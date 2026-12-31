#include "state.hpp"
#include "motion.hpp"
#include "spoken.hpp"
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
#include "ui/inspect.inc"
#include "ui/car.inc"
#include "ui/energy.inc"
#include "ui/nav_art.inc"
#include "ui/map.inc"
#include "ui/guidance.inc"
#include "ui/settings.inc"
#include "ui/compact.inc"
#include "ui/phone.inc"
#include "ui/drive.inc"
#include "ui/music.inc"
#include "ui/faults.inc"
#include "ui/directory.inc"
#include "ui/controls.inc"
#include "ui/transition.inc"

// The panorama and the warm version of the regular background never
// appear at once. Share a single cached sheet and leave the atlas intact.
void backdrop(const State& t){
    const bool warm=t.prefs.ember;
    const bool deck=!t.directory&&!t.controlsVisible&&!t.carView.open&&t.panorama();
    selectPalette(warm);
    cockpit::output=warm?0xff9954:0x58caff;
    if(!deck&&!warm){sprite(chrome);return;}
    static uint32_t cache[H][W];
    static int previous=-1;
    const int key=int(warm)+2*int(deck);
    if(key!=previous){
        sprite(chrome);
        if(warm){
            const int rows=deck?75:H;
            for(int y=0;y<rows;y++)for(int x=0;x<W;x++)pixels[y][x]=palette::ember(pixels[y][x]);
        }
        if(deck)cockpit::instrumentDeck();
        memcpy(cache,pixels,sizeof pixels);
        previous=key;
    }else memcpy(pixels,cache,sizeof pixels);
}
void draw(State& t){
    focusFinish=t.prefs.focus;markerFinish=t.prefs.markers;clearCues=t.prefs.rings;
    road::background=nullptr;
    backdrop(t);
    if(t.controlsVisible){controlsPage(t);return;}
    if(t.directory){directoryPage(t);tabPrompts(t);return;}
    if(t.carView.open)inspection(t);
    else switch(t.page){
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
        case Drive:drive(t);break;
        case Media:music(t);break;
        case Link:linkPage(t);break;
        case Faults:faultPage(t);break;
    }
    if(t.compact())compact(t);else header(t);
    actionStrip(t);
    tabPrompts(t);
}
void input(State& t,int k){
    t.cancelReturn();
    if(k=='h'){t.toggleControls();return;}
    if(t.controlsVisible&&k!=kHostKeyEscape){
        if(k==kHostKeyLeft||k==kHostKeyRight)t.controlFocus=0;
        else if(k=='a')t.back();
        else if(k=='d')t.controlFocus=3;
        else if(k==kHostKeyUp)t.focusShortcuts();
        else if(k==kHostKeyDown)t.controlFocus=5;
        else t.toggleControls();
        return;
    }
    switch(k){
    case kHostKeyEscape:t.quit=true;break;
    case kHostKeyBackspace:t.back();break;
    case kHostKeyRight:t.dial(1);break;
    case kHostKeyLeft:t.dial(-1);break;
    case kHostKeyUp:case kHostKeyDown:
        t.tilt(k==kHostKeyUp?-1:1);
        break;
    case 'u':t.menuButton();break;
    case 'o':t.optionAction();break;
    case 'p':t.navigationKey(Places);break;
    case 'c':t.communicationKey();break;
    case 'm':t.mediaShortcut();break;
    case 'j':t.navigationKey(Journey);break;
    case 'a':t.horizontal(-1);break;
    case 'd':t.horizontal(1);break;
#ifndef WAYLINE_HEADUNIT
    case 'l':if(t.replay){
        t.scenario=Motorway;t.seconds=76324*kMiles*3600/54;
        t.paused=true;t.go(Journey);
    }break;
    case ' ':if(t.demo)t.active().paused=!t.active().paused;else t.press();break;
#endif
    case kHostKeyTab:if(t.demo)t.cycle(1);else t.options();break;
    case 'r':if(t.demo)t.restart();break;
    case kHostKeyReturn:t.press();break;
    }
}
// Manager can take the display while the SDK polls the controller. A batch
// has no side effects until the viewer has checked for SHOW a second time.
struct ControllerBatch {
    struct Change {nbt_controller_wire_state state;nbt::controller::Event event;};
    Change changes[64]; // The SDK drains up to 64 datagrams per poll.
    unsigned count=0;
    static void add(void* ctx,const nbt_controller_wire_state& state,const nbt::controller::Event& event){
        auto& b=*static_cast<ControllerBatch*>(ctx);
        if(b.count<sizeof b.changes/sizeof b.changes[0])b.changes[b.count++]={state,event};
    }
};
void controller(State& t,const nbt_controller_wire_state& state,const nbt::controller::Event& ev){
    if(t.quit)return;
    if(!state.connected){t.heldOption=0;t.resetArmed=false;return;}
    if(ev.pressed||ev.rotation)t.cancelReturn();
    // Short OPTION acts on release. After a long press the release is
    // consumed. Never apply a simultaneous PUSH to the newly opened row.
    if(ev.released&NBT_CONTROLLER_OPTION){
        if(state.keys||ev.rotation)t.heldOption=0;
        else t.optionUp(monotonic_ms());
        return;
    }
    if(state.keys&NBT_CONTROLLER_OPTION){
        if(state.keys!=NBT_CONTROLLER_OPTION||ev.rotation)t.heldOption=0;
        else if(ev.pressed&NBT_CONTROLLER_OPTION){
            if(t.controlsVisible)t.toggleControls();
            else t.optionDown(monotonic_ms());
        }
        return;
    }
    // A tilt or turn with the centre button depressed moves the cursor.
    // Activating a command or saving an edit needs an unambiguous press.
    const uint32_t keys=state.keys==NBT_CONTROLLER_PUSH&&!ev.rotation?
        ev.pressed:ev.pressed&~NBT_CONTROLLER_PUSH;
    const bool diagonal=(state.keys&(NBT_CONTROLLER_TILT_UP|NBT_CONTROLLER_TILT_DOWN))&&
                        (state.keys&(NBT_CONTROLLER_TILT_LEFT|NBT_CONTROLLER_TILT_RIGHT));
    if(t.controlsVisible){
        if(diagonal)return;
        if(keys&(NBT_CONTROLLER_PUSH|NBT_CONTROLLER_BACK|NBT_CONTROLLER_TILT_LEFT)){t.toggleControls();return;}
        if(keys&NBT_CONTROLLER_TILT_UP){t.focusShortcuts();return;}
        if(keys&NBT_CONTROLLER_TILT_RIGHT)t.controlFocus=3;
        else if(keys&NBT_CONTROLLER_TILT_DOWN)t.controlFocus=5;
        else if(ev.rotation)t.controlFocus=0;
        if(!(keys&(NBT_CONTROLLER_MENU|NBT_CONTROLLER_NAV|NBT_CONTROLLER_MAP|
                   NBT_CONTROLLER_MEDIA|NBT_CONTROLLER_COM)))return;
        t.toggleControls();
    }
    if(!keys)t.dial(ev.rotation);
    // A diagonal is a single gesture. Never go back or submit when
    // both axes are asserted together. Favourites stay with BMW.
    if(keys&NBT_CONTROLLER_MENU)t.menuButton();
    else if(keys&NBT_CONTROLLER_BACK)t.back();
    else if(keys&NBT_CONTROLLER_NAV)t.navigationKey(Places);
    else if(keys&NBT_CONTROLLER_MAP)t.navigationKey(Journey);
    else if(keys&NBT_CONTROLLER_MEDIA)t.mediaShortcut();
    else if(keys&NBT_CONTROLLER_COM)t.communicationKey();
    // A push that arrives with the upward jog must never activate the
    // previous selection, especially in Settings or Diagnostics.
    else if(diagonal)return;
    else if(keys&NBT_CONTROLLER_TILT_UP)t.tilt(-1);
    else if(keys&NBT_CONTROLLER_TILT_LEFT)t.back();
    else if(keys&NBT_CONTROLLER_PUSH)t.press();
    else if(keys&NBT_CONTROLLER_TILT_DOWN)t.tilt(1);
    else if(keys&NBT_CONTROLLER_TILT_RIGHT)t.horizontal(1);
}
}
using namespace view;
int main(int argc,char** argv){
    log_init("wayline");
    Lifecycle life;
    if(life.init(argc,argv))return 1;
    if(life.is_user_mode()&&life.is_service())return wayline::bridge::serve(life);
#ifndef WAYLINE_HEADUNIT
    // A desktop Mesa worker per CPU can exhaust the Manager test host's
    // data limit on many-core machines. Honour a developer's override.
    setenv("LP_NUM_THREADS","2",0);
#endif
    // Leave the viewer's page state, route cache and audio player
    // unconstructed in the independent background service.
    static State trip;
    static spoken::Player directions;
    const char* dir=getenv("NBT_ASSETS_DIR");
    if(!dir)dir="build/resources";
    if(readFile(dir,"wayline.bin",data,sizeof data)!=sizeof data)return 1;
    prepareChrome();
    trip.car.inputs.enabled=true;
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
    long replayMetres=-1;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--compact"))cfg.host_width=CW;
        if(!strcmp(argv[i],"--guide-still")){
            trip.guideStill=true;
            trip.station.paused=true; // This replay has its own clock.
        }
        if(!strncmp(argv[i],"--finish=",9)&&strlen(argv[i])==11&&
           argv[i][9]>='0'&&argv[i][9]<='3'&&argv[i][10]>='0'&&argv[i][10]<='3'){
            trip.prefs.focus=argv[i][9]-'0';
            trip.prefs.markers=argv[i][10]-'0';
        }
        // Desktop-only regression fixture for data saved before 0.5.5.
        if(!strcmp(argv[i],"--legacy-cds"))trip.car.inputs.enabled=false;
        if(!strcmp(argv[i],"--replay"))simulated=true;
        if(!strcmp(argv[i],"--lane"))lane=simulated=true;
        if(!strcmp(argv[i],"--ember"))trip.prefs.ember=true;
        if(!strncmp(argv[i],"--replay-at=",12)){
            char* end=nullptr;
            long m=strtol(argv[i]+12,&end,10);
            if(*end||end==argv[i]+12||m<0||m>5000000)return 2;
            replayMetres=m;lane=simulated=true;
        }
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
    if(!life.send_ready()){
        road::ground.stop();gpu.shutdown();video.shutdown();life.close_fds();return 1;
    }
    if(!life.is_check_mode()){
        Lifecycle::Beat opening(life);
        if(!simulated)trip.manager.read(life.settings());
        if(!simulated)trip.fast.assets=dir;
        trip.start(files,life.data_dir(),simulated,life.has_cap("service"));
        // The 1.1 module ABI exposes diagnostic and HUD datagrams, not a
        // raw MOST descriptor. Use CDS and optional KOMBI on this runner.
#ifndef WAYLINE_HEADUNIT
        trip.radio.attach(!trip.demo&&life.has_cap("most"));
#endif
#ifndef WAYLINE_HEADUNIT
        if(lane)input(trip,'l');
        if(trip.replay&&replayMetres>=0)trip.seconds=replayMetres*kMiles*3600/54;
#endif
        if(trip.demo&&!trip.replay){updates.loadMap(files);installLayer();}
    }
    int rc=0;
    bool noSurface=false;
    uint64_t last=monotonic_ms(),refresh=0,nextTraffic=0;
    while(!trip.quit && !life.stopping()){
        uint64_t now=monotonic_ms();
        bool interrupted=now<last||now-last>1200;
        if(trip.demo&&!interrupted)trip.active().step(std::min(250.,double(now-last))*trip.rate/1000.);
        last=now;
        bool settingsChanged=false;
        life.tick(now,trip.demo?"Wayline demo":"Wayline",&settingsChanged);
        if(!life.is_check_mode()){
            bool shown=life.consume_show_requested()||interrupted||noSurface;
            // Only pack reopen and foreground code open or close descriptors.
            // The module runner's descriptor allocator is not thread-safe.
            atlas::FileAccess access;
            if(settingsChanged)trip.applyManager(life.settings());
            HostEvent event;
            while(video.poll_event(&event)){
                if(event.type==HostEvent::kClose)trip.minimise();
                if(!shown&&event.type==HostEvent::kKeyDown)input(trip,event.key);
                if(trip.quit)break;
                refresh=0;
            }
            if(trip.quit)break;
            const int vw=video.window_width(),vh=video.window_height();
            if(vw<=0||vh<=0){
                // Never resize GL storage or request live display data for
                // an empty surface. Keep the Manager heartbeat alive.
                noSurface=true;directions.stop();
                dial.poll(life.controller_fd(),nullptr,nullptr);
                poll(nullptr,0,40);continue;
            }
            if(shown)dial.reset();
            uint32_t seq=dial.state().sequence;
            ControllerBatch batch;
            dial.poll(life.controller_fd(),ControllerBatch::add,&batch);
            if(batch.count){
                if(life.stopping())break;
                const uint64_t readAt=monotonic_ms();
                if(life.consume_show_requested()||readAt<now||readAt-now>500){
                    shown=true;now=last=readAt;
                }
            }
            if(shown){
                // Rebase the absolute dial position at the end of queued
                // input, even if the pause straddled the first poll.
                for(int i=0;i<4;i++){
                    const uint32_t previous=dial.state().sequence;
                    dial.poll(life.controller_fd(),nullptr,nullptr);
                    if(dial.state().sequence==previous)break;
                }
                if(dial.state().keys)dial.reset();
                directions.stop();trip.shown();
                transition.fallback();motion=Motion();
                noSurface=false;refresh=nextTraffic=0;
            }else{
                for(unsigned i=0;i<batch.count&&!trip.quit;i++)
                    controller(trip,batch.changes[i].state,batch.changes[i].event);
            }
            if(trip.quit)break;
            if(seq!=dial.state().sequence)refresh=0;
            if(trip.demo && !trip.replay && files && (trip.page==Journey||trip.page==Overview) && now>=nextTraffic){
                updates.traffic(files);nextTraffic=now+3000;refresh=0;
            }
            if(now>=refresh){
                bool narrow=compactSurface(vw,vh);
                if(narrow!=trip.narrow){
                    transition.fallback();
                    trip.narrow=narrow;frame.width=narrow?CW:W;
                    if(!video.cpu_only()){
                        gpu.shutdown();
                        if(!gpu.init(frame.width,H)){rc=1;break;}
                    }
                }
                trip.tick(now);
                directions.tick(trip,dir);
                if(trip.wantStudio())bodyModel.open(dir,trip.prefs.sport,trip.page==Cabin&&!trip.carView.open);
                else bodyModel.release();
                access.release();
                if(motion.begin(trip))transition.capture(trip.compact());
                draw(trip);
                transition.layer(trip.compact());
                bool flow=!trip.directory&&trip.carView.open&&trip.carView.view==vehicle3d::Inspector::Pack&&
                    std::isfinite(trip.sample.pack.kw())&&fabs(trip.sample.pack.kw())>=.15;
                const bool graph=!trip.directory&&!trip.controlsVisible&&!trip.carView.open&&
                    (trip.page==Battery||(trip.page==Drive&&!trip.tripView));
                // Redraw between GPS reports without increasing the CDS
                // or worker request rates. Parked views can settle to idle.
                const bool map=!trip.directory&&!trip.controlsVisible&&(trip.page==Journey||trip.driveMap())&&
                    (trip.mapTrack.settling||(trip.demo&&trip.replay&&!trip.paused)||(!trip.demo&&trip.mapTrack.fix&&
                     now>=trip.mapTrack.fix&&now-trip.mapTrack.fix<2400));
                refresh=now+(motion.animating()?16:(graph||map)?33:flow?50:trip.demo||trip.page==Options||trip.page==Cabin?100:160);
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
                            road::accelerated=false;road::ground.stop();transition.fallback();draw(trip);
                        }
                    }
                    gpu.upload(frame);gpu.draw(width,height,road::background!=nullptr);video.swap();
                }
            }
        }
        // No sleeps inside a transition. Input always wins over the next
        // frame and a slow renderer skips ahead using elapsed wall time.
        uint64_t done=monotonic_ms();
        poll(nullptr,0,life.is_check_mode()?35:done<refresh?int(std::min<uint64_t>(18,refresh-done)):0);
    }
    if(!trip.quit&&life.is_user_mode()&&!life.is_check_mode()&&life.stopping())trip.returningToManager=true;
    if(!life.is_check_mode())life.request_stop();
    directions.stop();
    // Release the surface before joining map workers or checkpointing data.
    road::ground.stop();gpu.shutdown();video.shutdown();
    trip.shutdown();
    bodyModel.release();
    life.close_fds();
    return rc;
}
