#include "state.hpp"
#include "chase.hpp"
#include "atlas.h"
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
namespace view {
// Single native translation unit shares the read-only glyph and sprite atlas.
// The vector map is painted on a separate worker, with its own back buffer.
#include "ui/base.inc"
#include "ui/car.inc"
#include "ui/energy.inc"
#include "ui/map.inc"
#include "ui/guidance.inc"
#include "ui/settings.inc"
#include "ui/compact.inc"
#include "ui/phone.inc"

void draw(State& t){
    road::background=nullptr;
    sprite(chrome);
    switch(t.page){
        case Vehicle:vehiclePage(t);break;
        case Tyres:tyres(t);break;
        case Battery:battery(t);break;
        case Charge:charging(t);break;
        case Efficiency:efficiency(t);break;
        case Plan:plan(t,t.prediction());break;
        case Overview:case Journey:guidance(t);break;
        case Chargers:chargers(t);break;
        case Options:settings(t);break;
        case Places:places(t);break;
        case Cabin:cabin(t);break;
        case Media:music(t);break;
    }
    if(t.compact())compact(t);else header(t);
}
void input(State& t,int k){
    switch(k){
    case kHostKeyEscape:t.quit=true;break;
    case kHostKeyBackspace:t.back();break;
    case kHostKeyRight:t.dial(1);break;
    case kHostKeyLeft:t.dial(-1);break;
    case kHostKeyUp:case kHostKeyDown:
        t.tilt(k==kHostKeyUp?-1:1);
        break;
    case 'o':t.options();break;
    case 'p':t.go(Places);break;
    case 'm':t.go(Media);break;
    case 'j':t.go(Journey);break;
    case 'a':t.horizontal(-1);break;
    case 'd':t.horizontal(1);break;
#ifndef WAYLINE_HEADUNIT
    case 'l':if(t.replay){
        t.scenario=Motorway;t.seconds=76000*kMiles*3600/54;
        t.paused=true;t.go(Journey);
    }break;
    case ' ':if(t.demo)t.active().paused=!t.active().paused;else t.press();break;
#endif
    case kHostKeyTab:if(t.demo)t.cycle(1);else t.options();break;
    case 'r':if(t.demo)t.restart();break;
    case kHostKeyReturn:t.press();break;
    }
}
void controller(void* ctx,const nbt_controller_wire_state& state,const nbt::controller::Event& ev){
    State& t=*static_cast<State*>(ctx);
    t.dial(ev.rotation);
    const uint32_t keys=ev.pressed;
    // A diagonal is a single gesture. Never delete a letter or submit when
    // both axes are asserted together. Favourites stay with BMW.
    if(keys&NBT_CONTROLLER_MENU)t.quit=true;
    else if(keys&NBT_CONTROLLER_BACK)t.back();
    else if(keys&NBT_CONTROLLER_OPTION)t.options();
    else if(keys&NBT_CONTROLLER_NAV)t.go(Places);
    else if(keys&NBT_CONTROLLER_MAP)t.go(Journey);
    else if(keys&NBT_CONTROLLER_MEDIA)t.go(Media);
    else if(keys&NBT_CONTROLLER_PUSH)t.press();
    else if((state.keys&(NBT_CONTROLLER_TILT_UP|NBT_CONTROLLER_TILT_DOWN))&&
            (state.keys&(NBT_CONTROLLER_TILT_LEFT|NBT_CONTROLLER_TILT_RIGHT)))return;
    else if(keys&NBT_CONTROLLER_TILT_UP)t.tilt(-1);
    else if(keys&NBT_CONTROLLER_TILT_DOWN)t.tilt(1);
    else if(keys&NBT_CONTROLLER_TILT_RIGHT)t.horizontal(1);
    else if(keys&NBT_CONTROLLER_TILT_LEFT)t.horizontal(-1);
}
State trip;
}
using namespace view;
int main(int argc,char** argv){
    log_init("wayline");
    Lifecycle life;
    if(life.init(argc,argv))return 1;
    if(life.is_user_mode()&&life.is_service())return wayline::bridge::serve(life);
    const char* dir=getenv("NBT_ASSETS_DIR");
    if(!dir)dir="build/resources";
    if(readFile(dir,"wayline.bin",data,sizeof data)!=sizeof data)return 1;
    prepareChrome();
    const char* files=life.files_dir();
    bool simulated=false;
#ifndef WAYLINE_HEADUNIT
    const char* flag=getenv("WAYLINE_DEMO");
    simulated=flag?!strcmp(flag,"1"):!getenv("NBT_LAUNCH")&&!getenv("NBT_CDS_DIR")&&!getenv("NBT_FILES_DIR");
#endif
    VideoEgl video;
    nbt::ui::GlPresenter gpu;
    nbt::controller::Input dial;
    VideoConfig cfg={"Wayline | BMW i3",W,H};
#ifndef WAYLINE_HEADUNIT
    bool lane=false;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--compact"))cfg.host_width=CW;
        if(!strcmp(argv[i],"--replay"))simulated=true;
        if(!strcmp(argv[i],"--lane"))lane=simulated=true;
    }
    if(simulated&&(!files||!*files))files="assets/replay";
#endif
    nbt::ui::Frame frame={reinterpret_cast<unsigned char*>(pixels),W,H,W*4};
    if(!life.is_check_mode()){
        if(!video.init(life.surface_id(),&cfg))return 1;
        trip.narrow=compactSurface(video.window_width(),video.window_height());
        frame.width=trip.narrow?CW:W;
        if(!video.cpu_only()){
            if(!gpu.init(frame.width,H))return 1;
            road::accelerated=road::ground.init();
#ifndef WAYLINE_HEADUNIT
            if(getenv("WAYLINE_CPU_MAP"))road::accelerated=false;
            fprintf(stderr,"Wayline perspective renderer: %s\n",road::accelerated?"OpenGL ES 2":"software");
#endif
        }
    }
    if(!life.send_ready())return 1;
    if(!life.is_check_mode()){
        trip.start(files,life.data_dir(),simulated,life.has_cap("service"));
#ifndef WAYLINE_HEADUNIT
        if(lane)input(trip,'l');
#endif
        if(trip.demo&&!trip.replay){updates.loadMap(files);installLayer();}
    }
    int rc=0;
    uint64_t last=monotonic_ms(),refresh=0,nextTraffic=0;
    while(!trip.quit && !life.stopping()){
        uint64_t now=monotonic_ms();
        if(trip.demo)trip.active().step(std::min(250.,double(now-last))*trip.rate/1000.);
        last=now;
        life.tick(now,trip.demo?"Wayline demo":"Wayline",nullptr);
        if(!life.is_check_mode()){
            // Only pack reopen and foreground code open or close descriptors.
            // The module runner's descriptor allocator is not thread-safe.
            atlas::FileAccess access;
            HostEvent event;
            while(video.poll_event(&event)){
                if(event.type==HostEvent::kClose)trip.quit=true;
                if(event.type==HostEvent::kKeyDown)input(trip,event.key);
                refresh=0;
            }
            uint32_t seq=dial.state().sequence;
            dial.poll(life.controller_fd(),controller,&trip);
            if(seq!=dial.state().sequence)refresh=0;
            if(trip.demo && !trip.replay && files && (trip.page==Journey||trip.page==Overview) && now>=nextTraffic){
                updates.traffic(files);nextTraffic=now+3000;refresh=0;
            }
            if(now>=refresh){
                int vw=video.window_width(),vh=video.window_height();
                bool narrow=compactSurface(vw,vh);
                if(narrow!=trip.narrow){
                    trip.narrow=narrow;frame.width=narrow?CW:W;
                    if(!video.cpu_only()){
                        gpu.shutdown();
                        if(!gpu.init(frame.width,H)){rc=1;break;}
                    }
                }
                trip.tick(now);
                access.release();
                draw(trip);
                refresh=now+(trip.demo||trip.page==Options?100:160);
                if(video.cpu_only()){
                    if(!video.present_pixels(pixels,frame.width,H,W*4)){rc=1;break;}
                }else{
                    int projected=int(frame.width);
                    int width=std::min(vw,vh*projected/H);
                    int height=std::min(vh,vw*H/projected);
                    if(road::background){
                        if(road::ground.draw(road::plane,*road::background,width,height,trip.compact(),projected))
                            road::opacity(trip.compact(),projected);
                        else{
                            road::accelerated=false;road::ground.stop();draw(trip);
                        }
                    }
                    gpu.upload(frame);gpu.draw(width,height,road::background!=nullptr);video.swap();
                }
            }
        }
        poll(nullptr,0,35);
    }
    trip.shutdown();
    road::ground.stop();gpu.shutdown();video.shutdown();life.close_fds();
    return rc;
}
