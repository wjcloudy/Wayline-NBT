// A live view of the high-voltage pack. Positive current enters the pack.
// Report direction explicitly: this is not a torque meter or motor output.
namespace cockpit {
constexpr int windows[]={30,60,120};
constexpr unsigned output=0x58caff, input=0x63f2c6;
const char* flowLabel(double kw,bool charging,double kph){
    if(!std::isfinite(kw))return "Pack power";
    if(fabs(kw)<.05)return "Idle";
    if(kw<0)return "Power out";
    if(charging)return "Charging";
    return kph>=1?"Recovery":"Power in";
}
void peakRail(double power,double regen){
    glass(36,318,748,44,19);
    text(58,348,1,dim,"10 s peaks");
    for(int i=0;i<2;i++){
        int x=i?491:196;double peak=i?regen:power;
        const unsigned col=i?input:output;
        rect(x-18,329,1,22,0x355372);
        glyph(i?Control::Down:Control::Up,x+10,340,col,false);
        text(x+34,348,2,col,i?"Regen":"Power");
        if(std::isfinite(peak))value(-(x+255),349,3,white,peak,1," kW");
        else text(-(x+268),347,1,dim,"-- kW");
    }
}
void instrument(const State& t,double kw,bool charging,double kph){
    PeakPair held=t.drivePeaks();
    double power=held.power.held(t.now),regen=held.regen.held(t.now);
    if(!charging)peakRail(power,regen);
    const int cx=165,cy=217;
    const bool live=std::isfinite(kw),in=live&&kw>=.05;
    const unsigned tint=in?input:output;
    const double amount=live?fabs(kw):0;
    // The two sides share one zero. Scale to the highest indicated mark
    // for the current reading. Tick spacing stays fixed on either side.
    const double scale=std::max(std::max(kw>0?amount*3:amount,0.),std::max(
        std::isfinite(power)?power:0.,std::isfinite(regen)?regen*3.:0.));
    const double unit=25.*std::max(1.,ceil(scale/150.)),sweep=.57,zero=4.71238898-1.14;
    const double needle=motion.needle.value(t.now);
    const bool into=needle>.05;
    const unsigned glow=into?input:output;
    const double fill=live?limit(needle/-unit,-2.,6.)*sweep:0;
    halo(cx,cy,159,144,tint,19);
    for(int i=-120;i<360;++i){
        double a=i*sweep/60.,b=(i+1)*sweep/60.,u=zero+a,v=zero+b;
        bool active=(fill<0?b<=0&&a>=fill:a>=0&&b<=fill);
        unsigned tone=active?blend(into?0x0fa899:0x246fee,glow,unsigned(255*ease(a/fill))):
            (i<0?0x25575c:0x1b4266);
        if(active)screen.stroke(cx+113*cos(u),cy+113*sin(u),cx+113*cos(v),cy+113*sin(v),12,tone,30);
        screen.stroke(cx+113*cos(u),cy+113*sin(u),cx+113*cos(v),cy+113*sin(v),active?6:3,tone);
        if(i%12==0){
            int r=i%60?121:127;
            screen.stroke(cx+119*cos(u),cy+119*sin(u),cx+r*cos(u),cy+r*sin(u),
                          i%60?1.4:2.,i%60?0x416282:i<0?input:i?dim:white);
        }
    }
    // Each short, luminous index sits outside the current-value dot.
    for(int i=0;i<2;i++){
        double p=i?regen:power;
        if(!std::isfinite(p))continue;
        double a=zero+(i?-1.:1.)*p/unit*sweep,x=cos(a),y=sin(a);
        unsigned c=i?input:output;
        halo(int(cx+125*x),int(cy+125*y),20,20,c,191);
        screen.stroke(cx+120*x,cy+120*y,cx+130*x,cy+130*y,7,c,169);
        screen.stroke(cx+120*x,cy+120*y,cx+130*x,cy+130*y,3,white);
    }
    if(live){
        double x=cx+113*cos(zero+fill),y=cy+113*sin(zero+fill);
        halo(int(x),int(y),33,31,glow,220);
        screen.disc(x,y,6.5,glow);screen.disc(x,y,3.8,white);
    }
    centre(cx,183,2,live?tint:dim,flowLabel(kw,charging,kph));
    char reading[28];
    if(live)snprintf(reading,sizeof reading,amount>=100?"%.0f":"%.1f",amount);
    else snprintf(reading,sizeof reading,"--");
    centre(cx,255,width(reading,15)>193?14:15,white,reading);
    centre(cx,289,4,dim,"kW");
}
void history(const State& t){
    Trace trace(t,false);
    const double window=trace.elapsed;
    const int left=54,right=784,zero=t.charging()?410:423;
    const double begin=trace.end-window;
    double peak=0,low=0;
    for(int k=0;k<trace.count;++k){
        double ts,kw,c;trace.at(k,ts,kw,c);
        if(ts<begin-6||ts>trace.end||!std::isfinite(kw))continue;
        peak=std::max(peak,-kw);low=std::max(low,kw);
    }
    peak=std::ceil(std::max(25.,peak)/25.)*25.;
    low=std::ceil(std::max(25.,low)/25.)*25.;
    const int start=left+54,top=t.charging()?351:381,bottom=463;
    for(int i=0;i<3;++i){
        const int y=i==1?zero:i?bottom:top;
        const unsigned shade=i==1?0x375574:0x1b3650;
        rect(start,y,right-start,1,shade);
        text(-(start-12),y+6,12,i==1?dim:i?input:output,"%.0f",!i?peak:i==1?0.:low);
        if(i!=1)glyph(i==0?Control::Up:Control::Down,44,y,i==0?output:input,false);
    }
    for(int x=start;x<=right;x+=(right-start)/4)
        for(int y=top+1;y<bottom;y+=7)screen.pixel(x,y,dim,72);
    // Split at zero in data space. Colour changes exactly when the current
    // changes sign. Retain empty time on a dropped frame or a stale signal.
    auto segment=[&](double x,double u,double y,double v,bool in){
        unsigned colour=in?input:output;
        double scale=in?(bottom-zero)/low:(zero-top)/peak;
        double a=zero+u*scale,b=zero+v*scale;
        if(y-x<.01)return;
        for(int px=int(ceil(x));px<y;++px){
            double h=u+(v-u)*(px-x)/(y-x);
            int count=int(fabs(h*scale));
            if(!count)continue;
            for(int j=1;j<count;++j)
                screen.pixel(px,zero+(in?j:-j),colour,unsigned(8+52*j/count));
        }
        screen.stroke(x,a,y,b,10,colour,21);
        screen.stroke(x,a,y,b,5,colour,57);
        screen.stroke(x,a,y,b,2.5,colour);
    };
    double last=NAN,prior=NAN,endX=0,endY=0;
    auto axis=[&](double ts){return start+(right-start)*(ts-begin)/window;};
    for(int k=0;k<trace.count;++k){
        double ts,kw,c;trace.plotted(k,ts,kw,c);
        if(ts>trace.end)break;
        if(ts>=begin&&std::isfinite(kw)){
            double y=axis(ts);
            if(std::isfinite(prior)&&ts>last&&ts-last<6){
                double x=axis(last);
                if(x<start){prior+=(kw-prior)*(begin-last)/(ts-last);x=start;}
                if(prior*kw<0){
                    const double mid=x+(y-x)*prior/(prior-kw);
                    segment(x,prior,mid,0,prior>0);
                    segment(mid,0,y,kw,kw>0);
                }else segment(x,prior,y,kw,kw>0||prior>0);
            }
            endX=y;endY=zero+kw*(kw>0?(bottom-zero)/low:(zero-top)/peak);
        }
        prior=kw;last=ts;
    }
    if(endX>0&&std::isfinite(prior)&&trace.end-last<6){
        const unsigned col=prior>0?input:output;
        halo(int(endX),int(endY),20,20,col,174);
        screen.disc(endX,endY,4.5,col);screen.disc(endX,endY,2.4,white);
    }
    if(!endX){
        screen.span(221,653,zero,0x051930,235);
        centre(437,zero+7,2,dim,t.demo||t.enabled()?"Waiting for paired power":"OPTION to set up car readings");
    }
    cue(48,509,Control::Turn,"History");
    for(int i=0;i<3;++i){
        bool on=i==t.driveWindow;const int x=194+i*75;
        text(x,509,1,on?white:dim,"%d s",windows[i]);
        if(on)activeLine(x-5,521,55);
    }
    cue(468,509,Control::Press,"Trip");
    cue(604,509,Control::Right,t.drivePack?"Body":"Energy flow");
}
// Render the same shaded frames as the vehicle inspector. Initialise the
// off-screen buffer from the actual road glow, then filter the result in
// both axes to preserve the wheel aspect and antialiased body silhouette.
void car(const State& t,double kw){
    constexpr int w=784,h=358,x=296,y=79,dw=522,dh=238;
    const bool incoming=kw>.05,moving=t.kph()>=1;
    const unsigned accent=incoming?input:output;
    const float cut=float(motion.cutaway.value(t.now));
    const float angle=float(motion.orbit.value(t.now));
    halo(550,201,352,164,incoming?0x0a8b96:0x135cba,147);
    halo(550,288,300,52,accent,75);
    if(std::isfinite(kw)&&(moving||t.charging())&&fabs(kw)>.15){
        const double magnitude=ease(fabs(kw)/45.);
        const double phase=fmod(t.now/2310.,1.);
        // Taper each reflection to the floor. Incoming and outgoing
        // particles move in opposite directions without implying speed.
        for(int i=0;i<7;i++){
            double u=fmod((incoming?1-phase:phase)+i*.391,1.);
            int length=64+i*9;
            double x0=331+(458-length)*u,y0=278+i*5;
            for(int j=0;j<length;++j){
                double f=double(j)/length,s=ease(1.-fabs(2*f-1));
                int row=int(y0+(f-.5)*3.);
                unsigned a=unsigned((54+100*magnitude)*s*ease(1.-fabs(2*u-1.)));
                screen.pixel(int(x0)+j,row,accent,a);
                screen.pixel(int(x0)+j,row-1,accent,a/3);
                screen.pixel(int(x0)+j,row+1,accent,a/3);
            }
        }
    }
    static unsigned work[w*h];
    for(int j=0;j<h;j++){
        unsigned* row=work+j*w;
        const unsigned* back=pixels[y+j*dh/h]+x;
        for(int i=0;i<w;++i)row[i]=back[i*dw/w];
    }
    Ink stage(work,w,h);
    if(!bodyModel.draw(stage,0,0,angle,cut,0,0,kw,t.now,t.brakeVisual())){
        centre(x+dw/2,198,3,dim,"Vehicle view unavailable");
        return;
    }
    for(int j=0;j<dh;++j){
        int v=((2*j+1)*h*128)/dh-128;
        unsigned* row=work+(v>>8)*w;
        for(int i=0;i<dw;++i){
            int u=((2*i+1)*w*128)/dw-128;
            unsigned* p=row+(u>>8);
            pixels[y+j][x+i]=blend(blend(p[0],p[1],u&255),blend(p[w],p[w+1],u&255),v&255);
        }
    }
}
}
void pedals(const State& t){
    double position=t.inputsFresh()?t.car.inputs.pedal:NAN;
    int brake=t.brakeVisual();
    const unsigned red=0xff606c;
    text(910,340,2,dim,"Accelerator");
    value(-1156,340,2,white,position,0,"%");
    level(910,355,246,position);
    if(position>1)halo(int(910+246*position*.01),359,29,16,blue,93);
    text(1197,340,2,dim,"Brake");
    if(brake>0)halo(1285,352,104,45,0xf02434,84);
    text(-1337,340,2,brake>0?red:brake<0?dim:white,brake<0?"--":brake?"On":"Off");
    rect(1198,355,137,9,brake>0?0xb93042:0x284461);
    if(brake>0)activeLine(1199,355,135,red);
}
void drive(const State& t){
    if(t.tripView){cabin(t);return;}
    const Pack& p=t.sample.pack;
    const double kw=p.kw(),kph=t.kph();
    const bool charging=t.charging();
    const double range=t.demo?(std::isfinite(p.soc)?t.prediction().energy.range():NAN):
        t.electricRange();
    cockpit::car(t,kw);
    cockpit::instrument(t,kw,charging,kph);
    cockpit::history(t);
    if(!t.demo&&std::isfinite(kw)){
        const double period=t.sessions.period(t.now);
        if(std::isfinite(period))text(-1344,163,12,blue,"%.2f s",period);
    }else if(!t.demo){
        const char* hint=t.diagText();
        if(!strcmp(hint,"Reading"))hint="Waiting for power";
        text(-1344,166,12,amber,"%s",hint);
    }
    const Moving m=t.tripTotals();
    if(charging){
        const int goal=t.demo?80:t.targetPct;
        const double cap=t.book.active()?t.book.active()->capacity:t.capacity();
        const double mins=chargeMinutes(p.soc,goal,cap,kw);
        title(Plug,"Charging");
        metric(p.soc,"%",1,10,mint);
        rule(312);
        char target[46];snprintf(target,sizeof target,"To %d%%",goal);
        if(p.soc>=goal)statusLine(357,"Target","Reached",mint);
        else stat(357,target,ceil(mins),0," min");
        stat(408,"Electric range",range,0," mi");
        stat(459,"Cell average",p.temp,1,"\177C");
        stat(510,"Cell spread",p.delta(),0," mV",mint);
        return;
    }
    const bool driving=kph>=1;
    title(driving?Graph:CarIcon,!std::isfinite(kph)?"Speed":kph==0?"Stationary":"Road speed");
    metric(kph/1.609344,"mph",0,11);
    rule(311);
    if(t.roadSensors()&&!t.drivePack){
        pedals(t);
        stat(409,"Electric range",range,0," mi",blue);
        if(driving||m.hours>0){
            stat(459,"Trip efficiency",m.efficiency(),2," mi/kWh");
            stat(510,"Recovered",m.hours>0?m.recovered:NAN,2," kWh",mint);
        }else{
            const auto& in=t.car.inputs;
            statusLine(459,"Doors",t.doorsFresh()?in.summary():"No reading",
                t.doorsFresh()&&in.openCount()?amber:white);
            if(!t.enabled())text(910,510,1,blue,"OPTION   /   Car readings");
            else cue(910,510,Control::Right,"Battery flow");
        }
        return;
    }
    stat(357,"Electric range",range,0," mi",blue);
    if(driving||m.hours>0){
        stat(408,"Trip efficiency",m.efficiency(),2," mi/kWh");
        stat(459,"Recovered",m.hours>0?m.recovered:NAN,2," kWh",mint);
    }else{
        if(std::isfinite(p.volts)){
            stat(408,"Pack voltage",p.volts,1," V");
            stat(459,"Cell spread",p.delta(),0," mV",blue);
        }else{
            stat(408,"Cabin",t.car.value(Car::Cabin,t.now),1,"\177C");
            stat(459,"Odometer",t.odometer(),0," mi");
        }
    }
    if(!t.demo&&!t.enabled()&&!std::isfinite(p.temp))text(910,510,1,blue,"OPTION   /   Car readings");
    else stat(510,"Cell average",p.temp,1,"\177C");
}
