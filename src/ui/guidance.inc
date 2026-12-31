void demoRoute(const State& t,const Estimate& e){
    mapView(t);
    double delay=updates.delay&&t.miles()*100<updates.to?updates.delay:0;
    int arrival=minute(t.seconds+(e.minutes+delay)*60);
    title(Pin,"Oxford");
    if(t.page==Overview){
        text(917,246,9,white,"%02d:%02d",arrival/60%24,arrival%60);
        text(1136,246,4,dim,t.left()<=0?"arrived":t.scenario==Charging?"if leaving now":"arrival");
        rowLabel(Mark::Road,299,4,dim,"%.1f mi   /   Via M40",t.left());
        rule(330);
        stat(380,Mark::Range,"Range",e.energy.range(),0," mi");
        stat(450,Mark::Charge,"Battery",std::round(e.energy.soc),0,"%",accent);
    }else{
        metric(t.left(),"mi",1);
        if(e.arrival>=0)chargeRow("On arrival",e.arrival,e.arrival<e.energy.reserve);
        else rowLabel(Mark::Plug,359,6,amber,"Charge before departure");
        bottom(Clock,t.left()<=0?"Arrived":t.scenario==Charging?"If leaving now":"Arrival");
        clockText(1304,452,3,arrival);
    }
}
void shortDistance(char* out,size_t cap,double metres){
    if(metres<23)snprintf(out,cap,"Now");
    else if(metres<320)snprintf(out,cap,"%d yd",10*int(lround(metres/9.144)));
    else snprintf(out,cap,"%.1f mi",metres*kMiles);
}
void head(double x,double y,double dx,double dy,double size,double weight,unsigned c){
    screen.stroke(x,y,x-dx*size+dy*size,y-dy*size-dx*size,weight,c);
    screen.stroke(x,y,x-dx*size-dy*size,y-dy*size+dx*size,weight,c);
    screen.disc(x,y,weight*.5,c);
}
void turnIcon(int x,int y,const Turn& turn){
    if(turn.action==Turn::Arrive||turn.action==Turn::Plug){
        icon(turn.action==Turn::Arrive?Flag:Plug,x-18,y-18,white);return;
    }
    if(turn.action==Turn::Roundabout){
        halo(x,y-4,46,44,skin(0x1598e5),80);
        navart::roundabout(screen,x-2,y,turn.rightTraffic);
        if(turn.exit&&turn.exit<=99){
            char n[6];snprintf(n,sizeof n,"%u",turn.exit);
            centre(x-3,y+(turn.exit>9?4:7),turn.exit>9?2:5,white,n);
        }
        return;
    }
    if(turn.action==Turn::Transport){icon(RouteIcon,x-18,y-18);return;}
    const unsigned indications[]={1,32,2,8,64,4,16,128};
    if(turn.action<8)navart::indication(screen,{nullptr,0,double(x),double(y),false},indications[turn.action],true,turn.rightTraffic);
}
void manoeuvre(const Turn& next,double progress){
    glass(24,94,505,108,17,true);
    turnIcon(73,146,next);
    char distance[32];shortDistance(distance,sizeof distance,next.at-progress);
    int end=text(124,139,7,white,"%s",distance);
    if(*next.road&&end<433)fit(end+23,138,3,accent,478-end,next.road);
    fit(125,178,3,white,384,next.instruction);
    if(*next.sign){
        char label[48];cut(label,sizeof label,next.sign,1,425);
        int span=width(label,1)+41;
        glass(25,209,span,42,8);
        text(45,237,1,white,"%s",label);
    }
}
void lanePanel(const LaneGroup& g,double progress,bool arrow,bool sport){
    char distance[24];shortDistance(distance,sizeof distance,g.at-progress);
    mark(Mark::Navigation,907,103,accent,true);text(959,132,5,white,"Lane guidance");
    text(-1340,132,6,accent,"%s",distance);
    const int mid=navart::Road::Mid,top=navart::Road::Top,base=navart::Road::Base;
    // Illustrate the nearest route-approved lane. Never infer the car's lane.
    const int lanes=g.lanes;
    if(lanes<2||lanes>8)return;
    const navart::Road roadPlane(lanes);
    int span=roadPlane.span;
    auto side=[&](double i,int y){return roadPlane.side(i,y);};
    for(int y=top;y<base;y++){
        double z=(y-top)/double(base-top);
        unsigned a=unsigned(255*ease(std::min(z*5.6,(1.-z)*3.6)));
        const double vp=roadPlane.horizon(),perspective=(y-vp)/(base-vp);
        auto stripe=[&](double x,double width,unsigned color,double fraction){
            const int start=int(floor(x-width)),end=int(ceil(x+width));
            for(int k=start;k<=end;k++){
                double coverage=limit(width+.5-fabs(x-k),0.,1.);
                screen.pixel(k,y,color,unsigned(a*fraction*coverage));
            }
        };
        double left=side(0,y),right=side(lanes,y);
        unsigned asphalt=blend(skin(0x0c2036),skin(0x1a3652),unsigned(255*ease(z)));
        screen.span(int(ceil(left)),int(ceil(right)),y,asphalt,a);
        for(int d=0;d<30;d++){
            int x=int(left)-d,u=int(ceil(right))+d;
            screen.pixel(x,y,skin(0x124984),unsigned(a*.40*ease(1.-(left-x)/30.)));
            screen.pixel(u,y,skin(0x124984),unsigned(a*.40*ease(1.-(u-right)/30.)));
        }
        for(int i=0;i<lanes;i++)if(g.mask&(1<<i)){
            double l=side(i+.09,y),r=side(i+.91,y);
            unsigned surface=blend(skin(0x087c85),0x039a85,unsigned(255*ease(z)));
            screen.span(int(ceil(l)),int(ceil(r)),y,surface,a*3/4);
            double softness=std::min(13.,(r-l)*.28);
            for(int d=0;d<softness;d++){
                int x=int(ceil(l))+d,u=int(r)-d;
                screen.pixel(x,y,mint,unsigned(a*.31*ease(1.-(x-l)/softness)));
                screen.pixel(u,y,mint,unsigned(a*.31*ease(1.-(r-u)/softness)));
            }
            double rim=.37+1.16*perspective;
            stripe(l,rim,mint,1.);stripe(r,rim,mint,1.);
        }
        const double weight=.35+perspective;
        stripe(left,weight,skin(0x75a8ce),1.);stripe(right,weight,skin(0x75a8ce),1.);
        // Equally spaced paint in road coordinates. Integrate the two
        // horizontal cut edges as well as the long edges of each dash.
        double distanceOnRoad=690.*(1./perspective-1.);
        double pixelsPerUnit=perspective*(y-vp)/690.;
        double dash=limit(.5+(19.-fabs(fmod(distanceOnRoad,92.)-45.))*pixelsPerUnit,0.,1.);
        if(dash>0)for(int j=1;j<lanes;j++)stripe(side(j,y),weight,skin(0x94b6ce),dash);
    }
    for(int i=0;i<lanes;i++)
        navart::indication(screen,{&roadPlane,i,0,0,false},g.arrows[i],g.mask&(1<<i),g.rightTraffic);
    int suggested=-1;
    for(int i=0;i<lanes;i++)if((g.mask&(1<<i))&&
       (suggested<0||abs(2*i+1-lanes)<abs(2*suggested+1-lanes)))suggested=i;
    // The road and the markers share one vanishing point. The marker
    // atlas starts with chase and plan, followed by each lane in 2..8.
    if(suggested>=0){
        if(arrow){
            const double y=392,scale=std::min(.93,span*.0112/lanes);
            int contact=int(lround(y+26*scale));
            halo(int(lround(roadPlane.centre(suggested,contact))),contact,
                 int(66*scale),int(15*scale),0x010612,205);
            navart::pointer(screen,{roadPlane.centre(suggested,y),y,0,-1,scale,
                                    double(mid),y-roadPlane.horizon(),0});
        }else{
            const int index=1+lanes*(lanes-1)/2+suggested;
            const int contact=navart::Road::Contact;
            road::projectedCar(roadCars[sport][index],int(lround(roadPlane.centre(suggested,contact))),contact);
        }
    }
    centre(mid,463,12,dim,"Suggested lanes from map data");
}
void routePanel(const State& t,const Estimate& e){
    const auto* r=t.book.active();
    if(!r){
        const bool map=t.mapZoomable();
        title(Nav,map?"Free drive":"Journey");
        if(map){
            const char* compass[]={"North","North east","East","South east","South","South west","West","North west"};
            int k=t.course.known()?(8+int(lround(t.course.radians*4/3.14159265359))%8)%8:0;
            rowLabel(Mark::Navigation,214,7,white,t.course.known()?compass[k]:t.freeChase?"3D map":"North up");
            rowLabel(Mark::Location,255,2,dim,t.book.problem?"Route file could not be read":!t.course.known()?"Waiting for direction":
                 t.freeChase?"Following BMW GPS":"North-up map");
            rule(288);
            stat(341,Mark::Range,"Range",t.electricRange(),0," mi");
            stat(393,Mark::Charge,t.shownSource(),t.shownLevel(),1,"%",t.unverifiedDisplay()?amber:white);
            cue(910,465,Control::Right,"Places",3);
            rowLabel(Mark::Search,508,1,dim,"NAV   /   Search or find a charger");
        }else{
            text(909,235,7,white,"No active route");
            text(909,298,2,dim,"Search local postcodes or send");
            text(909,332,2,dim,"a route from Wayline Auto.");
            rule(370);
            rowLabel(Mark::Info,418,3,t.book.problem?amber:accent,t.book.problem?"Route file could not be read":"Press for Places");
            rowLabel(Mark::Knob,473,1,dim,t.book.problem?"Press for Places":"Use the dial to choose a stop.");
        }
        return;
    }
    mark(Mark::Location,907,113,accent,true);
    fit(958,144,6,white,391,r->name);
    if(!e.valid){
        text(908,233,7,white,t.book.waiting?"Guidance paused":t.book.off?"Off route":"Route preview");
        rowLabel(Mark::Road,285,3,accent,"%.1f mi   /   %u min",r->length*kMiles,(r->seconds+59)/60);
        rule(332);
        if(t.offDialRoute()){
            if(t.directRouting()){
                rowLabel(Mark::Refresh,394,2,accent,"Recalculating route");
                cue(910,451,Control::Press,"Cancel");
            }else if(t.canRecalculate()){
                cue(910,393,Control::Press,"Recalculate",3);
                fit(910,450,1,t.remote.status==Controls::Idle?dim:amber,430,
                    t.remote.status==Controls::Idle?t.localRoute()?"Use offline roads and BMW GPS.":"Use your current BMW position.":
                    t.remote.status==Controls::GraphError?offline::reason(t.planner.last):
                    t.remote.status==Controls::NeedAccess?"Check the entrance. Choose another pin.":"No matching route. Press to retry.");
            }else{
                rowLabel(Mark::Location,394,2,amber,t.car.position(t.now).valid(t.now)?"Check phone navigation":"Waiting for GPS");
                cue(910,451,Control::Right,"Choose a destination");
            }
            return;
        }
        rowLabel(Mark::Navigation,394,2,dim,t.book.off?"Check rerouting on your phone.":t.book.waiting?
             "Waiting for updated guidance.":"Waiting for a fresh position.");
        rowLabel(Mark::Source,451,1,dim,t.book.onboard?"Offline route":t.book.preview?"Dial route":t.book.manual?"Stored route":"Latest route from phone");
        return;
    }
    if(t.page==Overview){
        if(e.arrivalTime>=0)text(907,245,9,white,"%02d:%02d",e.arrivalTime/60,e.arrivalTime%60);
        else text(908,245,9,dim,"--:--");
        text(1145,245,4,dim,e.left<.004?"arrived":"arrival");
        rowLabel(Mark::Road,292,4,dim,"%.1f mi    /    %.0f min",e.left,ceil(e.minutes));
        rule(320);
        if(e.first){
            rowLabel(Mark::Station,362,1,e.cachedStops?amber:accent,e.cachedStops?"Saved stop":"Next charge");
            fit(-1336,363,3,white,238,e.first->name);
        }else stat(364,Mark::Charge,t.sourceLabel(),std::round(t.routeLevel()),0,"%");
        stat(420,Mark::Arrival,e.arrivalLabel(),e.arrival,0,"%",e.surplus<0?amber:accent);
    }else{
        metric(e.left,"mi",e.left<100?1:0,e.left>=1000?9:10);
        if(e.hasPower&&e.surplus<0&&std::isfinite(e.arrival))
            rowLabel(Mark::Warning,315,1,amber,"Below reserve on this route");
        if(e.hasPower&&!std::isfinite(e.arrival))rowLabel(Mark::Plug,365,5,amber,"Additional charge needed");
        else chargeRow(t.unverified()?"Verify CDS":e.topUp||e.cachedStops?e.arrivalLabel():t.phoneBattery()&&t.book.levelCode>100?"Est. arrival":e.arrivalLabel(),e.arrival,e.surplus<0);
        bottom(Clock,"Arrival");clockText(1304,452,3,e.arrivalTime);
    }
    if(t.book.problem||t.book.feedProblem)rowLabel(Mark::Warning,505,1,amber,"Update rejected   /   Using cache");
    else if(t.unverified())rowLabel(Mark::Warning,505,1,amber,"Settings   /   BMW battery %%");
    else if(e.cachedStops)rowLabel(Mark::Plug,505,1,amber,"Saved stops   /   Charge excluded");
    else if(e.first&&e.first->target){
        const bool known=e.first->known(t.book.utc);
        rowLabel(Mark::Goal,505,1,known&&e.first->free?accent:amber,"Leave at %u%%   /   %s",e.first->target,
            !known?"Availability unknown":e.first->free?"Spaces reported":"None free");
    }
    else if(t.book.onboard){
        const auto& end=r->turns[r->nTurns-1];
        if(end.road[0])rowLabel(Mark::Map,505,1,amber,"Offline   /   %s",end.road);
        else rowLabel(Mark::Traffic,505,1,dim,"Offline test   /   No traffic");
    }
    else if(t.book.preview&&!e.traffic)rowLabel(Mark::Traffic,505,1,dim,"Phone route   /   No current traffic");
    else if(!e.traffic&&t.cdsOnly()&&t.verifiedCDS)rowLabel(Mark::Charge,505,1,accent,"Battery source   /   BMW CDS");
    else if(e.traffic&&e.delay>0)rowLabel(Mark::TrafficTime,505,1,amber,"Traffic   +%.0f min",ceil(e.delay/60));
    else rowLabel(Mark::Traffic,505,1,e.traffic?mint:dim,e.traffic?"Traffic refreshed":"No current traffic data");
    if(e.stops&&!e.first)text(-1340,505,1,accent,"%d stop%s",e.stops,e.stops==1?"":"s");
}
void guidance(State& t){
    Estimate e=t.prediction();
    if(t.demo&&!t.followingDemo()){
        if(!e.valid){
            vehiclePage(t);glass(118,174,581,132);
            text(153,231,7,amber,"Battery signal lost");
            text(153,275,2,dim,"Choose another scenario in Settings.");return;
        }
        demoRoute(t,e);return;
    }
    road::draw(t);
    const Route* r=t.book.active();
    if(e.valid&&t.page==Journey){
        manoeuvre(r->turns[r->next(t.book.progress)],t.book.progress);
        if(const LaneGroup* l=r->lanesAhead(t.book.progress)){
            lanePanel(*l,t.book.progress,t.arrow,t.prefs.sport);
            text(911,515,3,white,"%.1f mi",e.left);
            if(e.hasPower&&std::isfinite(e.arrival)){
                icon(Cell,1050,485,e.surplus<0?amber:accent);
                text(1092,513,2,e.surplus<0?amber:accent,"%.0f%%",e.arrival);
            }else text(1053,513,1,dim,"Arrival");
            clockText(1336,515,3,e.arrivalTime);return;
        }
    }
    routePanel(t,e);
}
const char* compass(const Geo& a,const Geo& b){
    if(a.metres(b)<10)return "Here";
    const char* names[]={"N","NE","E","SE","S","SW","W","NW"};
    const double angle=atan2((b.lon-a.lon)*a.scale(),double(b.lat-a.lat));
    return names[(8+int(lround(angle*4./3.14159265358979)))%8];
}
void chargers(const State& t){
    Geo here{};const bool located=t.chargerCentre(here);
    const bool local=t.useLocal();
    int n=t.count();
    const char* source=local?t.ccs?"Nearby CCS":"Nearby chargers":"Along the route";
    if(t.byPin)text(52,135,6,white,"%s   /   %s",t.chargerPin.label,t.ccs?"CCS":"All plugs");
    else text(52,135,6,white,"%s",source);
    if(n)text(-783,134,2,dim,"%d / %d",t.site+1,n);
    int start=std::max(0,std::min(n-4,t.site-1));
    if(!n&&t.directRouting()){
        glass(53,205,735,178);
        fit(87,270,7,white,660,t.proposedName);
        text(87,329,2,dim,"Waiting for a route. Press to cancel.");
    }else if(!n){
        glass(53,205,735,178);
        text(87,270,7,white,!t.chargerCount()?"Charger pack needed":located?"No sites found":"Choose a location");
        text(87,329,2,dim,!t.chargerCount()?"Import uk.wlc in Wayline Files.":t.canPick()?"Press to search near a GB postcode.":"Use a fresh GPS fix or choose a place.");
    }
    if(n)focusBand(49,161+motion.dy(76),741,67);
    for(int i=start;i<n&&i<start+4;i++){
        const auto& place=t.near[i%12].place;
        const Station* stop=local?nullptr:t.phoneSite(i);
        double distance=local?t.near[i%12].dist*kMiles:
            std::max(0.,stop->at-(t.book.ready(t.now)?t.book.progress:0.))*kMiles;
        int y=161+(i-start)*76;
        if(i!=t.site)rect(71,y+70,697,1,skin(0x193451));
        bool known=stop&&stop->known(t.book.utc);
        icon(stop&&stop->planned()?Flag:Plug,68,y+13,i==t.site?accent:dim);
        fit(123,y+43,3,white,local?317:354,local?place.name:stop->name);
        if(known)text(-639,y+42,2,stop->free?mint:amber,"%u/%u free",stop->free,stop->total);
        else if((local?place.kw:stop->kw)>0)text(local?-544:-639,y+42,2,dim,"%u kW",local?place.kw:stop->kw);
        if(local&&located){
            text(-602,y+42,1,dim,"%s",compass(here,place.p));
            value(-769,y+43,3,accent,distance,distance<10?2:1," mi");
        }else value(-769,y+43,3,accent,distance,1," mi");
    }
    if(n)cue(55,479,Control::Turn,"Browse");
    if(n||t.chargerCount()||t.phoneSite(0))cue(n?220:55,479,Control::Down,t.chargerAction());
    if(t.directRouting())cue(558,479,Control::Right,"Cancel route");
    else if(n&&t.canPick())cue(558,479,Control::Right,t.byPin?"Change postcode":"Postcode");
    if(local&&n){
        const auto& entry=t.near[t.site%12];
        bool irve=entry.directory&&entry.source&&!strcmp(entry.source->code,"FR");
        text(56,518,0,dim,"%s   /   %02u.%02u.%04u",irve?"IRVE - Licence Ouverte 2.0":"~ OpenStreetMap contributors",
             entry.edition%100,entry.edition/100%100,entry.edition/10000);
    }else if(!local)text(56,518,0,dim,t.book.ready(t.now)?"Along-route distance":"Distance from route start");
    if(n||t.directRouting())cue(477,518,Control::Press,t.stationAction());
    else cue(478,518,Control::Press,!t.chargerCount()?"Map files":t.canPick()?"Search postcode":"Places");
    if(!n&&!t.directRouting()){
        title(Plug,"Offline database");
        text(910,260,14,white,"%u",t.chargerCount());
        rowLabel(Mark::Station,312,3,dim,"Offline charger records");
        rowLabel(Mark::Wireless,402,2,dim,"No live availability offline.");
        return;
    }
    if(t.directRouting()){
        title(Plug,"Navigating to");
        fit(910,220,6,white,435,t.proposedName);
        rule(254);
        rowLabel(Mark::Route,315,4,accent,t.localSearch()?"Calculating offline":"Calculating route");
        rowLabel(Mark::Goal,364,2,dim,"Guidance will start here.");
        rowLabel(Mark::Info,468,2,white,"BACK to cancel");
        return;
    }
    const auto& place=t.near[t.site%12].place;
    const Station* stop=local?nullptr:t.phoneSite(t.site);
    title(Plug,t.byPin?"Near postcode":!stop?"Nearby":stop->planned()?"Planned stop":"Route option");
    if(local&&t.near[t.site%12].pins>1)
        text(-1338,146,1,dim,"%u pins",t.near[t.site%12].pins);
    fit(910,220,6,white,435,local?place.name:stop->name);
    rule(254);
    unsigned kw=local?place.kw:stop->kw;
    stat(305,Mark::Power,"Site rating",kw?double(kw):NAN,0," kW");
    if(local){
        const unsigned flags=place.flags;
        const auto* area=t.near[t.site%12].source;
        bool usa=area&&!strcmp(area->code,"US");
        statusLine(359,Mark::Plug,"Connector",(flags&3)==3?"CCS / Type 2":flags&1?(usa?"CCS1":"CCS2"):flags&2?"Type 2":"Unknown");
        statusLine(413,Mark::Wireless,"Availability","No live data",dim);
    }else{
        if(stop->known(t.book.utc)){
            rowLabel(Mark::Wireless,359,2,dim,"Available");
            text(-1335,359,4,stop->free?mint:amber,stop->partial()?"%u / %u   partial":"%u / %u",stop->free,stop->total);
        }else statusLine(359,Mark::Wireless,"Availability","Unknown",dim);
        if(stop->planned())stat(413,Mark::Timer,"Planned time",stop->minutes?double(stop->minutes):NAN,0," min");
        else if(stop->known(t.book.utc))rowLabel(Mark::Time,413,2,dim,"Checked %d min ago",int((t.book.utc-stop->seen)/60));
    }
    const auto need=t.routeRequirement(t.stationPoint());
    const auto status=t.remote.status;
    if(need!=Controls::Idle&&!t.demo){
        const bool gps=need==Controls::NeedGPS,outside=need==Controls::OutsideMap;
        const char* reason=gps?"Waiting for BMW GPS":outside?"Outside route area":
            need==Controls::NeedGraph?"Road file needed":need==Controls::NoLink?"Phone navigation offline":"Route access is off";
        rowLabel(Mark::Warning,466,2,amber,"%s",reason);
        fit(948,506,1,dim,393,gps?"Retain GPS access in Manager.":outside?"Check the installed map region.":
            need==Controls::NeedGraph?"Add uk.wlg with Manager Files.":status==need?"BMW iDrive   /   Start iDrive navigation":
            t.manager.source==State::Manager::Automatic?"Start phone navigation or add uk.wlg.":"Press for connection details.");
    }else if(!t.demo&&status==Controls::GraphError){
        legend(466,Mark::Warning,offline::reason(t.planner.last),390,2,amber);
        text(948,506,1,dim,"Check the site or try another charger.");
    }else if(!t.demo&&status==Controls::NeedAccess){
        rowLabel(Mark::Warning,466,2,amber,"Route ends over 150 m away");
        text(948,506,1,dim,"Check the entrance or try another site.");
    }else if(!t.demo&&(status==Controls::OffRoute||status==Controls::TimedOut||status==Controls::Unavailable||status==Controls::OpenPhone)){
        rowLabel(Mark::Warning,466,2,amber,status==Controls::OffRoute?"Off the returned route":status==Controls::TimedOut?"Route timed out":"Route unavailable");
        text(948,506,1,dim,"Press to retry from your location.");
    }else{
        if(local)rowLabel(Mark::Location,466,2,white,"%.5f, %.5f",place.p.lat*1e-6,place.p.lon*1e-6);
        else if(stop->planned())stat(466,Mark::Goal,"Target",stop->target?double(stop->target):NAN,0,"%");
        rowLabel(Mark::Map,506,1,dim,t.demo?"Demo   /   Route calculation offline":t.localRoute()?"Offline route   /   Check site access":t.book.active()?"Navigate replaces this route.":
            local?(t.byPin?"Straight line from the postcode":place.flags&4?"Straight line   /   Check access":"Straight-line distance"):"Press to navigate to this site.");
    }
}
