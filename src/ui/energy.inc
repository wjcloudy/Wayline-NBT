struct Trace {
    const State& t;
    bool charge;
    double elapsed=0,begin=0,end=0,step=0;
    int count=0;
    Trace(const State& s,bool dc):t(s),charge(dc){
        const Sessions& log=s.sessions;
        count=t.demo?(std::isfinite(t.sample.pack.soc)?181:0):dc?log.trace.count:log.recent.count;
        if(!charge){
            end=t.demo?t.active().seconds:motion.traceClock.end();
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
    // Render fractional points solely on a span bounded by measurements.
    // Pixels and animation never enter Series, training or held maxima.
    template<class Draw> void curve(double pixels,Draw draw)const{
        struct P {double time=NAN,kw=NAN,deg=NAN;};
        if(!count||end<=begin)return;
        auto sample=[&](int i){
            P p;
            if(i>=0&&i<count)at(i,p.time,p.kw,p.deg);
            return p;
        };
        auto contiguous=[&](double delta,double prev,double next){
            return t.demo?delta>0:TraceCurve::contiguous(delta,prev,next,charge);
        };
        P c=sample(0),a,b;
        if(c.time>=begin&&c.time<=end)draw(c.time,c.kw,c.deg,false);
        for(int i=1;i<count;i++){
            a=b;b=c;c=sample(i);
            if(c.time<begin)continue;
            if(b.time>end)break;
            if(b.time<begin)draw(b.time,b.kw,b.deg,false);
            const double duration=c.time-b.time,prev=b.time-a.time;
            P d=sample(i+1);
            const double next=d.time-c.time;
            if(!contiguous(duration,prev,next)){
                if(c.time>end)break;
                draw(c.time,c.kw,c.deg,false);continue;
            }
            double visible=TraceClock::fraction(end,b.time,c.time);
            if(!t.demo&&i+1==count&&(charge||motion.traceClock.lag<1.||duration>.6))
                visible=std::min(visible,motion.reveal.value(t.now));
            const double prior=contiguous(prev,NAN,duration)?prev:0;
            const double following=contiguous(next,duration,NAN)?next:0;
            TraceCurve::Span power(b.kw,c.kw,duration,a.kw,d.kw,prior,following);
            TraceCurve::Span heat(b.deg,c.deg,duration,a.deg,d.deg,prior,following);
            int n=std::max(1,std::min(32,int(ceil(duration*pixels/((end-begin)*2.3)))));
            for(int j=1;j<=n;j++){
                const double u=std::min(visible,double(j)/n);
                draw(b.time+duration*u,power.value(u),heat.value(u),true);
                if(u>=visible)break;
            }
        }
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
    motion.smoothScale(peak,trough);
    low=floor(low/10)*10;high=low+ceil((high-low)/20)*20;
    text(55,135,7,white,dc?"Charge curve":"Battery power");
    if(dc){
        const auto& drive=t.sample.drive;
        if(!t.chargeSummary&&t.charging()&&(drive.ac[0]>0||drive.ac[1]>0||drive.ac[2]>0)){
            int x=58;mark(Mark::AC,x,143,accent);x+=38;
            for(int i=0;i<3;i++)if(drive.ac[i]>0)
                x=text(x,164,1,dim,"L%d  %.0f V",i+1,drive.ac[i])+28;
        }else if(t.demo&&t.separate())text(57,164,12,accent,"Separate charge replay");
        else if(t.hasSession())text(57,164,12,dim,"Latest observed session");
    }else{
        cue(56,164,Control::Turn,"History");
        text(194,164,1,accent,"%d s",t.secondsShown());
        cue(331,164,Control::Press,"Charging");
        cue(602,164,Control::Right,"3D pack");
    }
    screen.stroke(435,125,464,125,4,accent);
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
        rect(left,row,right-left,1,fabs(n)<.01?skin(0x4f7495):skin(0x213c57));
    }
    for(int i=0;i<3;i++)
        text(right+14,base-(base-top)*i/2+6,12,amber,"%.0f",low+(high-low)*i/2);
    for(int j=0;j<=6;j++){
        double delta=j*trace.step;
        if(trace.begin+delta>trace.end+.01)break;
        int px=int(lround(x(trace.begin+delta)));
        char stamp[24];
        if(dc)snprintf(stamp,sizeof stamp,trace.step>=3600?"%.0f h":"%.0f min",delta/(trace.step>=3600?3600:60));
        else if(j==4)snprintf(stamp,sizeof stamp,motion.traceClock.lag>1.?"Live":"Now");
        else snprintf(stamp,sizeof stamp,fmod(trace.elapsed-delta,1.)?"-%.1f s":"-%.0f s",trace.elapsed-delta);
        for(int yy=top;yy<base;yy+=6)rect(px,yy,1,3,skin(0x223e58));
        centre(px,409,12,dim,stamp);
    }
    for(int layer=0;layer<2;layer++){
        double px=0,py=0,at=0;
        trace.curve(right-left,[&](double time,double kw,double deg,bool connected){
            if(!connected)px=0;
            if(!dc)kw=-kw;
            if(!std::isfinite(layer?deg:kw)){px=0;return;}
            if(!layer)kw=limit(kw,trough,peak);
            double u=x(time);
            double v=base-(base-top)*(layer?(deg-low)/(high-low):(kw-trough)/(peak-trough));
            if(px&&u>=left&&u>px&&time>at){
                if(px<left){py+=(v-py)*(left-px)/(u-px);px=left;}
                if(!layer){
                    const int zero=y(0);
                    for(int col=int(ceil(px));col<u;col++){
                        int row=int(lround(py+(v-py)*(col-px)/(u-px)));
                        unsigned c=dc||row<=zero?skin(0x1d9fff):0x26d9aa;
                        for(int j=std::min(row,zero);j<std::max(row,zero);j++)
                            screen.pixel(col,j,c,unsigned(79*ease(abs(j-zero)/double(std::max(1,abs(row-zero))))));
                    }
                    auto segment=[&](double ax,double ay,double bx,double by){
                        unsigned c=dc||ay+by<=zero*2?accent:mint;
                        screen.stroke(ax,ay,bx,by,6,c,19);
                        screen.stroke(ax,ay,bx,by,3.5,c);
                    };
                    if(!dc&&(py-zero)*(v-zero)<0){
                        double mid=px+(u-px)*(zero-py)/(v-py);
                        segment(px,py,mid,zero);segment(mid,zero,u,v);
                    }else segment(px,py,u,v);
                }else screen.stroke(px,py,u,v,2.8,amber);
            }
            px=u;py=v;at=time;
        });
        if(px>=left&&(t.demo||dc||trace.end-at<6)){
            const unsigned tint=layer?amber:dc||py<=y(0)?accent:mint;
            halo(int(lround(px)),int(lround(py)),14,14,tint,76);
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
    rect(57,440,733,1,skin(0x2c455f));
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
    stat(351,Mark::Charge,t.shownSource(),t.shownLevel(),1,"%",t.unverifiedDisplay()?amber:accent);
    stat(401,Mark::Voltage,"Pack voltage",p.volts,1," V");
    stat(451,Mark::Current,"Pack current",p.amps,1," A");
    double period=t.sessions.period(t.now);
    if(!t.demo&&std::isfinite(kw)&&std::isfinite(period))
        text(-1337,181,12,accent,"Reading interval   %.2f s",period);
    else text(-1336,181,12,dim,"Output above zero   /   Input below");
    if(std::isfinite(p.maxMv)){
        rowLabel(Mark::Voltage,502,2,dim,"Cell range");text(-1335,502,3,white,"%.3f - %.3f V",p.minMv*.001,p.maxMv*.001);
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
    rect(57,440,733,1,skin(0x2c455f));
    text(58,471,1,dim,"Peak input");
    value(57,511,6,accent,peak,1," kW");
    text(294,471,1,dim,"First cell avg.");
    value(294,511,6,white,first,1,"\177C");
    text(566,471,1,dim,"Last cell avg.");
    value(566,511,6,white,last,1,"\177C");
    title(Plug,t.charging()?"This session":"Last session");
    metric(amount,"kWh",1,9,mint);
    rule(308);
    const int seconds=int(std::max(0.,trace.elapsed));
    rowLabel(Mark::Timer,352,2,dim,"Observed span");
    text(-1335,352,3,white,"%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
    if(t.prefs.tariff){
        rowLabel(Mark::Cost,406,2,dim,"Pack cost est.");
        text(-1335,406,3,accent,"GBP %.2f",amount*t.prefs.tariff*.01);
    }else stat(406,Mark::Heat,"Cell change",last-first,1,"\177C");
    if(std::isfinite(t.sample.drive.soh))stat(459,Mark::Health,"Battery health now",t.sample.drive.soh,0,"%");
    else rowLabel(Mark::Energy,459,1,dim,"Latest session   /   Pack energy only");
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
    if(running)metric(p.kw(),"kW",1,9);
    else if(trace)metric(amount,"kWh",1,9);
    else metric(t.shownLevel(),"%",1,9,t.unverifiedDisplay()?amber:white);
    rule(302);
    if(trace)stat(342,Mark::Charge,t.shownSource(),t.shownLevel(),1,"%",t.unverifiedDisplay()?amber:accent);
    else if(t.unverifiedDisplay())statusLine(342,Mark::Car,"BMW reading*","Unverified",amber);
    else statusLine(342,Mark::Data,"Charge data",t.demo?"Demo":t.diagText(),t.enabled()?accent:dim);
    char goal[48];snprintf(goal,sizeof goal,"Est. to %d%%",target);
    if(!running)stat(385,Mark::Goal,"Charge target",target,0,"%");
    else if(reached)statusLine(385,Mark::Goal,goal,"Reached",mint);
    else stat(385,Mark::Goal,goal,ceil(minutes),0," min");
    if(running)stat(428,Mark::Regeneration,"Added",amount,2," kWh",mint);
    else if(trace){
        int mins=t.demo?int(t.active().seconds/60):
            int((session.lastPositive-session.trace[0].time)/60000);
        rowLabel(Mark::Timer,428,2,dim,"Observed span");
        text(-1336,428,3,white,"%d h  %02d min",mins/60,mins%60);
    }else rowLabel(Mark::History,428,1,dim,"No session recorded yet");
    stat(471,Mark::Supply,"12 V supply",t.sample.drive.supply,1," V");
    cue(910,517,Control::Press,trace?"Summary":t.enabled()?"Target":"Set up");
    if(running&&std::isfinite(minutes)&&t.clock()>=0&&!reached)
        text(-1335,517,1,accent,"Est. %02d:%02d",(t.clock()+int(ceil(minutes)))/60%24,
             (t.clock()+int(ceil(minutes)))%60);
    else cue(1193,517,Control::Right,"Battery");
}
// Same distance scale as the handset and projection. Hue expresses data
// coverage, independent of the height (the actual efficiency reading).
unsigned trainedColour(double miles){
    if(!(miles>0))return skin(0x8b9fb4);
    const unsigned colours[]={0xffbc55,skin(0x76d9ff),skin(0x448eff),0x42e9a8};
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
        text(88,270,7,white,!route?"No active route":!e.valid?"Waiting for route position":"Waiting for battery data");
        text(88,326,2,dim,!route?"Press NAV to choose a destination.":!e.valid?
             "An on-route GPS fix is required.":t.unverified()?"Check Settings   /   BMW battery %%.":"Wait for the car or Android battery reading.");
        text(88,369,2,dim,"Reserve    %d%%",t.reserve);
        title(Flag,"Reserve margin");metric(NAN,"mi");
        stat(366,Mark::Charge,"State of charge",t.routeLevel(),1,"%");
        stat(429,Mark::Charge,"Arrival reserve",t.reserve,0,"%");
        hint(t);return;
    }
    const bool low=e.surplus<0;
    const int left=77,right=765,base=439;
    auto x=[&](double miles){return left+int(miles/std::max(.001,e.left)*(right-left));};
    auto y=[&](double pct){return base-int(limit(pct,0,100)*2.49);};
    for(int i=0;i<=4;i++)rect(left,y(i*25),right-left,1,skin(0x193149));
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
    point(left,start);text(left-12,label(start),4,white,"%.0f%%",std::round(e.energy.soc));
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
    if(std::isfinite(e.arrival))stat(357,Mark::Arrival,e.arrivalLabel(),e.arrival,0,"%",low?amber:accent);
    else rowLabel(Mark::Warning,357,3,amber,"Additional charge needed");
    stat(407,Mark::Charge,"Reserve",t.reserve,0,"%");
    stat(457,Mark::Efficiency,"Efficiency",e.energy.efficiency,2," mi/kWh");
    if(e.first&&!e.cachedStops&&e.first->target)
        rowLabel(Mark::Goal,504,1,accent,"Leave at %u%%   /   %s",e.first->target,
            !e.first->known(t.book.utc)?"Availability unknown":e.first->free?"Spaces reported":"None free");
    else rowLabel(Mark::Info,504,1,dim,t.phoneBattery()?t.batterySource():e.cachedStops?"Refresh the route on your phone":t.cdsOnly()?"Battery source   /   BMW CDS":e.grid?"Speed, air and offline terrain":e.adjusted?"Speed and air temperature":
        e.weather&&e.terrain?"Road speed, terrain and weather":e.terrain?"Road speed and terrain":
        e.weather?"Road speed and weather":e.profiled?"Route speed model":
        e.stops?"Assumes scheduled charging":"Uses journey efficiency");
}
