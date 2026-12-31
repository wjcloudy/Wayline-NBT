// The full instrument and the narrow pane use the same pack sign, tick
// split, peak marks and history. Only the static backplate is cached.
void instrumentDeck(){
    const int axis=264;
    for(int y=75;y<H;y++){
        const double k=(y-75.)/(H-75);
        rect(0,y,W,1,blend(skin(0x071933),0x010813,unsigned(255*ease(k*1.3))));
    }
    halo(720,axis,683,307,skin(0x0a509e),115);
    for(int side:{-1,1}){
        const unsigned shoulder=side<0?0x46e7dc:skin(0x539dff);
        halo(720+side*468,240,334,241,side<0?0x114457:skin(0x122f65),102);
        // Reflected light on a curved shoulder. Lines vanish long before
        // the display edge, even when the BMW split widget is present.
        for(int i=0;i<719;i++){
            const int x=720+side*i;
            const double t=i/718.,q=1.-t;
            const double arc=axis+93*ease((t-.14)*1.04);
            const int row=int(arc);
            const double alpha=std::min(1.,1.36*q)*ease(t*4.);
            for(int j=0;j<94;j++){
                const double w=1.-j/94.;
                screen.pixel(x,row+j,shoulder,unsigned(53*w*w*alpha));
            }
            screen.pixel(x,row,shoulder,unsigned(alpha*115*(1.+row-arc)));
            screen.pixel(x,row+1,shoulder,unsigned(alpha*115*(arc-row)));
            for(int j=3;j<62;j+=6)screen.pixel(x,row+j,shoulder,unsigned(alpha*26*(1.-j/63.)));
        }
    }
}
void cap(int x,int y,Mark shape,const char* name,unsigned col=dim,int font=2){
    mark(shape,x,y-(font==1||font==12?21:23),col==dim?skin(0x82bde6):col);
    text(x+36,y,font,col,"%s",name);
}
void edge(int x,int y,int w,unsigned tint=skin(0x73beed)){
    for(int i=0;i<w;i++)
        screen.pixel(x+i,y,tint,unsigned(111*ease(std::min(i,w-i)/double(w)*3.)));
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
// Two independent scales meet above the speed in the map panel.
void crystalArc(const Instruments& a,int x){
    auto scale=[](double minimum,double peak,double now){
        return std::max(minimum,std::max(std::isfinite(peak)?peak:0.,std::isfinite(now)?now:0.));
    };
    const double needle=std::isfinite(a.kw)?motion.needle.value(a.t.now):a.kw;
    dial::mapFace.draw(x,222,needle,scale(50.,a.regen,a.kw),scale(150.,a.draw,-a.kw),a.regen,a.draw);
}

// All three compositions use the same units, precision and trip source.
const char* cornerId(int k){static const char* names[]={"FL","FR","RL","RR"};return names[k];}
const char* const degree="\177C";
struct ReadingStrip{
    Mark icon;
    const char* name;
    double n;
    int places;
    const char* unit;
    unsigned tone;
    void put(int x,int y,int f)const{value(x,y,f,tone,n,places,unit);}
    void line(int x,int right,int baseline,int lab=1,int f=3)const{
        // A signed torque reading can take more space than the range
        // above it. Keep both units when the map panel is narrow.
        char label[48];
        if(std::isfinite(n))snprintf(label,sizeof label,"%.*f%s",places,n,unit);
        else snprintf(label,sizeof label,"--");
        const int room=right-x-36-width(name,lab)-12;
        if(f>3&&width(label,f)>room)f=3;
        if(f>1&&width(label,f)>room)f=1;
        cap(x,baseline,icon,name,dim,lab);
        text(-right,baseline,f,std::isfinite(n)?tone:dim,"%s",label);
    }
    void align(int cx,int baseline,int f,int gap)const{
        const int x=cx-(width(name,1)+33)/2;
        mark(icon,x,baseline-21,skin(0x82c3eb));
        text(x+33,baseline,1,dim,"%s",name);
        number(cx,baseline+gap,f,n,places,tone,unit);
    }
};
struct DriveData{
    ReadingStrip torque,motor,inverter,cells,eff,recovered,miles;
    explicit DriveData(const Instruments& a):
       torque{Mark::Torque,"Torque",a.t.sample.drive.torque,0," Nm",white},
       motor{Mark::Motor,"Motor",a.t.sample.drive.hotMotor(),0,degree,white},
       inverter{Mark::PowerTrain,"Inverter",a.t.sample.drive.hotInverter(),0,degree,white},
       cells{Mark::Charge,"Battery",a.p.temp,1,degree,white},
       eff{a.trip.showEfficiency()?Mark::Efficiency:Mark::Energy,a.trip.metric(),a.trip.reading(),2,a.trip.unit(),white},
       recovered{Mark::Regeneration,"Recovered",a.trip.hours?a.trip.recovered:NAN,2," kWh",input},
       miles{Mark::Range,"Range",a.range,0," mi",accent}{}
};

void mapPanel(const Instruments& a){
    const DriveData d(a);
    const bool compact=a.t.compact();
    const int l=904,r=compact?1340:1406,x=(l+r)/2;
    const int offset=(r-l)/2-(compact?43:54);
    halo(x,189,196,135,skin(0x0a4174),92);
    crystalArc(a,x);
    const double mph=std::round(a.kph/1.609344);
    number(x,189,mph>=99.5?15:9,mph,0);
    centre(x,218,2,dim,"mph");
    for(int s:{-1,1}){
        const int u=x+s*offset;
        const bool in=s<0;
        centre(u,153,1,in?input:output,in?"Regen":"Power");
        const double peak=in?a.regen:a.draw;
        number(u,185,peak>=99.95?(compact?1:3):(compact?2:5),peak,1,white," kW");
        centre(u,211,12,dim,"60 s peak");
    }
    usage(a,x,258,5);
    history(a.t,281,338,l+69,r-3);

    const int cut=l+int(.485*(r-l));
    const int spread=(cut-l)/4;
    int centreX=(l+cut)/2;
    edge(l-5,354,r-l+10);
    splitRule(cut,359,172);
    cap(l+2,387,Mark::Wheels,"Tyres",white,2);
    for(int i=0;i<4;i++){
        const int u=centreX+(i%2?spread:-spread)-(compact?47:42),y=423+i/2*69;
        text(u,y,12,dim,"%s",cornerId(i));
        value(u+(compact?29:33),y+1,3,white,a.t.sample.tyres[i].degrees,0,degree);
        number(u+41,y+26,1,a.wheel(i),a.t.psi?1:2,accent,a.pressure());
    }
    int y=390;
    for(const auto& e:{d.torque,d.motor,d.inverter,d.cells}){
        e.line(cut+15,r-2,y,1,3);
        y+=43;
    }
}

void roadInstruments(const Instruments& a){
    const DriveData d(a);
    const int l=906,r=a.t.compact()?1338:1400;
    roadReadings(a);
    a.rail();
    history(a.t);
    cap(l,126,Mark::Speed,"Road speed",white,3);
    a.velocity(l-3,221);
    const int mid=(l+r)/2;
    d.miles.line(mid+8,r,149,1,5);
    d.torque.line(mid+8,r,210,1,5);
    edge(l,249,r-l);
    int i=0;
    for(auto s:{d.motor,d.inverter,d.cells}){
        const int u=l+(r-l)*(2*i+1)/6;
        s.align(u,295,6,47);
        if(i)splitRule(l+(r-l)*i/3,267,91);
        i++;
    }
    edge(l,380,r-l);
    d.eff.line(l,r,430,2,5);
    d.recovered.line(l,r,497,2,5);
}

void axleZone(const Instruments& a,int l,int r,int y){
    const int cx=(l+r)/2;
    mark(Mark::Wheels,l,y-22,accent);wheelTitle(a,l+34,y,r);
    chassis(cx,y+89,28,38);
    for(int i=0;i<4;i++){
        const int x=i%2?cx+66:l+4;
        const int base=y+(i<2?54:129);
        text(x,base-2,1,dim,"%s",cornerId(i));
        value(x+36,base,7,white,a.t.sample.tyres[i].degrees,0,degree);
        value(x+37,base+29,1,accent,a.wheel(i),a.t.psi?1:2,a.pressure());
    }
}

void panoramic(const Instruments& a){
    const DriveData d(a);
    const int l=a.t.compact()?111:65, r=W-l;
    instrument(a.t,a.kw,a.charging,a.kph,l+130,211);
    int x=l+284;
    cap(x,126,Mark::Torque,"Torque",dim,1);
    d.torque.put(x,167,6);
    cap(x,222,Mark::Range,"Range",dim,1);
    d.miles.put(x,265,6);
    edge(x,189,142);
    halo(721,183,189,128,skin(0x0a4174),132);
    number(721,196,11,std::round(a.kph/1.609344),0);
    centre(721,229,5,dim,"mph");
    glass(525,243,392,70,15);
    cap(549,273,Mark::PowerIn,"Regen",input,12);
    value(653,273,3,white,a.regen,1);
    cap(735,273,Mark::PowerOut,"Power",output,12);
    value(842,273,3,white,a.draw,1);
    centre(720,302,12,dim,"60 s peaks  /  kW");
    axleZone(a,r-(a.t.compact()?390:425),r,124);
    history(a.t,328,388,l+74,r);
    glass(l-10,407,r-l+20,72,14);
    const int w=(r-l)/5;
    int j=0;
    for(const auto& s:{d.motor,d.inverter,d.cells,d.eff,d.recovered}){
        if(j)splitRule(l+w*j,408,69);
        s.align(l+w*j+w/2,430,5,37);
        ++j;
    }
}
