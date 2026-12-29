void studio(bool top){
    // A soft floor reflection on a dark blue cyclorama, continuous with chrome.
    halo(402,270,503,305,0x124989,157);
    halo(380,305,438,186,0x2771c7,82);
    if(top)return;
    for(int y=0;y<150;y++){
        unsigned c=blend(0x5c94c9,0x0e4994,std::min(255,175+y));
        unsigned a=unsigned(67*ease(1.-fabs(y-65.)/65.));
        if(a){
            screen.span(0,635,290+y,c,a);
            for(int d=0;d<203;d++)screen.pixel(635+d,290+y,c,unsigned(a*ease(1.-d/203.)));
        }
    }
    halo(404,373,484,99,0x9ed8ff,102);
    halo(396,431,400,68,0x0b67e5,125);
    halo(405,416,372,43,0x010916,248);
    halo(379,422,317,29,0x000512,229);
}
void vehiclePage(const State& t){
    studio(false);
    const Sprite& car=t.side?sideCar:frontCar;
    if(t.side){
        halo(415,428,372,21,0x020813,195);
        halo(172,431,99,13,0x00040a,245);halo(651,431,100,13,0x00040a,245);
    }else{
        halo(490,404,264,26,0x000615,229);
        halo(690,402,99,12,0x00040a,250);halo(405,431,107,14,0x00040a,249);
        halo(151,417,119,12,0x00040a,240);
    }
    paint(car,414-car.w/2,434-car.h);
    const Pack& p=t.sample.pack;
    bool available=std::isfinite(p.soc);
    double distance=t.demo?(available?t.prediction().energy.range():NAN):t.car.value(Car::Range,t.now)/1.609344;
    double cabin=t.demo?(available?21.:NAN):t.car.value(Car::Cabin,t.now);
    double odo=t.demo?(available?29838+t.miles():NAN):t.car.value(Car::Odometer,t.now)/1.609344;
    double soc=available?p.soc:t.car.value(Car::Reported,t.now);
    text(56,488,6,white,"BMW i3");text(185,488,2,dim,"120 Ah");
    value(-781,488,3,dim,odo,0," mi");
    text(57,519,12,blue,"Press for tyres");
    text(-781,519,12,dim,t.side?"Tilt up or down for front view":"Tilt up or down for side view");
    title(RouteIcon,"Electric range");
    metric(distance,"mi",0,distance>=1000?10:11);
    bool reported=!available&&std::isfinite(soc);
    chargeRow(!reported?"Battery":t.verifiedCDS?"BMW CDS":"CDS unverified",soc,reported&&!t.verifiedCDS);
    stat(439,"Cabin",cabin,1,"\177C");
    stat(489,"Cell average",p.temp,1,"\177C");
    if(!t.demo&&!std::isfinite(distance)&&!std::isfinite(cabin)&&!available)
        text(914,318,1,amber,t.car.connected?"Waiting for iDrive":"No vehicle connection");
}
void tyres(const State& t){
    studio(true);
    halo(425,300,204,234,0x010712,247);
    paint(topCar,425-topCar.w/2,109);
    int n=0;
    for(int i=0;i<4;++i){
        const Tyre& wheel=t.sample.tyres[i];
        bool right=i%2,rear=i>=2;
        bool valid=std::isfinite(wheel.bar)||std::isfinite(wheel.degrees);
        if(valid)n++;
        int x=right?603:62,y=rear?323:130;
        int ax=right?530:320,ay=rear?407:189;
        screen.stroke(right?596:255,ay,ax,ay,1.5,valid?blue:0x546d82);
        screen.disc(ax,ay,9,0x041c33);screen.disc(ax,ay,5,valid?blue:dim);
        text(x,y+9,1,dim,"%s %s",rear?"Rear":"Front",right?"right":"left");
        int end=std::isfinite(wheel.bar)?
            text(x-2,y+64,13,white,"%.*f",t.psi?1:2,t.psi?wheel.bar*14.5037738:wheel.bar):
            text(x-2,y+64,13,dim,"--");
        text(end+10,y+63,2,blue,"%s",t.psi?"psi":"bar");
        value(x,y+103,5,dim,wheel.degrees,0,"\177C");
    }
    title(CarIcon,"Tyre readings");
    text(911,237,14,white,"%d",n);text(963,235,7,dim,"of 4 wheels");
    text(911,282,2,dim,"Pressure and temperature");
    rule(314);
    stat(362,"Outside",t.air(),1,"\177C");
    statusLine(415,"Source",t.demo?"Simulation":n?"DSC":t.diagText(),n?blue:dim);
    rule(441);
    text(909,482,1,white,"Tilt to change units. Press for vehicle.");
    if(!t.demo&&n<4)text(909,515,12,dim,"A sensor can be asleep or unavailable.");
}
