// The left panel and the right readout are re-sampled independently in
// split screen. Keep all critical content inside both clear apertures.
namespace cockpit {
struct Instruments {
    const State& t;
    const Pack& p;
    const Moving trip;
    const double kw,kph,range,draw,regen;
    const bool charging;
    const unsigned colour;
    Instruments(const State& s):t(s),p(s.sample.pack),trip(s.tripTotals()),
        kw(p.kw()),kph(t.displayedKph()),range(t.driveRange()),
        draw(t.drivePeaks().power.held(t.now)),regen(t.drivePeaks().regen.held(t.now)),
        charging(t.charging()),colour(!std::isfinite(kw)?dim:kw>=.05?input:output){}
    const char* pressure()const{return t.psi?" psi":" bar";}
    double wheel(int i)const{return t.sample.tyres[i].bar*(t.psi?14.5037738:1.);}
    void rail()const{if(!charging)peakRail(draw,regen);}
    void dial()const{instrument(t,kw,charging,kph);}
    void interval(int x,int y)const{
        if(t.demo)return;
        if(std::isfinite(kw)){
            const double period=t.sessions.period(t.now);
            if(std::isfinite(period))text(-x,y,12,accent,"%.2f s",period);
        }else{
            const char* s=t.diagText();
            fit(-x,y,12,amber,162,strcmp(s,"Reading")?s:"No power yet");
        }
    }
    void velocity(int x,int y)const{
        const double mph=std::round(kph/1.609344);
        const bool three=mph>=99.5;
        int u=std::isfinite(mph)?text(x,y,three?9:10,white,"%.0f",mph):text(x,y,10,dim,"--");
        text(u+(three?9:14),y-2,three?6:8,dim,"mph");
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
};
void chassis(int x,int y,int dx,int dy){
    // The four unmistakable contact patches are ordered as viewed from above.
    screen.stroke(x,y-dy,x,y+dy,1.35,skin(0x578dbb),155);
    for(int row:{-1,1}){
        const int cy=y+row*dy;
        screen.stroke(x-dx,cy,x+dx,cy,1.65,skin(0x8fb7da),165);
        for(int col:{-1,1}){
            int cx=x+dx*col;
            screen.stroke(cx,cy-15,cx,cy+15,17,skin(0x04101c));
            screen.stroke(cx,cy-15,cx,cy+15,12,skin(0x356084));
            screen.stroke(cx-2,cy-15,cx-2,cy+15,2,skin(0x9ed4ff),148);
            for(int j=-14;j<=14;j+=5)screen.stroke(cx-5,cy+j-1,cx+4,cy+j+1,1.3,skin(0x091a2c));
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
        value(x+41,y+28,1,accent,a.wheel(i),a.t.psi?1:2,a.pressure());
    }
}
#include "driving_sport.inc"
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
    if(a.charging){
        roadReadings(a);history(t,344);a.plugged();
    }else if(t.driveMap())liveMap(t,a);
    else if(t.panorama())panoramic(a);
    else roadInstruments(a);
    shortcuts(t);
}
