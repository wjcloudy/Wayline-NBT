// The left panel and the right readout are re-sampled independently in
// split screen. Keep all critical content inside both clear apertures.
namespace cockpit {
struct Instruments {
    const State& t;
    const Pack& p;
    const Moving trip;
    const Force g;
    const double kw,kph,range,draw,regen;
    const bool charging;
    const unsigned colour;
    Instruments(const State& s):t(s),p(s.sample.pack),trip(s.tripTotals()),g(t.force()),
        kw(p.kw()),kph(t.displayedKph()),range(t.demo?(std::isfinite(p.soc)?t.prediction().energy.range():NAN):t.electricRange()),
        draw(t.drivePeaks().power.held(t.now)),regen(t.drivePeaks().regen.held(t.now)),
        charging(t.charging()),colour(!std::isfinite(kw)?dim:kw>=.05?input:output){}
    const char* flow()const{return flowLabel(kw,charging,kph);}
    const char* pressure()const{return t.psi?" psi":" bar";}
    double wheel(int i)const{return t.sample.tyres[i].bar*(t.psi?14.5037738:1.);}
    void largePower(int x,int y,int font=9)const{
        int u=std::isfinite(kw)?text(x,y,font,white,"%.1f",fabs(kw)):text(x,y,font,dim,"--");
        text(u+11,y-2,7,colour,"kW");
    }
    void rail()const{if(!charging)peakRail(draw,regen);}
    void dial()const{instrument(t,kw,charging,kph);}
    void interval(int x,int y)const{
        if(t.demo)return;
        if(std::isfinite(kw)){
            const double period=t.sessions.period(t.now);
            if(std::isfinite(period))text(-x,y,12,blue,"%.2f s",period);
        }else{
            const char* s=t.diagText();
            fit(-x,y,12,amber,162,strcmp(s,"Reading")?s:"No power yet");
        }
    }
    void velocity(int x,int y,int font=11)const{
        int u=std::isfinite(kph)?text(x,y,font,white,"%.0f",kph/1.609344):text(x,y,font,dim,"--");
        text(u+14,y-2,8,dim,"mph");
    }
    void speed()const{
        title(Mark::Speed,!std::isfinite(kph)?"Speed":kph==0?"Stationary":"Road speed");
        interval(1336,146);
        velocity(910,283);
        rule(306);
    }
    void normal()const{
        speed();
        if(t.roadSensors()){
            pedals(t);
            stat(410,Mark::Range,"Electric range",range,0," mi",blue);
            if(kph==0){
                const auto& in=t.car.inputs;
                statusLine(459,Mark::Door,"Doors",t.doorsFresh()?in.summary():"No reading",
                    t.doorsFresh()&&in.openCount()?amber:white);
                stat(510,Mark::Heat,"Cell average",p.temp,1,"\177C");
                return;
            }
        }else{
            stat(357,Mark::Heat,"Cell average",p.temp,1,"\177C");
            stat(410,Mark::Range,"Electric range",range,0," mi",blue);
        }
        stat(459,Mark::Efficiency,"Trip efficiency",trip.efficiency(),2," mi/kWh");
        stat(510,Mark::Regeneration,"Recovered",trip.hours>0?trip.recovered:NAN,2," kWh",mint);
    }
    void plugged()const{
        const int goal=t.demo?80:t.targetPct;
        const double cap=t.book.active()?t.book.active()->capacity:t.capacity();
        const double mins=chargeMinutes(p.soc,goal,cap,kw);
        title(Plug,"Charging");interval(1336,146);
        metric(p.soc,"%",1,10,mint);rule(312);
        char target[46];snprintf(target,sizeof target,"To %d%%",goal);
        if(p.soc>=goal)statusLine(357,Mark::Goal,"Target","Reached",mint);
        else stat(357,Mark::Timer,target,ceil(mins),0," min");
        stat(408,Mark::Range,"Electric range",range,0," mi");
        stat(459,Mark::Heat,"Cell average",p.temp,1,"\177C");
        stat(510,Mark::Balance,"Cell spread",p.delta(),0," mV",mint);
    }
    void rangePlus()const{
        speed();
        stat(357,Mark::Range,"Electric range",range,0," mi",blue);
        stat(408,Mark::Efficiency,"Trip efficiency",trip.efficiency(),2," mi/kWh");
        stat(459,Mark::Regeneration,"Recovered",trip.hours?trip.recovered:NAN,2," kWh",mint);
        stat(510,Mark::Heat,"Cell average",p.temp,1,"\177C");
    }
};
void chassis(int x,int y,int dx,int dy){
    // The four unmistakable contact patches are ordered as viewed from above.
    screen.stroke(x,y-dy,x,y+dy,1.35,0x578dbb,155);
    for(int row:{-1,1}){
        const int cy=y+row*dy;
        screen.stroke(x-dx,cy,x+dx,cy,1.65,0x8fb7da,165);
        for(int col:{-1,1}){
            int cx=x+dx*col;
            screen.stroke(cx,cy-15,cx,cy+15,17,0x04101c);
            screen.stroke(cx,cy-15,cx,cy+15,12,0x356084);
            screen.stroke(cx-2,cy-15,cx-2,cy+15,2,0x9ed4ff,148);
            for(int j=-14;j<=14;j+=5)screen.stroke(cx-5,cy+j-1,cx+4,cy+j+1,1.3,0x091a2c);
        }
    }
    screen.stroke(x-8,y-1,x,y-9,2.2,white);
    screen.stroke(x+8,y-1,x,y-9,2.2,white);
}
void wheelTitle(const Instruments& a,int x,int y,int edge){
    text(x,y,3,white,"Tyres");
    int oldest=-1,n=0;
    for(const Tyre& v:a.t.sample.tyres)if(v.fresh(a.t.now)){
        ++n;oldest=std::max(oldest,int((a.t.now-v.readAt)/1000));
    }
    if(!n)text(-edge,y,12,dim,a.t.enabled()||a.t.demo?"Awaiting wheels":"OPTION   /   Car readings");
    else if(n<4)text(-edge,y,1,dim,"%d of 4 wheels",n);
    else text(-edge,y,1,oldest>59?amber:dim,"DSC   /   %d s ago",oldest);
}
void roadReadings(const Instruments& a){
    a.dial();
    splitRule(316,101,203);
    wheelTitle(a,351,131,777);
    chassis(568,221,33,39);
    for(int i=0;i<4;++i){
        bool right=i%2;
        int x=right?632:352,y=i<2?187:262;
        const Tyre& w=a.t.sample.tyres[i];
        text(x,y-3,1,dim,"%s",i==0?"FL":i==1?"FR":i==2?"RL":"RR");
        value(x+41,y,7,white,w.degrees,0,"\177C");
        value(x+41,y+28,1,blue,a.wheel(i),a.t.psi?1:2,a.pressure());
    }
}
void axisValue(int x,int y,const char* title,double g,bool estimate=false,int font=7){
    text(x,y,1,dim,"%s",title);
    if(estimate)text(x+118,y,12,blue,"Est.");
    int u=std::isfinite(g)?text(x,y+44,font,white,"%s%.2f",g>=.005?"+":"",fabs(g)<.005?0.:g):
        text(x,y+44,font,dim,"--");
    text(u+8,y+43,2,blue,"g");
}
// A fading trail uses only fresh complete measurements. The lateral
// component is never approximated from the longitudinal measurement.
struct Path {
    struct Position {uint64_t at=0;double x=0,y=0;};
    Position points[26];
    int next=0;
    uint64_t previous=0;
    bool inferred=false,simulated=false;
    void paint(const Instruments& a,int cx,int cy,int radius){
        const uint64_t now=a.t.now;
        if(!a.g.both()||now<previous||now-previous>650||a.g.inferred!=inferred||a.t.demo!=simulated){
            for(auto& p:points)p.at=0;
            previous=0;
        }
        const bool paired=a.g.both();
        const double lateral=motion.lateral.value(now),along=motion.longitudinal.value(now);
        const double length=paired?hypot(lateral,along):0;
        const double unit=radius/std::max(.6,length);
        const double x=paired?lateral*unit/radius:0,y=paired?-along*unit/radius:0;
        if(paired&&(!previous||now-previous>=96)){
            points[next].at=now;points[next].x=x;points[next].y=y;next=(next+1)%26;
            previous=now;inferred=a.g.inferred;simulated=a.t.demo;
        }
        halo(cx,cy,radius+24,radius+24,0x052449,128);
        for(int i=1;i<=3;i++)
            rim(cx,cy,radius*i/3,-tau*.5,tau*.5,i==3?2.1:1.2,i==3?0x5eade2:0x2b5f86,i==3?0x388eff:0x3585ae,192);
        for(int i=0;i<24;++i){
            double u=cos(i*tau/24),v=sin(i*tau/24);
            if(i%6)screen.stroke(cx+(radius-5)*u,cy+(radius-5)*v,cx+radius*u,cy+radius*v,1.4,dim,121);
            else screen.stroke(cx,cy,cx+radius*u,cy+radius*v,1.1,0xa3d8ff,133);
        }
        for(int k=1;k<26;k++){
            const auto& u=points[(next+k-1)%26];const auto& v=points[(next+k)%26];
            if(u.at&&v.at>u.at&&v.at<=now&&now-u.at<2500)
                screen.stroke(cx+radius*u.x,cy+radius*u.y,cx+radius*v.x,cy+radius*v.y,3,
                    mint,unsigned(185*(1.-(now-u.at)/2500.)));
        }
        if(paired){
            const double px=cx+x*radius,py=cy+y*radius;
            screen.stroke(cx,cy,px,py,1.8,mint,175);
            screen.disc(px,py,11,length>.6?amber:mint,53);
            tip(px,py,length>.6?amber:mint);
        }else{
            // One tick, on the available axis only. No fictitious 2-D dot.
            if(std::isfinite(a.g.along)){
                const double j=cy-limit(along,-.6,.6)*radius/.6;
                screen.stroke(cx-8,j,cx+8,j,3.5,mint);
            }else if(std::isfinite(a.g.lateral)){
                const double i=cx+limit(lateral,-.6,.6)*radius/.6;
                screen.stroke(i,cy-8,i,cy+8,3.5,mint);
            }else centre(cx,cy+7,2,dim,"--");
        }
    }
} forces;
void dynamics(const Instruments& a){
    forces.paint(a,164,203,99);
    text(248,136,12,dim,"0.6 g");
    axisValue(325,146,"Lateral",a.g.lateral);
    axisValue(325,242,"Longitudinal",a.g.along,a.g.inferred);
    splitRule(501,119,175);
    text(541,145,3,a.colour,"%s",a.flow());
    a.largePower(539,222,15);
    if(a.g.both()){
        text(541,277,1,dim,"Combined");
        value(-782,277,5,mint,hypot(a.g.lateral,a.g.along),2," g");
    }else text(541,277,1,dim,"Awaiting both axes");
}
void scope(const Instruments& a){
    text(54,134,4,a.colour,"%s",a.flow());
    a.largePower(49,221);
    splitRule(354,107,121);
    for(int i=0;i<2;++i){
        int x=395+i*208;
        text(x,136,2,i?input:output,i?"Regen peak":"Power peak");
        value(x,183,7,white,i?a.regen:a.draw,1," kW");
        text(x,220,1,dim,"60 s");
    }
    history(a.t,258,456);
}
void economy(const Instruments& a){
    const Moving& m=a.trip;
    const double eff=m.efficiency();
    text(54,132,3,blue,"Trip efficiency");
    int end=std::isfinite(eff)?text(49,227,10,white,"%.2f",eff):text(49,227,10,dim,"--");
    text(end+12,226,5,dim,"mi/kWh");
    const bool valid=m.hours>0;
    text(53,284,2,dim,"Net used");
    value(164,285,5,white,valid?m.used-m.recovered:NAN,2," kWh");
    splitRule(428,107,192);
    text(464,132,3,white,"Energy used");
    value(-782,132,5,white,valid?m.used:NAN,2," kWh");
    // The inset length is the recovered fraction of the energy drawn.
    // Capped at 100% on a net descent. The numerical amount is uncapped.
    const double percent=m.used>.01?100*m.recovered/m.used:NAN;
    screen.stroke(468,175,778,175,9,0x244967);
    if(std::isfinite(percent)){
        const int x=468+int(310*limit(motion.recovered.value(a.t.now)*.01,0.,1.));
        if(x>468)screen.stroke(468,175,x,175,9,input);
    }
    text(464,219,2,input,"Recovered");
    value(-782,219,5,white,valid?m.recovered:NAN,2," kWh");
    text(464,283,2,dim,"Distance");
    value(-782,283,5,white,valid?m.miles:NAN,1," mi");
    a.speed();
    stat(358,Mark::Power,a.flow(),fabs(a.kw),1," kW",a.colour);
    stat(409,Mark::Range,"Electric range",a.range,0," mi",blue);
    stat(459,Mark::Heat,"Cell average",a.p.temp,1,"\177C");
    stat(510,Mark::Aux,"Auxiliary load",a.t.sample.aux,2," kW");
}
void tyreFace(int x,int y){
    // A rounded shoulder and alternating cut grooves make each contact
    // patch easy to locate without suggesting a temperature threshold.
    for(int i=-23;i<=23;i++){
        double v=fabs(i)/23.;
        int h=35+int(7.*sqrt(1.-v*v));
        unsigned c=blend(0x173250,0x0a1c30,unsigned(215*v));
        c=blend(c,blue,unsigned(80*ease((v-.65)*4.)));
        if(abs(i)==8||abs(i)==9||abs(i)==19)c=0x03142b;
        screen.stroke(x+i,y-h,x+i,y+h,1,c);
    }
    for(int j=-30;j<=30;j+=10){
        for(int side:{-1,1}){
            screen.stroke(x+side*3,y+j-1,x+side*7,y+j-4,1.7,0x427291);
            screen.stroke(x+side*10,y+j-4,x+side*19,y+j+3,1.7,0x447699);
            screen.stroke(x+side*10,y+j-2,x+side*19,y+j+5,1.8,0x06192b);
        }
    }
}
void wheels(const Instruments& a){
    wheelTitle(a,58,131,779);
    splitRule(417,154,160);
    for(int i=0;i<4;i++){
        bool right=i%2;
        int x=right?469:66,y=i<2?196:286;
        tyreFace(x+18,y);
        text(x+66,y-11,1,dim,"%s %s",i<2?"Front":"Rear",right?"right":"left");
        value(x+66,y+26,5,blue,a.wheel(i),a.t.psi?1:2,a.pressure());
        value(-(x+298),y+16,8,white,a.t.sample.tyres[i].degrees,0,"\177C");
    }
    if(!a.charging){
        text(57,374,2,a.colour,"%s",a.flow());
        value(-352,374,5,white,fabs(a.kw),1," kW");
        text(482,374,2,dim,"Range");
        value(-779,374,5,blue,a.range,0," mi");
    }
    history(a.t,a.charging?350:397,462);
    a.speed();
    stat(357,Mark::Heat,"Cell average",a.p.temp,1,"\177C");
    stat(408,Mark::Efficiency,"Trip efficiency",a.trip.efficiency(),2," mi/kWh");
    stat(460,Mark::PowerOut,"Power peak   60 s",a.draw,1," kW",output);
    stat(510,Mark::PowerIn,"Regen peak   60 s",a.regen,1," kW",input);
}
void batteryData(const Instruments& a){
    const Pack& p=a.p;
    text(54,132,3,a.colour,"%s",a.flow());a.largePower(49,224);
    text(54,282,2,dim,"Auxiliary");
    value(-351,282,5,white,a.t.sample.aux,2," kW");
    splitRule(395,102,196);
    text(436,132,3,dim,"Pack voltage");value(-782,132,6,white,p.volts,1," V");
    text(436,180,3,dim,"Current");value(-782,180,6,a.colour,p.amps,1," A");
    text(436,232,3,dim,"Cell delta");value(-782,232,6,white,p.delta(),0," mV");
    text(436,282,3,dim,"Cell average");value(-782,282,6,white,p.temp,1,"\177C");
    a.speed();
    stat(357,Mark::Cold,"Coolest cell",p.low,1,"\177C",blue);
    stat(408,Mark::Warm,"Warmest cell",p.high,1,"\177C");
    stat(459,Mark::Range,"Electric range",a.range,0," mi",blue);
    stat(510,Mark::Health,"Battery health",a.t.sample.drive.soh,0,"%");
}
void night(const Instruments& a){
    wash(0,75,W,H-75,0x010a16,143);
    text(56,144,3,dim,"Road speed");
    a.velocity(49,285);
    splitRule(426,125,177);
    text(501,144,3,a.colour,"%s",a.flow());
    a.largePower(495,268,10);
    if(!a.charging){
        text(57,355,1,dim,"60 s peaks");
        value(192,355,5,output,a.draw,1," kW out");
        value(487,355,5,input,a.regen,1," kW in");
    }
    title(RouteIcon,"Electric range");
    metric(a.range,"mi",0,10);rule(311);
    stat(376,Mark::Efficiency,"Trip efficiency",a.trip.efficiency(),2," mi/kWh");
    stat(440,Mark::Regeneration,"Recovered",a.trip.hours?a.trip.recovered:NAN,2," kWh",mint);
    a.interval(1337,510);
}
void nextTurn(const Instruments& a){
    const State& t=a.t;
    const auto* r=t.book.active();
    const bool on=t.book.ready(t.now)&&r&&r->nTurns;
    glass(38,101,749,123,19,true);
    if(on){
        const Turn& step=r->turns[r->next(t.book.progress)];
        turnIcon(98,161,step);
        char distance[32];shortDistance(distance,sizeof distance,step.at-t.book.progress);
        int x=text(160,156,8,white,"%s",distance);
        if(*step.road&&x<646)fit(x+28,154,4,blue,725-x,step.road);
        fit(160,200,6,white,596,step.instruction);
    }else{
        icon(Nav,78,143);
        text(145,154,7,white,!r?"Free drive":t.book.off?"Off route":"Guidance paused");
        fit(146,198,3,dim,615,!r?"MAP opens your position. NAV opens Places.":
            t.book.off?"Open the map to review your route.":"Waiting for a matching position.");
    }
    text(54,284,2,a.colour,"%s",a.flow());value(-371,285,6,white,fabs(a.kw),1," kW");
    text(455,284,2,dim,"Range");value(-772,285,6,blue,a.range,0," mi");
    if(!on){a.rangePlus();return;}
    const auto e=t.prediction();
    a.speed();
    legend(355,Mark::Goal,r->name,390,4,white);
    stat(408,Mark::Road,"Distance",e.valid?e.left:NAN,1," mi");
    if(e.valid&&e.arrivalTime>=0){
        rowLabel(Mark::Time,459,2,dim,"Arrival");
        clockText(1335,459,5,e.arrivalTime);
    }else statusLine(459,Mark::Time,"Arrival","--");
    stat(510,Mark::Arrival,e.arrivalLabel(),e.valid&&e.hasPower?e.arrival:NAN,0,"%",e.surplus<0?amber:mint);
}
void balance(const Instruments& a){
    forces.paint(a,412,203,104);
    text(477,121,12,dim,"0.6 g");
    for(int i=0;i<4;i++){
        const int x=i%2?590:58,y=i<2?130:250;
        text(x,y,2,dim,"%s %s",i<2?"Front":"Rear",i%2?"right":"left");
        value(x,y+46,7,white,a.t.sample.tyres[i].degrees,0,"\177C");
        value(x+92,y+45,1,blue,a.wheel(i),a.t.psi?1:2,a.pressure());
    }
    a.speed();
    axisValue(917,354,"Lateral",a.g.lateral);
    axisValue(1143,354,"Longitudinal",a.g.along,a.g.inferred);
    stat(459,Mark::Power,a.flow(),fabs(a.kw),1," kW",a.colour);
    stat(510,Mark::Range,"Electric range",a.range,0," mi",blue);
}
void twins(const Instruments& a){
    const int cx=224,cy=215;
    double from=2.43,sweep=4.56;
    const double mph=a.kph/1.609344;
    halo(cx,cy,120,120,0x03172b,135);
    rim(cx,cy,108,from,from+sweep,4,0x356286,0x153355);
    ticks(cx,cy,116,from,sweep/50,50,5);
    if(std::isfinite(mph)){
        const double stop=from+sweep*limit(motion.roadSpeed.value(a.t.now)/160.9344,0.,1.);
        rim(cx,cy,108,from,stop,7,0x1e6aff,blue);
        tip(cx+108*cos(stop),cy+108*sin(stop),blue);
    }
    number(cx,cy+19,9,mph,0);
    centre(cx,cy+66,4,dim,"mph");
    splitRule(415,133,150);
    instrument(a.t,a.kw,a.charging,a.kph,604,cy);
    title(RouteIcon,"Electric range");metric(a.range,"mi",0,10);
    rule(311);
    stat(358,Mark::Efficiency,"Trip efficiency",a.trip.efficiency(),2," mi/kWh");
    stat(410,Mark::Regeneration,"Recovered",a.trip.hours?a.trip.recovered:NAN,2," kWh",mint);
    stat(459,Mark::Heat,"Cell average",a.p.temp,1,"\177C");
    stat(510,Mark::Balance,"Cell delta",a.p.delta(),0," mV");
}
#include "driving_sport.inc"
void panorama(const Instruments& a){
    switch(a.t.driveView()){
        case Cockpit::Orbital:orbital(a);return;
        case Cockpit::Vector:vectorView(a);return;
        case Cockpit::Pulse:pulseView(a);return;
        case Cockpit::Matrix:temperatureView(a);return;
        default:break;
    }
    instrumentDeck(0);
    constexpr int cx=720;
    crystalArc(a,cx,289,176,1.4,false);
    velocityText(a,cx,260);
    usage(a,cx,349);
    peaks(a,cx,305,169,false);
    const int left=a.t.compact()?116:73;
    horizonReadings(a,left,W-left);
    history(a.t,388,457,492,978);
}
void liveMap(State& t,const Instruments& a){
    if(t.demo&&!t.followingDemo()){
        mapView(t);
    }else{
        road::draw(t);
        const auto* r=t.book.active();
        if(t.book.ready(t.now)&&r&&r->nTurns)manoeuvre(r->turns[r->next(t.book.progress)],t.book.progress);
    }
    mapPanel(a);
}
}
void drive(State& t){
    if(t.tripView){cabin(t);return;}
    using namespace cockpit;
    const Instruments a(t);
    if(t.drivePack()){
        car(t,a.kw);a.dial();a.rail();history(t);
        if(a.charging)a.plugged();else a.rangePlus();
    }else if(a.charging&&!t.comparing()){
        roadReadings(a);history(t,344);a.plugged();
    }else{
        if(t.driveMap()){liveMap(t,a);shortcuts(t);return;}
        if(t.panorama()){panorama(a);shortcuts(t);return;}
        switch(t.driveView()){
            case Cockpit::Forces:dynamics(a);a.normal();break;
            case Cockpit::Scope:scope(a);a.normal();break;
            case Cockpit::Economy:economy(a);break;
            case Cockpit::Wheels:wheels(a);break;
            case Cockpit::Pack:batteryData(a);break;
            case Cockpit::Quiet:night(a);break;
            case Cockpit::Guidance:nextTurn(a);break;
            case Cockpit::Balance:balance(a);break;
            case Cockpit::Twin:twins(a);break;
            default:roadReadings(a);a.normal();break;
        }
        if(t.driveView()!=Cockpit::Scope&&t.driveView()!=Cockpit::Wheels){
            if(t.driveView()!=Cockpit::Quiet)a.rail();
            history(t);
        }
    }
    shortcuts(t);
}
