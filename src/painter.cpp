#include "painter.hpp"
#include <new>
#include <poll.h>

namespace wayline {
namespace atlas {
pthread_mutex_t FileAccess::gate=PTHREAD_MUTEX_INITIALIZER;
void Backdrop::add(unsigned kind,double x,double y,const char* label){
    if(!*label||x<10||x>=Width-10||y<10||y>=Height-10)return;
    if(n>=MaxText||(kind<Village&&n>MaxText-140)||(kind<City&&n>MaxText-20))return;
    Label& l=labels[n++];
    l={short(x),short(y),kind,{}};
    memcpy(l.value,label,strlen(label)+1);
}
namespace {
constexpr unsigned ocean[Village]={0,0x103239,0x0a4170,0x112944,0x227aba,0x156198,
    0x27415c,0x253f56,0x35556e,0x426887,0x497496,0x6493b6,0x73a4c8,0x80b2d7};
// Keep water and parks distinct from the warm road hierarchy. The worker
// receives a copy of the palette choice with the camera, never a UI global.
constexpr unsigned ember[Village]={0,0x18282a,0x1e344b,0x39151e,0x6186a1,0x416078,
    0x522a31,0x682b36,0x9e3645,0xc34750,0xd65354,0xe46c68,0xf18a75,0xffb098};
constexpr double widths[Village]={0,0,0,0,1.8,1.8,.8,1.1,2.1,2.75,3.4,4.,4.75,5.6};
struct Draw {
    Backdrop& frame;
    Ink ink;
    const Camera& camera;
    const unsigned* colours;
    int budget=16000000;
    double x0,y0,dx,dy;
    Draw(Backdrop& f,uint8_t* rank):frame(f),ink(f.pixels,f.Width,f.Height,rank),camera(f.camera),
        colours(camera.ember?ember:ocean){}
    double x(const uint8_t* p)const{return x0+le16(p)*dx;}
    double y(const uint8_t* p)const{return y0+le16(p+2)*dy;}
    // This is an even/odd fill of clipped OSM areas. Bound both the number
    // of crossings and the total per-frame work, even for malformed geometry.
    void area(const uint8_t* p,unsigned n,unsigned colour){
        if(n>4096)return;
        double top=frame.Height,bottom=0;
        for(unsigned i=0;i<n;i++){
            double v=y(p+i*4);top=std::min(top,v);bottom=std::max(bottom,v);
        }
        int j0=std::max(0,int(ceil(top))),j1=std::min(int(frame.Height),int(ceil(bottom)));
        if(j1<=j0||int(n)*(j1-j0)>budget)return;
        budget-=n*(j1-j0);
        for(int j=j0;j<j1;j++){
            int xs[128];unsigned cuts=0;
            const uint8_t* a=p+4*(n-1);
            double ya=y(a);
            for(unsigned i=0;i<n;i++){
                const uint8_t* b=p+4*i;
                double yb=y(b);
                if((ya>j)!=(yb>j)){
                    if(cuts==128)return;
                    double xa=x(a);
                    xs[cuts++]=int(ceil(xa+(j-ya)*(x(b)-xa)/(yb-ya)));
                }
                ya=yb;a=b;
            }
            std::sort(xs,xs+cuts);
            for(unsigned i=1;i<cuts;i+=2){
                int l=std::max(0,xs[i-1]),r=std::min(xs[i],int(frame.Width));
                if(l>=r)continue;
                if((budget-=r-l)<0)return;
                ink.span(l,r,j,colour);
            }
        }
    }
    void feature(unsigned type,const char* label,int lon,int lat,int step,const uint8_t* p,unsigned n){
        if(budget<1)return;
        x0=frame.Width*.5+(lon-camera.centre.lon)*camera.sx;
        y0=frame.Height*.5+(camera.centre.lat-lat)*camera.sy;
        dx=step*camera.sx;dy=step*camera.sy;
        double a=x(p),b=y(p);
        if(type>=Village){
            if(type>Village || camera.metres<40)frame.add(type,a,b,label);
            return;
        }
        ink.kind=type<=Built?(type==Water?3:type==Green?2:1):int(type);
        if(type<=Built){area(p,n,colours[type]);return;}
        double mpp=camera.metres;
        double pen=std::max(.55,widths[type]*(camera.perspective?1.24:1.)*(mpp<4?1.05:mpp<10?.78:mpp<28?.59:mpp<85?.48:.38));
        double length=0,lx=0,ly=0;
        bool visible=false;
        for(unsigned i=1;i<n;i++){
            double u=x(p+4*i),v=y(p+4*i);
            if(std::max(a,u)>-6 && std::max(b,v)>-6 && std::min(a,u)<frame.Width+6 && std::min(b,v)<frame.Height+6){
                double d=std::max(fabs(u-a),fabs(v-b));
                budget-=int(std::min(1120.,d)+1);
                if(budget<=0)break;
                ink.stroke(a,b,u,v,pen,colours[type]);
                if(!visible||length<64){lx=(a+u)*.5;ly=(b+v)*.5;}
                visible=true;length+=d;
            }
            a=u;b=v;
        }
        if(*label&&visible&&((type>=Primary&&length>=24)||(mpp<=6&&length>=100)))
            frame.add(type,lx,ly,label);
    }
};
}
bool Painter::start(const char* dir){
    if(running_||!dir||!*dir)return running_;
    dir_=dir;stop_=false;reload_=true;pending_=ready_=false;submitted_={};
    views_[0]=new(std::nothrow) Backdrop;
    views_[1]=new(std::nothrow) Backdrop;
    rank_=static_cast<uint8_t*>(malloc(Backdrop::Width*Backdrop::Height));
    running_=views_[0]&&views_[1]&&rank_&&pthread_create(&thread_,nullptr,run,this)==0;
    if(!running_)stop();
    return running_;
}
void Painter::stop(){
    if(running_){
        pthread_mutex_lock(&lock_);stop_=true;pthread_mutex_unlock(&lock_);
        pthread_join(thread_,nullptr);running_=false;
    }
    tiles_.close();
    delete views_[0];delete views_[1];free(rank_);
    views_[0]=views_[1]=nullptr;rank_=nullptr;
}
void Painter::reload(){
    pthread_mutex_lock(&lock_);
    reload_=true;
    if(submitted_.metres>0)pending_=true;
    pthread_mutex_unlock(&lock_);
}
const Backdrop* Painter::request(const Camera& camera){
    if(!running_)return nullptr;
    pthread_mutex_lock(&lock_);
    if(ready_){front_=1-front_;ready_=false;}
    const Backdrop* f=views_[front_];
    if(!submitted_.covers(camera,68)){
        submitted_=wanted_=camera;pending_=true;
    }
    pthread_mutex_unlock(&lock_);
    // During a tight turn the camera rotates around the current fix.
    // Keep sampling the correctly registered ground while the next texture
    // is drawn. Flat maps use memcpy and require the smaller safe margin.
    return f->camera.covers(camera,camera.perspective?202:94)?f:nullptr;
}
void Painter::loop(){
    for(;;){
        pthread_mutex_lock(&lock_);
        bool quit=stop_,load=reload_,doWork=pending_&&!ready_;
        reload_=false;
        Camera c=wanted_;
        Backdrop& v=*views_[1-front_];
        if(doWork)pending_=false;
        pthread_mutex_unlock(&lock_);
        if(quit)return;
        if(load){
            FileAccess access;
            tiles_.open(dir_);
            pthread_mutex_lock(&lock_);date_=tiles_.date;region_=tiles_.region;invalid_=tiles_.rejected;pthread_mutex_unlock(&lock_);
        }
        if(!doWork){poll(nullptr,0,45);continue;}
        v.serial=++serial_;v.camera=c;v.n=0;v.tiles=v.bad=0;v.date=tiles_.date;
        int size=v.Width*v.Height;
        std::fill(v.pixels,v.pixels+size,c.ember?0x200e17:0x0a1e32);
        memset(rank_,0,size);
        if(tiles_.count()){
            int z=c.metres<=8?0:c.metres<=35?1:c.metres<=185?2:3;
            Box box;
            for(;;){
                int dx=int(std::min(360e6,(v.Width*.5+3)/c.sx));
                int dy=int(std::min(180e6,(v.Height*.5+3)/c.sy));
                box=Box::around(c.centre,dx,dy,z,*tiles_.region);
                if(z>=3||tiles_.weight(box,z)<(z>=2?3600000u:1650000u))break;
                z++;
            }
            v.layer=z;
            Draw render(v,rank_);
            for(int x=box.x0;x<=box.x1&&render.budget>0;x++){
                pthread_mutex_lock(&lock_);quit=stop_;pthread_mutex_unlock(&lock_);
                if(quit)return;
                for(int y=box.y0;y<=box.y1;y++){
                    TileView t=tiles_.find(key(z,x,y));
                    if(t.bytes){
                        if(tiles_.draw(t,render))v.tiles++;else v.bad++;
                    }
                }
            }
            if(render.budget<=0)v.bad++;
            std::sort(v.labels,v.labels+v.n,[](const Label& a,const Label& b){return a.kind>b.kind;});
        }
        pthread_mutex_lock(&lock_);ready_=true;pthread_mutex_unlock(&lock_);
    }
}
}
}
