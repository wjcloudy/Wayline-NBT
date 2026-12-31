#pragma once
#include "state.hpp"
#include "trace_curve.hpp"

namespace wayline {
// Animations follow monotonic time. Changing the target retimes the visible
// position so a fast second detent never finishes the first one in a queue.
struct Glide {
    double from=0,to=0;
    uint64_t since=0;
    unsigned length=0;
    bool instrument=false,valid=false;
    double tangent=0;
    static double curve(double t){
        t=std::min(1.,std::max(0.,t));
        const double u=1.-t;
        return 1.-u*u*u;
    }
    bool moving(uint64_t now)const{return length&&now>=since&&now-since<length;}
    double value(uint64_t now)const{
        if(!moving(now))return to;
        double t=double(now-since)/length;
        return from+(to-from)*(instrument?t*t*(3.-2.*t)+tangent*t*(1.-t)*(1.-t):curve(t));
    }
    void target(double x,uint64_t now,bool jump=false,unsigned duration=140){
        if(!jump&&to==x)return;
        // Preserve the visible velocity when a measurement arrives before
        // the last sweep has settled. A normalised slope in [0,3] and a
        // zero end slope give a monotone cubic even on a sign reversal.
        double velocity=0;
        if(instrument&&!jump&&moving(now)){
            double t=double(now-since)/length;
            velocity=(to-from)*(1.-t)*(6.*t+tangent*(1.-3.*t))/length;
        }
        from=jump?x:value(now);
        to=x;since=now;length=from==to?0:duration;
        tangent=length?limit(velocity*length/(to-from),0.,3.):0.;
    }
    void observe(double x,uint64_t now,bool jump,unsigned duration){
        instrument=true;
        const bool present=std::isfinite(x);
        target(present?x:0.,now,jump||!valid||!present,duration);
        valid=present;
    }
};

struct Motion {
    Glide group,topMenu,column,row,letter,course,actionOpen,actionCursor;
    bool haveCourse=false;
    Glide orbit,cutaway,wheels,thermal,speed;
    Glide span,needle,reveal,shaft,accelerator,lateral,longitudinal,roadSpeed,heat[4],recovered;
    Glide chartMax,chartMin;
    TraceClock traceClock;
    int scaleScene=-1;
    void smoothScale(double& upper,double& lower){
        const bool reset=scene!=scaleScene;
        scaleScene=scene;
        chartMax.target(upper,now,reset,260);chartMin.target(lower,now,reset,260);
        upper=chartMax.value(now);lower=chartMin.value(now);
    }
    uint64_t lastPoint=0;
    bool joinedBody=false;
    // Only the display animates. All decisions, numbers and peak holds
    // read the measured sample. Do not draw through missing time.
    void plot(const State& t,bool changed){
        const bool dc=t.page==Charge;
        const double kw=t.sample.pack.kw();
        span.target(t.secondsShown(),now,changed,306);
        reveal.instrument=true;
        if(t.page==Drive){
            const Force force=t.force();
            lateral.observe(force.lateral,now,changed,142);
            longitudinal.observe(force.along,now,changed,142);
            const double pedal=t.demo?(std::isfinite(kw)?std::min(100.,std::max(0.,-kw/1.3)):NAN):
                t.inputsFresh()?t.car.inputs.pedal:NAN;
            accelerator.observe(pedal,now,changed,156);
            const auto& motor=t.sample.drive;
            shaft.observe(motor.rpm,now,changed,560);
            roadSpeed.observe(t.displayedKph(),now,changed,t.broadcastSpeed()?
                unsigned(limit(double(t.radio.road.interval)*.86,62.,175.)):t.clusterSpeed()?251:172);
            if(t.driveView()==Cockpit::Matrix){
                const double readings[]={t.sample.pack.temp,motor.hotMotor(),motor.hotInverter(),motor.converter};
                for(int k=0;k<4;++k)heat[k].observe(readings[k],now,changed,408);
            }
            if(t.driveView()==Cockpit::Economy){
                const auto& trip=t.tripTotals();
                recovered.observe(trip.used>.01?100.*trip.recovered/trip.used:NAN,now,changed,240);
            }
        }
        const auto& recent=t.sessions.recent;
        traceClock.follow(now,t.sessions.period(now),!dc&&!t.demo&&t.graphRate()==2,changed);
        unsigned glide=196;
        if(!t.demo&&recent.count>1){
            uint64_t period=recent[recent.count-1].time-recent[recent.count-2].time;
            const unsigned limitMs=t.graphRate()==2&&period<750?560:384;
            glide=unsigned(std::min<uint64_t>(limitMs,std::max<uint64_t>(125,period+18)));
        }
        needle.observe(kw,now,changed,glide);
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
            reveal.target(1,now,false,dc?346:glide);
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
            t.page==Cabin?int(t.doorView):t.page==Drive?(t.tripView?1:t.driveMap()?32+t.driveView():t.drivePack()?2:3+t.driveView()):t.page==Charge?int(t.chargeSummary):t.page==Journey?int(t.perspective()):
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
        bool tracking=(t.page==Journey||t.driveMap())&&!t.book.active()&&t.course.known();
        if(tracking)course.target(t.course.radians,now,!haveCourse||changed,410);
        haveCourse=tracking;
        if(!t.directory&&!t.controlsVisible&&!t.carView.open&&
           ((t.page==Drive&&!t.tripView)||t.page==Battery||t.page==Charge))plot(t,changed);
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
        }else if(t.page==Cabin){
            // A detent moves nine degrees. Enter the cutaway from above.
            if(reset||scene/16!=Cabin)orbit.target(12,now,true);
            double distance=fabs(orbit.value(now)-t.cabinView);
            orbit.target(t.cabinView,now,false,unsigned(115+21*distance));
        }else if(t.page==Drive&&!t.tripView&&t.drivePack()){
            // One short, interruptible camera move on entry. No looping
            // rotation while driving. Tilt reveals the working chassis.
            double angle=t.roadSensors()?306.:54.;
            if(changed)orbit.target(t.drivePack()?angle+24:angle-21,now,true);
            orbit.target(t.drivePack()?angle+24:angle,now,false,t.drivePack()?460:560);
            cutaway.target(t.drivePack(),now,changed,440);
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
    bool movingCar()const{return (scene==800||scene==Vehicle*16||scene==Drive*16+2||scene/16==Cabin)&&(orbit.moving(now)||cutaway.moving(now)||wheels.moving(now));}
    bool animating()const{return changing()||(haveCourse&&course.moving(now))||span.moving(now)||needle.moving(now)||reveal.moving(now)||
        shaft.moving(now)||accelerator.moving(now)||lateral.moving(now)||longitudinal.moving(now)||
        roadSpeed.moving(now)||recovered.moving(now)||heat[0].moving(now)||heat[1].moving(now)||
        heat[2].moving(now)||heat[3].moving(now)||
        chartMax.moving(now)||chartMin.moving(now)||movingCar()||group.moving(now)||topMenu.moving(now)||actionCursor.moving(now)||actionOpen.moving(now)||column.moving(now)||row.moving(now)||letter.moving(now)||thermal.moving(now)||speed.moving(now);}
    int dy(int step)const{return int(lround(step*row.value(now)));}
    int dx(int step)const{return int(lround(step*column.value(now)));}
};
}
