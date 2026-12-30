struct Trace {
    const State& t;
    bool charge;
    double elapsed=0,begin=0,end=0,step=0;
    int count=0;
    Trace(const State& s,bool dc):t(s),charge(dc){
        const Sessions& log=s.sessions;
        count=t.demo?(std::isfinite(t.sample.pack.soc)?181:0):dc?log.trace.count:log.recent.count;
        if(!charge){
            end=t.demo?t.active().seconds:s.now/1000.;
            elapsed=motion.span.value(t.now);if(elapsed<1)elapsed=s.secondsShown();
            begin=end-elapsed;step=elapsed/4.;
        }else{
            begin=t.demo||!count?0:log.trace[0].time/1000.;
            elapsed=t.demo?t.active().seconds:count?log.lastPositive/1000.-begin:0;
            const double ticks[]={60,120,300,600,1200,1800,3600,7200,14400,21600,43200};
            step=60;
            for(double k:ticks){step=k;if(elapsed<=k*6)break;}
            end=begin+step*std::max(4.,ceil(elapsed/step));
        }
    }
    void at(int i,double& time,double& kw,double& temp)const{
        if(t.demo){
            const Trip& trip=t.active();
            time=(charge?0:std::max(0.,begin))+(charge?elapsed:std::min(elapsed,end))*i/(count-1);
            kw=time>=trip.duration()&&charge?trip.power(trip.duration()-.001):trip.power(time);
            temp=(trip.scenario==Winter?-2.4:18.7)+time*(trip.scenario==Charging?.0045:.0012);
        }else{
            const ReadingPoint& v=charge?t.sessions.trace[i]:t.sessions.recent[i];
            time=v.time/1000.;kw=v.kw;temp=v.deg;
        }
    }
    // Ease the newest stroke in time and power together, tracing the
    // actual segment. No extrapolation past the latest reading.
    void plotted(int i,double& stamp,double& kw,double& temp)const{
        at(i,stamp,kw,temp);
        if(t.demo||i<1||i+1!=count||!motion.reveal.moving(t.now))return;
        double prior,power,deg;at(i-1,prior,power,deg);
        if(stamp<=prior||stamp-prior>=(charge?11.:6.))return;
        const double u=motion.reveal.value(t.now);
        stamp=prior+u*(stamp-prior);
        kw=power+u*(kw-power);
        if(std::isfinite(deg)&&std::isfinite(temp))temp=deg+u*(temp-deg);
    }
};
void powerPlot(const State& t,bool dc){
    Trace trace(t,dc);
    const int left=97,right=746,top=190,base=377;
    double peak=dc?8:25,trough=dc?0:-25,low=-10,high=50;
    for(int i=0;i<trace.count;i++){
        double ts,kw,deg;trace.at(i,ts,kw,deg);
        if(ts<trace.begin)continue;
        if(!dc)kw=-kw;
        peak=std::max(peak,kw);trough=std::min(trough,kw);
        if(std::isfinite(deg)){low=std::min(low,deg);high=std::max(high,deg);}
    }
    if(dc)peak=peak<=10?10:peak<=15?15:peak<=30?30:peak<=50?50:std::max(70.,ceil(peak/10.)*10.);
    else{peak=std::max(peak,-trough);peak=ceil(peak/20)*20;trough=-peak;}
    low=floor(low/10)*10;high=low+ceil((high-low)/20)*20;
    text(55,135,7,white,dc?"Charge curve":"Battery power");
    if(dc){
        if(t.demo&&t.separate())text(57,164,12,blue,"Separate charge replay");
        else if(t.hasSession())text(57,164,12,dim,"Latest observed session");
    }else{
        cue(56,164,Control::Turn,"History");
        text(194,164,1,blue,"%d s",t.secondsShown());
        cue(331,164,Control::Press,"Charging");
        cue(602,164,Control::Right,"3D pack");
    }
    screen.stroke(435,125,464,125,4,blue);
    text(475,133,1,dim,dc?"Input  kW":"Out  kW");
    screen.stroke(603,125,632,125,3,amber);
    text(644,133,1,dim,"Cells  \177C");
    auto y=[&](double v){return base-int(lround((v-trough)/(peak-trough)*(base-top)));};
    auto x=[&](double time){return left+(time-trace.begin)/(trace.end-trace.begin)*(right-left);};
    int ticks=dc?5:4;
    for(int i=0;i<=ticks;i++){
        int row=base-(base-top)*i/ticks;
        double n=trough+(peak-trough)*i/ticks;
        text(-(left-16),row+6,12,dim,"%.0f",n);
        rect(left,row,right-left,1,fabs(n)<.01?0x4f7495:0x213c57);
    }
    for(int i=0;i<3;i++)
        text(right+14,base-(base-top)*i/2+6,12,amber,"%.0f",low+(high-low)*i/2);
    for(int j=0;j<=6;j++){
        double delta=j*trace.step;
        if(trace.begin+delta>trace.end+.01)break;
        int px=int(lround(x(trace.begin+delta)));
        char stamp[24];
        if(dc)snprintf(stamp,sizeof stamp,trace.step>=3600?"%.0f h":"%.0f min",delta/(trace.step>=3600?3600:60));
        else if(j==4)snprintf(stamp,sizeof stamp,"Now");
        else snprintf(stamp,sizeof stamp,fmod(trace.elapsed-delta,1.)?"-%.1f s":"-%.0f s",trace.elapsed-delta);
        for(int yy=top;yy<base;yy+=6)rect(px,yy,1,3,0x223e58);
        centre(px,409,12,dim,stamp);
    }
    for(int layer=0;layer<2;layer++){
        double px=0,py=0,at=0;
        for(int i=0;i<trace.count;i++){
            double time,kw,deg;trace.plotted(i,time,kw,deg);
            if(time>trace.end+.001)break;
            if(!dc)kw=-kw;
            if(!std::isfinite(layer?deg:kw)){px=0;continue;}
            double u=x(time);
            double v=base-(base-top)*(layer?(deg-low)/(high-low):(kw-trough)/(peak-trough));
            if(px&&u>=left&&u>px&&time>at&&(t.demo||time-at<(dc?11:6))){
                if(px<left){py+=(v-py)*(left-px)/(u-px);px=left;}
                if(!layer){
                    const int zero=y(0);
                    for(int col=int(ceil(px));col<u;col++){
                        int row=int(lround(py+(v-py)*(col-px)/(u-px)));
                        unsigned c=dc||row<=zero?0x1d9fff:0x26d9aa;
                        for(int j=std::min(row,zero);j<std::max(row,zero);j++)
                            screen.pixel(col,j,c,unsigned(118*ease(abs(j-zero)/double(std::max(1,abs(row-zero))))));
                    }
                    auto segment=[&](double ax,double ay,double bx,double by){
                        unsigned c=dc||ay+by<=zero*2?blue:mint;
                        screen.stroke(ax,ay,bx,by,10,c,37);
                        screen.stroke(ax,ay,bx,by,3.5,c);
                    };
                    if(!dc&&(py-zero)*(v-zero)<0){
                        double mid=px+(u-px)*(zero-py)/(v-py);
                        segment(px,py,mid,zero);segment(mid,zero,u,v);
                    }else segment(px,py,u,v);
                }else screen.stroke(px,py,u,v,2.8,amber);
            }
            px=u;py=v;at=time;
        }
        if(px>=left&&(t.demo||dc||trace.end-at<6)){
            const unsigned tint=layer?amber:dc||py<=y(0)?blue:mint;
            halo(int(lround(px)),int(lround(py)),19,19,tint,129);
            screen.disc(px,py,5,tint);screen.disc(px,py,2.6,white);
        }
    }
    if(!trace.count){
        glass(192,240,459,79);
        centre(421,290,3,white,t.demo?"Battery signal lost":!t.enabled()?"Car readings off":
               !dc?"Waiting for pack power":!std::isfinite(t.kph())?"Waiting for vehicle speed":
               t.kph()>0?"No stationary charge":"Waiting for sustained charging");
    }
}
void cellStrip(const State& t){
    const Pack& p=t.sample.pack;
    rect(57,440,733,1,0x2c455f);
    int x[]={58,271,584};
    text(x[0],470,1,dim,"Cell delta");
    text(x[1],470,1,dim,"Coldest / warmest");
    text(x[2],470,1,dim,"Cell average");
    value(x[0],510,6,white,p.delta(),0," mV");
    if(std::isfinite(p.low)&&std::isfinite(p.high))
        text(x[1],510,6,white,"%.1f / %.1f\177C",p.low,p.high);
    else text(x[1],510,6,dim,"-- / --");
    value(x[2],510,6,white,p.temp,1,"\177C");
}
void battery(const State& t){
    const Pack& p=t.sample.pack;
    powerPlot(t,false);
    cellStrip(t);
    double kw=p.kw();
    title(Cell,!std::isfinite(kw)?"Battery":fabs(kw)<.05?"Idle":kw<0?"Discharging":t.charging()?"Charging":"Power in");
    metric(fabs(kw),"kW",1,std::abs(kw)>=100?9:10,kw>.05?mint:white);
    rule(308);
    stat(351,t.shownSource(),t.shownLevel(),1,"%",t.unverified()?amber:blue);
    stat(401,"Pack voltage",p.volts,1," V");
    stat(451,"Pack current",p.amps,1," A");
    double period=t.sessions.period(t.now);
    if(!t.demo&&std::isfinite(kw)&&std::isfinite(period))
        text(-1337,181,12,blue,"Reading interval   %.2f s",period);
    else text(-1336,181,12,dim,"Output above zero   /   Input below");
    if(std::isfinite(p.maxMv)){
        text(910,502,2,dim,"Cell range");text(-1335,502,3,white,"%.3f - %.3f V",p.minMv*.001,p.maxMv*.001);
    }else hint(t);
}
// Keep observed session energy distinct from a present pack measurement.
// Peak and temperature change are from actual plotted samples. Missing time
// is not filled in when a link disappears halfway through a charge.
void summary(const State& t,double amount){
    Trace trace(t,true);
    double peak=NAN,first=NAN,last=NAN;
    for(int k=0;k<trace.count;k++){
        double ts,kw,c;trace.at(k,ts,kw,c);
        if(std::isfinite(kw)&&(!std::isfinite(peak)||kw>peak))peak=kw;
        if(std::isfinite(c)){
            if(!std::isfinite(first))first=c;
            last=c;
        }
    }
    rect(57,440,733,1,0x2c455f);
    text(58,471,1,dim,"Peak input");
    value(57,511,6,blue,peak,1," kW");
    text(294,471,1,dim,"First cell avg.");
    value(294,511,6,white,first,1,"\177C");
    text(566,471,1,dim,"Last cell avg.");
    value(566,511,6,white,last,1,"\177C");
    title(Plug,t.charging()?"This session":"Last session");
    metric(amount,"kWh",1,9,mint);
    rule(308);
    const int seconds=int(std::max(0.,trace.elapsed));
    text(910,352,2,dim,"Observed span");
    text(-1335,352,3,white,"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
    if(t.prefs.tariff){
        text(910,406,2,dim,"Pack cost est.");
        text(-1335,406,3,blue,"GBP %.2f",amount*t.prefs.tariff*.01);
    }else stat(406,"Cell change",last-first,1,"\177C");
    text(910,459,1,dim,"Latest session   /   Pack energy only");
    cue(910,511,Control::Press,"Return to charging",2);
}
void charging(const State& t){
    const Pack& p=t.sample.pack;
    const Sessions& session=t.sessions;
    powerPlot(t,true);
    const bool running=t.charging();
    const int target=t.demo?80:t.targetPct;
    const bool reached=p.soc>=target;
    const bool trace=t.hasSession();
    const double cap=t.demo?t.capacity():t.book.active()?t.book.active()->capacity:t.capacity();
    const double amount=t.demo?(p.soc-t.active().startSoc())*.01*cap:session.kwh;
    if(t.chargeSummary&&trace){summary(t,amount);return;}
    cellStrip(t);
    double minutes=running?chargeMinutes(p.soc,target,cap,p.kw()):NAN;
    title(Plug,running?"Charging":trace?"Last session":"Charge monitor");
    if(running)metric(p.kw(),"kW",1,10);
    else if(trace)metric(amount,"kWh",1,9);
    else metric(t.shownLevel(),"%",1,10,t.unverified()?amber:white);
    rule(307);
    if(trace)stat(350,t.shownSource(),t.shownLevel(),1,"%",t.unverified()?amber:blue);
    else if(t.unverified())statusLine(350,"BMW reading*","Unverified",amber);
    else statusLine(350,"Charge data",t.demo?"Demo":t.diagText(),t.enabled()?blue:dim);
    char goal[48];snprintf(goal,sizeof goal,"Est. to %d%%",target);
    if(!running)stat(403,"Charge target",target,0,"%");
    else if(reached)statusLine(403,goal,"Reached",mint);
    else stat(403,goal,ceil(minutes),0," min");
    if(running)stat(456,"Added",amount,2," kWh",mint);
    else if(trace){
        int mins=t.demo?int(t.active().seconds/60):
            int((session.lastPositive-session.trace[0].time)/60000);
        text(910,456,2,dim,"Observed span");
        text(-1336,456,3,white,"%d h  %02d min",mins/60,mins%60);
    }else text(910,456,1,dim,"No session recorded yet");
    cue(910,511,Control::Press,trace?"Summary":t.enabled()?"Target":"Set up");
    if(running&&std::isfinite(minutes)&&t.clock()>=0&&!reached)
        text(-1335,511,1,blue,"Est. %02d:%02d",(t.clock()+int(ceil(minutes)))/60%24,
             (t.clock()+int(ceil(minutes)))%60);
    else cue(1193,511,Control::Right,"Battery");
}
// Same distance scale as the handset and projection. Hue expresses data
// coverage, independent of the height (the actual efficiency reading).
unsigned trainedColour(double miles){
    if(!(miles>0))return 0x8b9fb4;
    const unsigned colours[]={0xffbc55,0x76d9ff,0x448eff,0x42e9a8};
    double stops[]={0.,5.,10.,sqrt(200.)};
    int i=miles<25?0:miles<100?1:2;
    double x=sqrt(std::min(200.,miles));
    return blend(colours[i],colours[i+1],int(255*(x-stops[i])/(stops[i+1]-stops[i])));
}
#include "efficiency.inc"
void plan(const State& t,const Estimate& e){
    const Route* route=t.book.active();
    fit(56,139,6,white,550,t.demo?"London to Oxford":route?route->name:"Energy plan");
    value(-790,139,3,dim,e.valid?e.left:NAN,1," mi");
    if(!e.valid||!e.hasPower){
        glass(58,195,714,213);
        text(88,270,7,white,!e.valid?"Waiting for route position":"Waiting for battery data");
        text(88,326,2,dim,!route?"Send a journey from Wayline Auto.":!e.valid?
             "An on-route GPS fix is required.":t.unverified()?"Check Settings   /   BMW battery %%.":"Wait for the car or Android battery reading.");
        text(88,369,2,dim,"Reserve    %d%%",t.reserve);
        title(Flag,"Reserve margin");metric(NAN,"mi");
        stat(366,"State of charge",t.routeLevel(),1,"%");
        stat(429,"Arrival reserve",t.reserve,0,"%");
        hint(t);return;
    }
    const bool low=e.surplus<0;
    const int left=77,right=765,base=439;
    auto x=[&](double miles){return left+int(miles/std::max(.001,e.left)*(right-left));};
    auto y=[&](double pct){return base-int(limit(pct,0,100)*2.49);};
    for(int i=0;i<=4;i++)rect(left,y(i*25),right-left,1,0x193149);
    int mark=y(t.reserve);
    for(int i=left;i<right;i+=15)rect(i,mark,9,2,low?amber:dim);
    auto label=[&](int row){
        int baseline=row-20;
        return baseline>=mark-4&&baseline<mark+26?mark-12:baseline;
    };
    for(int i=1;i<e.n;i++){
        const auto& a=e.points[i-1];const auto& b=e.points[i];
        int u=x(a.miles),v=x(b.miles);
        curveLine(u,y(a.out),v,y(b.in),base,mark);
        if(b.out>b.in&&b.in>=0){
            screen.stroke(v,y(b.in),v,y(b.out),4,mint);
            point(v,y(b.in),mint);point(v,y(b.out),mint);
        }
        if(b.in<0)break;
    }
    int start=y(e.energy.soc);
    point(left,start);text(left-12,label(start),4,white,"%.0f%%",e.energy.soc);
    if(std::isfinite(e.arrival)){
        int end=y(e.arrival);
        point(right,end);text(-778,label(end),4,low?amber:white,"%.0f%%",e.arrival);
    }
    text(56,492,2,dim,"Now");
    if(e.cachedStops)text(217,492,2,amber,"Saved stops   /   No charge included");
    else if(e.stops)text(284,492,2,mint,"%d charge stop%s",e.stops,e.stops==1?"":"s");
    else text(325,492,2,dim,"%d%% reserve",t.reserve);
    text(-783,492,2,dim,"Arrival");
    title(Flag,low?"Below reserve":"Reserve margin");
    double miles=fabs(e.surplus);
    metric(miles,"mi",0,miles>=1000?9:10,low?amber:white);
    rule(307);
    if(std::isfinite(e.arrival))stat(357,e.arrivalLabel(),e.arrival,0,"%",low?amber:blue);
    else text(910,357,3,amber,"Additional charge needed");
    stat(407,"Reserve",t.reserve,0,"%");
    stat(457,"Efficiency",e.energy.efficiency,2," mi/kWh");
    if(e.first&&!e.cachedStops&&e.first->target)
        text(910,504,1,blue,"Leave at %u%%   /   %s",e.first->target,
            !e.first->known(t.book.utc)?"Availability unknown":e.first->free?"Spaces reported":"None free");
    else text(910,504,1,dim,t.phoneBattery()?t.batterySource():e.cachedStops?"Refresh the route on your phone":t.cdsOnly()?"Battery source   /   BMW CDS":e.adjusted?"Adjusted for outside temperature":
        e.weather&&e.terrain?"Road speed, terrain and weather":e.terrain?"Road speed and terrain":
        e.weather?"Road speed and weather":e.profiled?"Route speed model":
        e.stops?"Assumes scheduled charging":"Uses journey efficiency");
}
