#pragma once
#include "atlas.hpp"

namespace wayline {
namespace atlas {

// A checked directory and four small blocks, even with a nationwide grid.
// Each process has its own read handle. No coordinates are written to disk.
class Heights {
    enum {Header=24+1024, MaxBytes=256*1024*1024, MaxBlocks=120000, MaxBlock=7204};
    struct Block {
        unsigned key=UINT_MAX;
        uint8_t data[MaxBlock];
        unsigned width()const{return data[0];}
        double at(unsigned x,unsigned y)const{
            if(x>=width()||y>=60)return NAN;
            unsigned i=y*width()+x;
            int v=data[1]==1?int(int16_t(le16(data+2)))+data[4+i]:int(int16_t(le16(data+4+2*i)));
            return v>=-500&&v<=9100?double(v):NAN;
        }
    };
    Block cache_[4];
    int fd_=-1;
    unsigned size_=0,slot_=0;
    uint8_t* entries_=nullptr;
    const Region* area_=nullptr;
    Signature file_;
    Heights(const Heights&)=delete;
    Heights& operator=(const Heights&)=delete;
    void close(){
        if(fd_>=0)::close(fd_);
        fd_=-1;free(entries_);entries_=nullptr;
        size_=date=0;area_=nullptr;
        for(auto& b:cache_)b.key=UINT_MAX;
    }
    Block* block(unsigned key){
        for(auto& b:cache_)if(b.key==key)return &b;
        unsigned a=0,b=size_;
        while(a<b){
            const unsigned i=(a+b)/2;
            TileView t=TileView::read(entries_+16*i);
            if(key<t.k){b=i;continue;}
            if(key>t.k){a=i+1;continue;}
            Block& next=cache_[(slot_++)%4];
            next.key=UINT_MAX;
            uint8_t* d=next.data;
            if(lseek(fd_,t.offset,SEEK_SET)!=long(t.offset)||!readExact(fd_,d,t.bytes)||
               crc(d,t.bytes)!=t.hash||d[0]<3||d[0]>60||d[1]<1||d[1]>2||
               t.bytes!=4u+60u*d[0]*d[1]){
                rejected=true;return nullptr;
            }
            next.key=key;return &next;
        }
        return nullptr;
    }
    double row(unsigned y,double u){
        const unsigned x=unsigned(u),key=(y/60)*7200+x;
        Block* b=block(key);
        if(!b)return NAN;
        double dx=(u-x)*b->width();
        unsigned k=unsigned(dx);
        double lower=b->at(k,y%60),fraction=dx-k;
        if(fraction<1e-7)return lower;
        if(++k==b->width()){b=x<7199?block(key+1):nullptr;k=0;}
        if(!b)return NAN;
        return lower+(b->at(k,y%60)-lower)*fraction;
    }
public:
    unsigned date=0,revision=0;
    bool rejected=false;
    Heights()=default;
    ~Heights(){close();}
    long bytes()const{return std::max(0L,file_.bytes);}
    bool open()const{return fd_>=0;}
    bool refresh(const char* dir,bool force,const Region* area=nullptr,unsigned day=0){
        bool changed=file_.changed(dir,"uk.wlh");
        if(!changed&&!force)return false;
        close();++revision;rejected=false;
        if(!file_.bytes)return true;
        int fd=openRead(dir,"uk.wlh");
        uint8_t h[24]={};
        const Region* r=fd>=0&&readExact(fd,h,sizeof h)?identify(h,'H'):nullptr;
        const unsigned n=le32(h+12);
        const unsigned stamp=le32(h+8);
        bool ok=r&&(!area||area->same(*r))&&validDate(stamp)&&(!day||stamp==day)&&
                n&&n<=MaxBlocks&&file_.bytes<=MaxBytes&&long(le32(h+20))==file_.bytes&&
                lseek(fd,0,SEEK_END)==file_.bytes&&lseek(fd,Header,SEEK_SET)==Header;
        auto* entries=ok?static_cast<uint8_t*>(malloc(n*16)):nullptr;
        ok=entries&&readExact(fd,entries,n*16)&&crc(entries,n*16)==le32(h+16);
        unsigned last=0,total=Header+n*16;
        for(unsigned i=0;i<n&&ok;i++){
            const TileView entry=TileView::read(entries+16*i);
            int x=int(entry.k%7200)-3600,y=1800-int(entry.k/7200);
            ok=x>=20*r->west&&x<20*r->east&&y<=20*r->north&&y>20*r->south&&
               (!i||entry.k>last)&&entry.offset==total&&entry.bytes>=184&&entry.bytes<=MaxBlock&&
               total<=MaxBytes-entry.bytes;
            last=entry.k;total+=entry.bytes;
        }
        if(!ok||long(total)!=file_.bytes){
            if(fd>=0)::close(fd);
            free(entries);rejected=true;return true;
        }
        area_=r;date=stamp;size_=n;entries_=entries;fd_=fd;return true;
    }
    double metres(Geo p){
        if(!area_||!area_->contains(p.lon,p.lat))return NAN;
        double u=(p.lon+180000000)/50000.,v=(90000000-p.lat)*.0012;
        if(u>=7200||v>=216000)return NAN;
        unsigned j=unsigned(v);
        double a=row(j,u);
        return v-j<1e-7?a:a+(row(j+1,u)-a)*(v-j);
    }
    // Use a recent fix only. Never borrow a route endpoint or a phone's
    // destination when the car is underground or the GPS has stopped.
    double atCar(const Car& car,uint64_t now){
        if(!open()||!car.gps.valid(now)||now-car.gps.at>1600||!(car.speed(now)>=8))return NAN;
        return metres(Geo::degrees(car.gps.lon,car.gps.lat));
    }
};

// Estimate the local terrain slope in the actual direction of travel. GLO-90
// describes a surface, not the deck of a bridge or a vehicle pitch sensor.
// Centre a short least-squares fit on the unsmoothed BMW position.
struct Incline {
    double slope=NAN,heading=NAN;
    unsigned revision=0;
    uint64_t stamp=0;
    double degrees()const{return atan(slope)*57.29577951308232;}
    static double sample(Heights& grid,Geo centre,double course){
        if(!std::isfinite(course)||!centre.valid())return NAN;
        const double east=sin(course)/(.111195*centre.scale()),north=cos(course)/.111195;
        double h[5];
        for(int i=0;i<5;++i){
            int distance=(i-2)*40;
            Geo p={int32_t(centre.lon+lround(distance*east)),int32_t(centre.lat+lround(distance*north))};
            h[i]=grid.metres(p);
            if(!std::isfinite(h[i])||(i&&fabs(h[i]-h[i-1])>10.))return NAN;
        }
        // A sharp crest, cut or abrupt change in the surface is ambiguous.
        if(fabs(h[0]+h[4]-2*h[2])>10.)return NAN;
        double ratio=(2.*(h[4]-h[0])+h[3]-h[1])/400.;
        return fabs(ratio)<=.18?ratio:NAN;
    }
    void observe(Heights& grid,const Fix& fix,double course,uint64_t courseAt,double speed,uint64_t now){
        if(!grid.open()||!(speed>=8.)||!std::isfinite(course)||!fix.valid(now)||
           now-fix.at>2100||!courseAt||now<courseAt||now-courseAt>3200){
            *this=Incline();return;
        }
        if(stamp==fix.at&&revision==grid.revision)return;
        bool continuous=stamp&&fix.at>stamp&&fix.at-stamp<=2100&&revision==grid.revision;
        double alignment=continuous?cos(heading-course):1.;
        double value=alignment<.77?NAN:sample(grid,Geo::degrees(fix.lon,fix.lat),course);
        if(continuous&&alignment>.94&&std::isfinite(slope)&&std::isfinite(value)){
            double amount=1.-std::exp(-.0016*double(fix.at-stamp));
            value=slope+(value-slope)*amount;
        }
        slope=fabs(value)<.003?0.:value;
        heading=course;stamp=fix.at;revision=grid.revision;
    }
};

// Build a small road profile incrementally. The UI never scans an entire
// motorway route in one frame. Progress is saved in memory for this route only.
struct RoadHeights {
    enum {Limit=8192};
    float samples[Limit+1]={};
    unsigned id=0,stamp=0,crc=0,revision=0,length=0,steps=0,filled=0,usable=0;
    bool ready()const{return steps&&filled==steps+1&&usable*5>=steps*4;}
    bool matches(const RouteBook& b)const{
        const Route* r=b.active();
        return r&&length==r->length&&id==r->id&&stamp==r->stamp&&crc==b.activeCrc;
    }
    void advance(Heights& grid,const RouteBook& b){
        const Route* r=b.active();
        if(!grid.open()||!r||!r->length){length=steps=0;return;}
        if(!matches(b)||revision!=grid.revision){
            id=r->id;stamp=r->stamp;crc=b.activeCrc;revision=grid.revision;
            length=r->length;filled=usable=0;
            steps=std::min(unsigned(Limit),std::max(1u,(length+149)/150));
        }
        const double span=double(length)/steps;
        for(unsigned k=0;k<16&&filled<=steps;k++){
            double h=grid.metres(r->point(span*filled));
            if(filled&&std::isfinite(h)&&std::isfinite(samples[filled-1])&&
               fabs(h-samples[filled-1])<=span*.18)++usable;
            samples[filled++]=float(h);
        }
    }
    struct Leg {
        double net=0,lowest=0,highest=0,swing=0;
        void add(double delta){
            net+=delta;
            lowest=std::min(lowest,net);
            highest=std::max(highest,net);
            swing=std::max(swing,net-lowest);
        }
        void append(const RoadHeights* grid,double from,double to,double draw,double load){
            if(to<=from)return;
            if(!grid){add((to-from)*kMiles*draw);return;}
            const double span=double(grid->length)/grid->steps;
            for(unsigned j=unsigned(std::max(0.,from)/span);j<grid->steps&&j*span<to;j++){
                const double start=std::max(from,j*span),end=std::min(to,(j+1)*span);
                if(end<=start)continue;
                double miles=(end-start)*kMiles;
                double delta=grid->samples[j+1]-grid->samples[j];
                if(!std::isfinite(delta)||fabs(delta)>span*.18){add(miles*draw);continue;}
                // A descent offsets wheel work first. Only excess energy can be
                // recovered. The independent electrical loads keep drawing power.
                double aux=miles*std::min(draw,load);
                double potential=RoadModel::hill(delta)*(end-start)/span;
                double wheels=(miles*draw-aux)*RoadModel::drive()+potential;
                add(aux+wheels*(wheels<0?RoadModel::recovery():1./RoadModel::drive()));
            }
        }
    };
    static Leg onboard(const RoadHeights* grid,const Route& r,double from,const RoadCost& prices,double fallback){
        Leg leg;
        // One forward pass over the remaining changes of pace and height.
        // A route restored from the on-disk cache has the same time anchors.
        double previous=0;
        unsigned time=r.seconds;
        for(unsigned i=0;i<r.nTurns;++i){
            const Turn& t=r.turns[i];
            if(t.at>from){
                double seconds=time>t.remain?time-t.remain:0.;
                double speed=seconds>0?(t.at-previous)*kMiles*3600./seconds:fallback;
                speed=limit(speed,7.5,90.);
                leg.append(grid,from,t.at,prices.draw(speed),prices.aux/speed);
                from=t.at;
            }
            previous=t.at;time=t.remain;
        }
        if(r.length>from)leg.append(grid,from,r.length,prices.draw(fallback),prices.aux/fallback);
        return leg;
    }

};
}
}
