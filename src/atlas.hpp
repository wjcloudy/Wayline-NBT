#pragma once
#include "routes.hpp"
#include <cstdlib>
#include <climits>
#include <sys/stat.h>

namespace wayline {
namespace atlas {
// Manager replaces files atomically. A repair can have exactly the old
// header and length even though it fixes a damaged tile, index or station.
// Compare metadata without scanning the entire map on each refresh.
struct Signature {
    uint8_t header[24]={};
    long bytes=0;
    time_t modified=0;
    uint64_t fileId=0;
    bool changed(const char* dir,const char* name){
        Signature newer;
        int fd=openRead(dir,name);
        if(fd>=0){
            struct stat info{};
            if(!fstat(fd,&info)){
                newer.modified=info.st_mtime;
                // Atomic replacement gets a new inode even if Manager
                // installs a repair within the very same timestamp tick.
                newer.fileId=uint64_t(info.st_ino);
                newer.bytes=uint64_t(info.st_size)>LONG_MAX?-1:long(info.st_size);
            }else{
                newer.bytes=lseek(fd,0,SEEK_END);
                if(lseek(fd,0,SEEK_SET)<0)newer.bytes=-1;
            }
            if(newer.bytes>0&&!readExact(fd,newer.header,std::min(size_t(newer.bytes),sizeof newer.header)))newer.bytes=-1;
            ::close(fd);
        }
        if(newer.fileId==fileId&&newer.modified==modified&&newer.bytes==bytes&&
           !memcmp(header,newer.header,sizeof header))return false;
        *this=newer;return true;
    }
};
struct Box {
    int x0,y0,x1,y1;
    static Box around(Geo centre,int dx,int dy,int z,const Region& r=home()){
        int size=1<<shift(z),x=centre.lon-r.west*1000000,y=r.north*1000000-centre.lat;
        int maxX=(r.east-r.west)*1000000/size,maxY=(r.north-r.south)*1000000/size;
        return {std::max(0,x-dx)/size,std::max(0,y-dy)/size,
                std::min(maxX,(x+dx)/size),std::min(maxY,(y+dy)/size)};
    }
};
struct TileView {
    unsigned k,offset,bytes,hash;
    static TileView read(const uint8_t* p){return {le32(p),le32(p+4),le32(p+8),le32(p+12)};}
};
class Tiles {
    int file_=-1;
    uint8_t* index_=nullptr;
    uint8_t* tile_=nullptr;
    unsigned count_=0;
    Tiles(const Tiles&)=delete;
    Tiles& operator=(const Tiles&)=delete;
public:
    const Region* region=&home();
    unsigned date=0,fingerprint=0;
    bool rejected=false;
    Tiles()=default;
    ~Tiles(){close();}
    void close(){
        if(file_>=0)::close(file_);
        file_=-1;
        free(index_);free(tile_);index_=tile_=nullptr;
        count_=date=fingerprint=0;region=&home();
    }
    // A replacement pack is accepted only after validating the complete
    // directory and bounds. Each accessed tile has a separate checksum.
    bool open(const char* dir){
        int f=openRead(dir,"uk.wlv");
        if(f<0){close();rejected=false;return false;}
        uint8_t h[24];
        const Region* next=readExact(f,h,sizeof h)?identify(h,'V'):nullptr;
        bool ok=next;
        unsigned n=ok?le32(h+12):0;
        if(!ok||!validDate(le32(h+8))||!n||n>maxTiles||le32(h+20)>maxPackBytes||
           lseek(f,0,SEEK_END)!=long(le32(h+20))||lseek(f,24,SEEK_SET)!=24){
            ::close(f);rejected=true;return false;
        }
        uint8_t* idx=(uint8_t*)malloc(n*16);
        ok=idx&&readExact(f,idx,n*16)&&crc(idx,n*16)==le32(h+16);
        unsigned before=0,end=24+n*16,max=0;
        for(unsigned i=0;i<n&&ok;i++){
            TileView t=TileView::read(idx+i*16);
            ok=validKey(t.k,*next)&&(!i||t.k>before)&&t.offset==end&&t.bytes>=8&&
               t.bytes<=maxTileBytes&&t.offset<=maxPackBytes-t.bytes;
            before=t.k;end=t.offset+t.bytes;max=std::max(max,t.bytes);
        }
        uint8_t* buf=(ok&&end==le32(h+20))?(uint8_t*)malloc(max):nullptr;
        if(!buf){free(idx);::close(f);rejected=true;return false;}
        close();
        region=next;index_=idx;count_=n;tile_=buf;file_=f;date=le32(h+8);fingerprint=le32(h+16);
        rejected=false;return true;
    }
    unsigned count()const{return count_;}
    TileView entry(unsigned i)const{return i<count_?TileView::read(index_+i*16):TileView{};}
    TileView find(uint32_t k)const{
        unsigned a=0,b=count_;
        while(a<b){
            unsigned i=(a+b)/2;
            TileView t=entry(i);
            if(t.k==k)return t;
            if(k<t.k)b=i;else a=i+1;
        }
        return {};
    }
    unsigned weight(Box box,int z)const{
        unsigned bytes=0;
        for(int x=box.x0;x<=box.x1;x++)for(int y=box.y0;y<=box.y1;y++)
            bytes+=find(key(z,x,y)).bytes;
        return bytes;
    }
    template<class Render> bool draw(TileView tile,Render& out){
        if(!tile.bytes||file_<0||tile.bytes>maxTileBytes||lseek(file_,long(tile.offset),SEEK_SET)!=long(tile.offset)||
           !readExact(file_,tile_,tile.bytes)||crc(tile_,tile.bytes)!=tile.hash)return false;
        Buffer b(tile_,tile.bytes);
        int z=tile.k>>24,step=1<<(z*2);
        int x=int(tile.k>>12&4095)*tileMax*step+region->west*1000000,y=region->north*1000000-int(tile.k&4095)*tileMax*step;
        while(b.left){
            unsigned type=b.u8(),len=b.u8(),count=b.u16();
            const uint8_t* points=b.take(count*4);
            char text[33];
            if(!points||!count||type>=Count||!type||!b.string(text,sizeof text,len))return false;
            if(type>=Village?(count!=1||!len):count<(type<=Built?3u:2u))return false;
            for(unsigned j=0;j<count*4;j+=2)if(le16(points+j)>tileMax)return false;
            out.feature(type,text,x,y,step,points,count);
        }
        return b.finished();
    }
};
struct Place {
    Geo p;
    unsigned kw,flags;
    char name[45];
};
struct Nearby {
    double dist;
    Place place;
    unsigned pins;
    const Region* source;
    unsigned edition;
    bool directory;
};
class Chargers {
    Place* sites_=nullptr;
    Chargers(const Chargers&)=delete;
    Chargers& operator=(const Chargers&)=delete;
public:
    const Region* region=&home();
    unsigned count=0,date=0;
    bool rejected=false;
    Chargers()=default;
    ~Chargers(){free(sites_);}
    bool open(const char* dir,const Region* expected=nullptr,const char* filename="uk.wlc",unsigned earliest=0){
        if(expected&&!expected->same(*region)){free(sites_);sites_=nullptr;count=date=0;}
        int f=openRead(dir,filename);
        if(f<0){free(sites_);sites_=nullptr;count=date=0;rejected=false;return false;}
        rejected=true;
        uint8_t h[20];
        const Region* candidate=readExact(f,h,20)?identify(h,'C'):nullptr;
        bool ok=candidate&&(!expected||expected->same(*candidate))&&validDate(le32(h+8))&&le32(h+8)>=earliest;
        unsigned n=ok?le32(h+12):0;
        long bytes;
        if(!ok||!n||n>maxPlugs||(bytes=lseek(f,0,SEEK_END))<long(20+n*13)||
           bytes>long(20+n*56)||lseek(f,20,SEEK_SET)!=20){
            ::close(f);return false;
        }
        bytes-=20;
        uint8_t* raw=(uint8_t*)malloc(bytes);
        ok=raw&&readExact(f,raw,size_t(bytes))&&crc(raw,bytes)==le32(h+16);
        ::close(f);
        // Construct Place objects with ordinary new only for a checked count.
        if(!ok){free(raw);return false;}
        Place* next=static_cast<Place*>(calloc(n,sizeof(Place)));
        if(!next){free(raw);return false;}
        Buffer b(raw,bytes);
        for(unsigned i=0;i<n&&ok;i++){
            Place& p=next[i];
            p.p=Geo::read(b);p.kw=b.u16();p.flags=b.u8();
            ok=candidate->contains(p.p.lon,p.p.lat)&&p.kw<=1000&&
               p.flags<=7&&(!earliest||p.flags==1)&&b.string(p.name,sizeof p.name,b.u8())&&p.name[0];
        }
        free(raw);
        if(!ok||!b.finished()){free(next);return false;}
        free(sites_);sites_=next;count=n;region=candidate;date=le32(h+8);rejected=false;return true;
    }
    // Straight-line proximity for browsing, never treated as road distance.
    int nearby(Geo p,Nearby* list,int size,bool ccsOnly,int n=0,bool directory=false)const{
        double scale=p.scale();
        if(size<=0)return 0;
        for(unsigned i=0;i<count;i++){
            const Place& s=sites_[i];
            if(ccsOnly&&!(s.flags&1))continue;
            double dx=(s.p.lon-p.lon)*scale,dy=s.p.lat-p.lat,dsq=(dx*dx+dy*dy)*.111195*.111195;
            if(dsq>160935.*160935.)continue;
            if(n==size&&dsq>(list[n-1].dist+38)*(list[n-1].dist+38))continue;
            // An operator may list individual pedestals within one forecourt.
            // Group close, otherwise identical pins, keeping a real, nearest
            // coordinate. Never combine different plug, rating or access data.
            double d=sqrt(dsq);
            unsigned pins=1;
            for(int j=0;j<n;++j){
                const auto& a=list[j].place;
                // The separate CCS directory can include the same physical site
                // as the detailed map. Keep plug and access information.
                if(directory!=list[j].directory&&(s.flags&a.flags&1)&&
                   fabs(list[j].dist-d)<=38&&s.p.metres(a.p)<=38){
                    if(!list[j].place.kw)list[j].place.kw=s.kw;
                    pins=0;break;
                }
                if(fabs(list[j].dist-d)>38||s.kw!=a.kw||a.flags!=s.flags||
                   strcmp(a.name,s.name)||s.p.metres(a.p)>38)continue;
                if(d>=list[j].dist){
                    ++list[j].pins;
                    pins=0;
                }else{
                    pins=list[j].pins+1;
                    for(int k=j;k<n-1;k++)list[k]=list[k+1];
                    --n;
                }
                break;
            }
            if(!pins)continue;
            int pos=0;while(pos<n&&list[pos].dist<=d)pos++;
            if(pos>=size)continue;
            if(n<size)++n;
            for(int k=n-1;k>pos;--k)list[k]=list[k-1];
            list[pos]={d,s,pins,region,date,directory};
        }
        return n;
    }
};

// Manager Files may supply a newer edition of a single country. A failed
// update never discards a known-good copy or disables the other countries.
struct FastChargers {
    const char* assets=nullptr;
    Chargers country[3];
    Signature installed[3];
    unsigned baseline[3]={};
    bool invalid[3]={};
    bool rejected()const{return invalid[0]||invalid[1]||invalid[2];}
    unsigned count()const{return country[0].count+country[1].count+country[2].count;}
    unsigned long long bytes()const{
        unsigned long long result=0;
        for(const auto& file:installed)if(file.bytes>0)result+=file.bytes;
        return result;
    }
    bool refresh(const char* dir,bool force){
        if(!assets)return false;
        static const char* names[]={"ccs-uk.wlc","ccs-us.wlc","ccs-fr.wlc"};
        static const char* codes[]={"UK","US","FR"};
        bool any=false;
        for(int i=0;i<3;i++){
            bool changed=dir&&*dir&&installed[i].changed(dir,names[i]);
            if(!changed&&!force)continue;
            const Region* area=profile(codes[i]);
            Chargers& list=country[i];
            if(!baseline[i]||!installed[i].bytes){
                if(list.open(assets,area,names[i],20200101))baseline[i]=list.date;
            }
            if(installed[i].bytes)
                invalid[i]=!list.open(dir,area,names[i],std::max(20200101u,baseline[i]));
            else invalid[i]=!list.count||list.rejected;
            any=true;
        }
        return any;
    }
    int append(Geo p,Nearby* list,int size,int n)const{
        for(const auto& c:country){
            const Region& r=*c.region;
            if(p.lon<(r.west-4)*1000000||p.lon>(r.east+4)*1000000||
               p.lat<(r.south-2)*1000000||p.lat>(r.north+2)*1000000)continue;
            n=c.nearby(p,list,size,true,n,true);
        }
        return n;
    }
};
}
}
