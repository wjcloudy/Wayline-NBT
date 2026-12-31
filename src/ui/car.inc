void studio(bool top){
    // A soft floor reflection on a dark blue cyclorama, continuous with chrome.
    halo(402,270,503,305,skin(0x124989),157);
    halo(380,305,438,186,skin(0x2771c7),82);
    if(top)return;
    // Only light the floor here. The atlas projects the shadow at each angle.
    halo(399,359,512,117,skin(0x77b0dd),65);
    halo(406,409,462,72,skin(0x165797),76);
}
void vehiclePage(const State& t){
    studio(false);
    // Same camera and baseline as the orbit. Keep the small sprite fallback
    // available if the removable model atlas cannot be opened or decoded.
    if(!bodyModel.draw(screen,23,90,float(motion.orbit.value(t.now)),
        float(motion.cutaway.value(t.now)),float(motion.wheels.value(t.now)),t.carView.corner(),
        t.sample.pack.kw(),t.now,t.brakeVisual())){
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
    }
    const Pack& p=t.sample.pack;
    bool available=std::isfinite(p.soc);
    double distance=t.demo?(available?t.prediction().energy.range():NAN):t.electricRange();
    double cabin=t.demo?(available?21.:NAN):t.car.value(Car::Cabin,t.now);
    double odo=t.demo?(available?29838+t.miles():NAN):t.odometer();
    double soc=available?p.soc:t.car.value(Car::Reported,t.now);
    text(56,488,6,white,"%s",t.prefs.carName());text(t.prefs.sport?201:185,488,2,dim,"120 Ah");
    if(std::isfinite(odo))value(-781,488,3,dim,odo,0," mi");
    else if(t.charging()||std::isfinite(t.kph()))text(-781,488,2,dim,t.charging()?"Charging":t.kph()>0?"Moving":"Stationary");
    cue(53,518,Control::Press,"Tyres");
    cue(230,518,Control::Right,"3D view");
    cue(451,518,Control::Down,t.side?"Front view":"Side view");
    title(RouteIcon,"Electric range");
    metric(distance,"mi",0,distance>=1000?10:11);
    bool reported=!available&&std::isfinite(soc);
    chargeRow(!reported?"Battery":t.verifiedCDS?"BMW CDS":"Unverified",soc,reported&&!t.verifiedCDS);
    if(t.roadSensors()&&t.doorsFresh()&&t.car.inputs.openCount())
        statusLine(439,Mark::Door,"Doors",t.car.inputs.summary(),amber);
    else if(t.charging())stat(439,Mark::Regeneration,"Pack input",p.kw(),1," kW",mint);
    else stat(439,Mark::Climate,"Cabin",cabin,1,"\177C");
    if(reported&&!t.verifiedCDS)rowLabel(Mark::Warning,489,1,amber,"Excluded from range estimates");
    else stat(489,Mark::Heat,"Cell average",p.temp,1,"\177C");
    if(!t.demo&&!std::isfinite(distance)&&!std::isfinite(cabin)&&!available)
        rowLabel(Mark::Wait,318,1,amber,t.car.connected?"Waiting for iDrive":"No vehicle connection");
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
        screen.stroke(right?596:255,ay,ax,ay,1.5,valid?accent:skin(0x546d82));
        screen.disc(ax,ay,9,skin(0x041c33));screen.disc(ax,ay,5,valid?accent:dim);
        text(x,y+9,1,dim,"%s %s",rear?"Rear":"Front",right?"right":"left");
        int end=std::isfinite(wheel.bar)?
            text(x-2,y+64,13,white,"%.*f",t.psi?1:2,t.psi?wheel.bar*14.5037738:wheel.bar):
            text(x-2,y+64,13,dim,"--");
        text(end+10,y+63,2,accent,"%s",t.psi?"psi":"bar");
        value(x,y+103,5,dim,wheel.degrees,0,"\177C");
        if(!t.demo&&wheel.fresh(t.now))
            text(x+94,y+102,12,dim,"%u s ago",unsigned((t.now-wheel.readAt)/1000));
    }
    title(Mark::Wheels,"Tyre readings");
    text(911,237,14,white,"%d",n);text(963,235,7,dim,"of 4 wheels");
    rowLabel(Mark::Wheels,282,2,dim,"Pressure and temperature");
    rule(314);
    stat(362,Mark::Outside,"Outside",t.air(),1,"\177C");
    statusLine(415,Mark::Source,"Source",t.demo?"Simulation":n?"DSC":t.diagText(),n?accent:dim);
    rule(441);
    cue(908,484,Control::Right,"3D wheel");
    cue(1141,484,Control::Down,t.psi?"Use bar":"Use psi");
    if(!t.demo&&n<4)rowLabel(Mark::Info,519,12,t.enabled()?dim:accent,t.enabled()?"A wheel can be asleep or unavailable.":"OPTION   /   Set up car readings");
}
