void demoRoute(const State& t,const Estimate& e){
    mapView(t);
    double delay=updates.delay&&t.miles()*100<updates.to?updates.delay:0;
    int arrival=minute(t.seconds+(e.minutes+delay)*60);
    title(Pin,"Oxford");
    if(t.page==Overview){
        text(917,246,9,white,"%02d:%02d",arrival/60%24,arrival%60);
        text(1136,246,4,dim,t.left()<=0?"arrived":t.scenario==Charging?"if leaving now":"arrival");
        text(920,299,4,dim,"%.1f mi   /   Via M40",t.left());
        rule(330);
        stat(380,"Range",e.energy.range(),0," mi");
        stat(450,"Battery",e.energy.soc,0,"%",blue);
    }else{
        metric(t.left(),"mi",1);
        if(e.arrival>=0)chargeRow("On arrival",e.arrival,e.arrival<e.energy.reserve);
        else text(906,359,6,amber,"Charge before departure");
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
// An indication is an arrow set for that lane, distinct from lane validity.
void arrows(int x,int y,unsigned signs,double s,unsigned c){
    if(!signs)return;
    double w=4*s;
    auto draw=[&](double x1,double y1,double x2,double y2){
        screen.stroke(x+x1*s,y+y1*s,x+x2*s,y+y2*s,w,c);
        screen.disc(x+x2*s,y+y2*s,w*.5,c);
    };
    draw(0,20,0,-4);
    if(signs&1){
        draw(0,-4,0,-23);head(x,y-23*s,0,-1,8*s,w,c);
    }
    for(int d:{-1,1}){
        if(signs&(d<0?2:4)){
            draw(0,-4,6*d,-10);draw(6*d,-10,19*d,-10);
            head(x+19*d*s,y-10*s,d,0,7*s,w,c);
        }
        if(signs&(d<0?32:64)){
            draw(0,-4,16*d,-20);
            head(x+16*d*s,y-20*s,.707*d,-.707,8*s,w,c);
        }
        if(signs&(d<0?8:16)){
            draw(0,-4,5*d,-9);draw(5*d,-9,18*d,4);
            head(x+18*d*s,y+4*s,.707*d,.707,7*s,w,c);
        }
    }
    if(signs&128){
        draw(0,-4,0,-12);draw(0,-12,4,-17);draw(4,-17,12,-17);
        draw(12,-17,17,-12);draw(17,-12,17,5);head(x+17*s,y+5*s,0,1,7*s,w,c);
    }
}
void turnIcon(int x,int y,const Turn& turn){
    if(turn.action==Turn::Arrive||turn.action==Turn::Plug){
        icon(turn.action==Turn::Arrive?Flag:Plug,x-18,y-18,white);return;
    }
    if(turn.action==Turn::Roundabout){
        screen.disc(x,y-2,23,white);screen.disc(x,y-2,18,0x0e3663);
        screen.stroke(x,y+19,x,y+34,5,white);
        head(x-20,y-10,.38,-.94,7,4,white);
        if(turn.exit){char n[6];snprintf(n,sizeof n,"%u",turn.exit);centre(x,y+6,3,white,n);}
        return;
    }
    if(turn.action==Turn::Transport){icon(RouteIcon,x-18,y-18);return;}
    const unsigned indications[]={1,32,2,8,64,4,16,128};
    if(turn.action<8)arrows(x,y,indications[turn.action],1.38,white);
}
void manoeuvre(const Turn& next,double progress){
    glass(24,94,505,108,17,true);
    turnIcon(73,146,next);
    char distance[32];shortDistance(distance,sizeof distance,next.at-progress);
    int end=text(124,139,7,white,"%s",distance);
    if(*next.road&&end<433)fit(end+23,138,3,blue,478-end,next.road);
    fit(125,178,3,white,384,next.instruction);
    if(*next.sign){
        char label[48];cut(label,sizeof label,next.sign,1,425);
        int span=width(label,1)+41;
        glass(25,209,span,42,8);
        text(45,237,1,white,"%s",label);
    }
}
void lanePanel(const LaneGroup& g,double progress,bool arrow){
    char distance[24];shortDistance(distance,sizeof distance,g.at-progress);
    icon(Nav,907,103);text(959,132,6,white,"Lanes");
    text(-1340,132,6,blue,"%s",distance);
    const int mid=1122,top=164,base=440;
    // Illustrate the nearest route-approved lane. Never infer the car's lane.
    const int lanes=g.lanes;
    int span=std::min(432,lanes*124);
    auto side=[&](double i,int y){
        double depth=limit((y-top)/double(base-top),0,1);
        return mid+(i/lanes-.5)*span*(.43+.71*depth);
    };
    for(int y=top;y<base;y++){
        double z=(y-top)/double(base-top);
        unsigned a=unsigned(255*ease(std::min(z*5.6,(1.-z)*3.6)));
        auto stripe=[&](double x,double width,unsigned color){
            const int start=int(x-width),end=int(x+width)+1;
            for(int k=start;k<end;k++){
                double coverage=limit(width+.5-fabs(x-k),0.,1.);
                screen.pixel(k,y,color,unsigned(a*coverage));
            }
        };
        double left=side(0,y),right=side(lanes,y);
        screen.span(int(left),int(right)+1,y,0x142c46,a);
        for(int d=0;d<30;d++){
            unsigned glow=unsigned(a*.44*ease(1.-d/30.));
            screen.pixel(int(left)-d,y,0x124984,glow);
            screen.pixel(int(right)+d,y,0x124984,glow);
        }
        for(int i=0;i<lanes;i++)if(g.mask&(1<<i)){
            double l=side(i+.09,y),r=side(i+.91,y);
            screen.span(int(l),int(r)+1,y,0x068c80,a*3/4);
            for(int d=0;d<12;d++){
                unsigned glow=unsigned(a*.35*ease(1.-d/12.));
                screen.pixel(int(l)+d,y,mint,glow);
                screen.pixel(int(r)-d,y,mint,glow);
            }
            stripe(l,1.45,mint);stripe(r,1.45,mint);
        }
        stripe(left,1.1,0x75a8ce);stripe(right,1.1,0x75a8ce);
        for(int k=0;k<9;k++){
            int start=int(top+12+k*14+2.55*k*k);
            if(y>=start&&y<start+7+2*k)
                for(int j=1;j<lanes;j++)stripe(side(j,y),1.1,0x91aec6);
        }
    }
    for(int i=0;i<lanes;i++){
        int y=293;
        int x=side(i+.5,y);
        unsigned c=(g.mask&(1<<i))?white:0x7492b1;
        arrows(x,y,g.arrows[i],std::min(1.48,span*.016/lanes*1.12),c);
    }
    int suggested=-1;
    for(int i=0;i<lanes;i++)if((g.mask&(1<<i))&&
       (suggested<0||abs(2*i+1-lanes)<abs(2*suggested+1-lanes)))suggested=i;
    int lane=side(suggested+.5,393);
    halo(lane,429,83,20,0x010612,245);
    if(arrow)road::arrowMarker(screen,lane,395,0,-1,std::min(.85,span*.012/lanes));
    else paint(rearCar,lane-rearCar.w/2,355);
    centre(mid,471,12,dim,"Suggested lanes   /   Map data");
}
void routePanel(const State& t,const Estimate& e){
    const auto* r=t.book.active();
    if(!r){
        title(Pin,"Wayline Auto");
        text(909,235,7,white,"No active route");
        text(909,298,2,dim,"Choose a destination on your");
        text(909,332,2,dim,"phone and send it to iDrive.");
        rule(370);
        text(910,418,3,t.book.problem?amber:blue,t.book.problem?"Route file could not be read":"Press for Places");
        text(910,473,1,dim,t.book.problem?"Press for Places":t.parkedEntry()?"Use the dial to choose a stop.":"Park and wait for speed data to type.");
        return;
    }
    icon(Pin,907,113);
    fit(958,144,6,white,391,r->name);
    if(!e.valid){
        text(908,233,7,white,t.book.waiting?"Guidance paused":t.book.off?"Off route":"Route preview");
        text(910,285,3,blue,"%.1f mi   /   %u min",r->length*kMiles,(r->seconds+59)/60);
        rule(332);
        text(910,394,2,dim,t.book.off?"Check rerouting on your phone.":t.book.waiting?
             "Waiting for updated guidance.":"Waiting for a fresh position.");
        text(910,451,1,dim,t.book.preview?"Dial route":t.book.manual?"Stored route":"Latest route from phone");
        return;
    }
    if(t.page==Overview){
        if(e.arrivalTime>=0)text(907,245,9,white,"%02d:%02d",e.arrivalTime/60,e.arrivalTime%60);
        else text(908,245,9,dim,"--:--");
        text(1145,245,4,dim,e.left<.015?"arrived":"arrival");
        text(910,292,4,dim,"%.1f mi    /    %.0f min",e.left,ceil(e.minutes));
        rule(320);
        if(e.first){
            text(910,362,1,e.cachedStops?amber:blue,e.cachedStops?"Saved stop":"Next charge");
            fit(-1336,363,3,white,265,e.first->name);
        }else stat(364,t.sourceLabel(),t.routeLevel(),0,"%");
        stat(420,e.arrivalLabel(),e.arrival,0,"%",e.surplus<0?amber:blue);
    }else{
        metric(e.left,"mi",e.left<100?1:0,e.left>=1000?9:10);
        if(e.hasPower&&e.surplus<0&&std::isfinite(e.arrival))
            text(911,315,1,amber,"Below reserve on this route");
        if(e.hasPower&&!std::isfinite(e.arrival))text(910,365,5,amber,"Additional charge needed");
        else chargeRow(t.unverified()?"Verify CDS":e.topUp||e.cachedStops?e.arrivalLabel():t.phoneBattery()&&t.book.levelCode>100?"Est. arrival":e.arrivalLabel(),e.arrival,e.surplus<0);
        bottom(Clock,"Arrival");clockText(1304,452,3,e.arrivalTime);
    }
    if(t.book.problem||t.book.feedProblem)text(909,505,1,amber,"Update rejected   /   Using cache");
    else if(t.unverified())text(909,505,1,amber,"Settings   /   BMW CDS level");
    else if(e.cachedStops)text(909,505,1,amber,"Saved stops   /   Charge excluded");
    else if(e.first&&e.first->target){
        const bool known=e.first->known(t.book.utc);
        text(909,505,1,known&&e.first->free?blue:amber,"Leave at %u%%   /   %s",e.first->target,
            !known?"Availability unknown":e.first->free?"Spaces reported":"None free");
    }
    else if(t.cdsOnly()&&t.verifiedCDS)text(909,505,1,blue,"Battery source   /   BMW CDS");
    else if(t.book.preview)text(909,505,1,dim,"Dial route   /   No live updates");
    else if(e.traffic&&e.delay>0)text(909,505,1,amber,"Traffic   +%.0f min",ceil(e.delay/60));
    else text(909,505,1,e.traffic?mint:dim,e.traffic?"Traffic refreshed":"No current traffic data");
    if(e.stops&&!e.first)text(-1340,505,1,blue,"%d stop%s",e.stops,e.stops==1?"":"s");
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
            lanePanel(*l,t.book.progress,t.arrow);
            text(911,515,3,white,"%.1f mi",e.left);
            text(1095,513,1,dim,"Arrival");clockText(1336,515,3,e.arrivalTime);return;
        }
    }
    routePanel(t,e);
}
void chargers(const State& t){
    const bool local=t.useLocal();
    int n=t.count();
    const char* source=local?t.ccs?"Nearby CCS":"Nearby chargers":"Along the route";
    text(52,135,6,white,"%s",source);
    if(n)text(-783,134,2,dim,"%d / %d",t.site+1,n);
    int start=std::max(0,std::min(n-4,t.site-1));
    if(!n){
        glass(53,205,735,178);
        text(87,270,7,white,!t.sites.count?"Charger pack needed":"Waiting for location");
        text(87,329,2,dim,!t.sites.count?"Import uk.wlc in Wayline Files.":"No charger distance without a current position.");
    }
    for(int i=start;i<n&&i<start+4;i++){
        const auto& place=t.near[i%12].place;
        const Station* stop=local?nullptr:t.phoneSite(i);
        double distance=local?t.near[i%12].dist*kMiles:
            std::max(0.,stop->at-(t.book.ready(t.now)?t.book.progress:0.))*kMiles;
        int y=161+(i-start)*76;
        if(i==t.site)glass(49,y,741,67,9,true);
        else rect(71,y+70,697,1,0x193451);
        bool known=stop&&stop->known(t.book.utc);
        icon(stop&&stop->planned()?Flag:Plug,68,y+13,i==t.site?blue:dim);
        fit(127,y+43,3,white,354,local?place.name:stop->name);
        if(known)text(-639,y+42,2,stop->free?mint:amber,"%u/%u free",stop->free,stop->total);
        else if((local?place.kw:stop->kw)>0)text(-639,y+42,2,dim,"%u kW",local?place.kw:stop->kw);
        value(-769,y+43,3,blue,distance,1," mi");
    }
    text(56,509,0,dim,local?"~ OpenStreetMap contributors":
         t.book.ready(t.now)?"Along-route distance":"Distance from route start");
    text(-788,507,1,blue,t.detail?(t.demo?"Turn to browse   /   Back to leave":n&&t.canRequestRoute(local?t.near[t.site%12].place.p:t.phoneSite(t.site)->p)?"Press to calculate route":"Press to review on phone"):
         t.phoneSite(0)?"Press to browse   /   Tilt down for source":"Tilt for CCS filter");
    if(!n){
        title(Plug,"Offline database");
        text(910,260,14,white,"%u",t.sites.count);
        text(910,312,3,dim,"UK charger locations");
        text(910,402,2,dim,"No live availability offline.");
        return;
    }
    const auto& place=t.near[t.site%12].place;
    const Station* stop=local?nullptr:t.phoneSite(t.site);
    title(Plug,!stop?"Nearby":stop->planned()?"Planned stop":"Route option");
    fit(910,220,6,white,435,local?place.name:stop->name);
    rule(254);
    unsigned kw=local?place.kw:stop->kw;
    stat(305,"Site rating",kw?double(kw):NAN,0," kW");
    if(local){
        const unsigned flags=place.flags;
        statusLine(359,"Connector",(flags&3)==3?"CCS / Type 2":flags&1?"CCS":flags&2?"Type 2":"Unknown");
        statusLine(413,"Availability","Offline",dim);
        text(910,469,1,dim,"Straight-line distance.");
        text(910,505,1,dim,flags&4?"Check customer access.":"Check access on your phone.");
    }else{
        if(stop->known(t.book.utc)){
            text(910,359,2,dim,stop->partial()?"Partial status":"Available");
            text(-1335,359,5,stop->free?mint:amber,"%u / %u",stop->free,stop->total);
        }else statusLine(359,"Availability","Unknown",dim);
        if(stop->planned()){
            stat(413,"Planned time",stop->minutes?double(stop->minutes):NAN,0," min");
            stat(468,"Target",stop->target?double(stop->target):NAN,0,"%");
        }else text(910,425,2,dim,"Select a stop on the phone.");
        if(stop->known(t.book.utc))text(910,511,12,dim,"Checked %d min ago",int((t.book.utc-stop->seen)/60));
    }
}
