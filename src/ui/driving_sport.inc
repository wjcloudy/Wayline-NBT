// The full instrument and the narrow pane use the same pack sign, tick
// split, peak marks and history. Only the static backplate is cached.
void instrumentDeck(int style){
    static uint32_t back[H-75][W];
    static int previous=-1;
    if(previous==style){memcpy(&pixels[75][0],back,sizeof back);return;}
    previous=style;
    const int axis=style==1?206:264;
    for(int y=75;y<H;y++){
        const double k=(y-75.)/(H-75);
        rect(0,y,W,1,blend(0x071933,0x010813,unsigned(255*ease(k*1.3))));
    }
    halo(720,axis,683,307,0x0a509e,115);
    for(int side:{-1,1}){
        const unsigned accent=side<0?0x46e7dc:0x539dff;
        halo(720+side*468,240,334,241,side<0?0x114457:0x122f65,102);
        // Reflected light on a curved shoulder. Lines vanish long before
        // the display edge, even when the BMW split widget is present.
        for(int i=0;i<719;i++){
            const int x=720+side*i;
            const double t=i/718.,q=1.-t;
            const double arc=axis+(style==1?-1:1)*93*ease((t-.14)*1.04);
            const int row=int(arc);
            const double alpha=std::min(1.,1.36*q)*ease(t*4.);
            for(int j=0;j<94;j++){
                const double w=1.-j/94.;
                screen.pixel(x,row+j,accent,unsigned(53*w*w*alpha));
            }
            screen.pixel(x,row,accent,unsigned(alpha*115*(1.+row-arc)));
            screen.pixel(x,row+1,accent,unsigned(alpha*115*(arc-row)));
            for(int j=3;j<62;j+=6)screen.pixel(x,row+j,accent,unsigned(alpha*26*(1.-j/63.)));
        }
    }
    memcpy(back,&pixels[75][0],sizeof back);
}
void cap(int x,int y,Mark shape,const char* name,unsigned col=dim,int font=2){
    mark(shape,x,y-(font==1||font==12?21:23),col==dim?0x82bde6:col);
    text(x+36,y,font,col,"%s",name);
}
void readout(int x,int y,Mark shape,const char* name,double v,int dp,const char* unit,
             unsigned colour=white,int font=6){
    cap(x,y,shape,name,dim,1);
    value(x+1,y+41,font,colour,v,dp,unit);
}
void edge(int x,int y,int w,unsigned tint=0x73beed){
    for(int i=0;i<w;i++)
        screen.pixel(x+i,y,tint,unsigned(111*ease(std::min(i,w-i)/double(w)*3.)));
}
// Orient each tyre with a pictogram as well as a text label. The bright
// corner represents its physical position when facing forward.
void corner(int x,int y,int wheel){
    for(int i=0;i<4;i++){
        const int u=x+(i%2)*15,v=y+(i/2)*15;
        const unsigned c=i==wheel?0x80e8ff:0x47779e;
        screen.stroke(u,v,u,v+6,6,c);
        screen.disc(u,v,3,c);screen.disc(u,v+6,3,c);
        if(i==wheel)screen.stroke(u-1,v-1,u-1,v+6,1.3,white,203);
    }
}
void tyreBank(const Instruments& a,int x,int y,int w,int gap,bool reduced=false){
    for(int i=0;i<4;i++){
        const int u=x+(i%2)*(w/2),v=y+(i/2)*gap;
        const auto& wheel=a.t.sample.tyres[i];
        corner(u+5,v-16,i);
        if(reduced){
            text(u+36,v,12,dim,i==0?"FL":i==1?"FR":i==2?"RL":"RR");
            value(u+68,v+3,5,white,wheel.degrees,0,"\177C");
            value(u+69,v+29,1,blue,a.wheel(i),a.t.psi?1:2,a.pressure());
        }else{
            text(u+36,v,1,dim,"%s %s",i<2?"Front":"Rear",i%2?"right":"left");
            value(u+1,v+44,7,white,wheel.degrees,0,"\177C");
            value(u+2,v+74,2,blue,a.wheel(i),a.t.psi?1:2,a.pressure());
        }
    }
}
void velocityText(const Instruments& a,int x,int baseline,int f=11){
    number(x,baseline,f,a.kph/1.609344,0);
    centre(x,baseline+(f==11?37:29),f==11?5:2,dim,"mph");
}
void usage(const Instruments& a,int x,int y,int f=5){
    const bool in=a.kw>.05;
    char s[42];
    if(std::isfinite(a.kw))snprintf(s,sizeof s,"%.1f kW",fabs(a.kw));
    else snprintf(s,sizeof s,"-- kW");
    const int left=x-(width(s,f)+36)/2;
    mark(in?Mark::Regeneration:Mark::Power,left,y-24,a.colour);
    text(left+36,y,f,a.colour,"%s",s);
}
// Two independent scales meet directly above the speed. A stationary
// charge isn't called braking, even if the layout picker is open.
void crystalArc(const Instruments& a,int x,int y,int r,double span,bool small){
    const double zero=-tau*.25;
    const double needle=motion.needle.value(a.t.now);
    const int lip=small?6:10,margin=small?12:17;
    for(int side:{-1,1}){
        const bool in=side<0;
        const double peak=in?a.regen:a.draw;
        const unsigned hue=in?input:output;
        const unsigned tail=in?0x169c88:0x196fff;
        const double extent=in?50.:150.;
        const double scale=std::max(extent,std::max(std::isfinite(peak)?peak:0.,
            std::isfinite(a.kw)?-side*a.kw:0.));
        const double p=std::isfinite(a.kw)?limit(-side*needle/scale,0.,1.):0.;
        double lo=in?zero-span:zero,hi=in?zero:zero+span;
        rim(x,y,r-1,lo,hi,lip+8,0x020d1d,0x071328,236);
        rim(x,y,r+lip/2+3,lo,hi,1.5,in?0x184267:0x8ed8ff,in?0xa4effc:0x17416b,175);
        rim(x,y,r-lip/2-4,lo,hi,1.1,in?0x143457:0x5696d1,in?0x5696d1:0x143457,188);
        rim(x,y,r,lo,hi,lip,in?0x16454b:0x1f496d,in?0x28617b:0x142f54);
        if(p>.001){
            lo=in?zero-p*span:zero;hi=in?zero:zero+p*span;
            rim(x,y,r,lo,hi,lip,in?hue:tail,in?tail:hue);
            rim(x,y,r+lip/2-1,lo,hi,1.6,white,0xccf4ff,137);
        }
        const int n=small?18:30;
        for(int i=0;i<=n;i++){
            const double theta=zero+side*span*i/n,u=cos(theta),v=sin(theta);
            const int m=i%(small?6:5)==0?8:3;
            const int rt=r+margin-3;
            screen.stroke(x+u*rt,y+v*rt,x+u*(rt+m),y+v*(rt+m),m==8?2:1.2,
                m==8?0xa6d6f6:0x6e99bc,193);
        }
        if(peak>0){
            const double theta=zero+side*span*peak/scale,u=cos(theta),v=sin(theta);
            screen.stroke(x+u*(r+margin-6),y+v*(r+margin-6),x+u*(r+margin+8),y+v*(r+margin+8),5,hue);
            screen.stroke(x+u*(r+margin-6),y+v*(r+margin-6),x+u*(r+margin+7),y+v*(r+margin+7),1.6,white);
        }
        if(p>.001)tip(x+r*cos(zero+side*span*p),y+r*sin(zero+side*span*p),hue);
    }
    screen.stroke(x,y-r-lip+1,x,y-r+lip-1,2,white);
}
void peaks(const Instruments& a,int x,int y,int spread,bool small){
    for(int s:{-1,1}){
        int u=x+spread*s;
        centre(u,y,small?12:1,s<0?input:output,s<0?"Regen":"Power");
        number(u,y+(small?29:34),small?3:5,s<0?a.regen:a.draw,1);
        if(small)centre(u,y+54,12,dim,"60 s / kW");
    }
}
void horizonReadings(const Instruments& a,int l,int r){
    cap(l,134,Mark::Grip,"G-force",white,3);
    axisValue(l,183,"Lateral",a.g.lateral,false,6);
    axisValue(l+192,183,"Longitudinal",a.g.along,a.g.inferred,6);
    cap(l,306,Mark::Timer,"60 s peaks   /   kW",dim,1);
    cap(l,347,a.kw>.05?Mark::Regeneration:Mark::Power,a.flow(),a.colour);
    cap(l,402,Mark::Range,"Electric range",dim,1);
    value(l,452,13,white,a.range,0," mi");
    const int bank=r-337;
    cap(bank,134,Mark::Wheels,"Tyres",white,3);
    tyreBank(a,bank,185,370,151);
}
void orbital(const Instruments& a){
    instrumentDeck(0);
    const bool split=a.t.compact();
    const int l=split?112:71,r=W-l,rx=r-329;
    const auto& motor=a.t.sample.drive;
    halo(720,275,216,211,0x020c21,208);
    crystalArc(a,720,280,170,2.05,false);
    velocityText(a,720,251);
    usage(a,720,338,7);
    peaks(a,720,304,223,false);
    centre(720,378,1,dim,"60 s peaks    /    kW");
    history(a.t,403,462,516,992);
    cap(l,132,Mark::Grip,"G-force",white,3);
    forces.paint(a,l+87,241,79);
    text(l+125,165,0,dim,"0.6 g");
    const int ax=l+200;
    cap(ax,196,Mark::Side,"Lateral",dim,1);
    value(ax+2,233,6,white,a.g.lateral,2," g");
    cap(ax,278,Mark::Forward,a.g.inferred?"Est. long.":"Long.",dim,1);
    value(ax+2,315,6,white,a.g.along,2," g");
    edge(l,368,337);
    readout(l,403,Mark::Motor,"Motor",motor.rpm,0," rpm",white,5);
    readout(l+198,403,Mark::Torque,"Torque",motor.torque,0," Nm",white,5);
    mark(Mark::Wheels,rx,109);
    wheelTitle(a,rx+37,132,r);
    tyreBank(a,rx,176,363,104);
    edge(rx,368,337);
    readout(rx,403,Mark::Heat,"Motor",motor.hotMotor(),0,"\177C",white,5);
    readout(rx+183,403,Mark::Range,"Range",a.range,0," mi",blue,5);
}
// A tapered wing on each side of the speed. No canvas transforms or
// perspective scaling of text. Light travels only as far as the reading.
void wing(const Instruments& a,int cx,int y,int start,int size,bool small){
    const double live=motion.needle.value(a.t.now);
    for(int side:{-1,1}){
        bool in=side<0;
        unsigned colour=in?input:output;
        const double peak=in?a.regen:a.draw,scale=in?50.:150.;
        const double fill=std::isfinite(a.kw)?limit(-side*live/scale,0.,1.):0.;
        const int steps=small?14:34;
        auto row=[&](double fraction){return y-(small?51:79)*(1.-pow(1.-fraction,2.7));};
        for(int i=0;i<size;i++){
            double u=(i+.5)/size,k=u*steps;
            int x=cx+side*(start+i);
            const double top=row(u),h=(small?13.:19.)*(.75+.8*u);
            const double active=limit(.5+size*(fill-u),0.,1.);
            const unsigned base=in?0x185358:0x154e83;
            const double amount=ease(u);
            const unsigned current=blend(in?0x19aa9a:0x1568d7,colour,unsigned(255*amount));
            const double split=ease((1.-(k-floor(k)))*size/steps/2);
            for(int j=int(top)-2;j<top+h+2;j++){
                const double t=j-top,b=limit(t/h,0.,1.);
                const double alpha=limit(.5+std::min(t,h-t),0.,1.);
                unsigned c=blend(base,current,unsigned(active*255));
                c=blend(c,0x081b34,unsigned((.3+.48*(1.-active))*b*255));
                c=blend(c,white,unsigned((1.-b)*(1.-b)*(33+65*active)));
                screen.pixel(x,j,c,unsigned(244*alpha*split));
            }
            const double shine=(.16+.84*active)*ease((1.-u)*5.);
            screen.pixel(x,int(top)-3,colour,unsigned(143*shine));
            screen.pixel(x,int(top+h)+2,colour,unsigned(91*shine));
        }
        if(std::isfinite(peak)&&peak>0){
            const double f=limit(peak/scale,0.,1.);
            int x=cx+side*int(start+size*f),v=int(row(f));
            screen.stroke(x,v-6,x,v+(small?19:34),4,colour,181);
            screen.stroke(x,v-6,x,v+(small?19:34),1.8,white);
        }
        if(fill>.001)tip(cx+side*(start+size*fill),row(fill),colour);
    }
}
void vectorView(const Instruments& a){
    instrumentDeck(1);
    int l=a.t.compact()?110:72,r=W-l;
    velocityText(a,720,206);
    wing(a,720,205,139,475,false);
    // Keep peaks against the rail ends, away from the speed field.
    for(int s:{-1,1}){
        int x=s<0?l:r-275;
        cap(x,201,s<0?Mark::PowerIn:Mark::PowerOut,s<0?"Regen":"Power",s<0?input:output);
        value(-(x+270),202,5,white,s<0?a.regen:a.draw,1," kW");
    }
    centre(720,282,12,dim,"60 s peaks");
    usage(a,720,331,7);
    history(a.t,364,460,501,974);
    mark(Mark::Wheels,l,239);wheelTitle(a,l+37,262,l+330);
    tyreBank(a,l,318,346,97,true);
    int x=r-335;
    cap(x,262,Mark::Motor,"Motor",white,2);
    value(-r,262,3,white,a.t.sample.drive.rpm,0," rpm");
    cap(x,304,Mark::Torque,"Torque",dim,1);
    value(-r,304,3,white,a.t.sample.drive.torque,0," Nm");
    const double pedal=a.t.demo?(std::isfinite(a.kw)?limit(-a.kw/1.3,0.,100.):NAN):
        a.t.inputsFresh()?a.t.car.inputs.pedal:NAN;
    const int brake=a.t.demo?(std::isfinite(a.kw)?int(a.kw>19):-1):a.t.brakeVisual();
    cap(x,351,Mark::Pedal,"Pedal",dim,1);
    value(-(x+196),351,3,white,pedal,0,"%");
    level(x,364,196,std::isfinite(pedal)?motion.accelerator.value(a.t.now):NAN);
    cap(x+224,351,Mark::Brake,"Brake",brake>0?amber:dim,1);
    if(brake<0)text(-(x+325),381,1,dim,"--");
    else level(x+226,364,99,brake*100,true);
    cap(x,426,Mark::Range,"Range",dim,1);
    value(-r,426,5,blue,a.range,0," mi");
    if(std::isfinite(a.g.along)){
        cap(x,468,Mark::Forward,a.g.inferred?"Est. long.":"Longitudinal",dim,1);
        value(-r,469,3,white,a.g.along,2," g");
    }
}
void pulseView(const Instruments& a){
    const auto& m=a.t.sample.drive;
    const int l=a.t.compact()?114:71,r=W-l;
    instrumentDeck(2);
    // Tachometer scale with the actual measured motor speed. A dead
    // signal has no needle and can never give the impression of zero rpm.
    const int x=720,y=287;
    constexpr double lo=-3.62,span=4.10;
    halo(x,y,207,203,0x041328,212);
    for(int i=0;i<12;i++){
        const double start=lo+i*span/12;
        rim(x,y,165,start+.006,start+span/12-.006,15,0x174775,0x2d6398,174);
    }
    const double p=std::isfinite(m.rpm)?limit(fabs(motion.shaft.value(a.t.now))/12000.,0.,1.):0.;
    if(p>0){
        rim(x,y,165,lo,lo+p*span,15,0x1971e2,0x67dbff);
        tip(x+165*cos(lo+p*span),y+165*sin(lo+p*span),output);
    }
    ticks(x,y,180,lo,span/60.,60,5);
    for(int i=0;i<=12;i+=2){
        double theta=lo+i*span/12;
        number(int(x+140*cos(theta)),int(y+140*sin(theta))+6,12,i,0,dim);
    }
    velocityText(a,x,268,10);
    number(x,346,5,m.rpm,0,blue," rpm");
    centre(x,374,12,dim,"Scale  x  1,000");
    history(a.t,394,461,485,986);
    cap(l,131,Mark::PowerTrain,"Battery power",white,3);
    a.largePower(l-3,215);
    cap(l,253,a.kw>.05?Mark::Regeneration:Mark::Power,a.flow(),a.colour);
    edge(l,282,339);
    readout(l,325,Mark::Torque,"Torque",m.torque,0," Nm");
    readout(l+188,325,Mark::Goal,"Requested",m.request,0," Nm",blue);
    cap(l,425,Mark::Timer,"60 s peaks",dim,1);
    value(l,463,3,input,a.regen,1," kW in");
    value(l+182,463,3,output,a.draw,1," kW out");
    const int rx=r-326;
    cap(rx,131,Mark::Heat,"Temperatures",white,3);
    for(int i=0;i<4;i++){
        const Mark shape[]={Mark::Motor,Mark::PowerTrain,Mark::Supply,Mark::Charge};
        const char* label[]={"Motor max","Inverter max","DC / DC","Cells"};
        const double data[]={m.hotMotor(),m.hotInverter(),m.converter,a.p.temp};
        int v=198+54*i;
        cap(rx,v,shape[i],label[i]);
        value(-r,v,5,white,data[i],1,"\177C");
    }
    edge(rx,385,333);
    double accelerator=a.t.demo?(std::isfinite(a.kw)?limit(-a.kw/1.3,0.,100.):NAN):
        a.t.inputsFresh()?a.t.car.inputs.pedal:NAN;
    cap(rx,429,Mark::Pedal,"Accelerator",dim,1);
    value(-(rx+235),429,3,white,accelerator,0,"%");
    level(rx,449,235,std::isfinite(accelerator)?motion.accelerator.value(a.t.now):NAN);
    int braking=a.t.demo?(std::isfinite(a.kw)?int(a.kw>19):-1):a.t.brakeVisual();
    cap(rx+244,429,Mark::Brake,"Brake",braking>0?amber:dim,12);
    if(braking<0)text(-r,457,2,dim,"--");
    else level(rx+262,449,63,braking>0?100.:0.,true);
}
void temperatureView(const Instruments& a){
    instrumentDeck(3);
    const int l=a.t.compact()?117:74,r=W-l;
    const auto& m=a.t.sample.drive;
    mark(Mark::Wheels,l,109);
    wheelTitle(a,l+37,132,l+342);
    tyreBank(a,l,200,356,146);
    cap(l,476,Mark::Health,"Battery health",dim,1);
    value(-(l+315),476,5,white,m.soh,0,"%");
    velocityText(a,720,220);
    usage(a,720,306,6);
    edge(492,323,456);
    peaks(a,720,360,158,false);
    centre(720,380,1,dim,"60 s  /  kW");
    history(a.t,416,462,528,968);
    int rx=r-343;
    cap(rx,132,Mark::Heat,"Thermal profile",white,3);
    double deg[]={a.p.temp,m.hotMotor(),m.hotInverter(),m.converter};
    const char* label[]={"Cell average","Motor max","Inverter max","DC / DC"};
    const Mark shape[]={Mark::Charge,Mark::Motor,Mark::PowerTrain,Mark::Supply};
    for(int i=0;i<4;i++){
        int y=195+i*80;
        const unsigned c=i==0?mint:i==1?0x9ae2ff:i==2?blue:0x739ffe;
        cap(rx,y,shape[i],label[i]);value(-r,y,5,white,deg[i],1,"\177C");
        for(int k=0;k<=60;k++){
            int x=rx+k*340/60;
            screen.stroke(x,y+17,x,y+(k%10?21:25),1.35,dim,k%10?80:151);
        }
        if(std::isfinite(deg[i])){
            double v=limit((motion.heat[i].value(a.t.now)+20)/120.,0.,1.);
            screen.stroke(rx,y+17,rx+340*v,y+17,3,c);
            tip(rx+340*v,y+17,c);
        }
    }
    text(rx,489,12,dim,"-20");text(-r,489,12,dim,"100\177C");
    centre(rx+170,489,12,dim,"40");
}
void mapPanel(const Instruments& a){
    const int view=a.t.driveView();
    const bool wingView=view==Cockpit::Vector||view==Cockpit::Forces||view==Cockpit::Balance;
    const bool tyres=view==Cockpit::Orbital||view==Cockpit::Wheels||view==Cockpit::Road;
    const bool flat=view==Cockpit::Horizon||view==Cockpit::Scope||view==Cockpit::Quiet||
        view==Cockpit::Economy||view==Cockpit::Flow||view==Cockpit::Guidance||view==Cockpit::Twin;
    if(flat){
        mark(Mark::Speed,909,99);
        text(947,121,1,dim,"Road speed");
        a.interval(1337,121);
        a.velocity(907,212,10);
        stat(259,Mark::Range,"Electric range",a.range,0," mi",blue);
        rule(279);
        legend(319,a.kw>.05?Mark::Regeneration:Mark::Power,a.flow(),198,3,a.colour);
        value(-1336,319,7,white,fabs(a.kw),1," kW");
        history(a.t,347,432,979,1337);
        legend(469,Mark::Timer,"60 s peaks",300,1);
        cap(910,513,Mark::PowerOut,"Out",output,1);value(-1114,513,3,white,a.draw,1," kW");
        cap(1143,513,Mark::PowerIn,"In",input,1);value(-1337,513,3,white,a.regen,1," kW");
        return;
    }
    if(wingView)wing(a,1123,179,80,132,true);
    else crystalArc(a,1123,230,118,1.24,true);
    velocityText(a,1123,201,9);
    peaks(a,1123,212,179,true);
    usage(a,1123,278,5);
    history(a.t,307,357,978,1337);
    if(tyres){
        tyreBank(a,917,415,449,76,true);
    }else if(wingView){
        forces.paint(a,985,447,65);
        cap(1085,423,Mark::Side,"Lateral",dim,1);
        value(-1336,425,4,white,a.g.lateral,2," g");
        edge(1082,451,265);
        cap(1085,492,Mark::Forward,a.g.inferred?"Est. long.":"Long.",dim,1);
        value(-1336,493,4,white,a.g.along,2," g");
    }else{
        const auto& m=a.t.sample.drive;
        if(view==Cockpit::Matrix){
            stat(414,Mark::Heat,"Cell average",a.p.temp,1,"\177C");
            stat(464,Mark::Motor,"Motor max",m.hotMotor(),1,"\177C");
            stat(514,Mark::PowerTrain,"Inverter max",m.hotInverter(),1,"\177C");
        }else if(view==Cockpit::Pack){
            stat(414,Mark::Voltage,"Pack voltage",a.p.volts,1," V");
            stat(464,Mark::Current,"Pack current",a.p.amps,1," A");
            stat(514,Mark::Balance,"Cell delta",a.p.delta(),0," mV");
        }else{
            stat(414,Mark::Motor,"Motor",m.rpm,0," rpm",blue);
            stat(464,Mark::Torque,"Torque",m.torque,0," Nm");
            stat(514,Mark::Heat,"Motor max",m.hotMotor(),1,"\177C");
        }
    }
}
