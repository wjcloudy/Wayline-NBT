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
constexpr int W=1280,H=480;
constexpr unsigned bg=0x03080e, dim=0xadbdcc,
    white=0xf0f7ff, mint=0x76eed7, blue=0x63c5ff, amber=0xffbe64;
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
void value(int x,int y,int f,unsigned color,double v,const char* unit,int digits=1){
    int end=std::isfinite(v)?text(x,y,f,color,"%.*f",digits,v):text(x,y,f,dim,"--");
    text(end+7,y,f>=7?5:3,dim,"%s",unit);
}
void ring(int x,int y,int r,unsigned color){
    dot(x,y,r,0x06101b);dot(x,y,r-3,white);dot(x,y,r-6,color);
}

void sprite(const Sprite& sp,int x,int y){
    for(int i=0;i<sp.h;++i)memcpy(pixels[y+i]+x,data+sp.offset+i*sp.w*4,sp.w*4);
}
void divider(int x,int y,int w){
    for(int i=0;i<w;++i){
        int a=std::min(140,3*std::min(i,w-i));
        pixels[y][x+i]=blend(pixels[y][x+i],0x819bb2,a);
        pixels[y+1][x+i]=blend(pixels[y+1][x+i],0,a+36);
    }
}
void bar(int x,int y,int w,int h,double pct,double mark,unsigned color){
    rect(x-1,y-1,w+2,h+2,0x60707e);rect(x,y,w,h,0x04070a);
    int level=int(std::max(0.,std::min(100.,pct))*w*.01);
    for(int i=1;i<h-1;i++){
        int a=i<h/2?int(158*i/h):int(195-140*i/h);
        rect(x+1,y+i,w-2,1,blend(0x111820,0x687584,a));
        rect(x+1,y+i,level-2,1,blend(color,0x001c47,a));
    }
    rect(x+1,y+1,level-2,1,blend(color,white,118));
    if(mark>=0 && mark<=100){
        int mx=x+int(w*mark/100);
        rect(mx-2,y-4,5,h+8,0x070d10);rect(mx-1,y-4,3,h+8,white);
    }
}
enum Page {Journey,Battery,Plan,Vehicle,Options};
const char* const cases[]={"Motorway","Winter","DC charging","Signal lost"};
const char* const titles[]={"Journey","Battery","Energy plan","Vehicle information","Options"};
struct State:Trip {
    Car car;
    int menu=0, previous=Journey, rate=30;
    bool editing=false;
    uint64_t now=0;
    bool demo()const{return page!=Vehicle && page!=Options;}
    void back(){
        if(editing)editing=false;
        else if(page==Options)page=previous;
        else if(page==Vehicle)quit=true;
        else page=Vehicle;
    }
    void options(){
        if(page==Options){editing=false;page=previous;}
        else {previous=page;page=Options;menu=0;}
    }
    void changeValue(int d){
        if(menu==0)change(d);
        if(menu==1)adjust(d);
        if(menu==2)rate=rate==1?(d>0?10:30):rate==10?(d>0?30:1):(d>0?1:10);
    }
    void dial(int d){
        if(!d)return;
        if(page!=Options)page=(page+4+d%4)%4;
        else if(editing)changeValue(d>0?1:-1);
        else menu=(menu+5+d%5)%5;
    }
    void press(){
        if(page==Options){
            if(menu<3)editing=!editing;
            else if(menu==3){seconds=0;paused=false;page=Journey;}
            else options();
        }else if(page==Vehicle)options();
        else if(seconds>=duration()){seconds=0;paused=false;}
        else paused=!paused;
    }
};
void header(const State& t){
    const Sprite* icons[]={&rail1,&rail2,&rail3,&rail0,&rail4};
    int order[]={1,2,3,0,4};
    sprite(chrome,0,0);
    sprite(*icons[t.page],0,60+72*order[t.page]);
    text(266,40,5,white,"%s",titles[t.page]);
    if(t.demo()){
        text(837,37,2,blue,"DEMO");
        text(-1060,37,1,white,"%s",cases[t.scenario]);
        if(t.seconds>=t.duration())text(-1255,38,3,white,"Finished");
        else if(t.paused)text(-1255,38,3,white,"Paused");
        else text(-1255,38,3,white,"%dx    %02d:%02d",t.rate,int(t.seconds)/60,int(t.seconds)%60);
    }else{
        text(837,38,3,white,"BMW i3");
        text(-1255,38,2,blue,t.page==Vehicle?"READ ONLY":"WAYLINE  0.3");
    }
}
void footer(const State& t){
    const char* turn=t.page==Options?(t.editing?"Adjust":"Select"):"Change view";
    const char* push=t.page==Options?(t.menu<3?(t.editing?"Done":"Change"):t.menu==3?"Restart":"Return"):
        t.page==Vehicle?"Options":t.seconds>=t.duration()?"Restart":t.paused?"Resume":"Pause";
    text(89,459,2,white,"Turn");text(159,459,1,dim,"%s",turn);
    text(367,459,2,white,"Press");text(450,459,1,dim,"%s",push);
    text(646,459,2,white,"OPTION");text(759,459,1,dim,t.page==Options?"Return":"Settings");
    text(965,459,2,white,"BACK");text(1052,459,1,dim,t.page==Vehicle?"Exit":t.page==Options?(t.editing?"Done":"Return"):"Vehicle");
    if(t.demo())text(-1255,459,1,white,"%d mph",int(t.speed()));
}
void mapView(const State& t){
    if(updates.external){
        for(int i=0;i<363;++i)memcpy(pixels[i+60]+82,updates.map+i*672*4,672*4);
    }else sprite(roadMap,82,60);
    const int count=int(sizeof track/sizeof *track);
    int k=0;
    while(k+1<count && track[k+1].mi<=t.miles()){
        line(82+track[k].x,60+track[k].y,82+track[k+1].x,60+track[k+1].y,3,0x758c9d);
        ++k;
    }
    bool delayed=updates.delay && t.miles()*100<updates.to;
    if(updates.external || delayed){
        for(int y=381;y<423;++y)
            for(int x=375;x<754;++x){
                unsigned v=y==381?0x6892b6:y<401?0x1c344a:0x051120;
                pixels[y][x]=blend(pixels[y][x],v,std::min(215,(x-375)*8));
            }
        if(updates.external)text(416,407,0,blue,"M40 pack");
        if(delayed){
            text(-729,407,0,amber,"Delay +%d min   %02d:%02d UTC",updates.delay,
                int(updates.stamp/3600%24),int(updates.stamp/60%60));
            for(int i=k;i+1<count;i++){
                if(track[i].mi*100>=updates.to || track[i+1].mi*100<=updates.from)continue;
                line(82+track[i].x,60+track[i].y,82+track[i+1].x,60+track[i+1].y,3,amber);
            }
        }
    }
    const int tx=track[count-1].x+82,ty=track[count-1].y+60;
    ring(tx,ty,14,blue);
    for(int a=0;a<4;a++)for(int b=0;b<4;b++)rect(tx+3*a-6,ty+3*b-6,3,3,(a+b)%2?white:bg);
    int x=track[k].x+82,y=track[k].y+60;
    ring(x,y,19,0x0066bc);
    int n=k;
    while(n<count-1 && track[n].mi-track[k].mi<.75)n++;
    double angle=atan2(track[n].y-track[k].y,track[n].x-track[k].x);
    if(n==k || t.scenario==Charging)dot(x,y,6,white);
    else for(int i=0;i<=14;++i){
        int a=x+int((9-i)*cos(angle)),b=y+int((9-i)*sin(angle));
        line(a,b,a-int(i*.5*sin(angle)),b+int(i*.5*cos(angle)),1,white);
        line(a,b,a+int(i*.5*sin(angle)),b-int(i*.5*cos(angle)),1,white);
    }
}
void route(const State& t,const Pack& p,const Energy& e){
    mapView(t);
    double a=e.arrival(t.left()), miles=e.range()-t.left()-e.full()*e.reserve*.01;
    unsigned col=a<e.reserve?amber:blue;
    text(789,113,7,white,"Oxford");
    text(-1243,110,5,white,"%.1f mi",t.left());
    text(791,148,3,dim,t.left()==0?"Arrived":t.scenario==Charging?"If leaving now":"Via M40");
    text(-1243,148,3,dim,"%d min",int(ceil(t.left()/54*60)));
    divider(757,166,522);
    text(791,204,3,dim,"Battery");
    text(1031,204,3,dim,"On arrival");
    value(785,275,9,white,p.soc,"%",0);
    if(a<0)text(1028,264,5,amber,"Shortfall");
    else value(1025,275,9,col,a,"%",0);
    bar(791,294,449,15,p.soc,e.reserve,0x537893);
    if(a>0)bar(791,294,int(449*a/100),15,100,-1,col);
    rect(790+int(449*e.reserve/100),290,3,23,white);
    if(a<0)text(790,357,4,amber,"Charge before departure");
    else text(790,357,4,col,"%.1f mi %s reserve",fabs(miles),miles<0?"below":"above");
    text(790,398,3,dim,"Range %.0f mi",e.range());
    text(-1242,398,3,dim,"Reserve %d%%",t.reserve);
}
void row(int y,const char* label,double number,const char* unit,int decimals=1){
    text(790,y,3,dim,"%s",label);
    if(std::isfinite(number))text(-1242,y,4,white,"%.*f %s",decimals,number,unit);
    else text(-1242,y,4,dim,"--");
}
void vehiclePage(const State& t){
    sprite(vehicle,82,60);
    int valid=0;double v[5];
    for(int i=0;i<5;++i){v[i]=t.car.fields[i].fresh(t.now);valid+=std::isfinite(v[i]);}
    text(116,397,5,white,"BMW i3");
    text(-719,396,3,blue,"eDrive");
    text(790,111,6,white,"Vehicle data");
    const char* state=valid?"As reported by iDrive":t.car.connected?"Waiting for iDrive":"No vehicle connection";
    text(791,145,1,valid?blue:amber,"%s",state);
    divider(757,162,522);
    for(int y=219;y<=360;y+=47)divider(784,y,463);
    row(204,"Electric range",v[0]/1.609344,"mi",0);
    row(251,"Reported charge",v[1],"%");
    row(298,"Outside temperature",v[2],"\177C");
    row(345,"Cabin temperature",v[3],"\177C");
    row(392,"Mileage",v[4]/1.609344,"mi",0);
}
void battery(const State& t,const Pack& p,const Energy& e){
    sprite(vehicle,82,60);
    text(117,397,5,white,"%.1f%%",p.soc);
    bar(252,375,285,16,p.soc,e.reserve,blue);
    text(-716,397,5,white,"%.0f mi",e.range());
    text(790,105,4,white,"Pack power");
    text(-1245,104,2,p.kw()>0?mint:blue,"%s",p.kw()==0?"Idle":p.kw()>0?t.scenario==Charging?"Charging":"Regenerating":"Discharging");
    value(786,164,8,p.kw()>0?mint:white,p.kw(),"kW");
    text(-1242,162,1,dim,"Last 2 min");
    for(int y=177;y<=267;y+=10) for(int x=791;x<1243;x+=6)rect(x,y,2,1,0x23394e);
    for(int i=0;i<151;i++){
        double s=t.seconds-(150-i)*.8;
        if(s<0)continue;
        double k=t.power(s);
        int h=std::max(1,int(fabs(k)*1.13));
        unsigned c=k>0?mint:blue;
        for(int j=0;j<h;j++)
            rect(791+i*3,227+(k>0?-1:1)*j,3,1,blend(0x112e43,c,40+152*j/h));
        rect(791+i*3,227+(k>0?-1:1)*h,3,2,c);
    }
    rect(790,227,455,1,0x82919e);
    divider(757,275,522);
    divider(783,324,465);divider(783,368,465);
    text(791,310,3,dim,"%.1f V",p.volts);
    text(-1243,310,3,dim,"%+.1f A",p.amps);
    text(791,353,3,dim,"Pack %.1f \177C",p.temp);
    text(-1243,353,2,white,"%.1f to %.1f \177C",p.low,p.high);
    text(791,398,3,dim,"Usable energy");
    text(-1242,398,4,white,"%.1f / %.1f kWh",p.soc*.01*e.capacity,e.capacity);
}

void plan(const State& t,const Pack& p,const Energy& e){
    double need=100*t.left()/e.full()+e.reserve, add=(need-p.soc)*e.capacity/100;
    bool charging=t.scenario==Charging;
    unsigned col=add>0?amber:blue;
    text(121,113,4,dim,"London   >   Oxford");
    text(118,178,7,charging?blue:col,"%s",charging?(p.soc>=80?"Target reached":"DC charging"):add>0?"Top-up needed":"Within range");
    text(121,223,3,white,"%.1f miles at %.1f mi/kWh",t.left(),e.efficiency);
    bar(122,263,580,23,p.soc,need,blue);
    text(121,329,4,white,"Current  %.1f%%",p.soc);
    text(-702,329,4,white,"Required  %.0f%%",ceil(need));
    text(122,393,3,col,add>0?"%.2f kWh needed for route and reserve":"%.2f kWh above route and reserve",fabs(add));
    text(790,114,6,white,"Energy budget");
    divider(757,137,522);
    divider(783,196,465);divider(783,243,465);
    row(181,"Route energy",t.left()/e.efficiency,"kWh");
    row(228,"Reserve",e.reserve,"% ",0);
    row(275,"Held in reserve",e.reserve*e.capacity*.01,"kWh");
    divider(757,302,522);
    if(charging){
        text(790,354,5,blue,"%d min to 80%%",int(ceil((t.duration()-t.seconds)/60)));
        text(790,395,3,dim,"At a constant 43 kW");
    }else{
        text(790,354,5,blue,"%.1f mi before reserve",e.safeMiles());
        text(790,395,3,dim,"90%% battery health");
    }
}
void settings(const State& t){
    const char* labels[]={"Scenario","Arrival reserve","Playback speed","Restart demo","Return"};
    for(int i=0;i<5;++i){
        int y=80+65*i;
        if(i==t.menu)sprite(selection,111,y);
        else divider(102,y+58,625);
        text(141,y+38,4,white,"%s",labels[i]);
        char a[48]={};
        if(i==0)snprintf(a,sizeof a,"%s",cases[t.scenario]);
        if(i==1)snprintf(a,sizeof a,"%d%%",t.reserve);
        if(i==2)snprintf(a,sizeof a,"%dx",t.rate);
        bool edit=t.editing && t.menu==i;
        text(-694,y+38,3,i==t.menu?white:dim,edit?"<  %s  >":"%s",a);
    }
    text(792,115,6,white,"Demo settings");
    text(792,165,3,blue,"%s",t.editing?"Turn to adjust, press to save.":"Turn to select, press to open.");
    divider(757,197,522);
    text(792,247,3,white,"Journey, Battery and Energy plan");
    text(792,283,3,white,"use simulated readings.");
    text(792,342,3,dim,"Vehicle information only shows");
    text(792,378,3,dim,"data received from iDrive.");
}
void draw(const State& t){
    header(t);
    if(t.page==Vehicle)vehiclePage(t);
    else if(t.page==Options)settings(t);
    else{
        Pack p=t.sample();
        Energy e={t.capacity(),t.efficiency(),p.soc,double(t.reserve)};
        if(!std::isfinite(p.soc)){
            sprite(vehicle,82,60);
            text(118,395,5,white,"BMW i3");
            text(790,140,6,amber,"Battery signal lost");
            divider(757,165,522);
            text(792,217,3,white,"Range and arrival estimates are");
            text(792,254,3,white,"unavailable until data returns.");
            text(792,332,3,dim,"Choose a connected scenario");
            text(792,368,3,dim,"in Options to resume.");
        }else if(t.page==Journey)route(t,p,e);
        else if(t.page==Battery)battery(t,p,e);
        else plan(t,p,e);
    }
    footer(t);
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
    case kHostKeyTab:if(t.demo())t.change(1);else t.options();break;
    case 'r':if(t.demo()){t.seconds=0;t.paused=false;}break;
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
        if(trip.demo())trip.step(std::min(250.,double(now-last))*trip.rate/1000.);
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
            if(files && trip.page==Journey && now>=nextTraffic){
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
