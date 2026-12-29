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
            elapsed=120;begin=end-elapsed;step=30;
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
            time=(charge?0:std::max(0.,begin))+(charge?elapsed:std::min(120.,end))*i/(count-1);
            kw=time>=trip.duration()&&charge?trip.power(trip.duration()-.001):trip.power(time);
            temp=(trip.scenario==Winter?-2.4:18.7)+time*(trip.scenario==Charging?.0045:.0012);
        }else{
            const ReadingPoint& v=charge?t.sessions.trace[i]:t.sessions.recent[i];
            time=v.time/1000.;kw=v.kw;temp=v.deg;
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
        peak=std::max(peak,kw);trough=std::min(trough,kw);
        if(std::isfinite(deg)){low=std::min(low,deg);high=std::max(high,deg);}
    }
    if(dc)peak=peak<=10?10:peak<=15?15:peak<=30?30:peak<=50?50:std::max(70.,ceil(peak/10.)*10.);
    else{peak=std::max(peak,-trough);peak=ceil(peak/20)*20;trough=-peak;}
    low=floor(low/10)*10;high=low+ceil((high-low)/20)*20;
    text(55,135,7,white,dc?"Charge curve":"Battery power");
    screen.stroke(435,125,464,125,4,blue);
    text(475,133,1,dim,"Power  kW");
    screen.stroke(603,125,632,125,3,amber);
    text(644,133,1,dim,"Cells  \177C");
    auto y=[&](double v){return base-int(lround((v-trough)/(peak-trough)*(base-top)));};
    auto x=[&](double time){return left+int(lround((time-trace.begin)/(trace.end-trace.begin)*(right-left)));};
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
        int px=x(trace.begin+delta);
        char stamp[24];
        if(dc)snprintf(stamp,sizeof stamp,trace.step>=3600?"%.0f h":"%.0f min",delta/(trace.step>=3600?3600:60));
        else if(!j)snprintf(stamp,sizeof stamp,"-2 min");
        else if(j==4)snprintf(stamp,sizeof stamp,"Now");
        else snprintf(stamp,sizeof stamp,"-%.0f s",120-delta);
        for(int yy=top;yy<base;yy+=6)rect(px,yy,1,3,0x223e58);
        centre(px,409,12,dim,stamp);
    }
    for(int layer=0;layer<2;layer++){
        int px=0;double py=0,at=0;
        for(int i=0;i<trace.count;i++){
            double time,kw,deg;trace.at(i,time,kw,deg);
            if(time<trace.begin||time>trace.end+.001)continue;
            if(!std::isfinite(layer?deg:kw)){px=0;continue;}
            int u=x(time);
            double v=base-(base-top)*(layer?(deg-low)/(high-low):(kw-trough)/(peak-trough));
            if(px&&(t.demo||time-at<(dc?11:6))){
                if(!layer){
                    for(int col=px;col<u;col++){
                        int row=int(lround(py+(v-py)*(col-px)/(u-px)));
                        int zero=y(0);
                        for(int j=std::min(row,zero);j<std::max(row,zero);j++)
                            screen.pixel(col,j,0x1d9fff,unsigned(131*ease(abs(j-zero)/double(std::max(1,abs(row-zero))))));
                    }
                    screen.stroke(px,py,u,v,9,0x058aff,57);
                }
                screen.stroke(px,py,u,v,layer?2.8:3.6,layer?amber:blue);
            }
            px=u;py=v;at=time;
        }
        if(px&&layer)screen.disc(px,py,5,amber);
        if(px&&!layer){halo(px,int(lround(py)),23,23,blue,78);point(px,int(lround(py)));}
    }
    if(!trace.count){
        glass(192,240,459,79);
        centre(421,290,3,white,t.demo?"Battery signal lost":!t.enabled()?"Diagnostics are off":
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
    metric(kw,"kW",1,std::abs(kw)>=100?9:10);
    rule(308);
    stat(351,"State of charge",p.soc,1,"%",blue);
    stat(401,"Pack voltage",p.volts,1," V");
    stat(451,"Pack current",p.amps,1," A");
    if(std::isfinite(p.maxMv)){
        text(910,502,2,dim,"Cell range");text(-1335,502,3,white,"%.3f - %.3f V",p.minMv*.001,p.maxMv*.001);
    }else hint(t);
}
void charging(const State& t){
    const Pack& p=t.sample.pack;
    const Sessions& session=t.sessions;
    powerPlot(t,true);cellStrip(t);
    bool running=t.charging();
    int target=t.demo?80:t.targetPct;
    bool reached=p.soc>=target;
    bool trace=t.demo?std::isfinite(p.soc):session.trace.count>0;
    double cap=t.book.active()?t.book.active()->capacity:t.capacity();
    double amount=t.demo?(p.soc-t.active().startSoc())*.01*cap:session.kwh;
    double minutes=running?chargeMinutes(p.soc,target,cap,p.kw()):NAN;
    title(Plug,running?"Charging":trace?"Last session":"Charge monitor");
    metric(running?p.kw():trace?amount:NAN,running||!trace?"kW":"kWh",1,10);
    rule(310);
    stat(354,"State of charge",p.soc,1,"%",blue);
    char goal[48];snprintf(goal,sizeof goal,"Est. to %d%%",target);
    if(reached)statusLine(406,goal,"Reached",mint);
    else stat(406,goal,ceil(minutes),0," min");
    stat(457,"Energy added",trace?amount:NAN,1," kWh");
    if(trace){
        int mins=t.demo?int(t.active().seconds/60):
            int((session.lastPositive-session.trace[0].time)/60000);
        text(910,505,1,dim,"Observed   %d:%02d",mins/60,mins%60);
        if(std::isfinite(minutes)&&t.clock()>=0)
            text(-1335,505,1,blue,"Est. %02d:%02d",(t.clock()+int(ceil(minutes)))/60%24,
                 (t.clock()+int(ceil(minutes)))%60);
    }else hint(t);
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
void efficiency(const State& t){
    const int temp=Climate::temp(t.air());
    int selected=t.band;
    const Climate& c=t.climate;
    const char* const labels[]={"< 0","0-4","5-9","10-14","15-19","20-24","25-29","30+"};
    text(55,137,6,white,"Outside temperature");
    text(-786,137,3,blue,"%s",bands[selected]);
    double maximum=5;
    for(auto& b:c.bins){
        if(b[selected].efficiency()>maximum)maximum=ceil(b[selected].efficiency());
    }
    const int base=391;
    for(int i=0;i<=4;i++)rect(57,base-i*47,738,1,0x203b55);
    for(int i=0;i<Climate::Temps;i++){
        double v=c.bins[i][selected].efficiency();
        int x=102+92*i;
        unsigned colour=trainedColour(c.bins[i][selected].miles);
        if(std::isfinite(v)){
            int y=base-int(v/maximum*190);
            for(int j=y;j<base;j++)
                screen.span(x-26,x+26,j,blend(0x0b417c,colour,202-138*(j-y)/(base-y)));
            rect(x-26,y,52,3,colour);
            char label[24];snprintf(label,sizeof label,"%.2f",v);
            centre(x,y-14,3,white,label);
        }else centre(x,368,3,dim,"--");
        centre(x,426,1,i==temp?white:i==Climate::Reference?mint:dim,labels[i]);
        if(i==temp)rect(x-27,438,54,2,blue);
    }
    text(56,491,2,dim,"mi/kWh   /   \177C");
    text(249,490,1,dim,"0 mi");
    for(int i=0;i<120;i++)rect(308+i,478,1,10,trainedColour(200.*i/119));
    text(437,490,1,dim,"200 mi");
    text(-786,490,1,dim,"Press to compare speeds");
    double ratio=c.ratio(temp,selected);
    bool valid=std::isfinite(ratio);
    title(Graph,"Temperature effect");
    if(valid){
        int x=text(905,260,9,ratio<.99?amber:white,"%.0f",(ratio-1)*100);
        text(x+14,258,8,dim,"%%");
        text(910,306,2,dim,"Compared with 15 - 19\177C");
    }else{
        text(910,233,7,white,"Learning");
        text(910,286,2,dim,temp<0?"Waiting for outside temperature":"20 mi in both bands needed");
    }
    rule(331);
    stat(378,"Outside",t.air(),1,"\177C",blue);
    stat(428,"This band",temp<0?NAN:c.bins[temp][selected].miles,1," mi");
    stat(478,"15 - 19\177C",c.bins[Climate::Reference][selected].miles,1," mi");
    if(!t.demo&&(t.saveFailed||!t.enabled()))text(910,516,12,amber,
        t.saveFailed?"Unable to save profile":"Learning paused. Check diagnostics.");
}
void plan(const State& t,const Estimate& e){
    const Route* route=t.book.active();
    fit(56,139,6,white,550,t.demo?"London to Oxford":route?route->name:"Energy plan");
    value(-790,139,3,dim,e.valid?e.left:NAN,1," mi");
    if(!e.valid||!e.hasPower){
        glass(58,195,714,213);
        text(88,270,7,white,!e.valid?"Waiting for route position":"Waiting for battery data");
        text(88,326,2,dim,!route?"Send a journey from Wayline Auto.":!e.valid?
             "An on-route GPS fix is required.":t.unverified()?"Check Settings   /   BMW CDS level.":"Wait for the car or Android battery reading.");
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
