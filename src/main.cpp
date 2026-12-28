#include "model.hpp"
#include "live.hpp"
#include "updates.hpp"
#include "nbt/app/car_data.hpp"
#include "atlas.h"
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <poll.h>
#include "nbt/app/clock.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/log.hpp"
#include "nbt/app/video.hpp"
#include "nbt/controller/input.hpp"
#include "nbt/ui/gl_presenter.hpp"

using namespace wayline;
using namespace nbt::app;
namespace {
constexpr int W=1440,H=540;
constexpr unsigned bg=0x030e1b, dim=0xaec5db, white=0xf8fcff, blue=0x69d6ff, amber=0xffbe64;
Updates updates;
uint32_t pixels[H][W];
alignas(4) unsigned char data[asset_size];
void rect(int x,int y,int w,int h,unsigned c){
    if(x>=W || x+w<=0 || w<=0)return;
    for(int j=std::max(0,y);j<std::min(H,y+h);++j)
        std::fill(pixels[j]+std::max(0,x),pixels[j]+std::min(W,x+w),c);
}
void dot(int x,int y,int r,unsigned c){
    for(int j=-r;j<=r;++j){
        int dx=int(sqrt(r*r-j*j)); rect(x-dx,y+j,dx*2+1,1,c);
    }
}
void line(int x,int y,int u,int v,int r,unsigned c){
    int n=std::max(1,std::max(abs(x-u),abs(y-v)));
    for(int i=0;i<=n;++i)dot(x+(u-x)*i/n,y+(v-y)*i/n,r,c);
}
unsigned blend(unsigned a,unsigned b,unsigned t){
    if(t==255)return b;
    unsigned rb=0xff00ff, g=0xff00;
    return ((((a&rb)*(256-t)+(b&rb)*t)>>8)&rb) | ((((a&g)*(256-t)+(b&g)*t)>>8)&g);
}
// Text coordinates refer to the baseline. A negative x right-aligns.
int text(int x,int y,int font,unsigned color,const char* format,...){
    char buf[128];
    va_list args; va_start(args,format); vsnprintf(buf,sizeof buf,format,args); va_end(args);
    if(x<0){
        x=-x;
        for(char* p=buf;*p;p++) x-=glyphs[font][*p>=32 && *p<127 ? *p-32:95].advance;
    }
    for(char* p=buf;*p;++p){
        const Glyph& g=glyphs[font][*p>=32 && *p<127 ? *p-32:95];
        for(int i=0;i<g.h;i++)for(int j=0;j<g.w;j++){
            int v=y+i+g.y,u=x+j+g.x;
            if(u>=0&&u<W&&v>=0&&v<H) pixels[v][u]=blend(pixels[v][u],color,data[g.pos+i*g.w+j]);
        }
        x+=g.advance;
    }
    return x;
}

enum Page {Vehicle,Overview,Journey,Battery,Charge,Plan,Options};
enum Icon {CarIcon,Tiles,Nav,Cell,Plug,Route,Sliders,Clock,Pin,Thermo,Flag,Graph,Bolt,Sun};
const char* const cases[]={"Motorway","Winter","DC charging","Signal lost"};
const char* const titles[]={"Vehicle","Overview","Journey","Battery","Charging","Energy plan","Settings"};

void icon(int i,int x,int y,unsigned color=blue){
    const unsigned char* mask=data+icon_offset+i*36;
    for(int j=0;j<36;++j)for(int k=0;k<36;++k){
        unsigned a=mask[j*504+k];
        if(a)pixels[y+j][x+k]=blend(pixels[y+j][x+k],color,a);
    }
}
void sprite(const Sprite& sp){
    for(int i=0;i<sp.h;++i)memcpy(pixels[i],data+sp.offset+i*sp.w*4,sp.w*4);
}
void wash(int x,int y,int w,int h,unsigned c,unsigned a){
    for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)
        pixels[j][i]=blend(pixels[j][i],c,a);
}
void level(int x,int y,int w,double pct,bool warn=false){
    const int len=std::isfinite(pct)?int(std::max(0.,std::min(100.,pct))*w/100.):0;
    for(int i=0;i<w;i++){
        unsigned c=i>=len?0x284461:warn?amber:blend(0x156dff,0x8fe6ff,255*i/std::max(1,len));
        int inset=i==0 || i==w-1?3:i<2 || i>=w-2?1:0;
        rect(x+i,y+inset,1,9-2*inset,c);
    }
}
void title(int sym,const char* name){
    icon(sym,924,117);
    text(972,148,6,white,"%s",name);
}
void metric(double number,const char* unit,int places=0,int font=11,unsigned color=white){
    int end=std::isfinite(number)?text(910,283,font,color,"%.*f",places,number):text(910,283,font,dim,"--");
    text(end+16,282,8,dim,"%s",unit);
}
void chargeRow(const char* label,double pct,bool warn=false){
    icon(Cell,905,326);
    text(954,357,4,white,"%s",label);
    if(std::isfinite(pct))text(-1314,359,7,warn?amber:white,"%.0f%%",pct);
    else text(-1314,359,7,dim,"--");
    level(906,382,406,pct,warn);
}
void bottom(int sym,const char* label){
    icon(sym,896,423,dim);
    text(946,452,2,dim,"%s",label);
}
void marker(int x,int y,int radius,unsigned color){
    // The map and chart markers stay inside the panel by at least their radius.
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        double d=radius-sqrt(double(i*i+j*j));
        if(d<=0)continue;
        unsigned& pixel=pixels[y+j][x+i];
        pixel=blend(pixel,bg,unsigned(255*std::min(d,1.)));
        if(d>2)pixel=blend(pixel,white,unsigned(255*std::min(d-2,1.)));
        if(d>5)pixel=blend(pixel,color,unsigned(255*std::min(d-5,1.)));
    }
}

// Fixed, aligned map artwork. Import the optional layer once, never per frame.
// Keep Wayline's own header and attribution outside the imported region.
void installLayer(){
    if(!updates.external)return;
    unsigned char* layer=data+roadMap.offset;
    for(int y=76;y<489;y++)for(int x=0;x<920;x++){
        unsigned char* dst=layer+(y*920+x)*4;
        if(updates.legacy){
            // The v1 pack used a smaller frame and a scale of 376.
            int xx=int(std::lround(63+(x-86)*376./458));
            int yy=int(std::lround(79+(y-164)*376./458));
            if(xx>=0 && xx<672 && yy>=0 && yy<329)
                memcpy(dst,updates.map+4*(yy*672+xx),4);
        }else{
            const unsigned char* src=updates.map+2*(y*920+x);
            unsigned n=src[0]+256u*src[1];
            dst[0]=(n&31)*255/31;dst[1]=((n>>5)&63)*255/63;dst[2]=(n>>11)*255/31;
        }
    }
}

struct State:Trip {
    Car car;
    // A standalone charging preview can be opened without resetting the drive.
    Trip station;
    int menu=1,previous=Journey,rate=30;
    bool editing=false;
    uint64_t now=0;
    State(){page=Journey;station.scenario=Charging;}
    bool demo()const{return page!=Vehicle && page!=Options;}
    bool separate()const{return page==Charge && scenario!=Charging && scenario!=Dropped;}
    Trip& active(){return separate()?station:*static_cast<Trip*>(this);}
    const Trip& active()const{return separate()?station:*static_cast<const Trip*>(this);}
    void back(){
        if(editing)editing=false;
        else if(page==Options)page=previous;
        else if(page==Vehicle)quit=true;
        else page=Vehicle;
    }
    void options(){
        if(page==Options){editing=false;page=previous;}
        else {previous=page;page=Options;menu=1;}
    }
    void cycle(int d){
        change(d);
        int& view=page==Options?previous:page;
        if(view==Charge && scenario!=Charging && scenario!=Dropped)view=Battery;
    }
    void dial(int d){
        if(!d)return;
        if(page!=Options){page=(page+6+d%6)%6;return;}
        if(!editing){menu=(menu+5+d%5)%5;return;}
        int delta=d>0?1:-1;
        if(menu==1)adjust(delta);
        if(menu==2)rate=rate==1?(delta>0?10:30):rate==10?(delta>0?30:1):(delta>0?1:10);
        if(menu==3)cycle(delta);
    }
    void restart(){active().seconds=0; active().paused=false;}
    void press(){
        if(page==Options){
            if(menu==0){page=Journey;editing=false;}
            else if(menu==4){page=previous==Vehicle?Journey:previous;restart();}
            else editing=!editing;
        }else if(page==Vehicle)options();
        else if(active().seconds>=active().duration())restart();
        else active().paused=!active().paused;
    }
};

// The demo clock follows simulated time, including pause and playback speed.
int minute(double seconds){return 9*60+36+int(seconds/60);}
void clockText(int right,int y,int font,int when){
    text(-right,y,font,white,"%02d:%02d",when/60%24,when%60);
}
void header(const State& t){
    text(102,49,5,white,"Wayline");
    int first=t.page<3?0:t.page==Options?4:3;
    for(int i=0;i<3;i++){
        int j=first+i,x=385+i*237;
        bool on=t.page==j;
        icon(j,x-3,21,on?blue:dim);
        text(x+41,49,on?3:2,on?white:dim,"%s",titles[j]);
        if(on)rect(x-9,66,177,3,blue);
    }
    if(t.demo()){
        const Trip& trip=t.active();
        text(236,48,1,blue,"DEMO");
        if(trip.seconds>=trip.duration())text(-1277,48,2,dim,"Finished");
        else if(trip.paused)text(-1277,48,2,dim,"Paused");
        else text(-1277,48,2,dim,"%s  %dx",trip.scenario==Charging?"DC":trip.scenario==Winter?"Winter":"",t.rate);
        rect(1300,29,1,21,0x475b70);
        clockText(1393,49,3,minute(trip.seconds));
    }else if(t.page==Vehicle){
        text(231,48,1,blue,"READ ONLY");
        double out=t.car.fields[2].fresh(t.now);
        if(std::isfinite(out)){
            icon(Sun,1167,20,white);text(1213,48,2,white,"%.1f\177C",out);
        }
        rect(1300,29,1,21,0x475b70);
        text(-1393,49,2,dim,"iDrive");
    }else text(-1393,48,2,blue,"Demo settings");
}
void vehiclePage(const State& t){
    sprite(vehicle);
    double v[5];int valid=0;
    for(int i=0;i<5;i++){v[i]=t.car.fields[i].fresh(t.now);valid+=std::isfinite(v[i]);}
    text(57,495,6,white,"BMW i3");text(188,495,2,dim,"120 Ah");
    if(std::isfinite(v[4]))text(-780,493,2,dim,"%.0f mi",v[4]/1.609344);
    else if(!valid)text(-780,493,2,dim,t.car.connected?"Waiting for iDrive":"No vehicle connection");
    title(Route,"Electric range");
    metric(v[0]/1.609344,"mi");
    chargeRow("Reported charge",v[1]);
    bottom(Thermo,"Cabin");
    if(std::isfinite(v[3]))text(-1304,452,4,white,"%.1f\177C",v[3]);
    else text(-1304,452,4,dim,"--");
}
void mapView(const Trip& t){
    sprite(roadMap);
    const int count=int(sizeof track/sizeof *track);
    int k=0;
    while(k+1<count && track[k+1].mi<=t.miles()){
        line(track[k].x,track[k].y,track[k+1].x,track[k+1].y,3,0x627e99);
        ++k;
    }
    text(24,519,0,white,"~ OpenStreetMap contributors");
    const bool delayed=updates.delay && t.miles()*100<updates.to;
    if(updates.external || delayed){
        wash(304,489,487,46,bg,212);
        if(updates.external)text(324,519,1,blue,"M40 pack");
        if(delayed){
            text(-770,519,1,amber,"Delay +%d min   %02d:%02d UTC",updates.delay,
                int(updates.stamp/3600%24),int(updates.stamp/60%60));
            for(int i=k;i+1<count;i++){
                if(track[i].mi*100>=updates.to || track[i+1].mi*100<=updates.from)continue;
                line(track[i].x,track[i].y,track[i+1].x,track[i+1].y,3,amber);
            }
        }
    }
    int tx=track[count-1].x,ty=track[count-1].y;
    marker(tx,ty,16,0x058af6);dot(tx,ty,4,white);
    int x=track[k].x,y=track[k].y;
    marker(x,y,26,0x036ccc);
    int n=k;
    while(n<count-1 && track[n].mi-track[k].mi<.75)n++;
    double angle=atan2(track[n].y-track[k].y,track[n].x-track[k].x);
    if(n==k || t.scenario==Charging)dot(x,y,6,white);
    else {
        double dx=cos(angle),dy=sin(angle);
        for(int j=-16;j<=16;j++)for(int i=-16;i<=16;i++){
            double u=i*dx+j*dy,v=std::abs(j*dx-i*dy);
            double edge=std::min((14-u)*.5-v,u+6-.42*v);
            if(edge<=-.5)continue;
            unsigned& pixel=pixels[y+j][x+i];
            pixel=blend(pixel,white,unsigned(255*std::min(edge+.5,1.)));
        }
    }
}
void route(const State& t,const Pack& p,const Energy& e){
    mapView(t);
    const int arrival=minute(t.seconds+t.left()*3600/54);
    const double charge=e.arrival(t.left());
    title(Pin,"Oxford");
    if(t.page==Overview){
        text(917,246,9,white,"%02d:%02d",arrival/60%24,arrival%60);
        text(1136,246,4,dim,t.left()<=0?"arrived":t.scenario==Charging?"if leaving now":"arrival");
        text(920,299,4,dim,"%.1f mi   /   Via M40",t.left());
        rect(906,330,408,1,0x354b64);
        text(906,380,2,dim,"Range");text(-1314,380,3,white,"%.0f mi",e.range());
        text(906,450,2,dim,"Battery");text(-1314,450,3,blue,"%.0f%%",p.soc);
    }else{
        metric(t.left(),"mi",1);
        if(charge>=0)chargeRow("On arrival",charge,charge<e.reserve);
        else text(906,359,6,amber,"Charge before departure");
        bottom(Clock,t.left()<=0?"Arrived":t.scenario==Charging?"If leaving now":"Arrival");
        clockText(1304,452,3,arrival);
    }
}
void curveLine(int x,int y,int u,int v,int floor,unsigned c){
    for(int i=x;i<u;i++){
        int a=y+(v-y)*(i-x)/(u-x);
        for(int j=a;j<floor;++j)
            pixels[j][i]=blend(pixels[j][i],0x2ab8ff,154*(floor-j)/(floor-a));
    }
    line(x,y,u,v,2,c);
}
void point(int x,int y){
    dot(x,y,11,0x081c35);dot(x,y,8,blue);dot(x,y,4,white);
}
void battery(const Trip& t,const Pack& p){
    text(64,140,6,white,"Pack power");text(-776,138,2,dim,"Last 2 min");
    for(int y=190;y<=460;y+=45)rect(67,y,710,1,0x29465f);
    int px=0,py=0;
    for(int i=0;i<=120;i++){
        double sec=t.seconds-120+i;
        if(sec<0)continue;
        double k=t.power(sec);
        int x=67+i*709/120,y=int(280-k*(t.scenario==Charging?2.2:5.0));
        if(px)curveLine(px,py,x,y,460,0x40baff);
        px=x;py=y;
    }
    rect(67,279,710,2,0x8bafca);
    point(px,py);
    text(68,498,1,dim,"-2 min");text(392,498,1,dim,"-1 min");text(-776,498,1,dim,"Now");
    double kw=p.kw();
    title(Cell,fabs(kw)<.05?"Idle":kw<0?"Discharging":t.scenario==Charging?"Charging":"Regenerating");
    metric(kw,"kW",1,10);
    chargeRow("Battery",p.soc);bottom(Thermo,"Pack");
    text(-1304,452,3,white,"%.1f\177C",p.temp);
}
void charging(const Trip& t,const Pack& p){
    int mins=int(ceil((t.duration()-t.seconds)/60));
    text(71,146,7,white,mins?"DC charging":"Target reached");text(-772,146,3,blue,"CCS");
    const unsigned frame=0x4d95cd;
    rect(82,205,659,3,frame);rect(82,365,659,3,frame);
    rect(82,205,3,163,frame);rect(738,205,3,163,frame);
    rect(741,246,19,3,frame);rect(757,246,3,80,frame);rect(741,324,19,3,frame);
    for(int i=0;i<24;i++){
        int x=95+i*53/2;
        double fraction=std::max(0.,std::min(1.,p.soc*.24-i));
        int lit=int(std::lround(21*fraction));
        rect(x,219,21,134,0x19334b);
        rect(x,219,21,3,0x315471);
        for(int j=0;j<134;j++)rect(x,219+j,lit,1,blend(0x09325c,0x34c6ff,195-j*185/134));
        rect(x,219,lit,3,0xa5eeff);
    }
    text(85,448,6,white,"%.0f%% charged",p.soc);text(-745,448,4,dim,"80%% target");
    title(Clock,"Time to 80%");
    metric(mins,"min");
    icon(Cell,905,326);text(954,357,4,white,mins?"Charging":"Complete");
    text(-1314,359,7,white,"%.0f kW",p.kw());
    level(906,382,406,p.soc);bottom(Flag,mins?"Ready at":"Reached at");
    clockText(1304,452,3,minute(t.duration()));
}
void plan(const Trip& t,const Pack& p,const Energy& e){
    double a=e.arrival(t.left()),miles=(a-t.reserve)*e.full()*.01;
    bool low=miles<0;
    text(65,142,7,white,"London to Oxford");text(-774,142,3,dim,"%.1f mi",t.left());
    // The chart shares one linear charge scale with the adjustable reserve.
    int left=70,right=768,base=443;
    auto y=[&](double pct){return base-int(std::max(0.,pct)*2.9);};
    int start=y(p.soc),end=y(a),mark=y(t.reserve);
    curveLine(left,start,right,end,base,blue);
    for(int x=70;x<769;x+=15)rect(x,mark,9,2,low?amber:dim);
    point(left,start);point(right,end);
    text(left,start-19,4,white,"%.0f%%",p.soc);
    text(-765,end-19,4,low?amber:white,"%.0f%%",a);
    text(339,mark-13,1,white,"%d%% reserve",t.reserve);
    text(65,486,2,dim,"Departure");text(-769,486,2,dim,"Arrival");
    title(Flag,low?"Below reserve":"Above reserve");
    metric(fabs(miles),"mi",0,11,low?amber:white);
    if(a<0)text(906,359,6,amber,"Charge before departure");
    else chargeRow("On arrival",a,low);
    bottom(Route,"Remaining");text(-1304,452,3,white,"%.1f mi",t.left());
}
void settings(const State& t){
    const char* labels[]={"Route","Arrival reserve","Playback speed","Scenario","Restart demo"};
    const int syms[]={Route,Cell,Clock,CarIcon,Flag};
    for(int i=0;i<5;i++){
        int y=101+82*i;
        bool selected=t.menu==i;
        if(selected){
            for(int j=0;j<66;j++)wash(45,y+j,750,1,0x339dff,28+j/2);
            for(int x=0;x<727;x++)rect(55+x,y+64,1,2,blend(0x156dff,0x8fe6ff,255*x/726));
        }else rect(65,y+72,714,1,0x2f4661);
        icon(syms[i],75,y+14,selected?blue:dim);
        text(136,y+43,4,white,"%s",labels[i]);
        char label[64];
        switch(i){
            case 0:snprintf(label,sizeof label,"London to Oxford");break;
            case 1:snprintf(label,sizeof label,"%d%%",t.reserve);break;
            case 2:snprintf(label,sizeof label,"%dx",t.rate);break;
            case 3:snprintf(label,sizeof label,"%s",cases[t.scenario]);break;
            default:snprintf(label,sizeof label,">");break;
        }
        text(-759,y+43,3,selected?blue:dim,selected&&t.editing?"<  %s  >":"%s",label);
    }
    title(syms[t.menu],labels[t.menu]);
    switch(t.menu){
        case 0:
            text(910,237,7,white,"London to Oxford");
            text(910,296,4,dim,"54.2 mi via M40");break;
        case 1:
            metric(t.reserve,"%");
            text(906,357,2,dim,"Equivalent range");
            text(-1314,357,3,blue,"%.0f mi",t.capacity()*t.efficiency()*t.reserve/100);
            break;
        case 2:metric(t.rate,"x");break;
        case 3:
            text(910,250,8,white,"%s",cases[t.scenario]);
            text(910,312,4,dim,"Simulated readings");break;
        case 4:
            text(910,240,6,white,"Reset elapsed time");
            text(910,296,2,dim,"Keeps the selected reserve.");break;
    }
    rect(906,390,408,1,0x304963);
    text(906,453,2,white,"%s",t.menu==0?"Press to open Journey.":t.menu==4?"Press to restart.":t.editing?"Turn to adjust. Press to save.":"Press to edit. Back to return.");
}
void draw(const State& t){
    sprite(chrome);
    if(t.page==Vehicle)vehiclePage(t);
    else if(t.page==Options)settings(t);
    else{
        const Trip& active=t.active();
        Pack p=active.sample();
        Energy e={active.capacity(),active.efficiency(),p.soc,double(t.reserve)};
        if(!std::isfinite(p.soc)){
            sprite(vehicle);
            text(57,495,6,white,"BMW i3");
            text(910,192,7,amber,"Battery signal lost");
            text(910,267,4,dim,"Range and arrival unavailable.");
            text(910,340,2,white,"Choose a connected scenario");
            text(910,376,2,white,"in Settings to resume.");
        }else if(t.page==Journey || t.page==Overview)route(t,p,e);
        else if(t.page==Battery)battery(active,p);
        else if(t.page==Charge)charging(active,p);
        else plan(active,p,e);
    }
    header(t);
}
void input(State& t,int k){
    switch(k){
    case kHostKeyEscape:t.quit=true;break;
    case kHostKeyBackspace:t.back();break;
    case kHostKeyRight:t.dial(1);break;
    case kHostKeyLeft:t.dial(-1);break;
    case kHostKeyUp:case kHostKeyDown:
        if(t.page==Options)t.dial(k==kHostKeyUp?-1:1);
        else if(t.demo())t.adjust(k==kHostKeyUp?1:-1);
        break;
    case 'o':t.options();break;
    case kHostKeyTab:if(t.demo())t.cycle(1);else t.options();break;
    case 'r':if(t.demo())t.restart();break;
    case ' ':case kHostKeyReturn:t.press();break;
    }
}
void controller(void* ctx,const nbt_controller_wire_state&,const nbt::controller::Event& ev){
    State& t=*static_cast<State*>(ctx);
    t.dial(ev.rotation);
    if(ev.pressed&NBT_CONTROLLER_PUSH)t.press();
    if(ev.pressed&NBT_CONTROLLER_BACK)t.back();
    if(ev.pressed&NBT_CONTROLLER_OPTION)t.options();
    if(ev.pressed&NBT_CONTROLLER_TILT_UP)input(t,kHostKeyUp);
    if(ev.pressed&NBT_CONTROLLER_TILT_DOWN)input(t,kHostKeyDown);
    if(ev.pressed&NBT_CONTROLLER_TILT_RIGHT)t.dial(1);
    if(ev.pressed&NBT_CONTROLLER_TILT_LEFT)t.dial(-1);
}
}
int main(int argc,char** argv){
    log_init("wayline");
    Lifecycle life;
    if(life.init(argc,argv))return 1;
    const char* dir=getenv("NBT_ASSETS_DIR");
    char path[512];
    if(!dir)dir="build/resources";
    if(snprintf(path,sizeof path,"%s/wayline.bin",dir)>=int(sizeof path))return 1;
    FILE* f=fopen(path,"rb");
    if(!f)return 1;
    bool ok=fread(data,1,sizeof data,f)==sizeof data && fgetc(f)==EOF;
    fclose(f);
    if(!ok)return 1;
    const char* files=getenv("NBT_FILES_DIR");
    updates.loadMap(files);
    installLayer();
    uint64_t nextTraffic=0;
    State trip;
    CarData cds;
    trip.car.connected=cds.init();
    if(trip.car.connected || getenv("NBT_LAUNCH"))trip.page=Vehicle;
#ifdef WAYLINE_HEADUNIT
    trip.page=Vehicle;
#endif
    VideoEgl video;
    nbt::ui::GlPresenter gpu;
    nbt::controller::Input dial;
    VideoConfig cfg={"Wayline | BMW i3",W,H};
    nbt::ui::Frame frame={reinterpret_cast<unsigned char*>(pixels),W,H,W*4};
    if(!life.is_check_mode() && (!video.init(life.surface_id(),&cfg) ||
       (!video.cpu_only()&&!gpu.init(W,H))))return 1;
    draw(trip);
    if(!life.send_ready())return 1;
    uint64_t last=monotonic_ms(),refresh=0,nextRead=0;
    while(!trip.quit && !life.stopping()){
        uint64_t now=monotonic_ms();
        if(trip.demo())trip.active().step(std::min(250.,double(now-last))*trip.rate/1000.);
        last=now;
        life.tick(now,trip.demo()?"Wayline demo":"Wayline",nullptr);
        if(!life.is_check_mode()){
            HostEvent event;
            while(video.poll_event(&event)){
                if(event.type==HostEvent::kClose)trip.quit=true;
                if(event.type==HostEvent::kKeyDown)input(trip,event.key);
                refresh=0;
            }
            dial.poll(life.controller_fd(),controller,&trip);
            if(trip.car.connected && now>=nextRead && trip.page==Vehicle){
                trip.car.poll(cds,now);nextRead=now+1000;refresh=0;
            }
            if(files && (trip.page==Journey || trip.page==Overview) && now>=nextTraffic){
                updates.traffic(files);nextTraffic=now+3000;refresh=0;
            }
            if(now>=refresh){
                trip.now=now;draw(trip);refresh=now+100;
                if(video.cpu_only()){
                    if(!video.present_pixels(pixels,W,H,W*4))return 1;
                }else{
                    gpu.upload(frame);gpu.draw(video.window_width(),video.window_height());video.swap();
                }
            }
        }
        poll(nullptr,0,40);
    }
    gpu.shutdown();video.shutdown();life.close_fds();
    return 0;
}
