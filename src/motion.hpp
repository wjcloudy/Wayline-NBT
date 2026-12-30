#pragma once
#include "state.hpp"

namespace wayline {
// Animations follow monotonic time. Changing the target retimes the visible
// position so a fast second detent never finishes the first one in a queue.
struct Glide {
    double from=0,to=0;
    uint64_t since=0;
    unsigned length=0;
    static double curve(double t){
        t=std::min(1.,std::max(0.,t));
        const double u=1.-t;
        return 1.-u*u*u;
    }
    bool moving(uint64_t now)const{return length&&now>=since&&now-since<length;}
    double value(uint64_t now)const{
        if(!moving(now))return to;
        return from+(to-from)*curve(double(now-since)/length);
    }
    void target(double x,uint64_t now,bool jump=false,unsigned duration=140){
        if(!jump&&to==x)return;
        from=jump?x:value(now);
        to=x;since=now;length=from==to?0:duration;
    }
};

struct Motion {
    Glide group,topMenu,column,row,letter,course,actionOpen,actionCursor;
    bool haveCourse=false;
    Glide orbit,cutaway,wheels,thermal,speed;
    Glide span,needle,reveal,columns[FineGrid::Speeds];
    bool barsMoving=false;
    uint64_t lastPoint=0;
    bool joinedBody=false;
    // Only the display animates. All decisions, numbers and peak holds
    // read the measured sample. Do not draw through missing time.
    void plot(const State& t,bool changed){
        const bool dc=t.page==Charge;
        const double kw=t.sample.pack.kw();
        span.target(t.secondsShown(),now,changed,306);
        needle.target(std::isfinite(kw)?kw:0.,now,changed||!std::isfinite(kw),204);
        const Sessions& s=t.sessions;
        int n=dc?s.trace.count:s.recent.count;
        if(t.demo||changed||n<2){
            lastPoint=(!t.demo&&n)?(dc?s.trace[n-1]:s.recent[n-1]).time:0;
            reveal.target(1,now,true);
            return;
        }
        const auto& point=dc?s.trace[n-1]:s.recent[n-1];
        const auto& prev=dc?s.trace[n-2]:s.recent[n-2];
        if(point.time==lastPoint)return;
        lastPoint=point.time;
        if(now>=point.time&&now-point.time<1800&&point.time>prev.time&&
           point.time-prev.time<(dc?11000u:6000u)){
            reveal.target(0,now,true);
            reveal.target(1,now,false,dc?346:202);
        }else reveal.target(1,now,true);
    }
    int scene=-1,focus=-1,letters=0,direction=1;
    bool compact=false;
    uint64_t start=0,now=0;
    unsigned duration=0;
    static int sceneOf(const State& t){
        if(t.controlsVisible)return 998;
        if(t.directory)return 999;
        if(t.carView.open)return 800;
        if(t.page==Faults)return 820+t.faults.unit;
        return t.page*16+(t.page==Places?int(t.remote.mode):t.page==Vehicle?0:
            t.page==Cabin?int(t.doorView):t.page==Drive?int(t.tripView):t.page==Charge?int(t.chargeSummary):t.page==Journey?int(t.perspective()):
            t.page==Efficiency?int(t.plot):t.page==Media?int(t.player.panel)*3+int(t.player.source):0);
    }
    static int focusOf(const State& t){
        if(t.controlsVisible)return t.controlFocus;
        if(t.directory)return t.toIndex(t.cursorPage);
        if(t.page==Options)return t.menu;
        if(t.page==Faults)return t.faults.focus();
        if(t.page==Media)return t.player.panel==Player::Sources?t.player.pick:t.player.key;
        if(t.page==Chargers)return t.site;
        if(t.page==Places)return t.remote.mode==Controls::Home?t.remote.home:t.remote.row;
        return 0;
    }
    bool begin(const State& t){
        now=t.now;
        const int next=sceneOf(t),at=focusOf(t);
        barsMoving=false;
        const bool reset=scene<0||t.compact()!=compact;
        const bool changed=reset||scene!=next;
        const bool first=changed&&!reset;
        const bool jump=changed||abs(at-focus)>1;
        if(changed){
            joinedBody=first&&(scene==800||scene==Vehicle*16)&&(next==800||next==Vehicle*16);
            start=now;
            duration=first?(t.directory?199:214):0;
            direction=t.direction<0?-1:1;
        }
        bool tracking=t.page==Journey&&!t.book.active()&&t.course.known();
        if(tracking)course.target(t.course.radians,now,!haveCourse||changed,410);
        haveCourse=tracking;
        if(next==Drive*16||next==Battery*16||next==Charge*16)plot(t,changed);
        group.target(t.quickIndex(t.highlighted()),now,reset,t.inShortcuts()?125:168);
        topMenu.target(t.inShortcuts()&&!t.controlsVisible,now,reset||changed,138);
        actionCursor.target(std::max(t.choice,0),now,reset||changed||actionOpen.to<.5,138);
        actionOpen.target(t.choosingAction(),now,reset||changed,135);
        if(t.controlsVisible){
            row.target(t.controlFocus,now,jump);
        }else
        if(t.directory){
            column.target(at/4,now,changed||abs(at/4-focus/4)>1);
            row.target(at%4,now,changed||abs(at%4-focus%4)>1);
        }else if(t.carView.open||t.page==Vehicle){
            const bool inspecting=t.carView.open;
            const bool entering=changed&&!joinedBody;
            double target=inspecting?t.carView.target():t.side?0.:54.;
            if(entering)orbit.target(target-(reset?0.:24.),now,true);
            target+=360.*round((orbit.value(now)-target)/360.);
            const bool wheel=inspecting&&t.carView.view==vehicle3d::Inspector::Wheels;
            const bool pack=inspecting&&t.carView.view==vehicle3d::Inspector::Pack;
            double travel=fabs(target-orbit.value(now));
            orbit.target(target,now,false,unsigned(limit(125+travel*(entering?13.:7.),185.,655.)));
            cutaway.target(pack,now,entering,457);
            wheels.target(wheel,now,entering,310);
        }else if(t.page==Efficiency){
            thermal.target(t.graphTemp(),now,changed||fabs(thermal.to-t.graphTemp())>1,148);
            speed.target(t.graphSpeed(),now,changed||fabs(speed.to-t.graphSpeed())>1,151);
            if(t.plot==State::Bars)for(int j=0;j<FineGrid::Speeds;j++){
                const double value=t.climate.fine.bins[t.graphTemp()][j].efficiency();
                columns[j].target(std::isfinite(value)?value:0.,now,changed,190);
                barsMoving|=columns[j].moving(now);
            }
        }else if(t.page==Cabin){
            // A detent moves nine degrees. Enter the cutaway from above.
            if(reset||scene/16!=Cabin)orbit.target(12,now,true);
            double distance=fabs(orbit.value(now)-t.cabinView);
            orbit.target(t.cabinView,now,false,unsigned(115+21*distance));
        }else if(t.page==Drive&&!t.tripView){
            // One short, interruptible camera move on entry. No looping
            // rotation while driving. Tilt reveals the working chassis.
            double angle=t.roadSensors()?306.:54.;
            if(changed)orbit.target(t.drivePack?angle+24:angle-21,now,true);
            orbit.target(t.drivePack?angle+24:angle,now,false,t.drivePack?460:560);
            cutaway.target(t.drivePack,now,changed,440);
        }else if(t.page==Faults){
            row.target(at-t.faults.top(),now,jump);
        }else if(t.page==Options){
            int top=std::min(t.rows()-5,std::max(0,at-2));
            row.target(at-top,now,jump);
        }else if(t.page==Chargers){
            int top=std::max(0,std::min(t.count()-4,at-1));
            row.target(at-top,now,jump);
        }else if(t.page==Media){
            if(t.player.panel==Player::Controls)column.target(at,now,jump);
            else row.target(at,now,jump);
        }
        else if(t.page==Places){
            row.target(at,now,jump);
            if(t.remote.mode==Controls::Keyboard){
                int n=t.remote.wheelSize();
                double u=t.remote.cursor;
                if(!changed&&n==letters)u+=n*round((letter.value(now)-u)/n);
                letter.target(u,now,changed||n!=letters,99);
                letters=n;
            }
        }
        focus=at;scene=next;compact=t.compact();
        return first;
    }
    bool changing()const{return duration&&now>=start&&now-start<duration;}
    bool movingCar()const{return (scene==800||scene==Vehicle*16||scene==Drive*16||scene/16==Cabin)&&(orbit.moving(now)||cutaway.moving(now)||wheels.moving(now));}
    bool animating()const{return changing()||(haveCourse&&course.moving(now))||barsMoving||span.moving(now)||needle.moving(now)||reveal.moving(now)||movingCar()||group.moving(now)||topMenu.moving(now)||actionCursor.moving(now)||actionOpen.moving(now)||column.moving(now)||row.moving(now)||letter.moving(now)||thermal.moving(now)||speed.moving(now);}
    int dy(int step)const{return int(lround(step*row.value(now)));}
    int dx(int step)const{return int(lround(step*column.value(now)));}
};
}
