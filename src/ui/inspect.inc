vehicle3d::Model bodyModel;
void studio(bool top);
void inspection(const State& t){
    using V=vehicle3d::Inspector;
    auto& a=t.carView;
    const auto& p=t.sample.pack;
    const bool wheel=a.view==V::Wheels,pack=a.view==V::Pack;
    const float angle=float(motion.orbit.value(t.now));
    const float cut=float(motion.cutaway.value(t.now));
    const float corner=float(motion.wheels.value(t.now));
    studio(false);
    if(!bodyModel.draw(screen,23,90,angle,cut,corner,a.corner(),p.kw(),t.now,t.brakeVisual())){
        centre(410,265,5,white,"3D view unavailable");
        centre(410,305,2,accent,"Press BACK for the standard view");
    }
    const char* labels[]={"Exterior","Battery","Wheels"};
    for(int i=0;i<3;i++){
        bool selected=i==int(a.view);
        int mid=172+238*i;
        if(selected)activeLine(mid-74,497,148);
        centre(mid,482,3,selected?white:dim,labels[i]);
    }
    text(59,525,1,accent,wheel?"Turn for another wheel":"Turn to rotate");
    text(-781,525,1,dim,"Press for next view   /   BACK to close");
    if(pack){
        const double kw=p.kw();
        const bool measured=std::isfinite(kw);
        const char* state=!measured?"Pack power":fabs(kw)<.15?"Pack idle":kw>0?"Into battery":"From battery";
        title(Bolt,state);
        metric(measured?fabs(kw):NAN,"kW",1,10,kw>.15?mint:white);
        rule(308);
        stat(355,Mark::Charge,t.shownSource(),t.shownLevel(),1,"%",t.unverifiedDisplay()?amber:accent);
        stat(403,Mark::Heat,"Cell average",p.temp,1,"\177C");
        stat(452,Mark::Balance,"Cell delta",p.delta(),0," mV");
        rowLabel(Mark::Layers,509,1,dim,"8 modules   /   96 cells   /   Illustration");
    }else if(wheel){
        int index=a.corner();
        const char* const labels[]={"Front left","Front right","Rear left","Rear right"};
        const auto& tyre=t.sample.tyres[index];
        title(Mark::Wheels,labels[index]);
        metric(t.psi?tyre.bar*14.5037738:tyre.bar,t.psi?"psi":"bar",t.psi?1:2,10);
        rule(310);
        stat(355,Mark::Heat,"Tyre temperature",tyre.degrees,0,"\177C",accent);
        stat(403,Mark::Reference,"DSC reference",t.psi?tyre.setBar*14.5037738:tyre.setBar,t.psi?1:2,t.psi?" psi":" bar");
        stat(451,Mark::Cell,"Sensor battery est.",tyre.months,0," mo");
        rowLabel(Mark::Info,504,1,dim,"Reference is the saved pressure.");
    }else{
        title(CarIcon,t.prefs.carName());
        rowLabel(Mark::Charge,199,3,dim,"120 Ah   /   Electric");
        rule(233);
        stat(286,Mark::Charge,t.shownSource(),t.shownLevel(),1,"%",t.unverifiedDisplay()?amber:accent);
        stat(336,Mark::Power,"Power",p.kw(),1," kW");
        stat(386,Mark::Climate,"Cabin",t.demo?(std::isfinite(p.soc)?21.:NAN):t.car.value(Car::Cabin,t.now),1,"\177C");
        if(t.roadSensors())statusLine(436,Mark::Door,"Doors",t.doorsFresh()?t.car.inputs.summary():"No reading",
            t.doorsFresh()&&t.car.inputs.openCount()?amber:accent);
        else stat(436,Mark::Outside,"Outside",t.air(),1,"\177C");
        rule(462);
        cue(910,506,Control::Press,"Reveal battery");
    }
}
