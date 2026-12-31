const char* replyText(Controls::Status s){
    switch(s){
        case Controls::Sent:return "Contacting phone";
        case Controls::Delivered:return "Request delivered";
        case Controls::Empty:return "No matches";
        case Controls::Unavailable:return "Unavailable";
        case Controls::Review:return "Review on phone";
        case Controls::OpenPhone:return "Open phone settings";
        case Controls::TimedOut:return "No response";
        case Controls::NoLink:return "Phone link needed";
        case Controls::NeedGPS:return "Waiting for BMW GPS";
        case Controls::OffRoute:return "Off route   /   Try again";
        case Controls::OutsideMap:return "Outside route coverage";
        case Controls::NeedRoutes:return "Enable iDrive navigation";
        case Controls::NeedAccess:return "Check the entrance";
        case Controls::NeedGraph:return "Add uk.wlg in Manager";
        case Controls::GraphError:return "No offline route";
        default:return "";
    }
}
void linkStatus(const State& t,int y,bool media){
    const auto& remote=t.remote;
    unsigned mode=remote.available(t.book.utc);
    const bool ready=media?remote.musicReady(t.book.utc):mode>=2;
    bool relevant=remote.status!=Controls::Idle&&
        !(ready&&(remote.status==Controls::NoLink||remote.status==Controls::OpenPhone))&&
        !(remote.status==Controls::NeedGPS&&t.car.position(t.now).valid(t.now))&&
        (remote.status>=Controls::NoLink||!remote.sent.type||
         (media==(strchr("BTN",remote.sent.type)!=nullptr)));
    bool local=!media&&t.localRoute()&&
        (remote.home!=Controls::Address||remote.mode==Controls::Preview||remote.mode==Controls::Results);
    const char* label=t.demo?"Desktop demo":t.localSearch()?"Calculating offline":t.routing()?"Calculating on phone":
        relevant&&remote.status==Controls::GraphError?offline::reason(t.planner.last):
        relevant?replyText(remote.status):local?"Offline routing ready":
        ready?(media?"Phone controls ready":mode>=3?"Dial routes ready":"Phone controls ready"):
            media&&(mode==4||mode==5)?"Navigation only":mode&&t.musicShown()?"Music controls only":"No phone controls";
    unsigned c=t.demo?blue:relevant&&remote.status>=Controls::Empty&&remote.status!=Controls::Review?
        amber:ready||local?mint:blue;
    screen.disc(922,y-8,6,c);fit(947,y,3,c,391,label);
}
void selector(const Controls& c){
    constexpr double tau=6.283185307179586;
    const int cx=229,cy=297,n=c.wheelSize();
    const char* chars=c.alphabet();
    halo(cx,cy,263,252,0x0086ff,106);
    // Circular geometry stays invariant on compact displays. A click is always
    // one detent, even when a dimmed character is unlikely for this postcode.
    screen.disc(cx,cy,197,0x29496a);screen.disc(cx,cy,196,0x071b32);
    for(int j=-194;j<=194;j++){
        int len=int(sqrt(194*194-j*j));
        unsigned col=blend(0x214c76,0x061329,limit((j+194)*255/248,0,255));
        screen.span(cx-len,cx+len,cy+j,col,197);
    }
    for(int i=0;i<n*3;i++){
        double ang=tau*i/(3*n),x=sin(ang),y=-cos(ang);
        int r=i%3?190:186;
        screen.stroke(cx+r*x,cy+r*y,cx+193*x,cy+193*y,i%3?1:2,i%3?0x456481:0x98c6ef);
    }
    screen.disc(cx,cy,135,0x335273);screen.disc(cx,cy,134,0x06182c);
    halo(cx,cy-26,129,124,0x1f72c0,95);
    double cursor=tau*motion.letter.value(motion.now)/n;
    int hotX=cx+int(lround(163*sin(cursor))),hotY=cy-int(lround(163*cos(cursor)));
    halo(hotX,hotY,42,42,0x0084ff,203);
    screen.disc(hotX,hotY,21,0x93e2ff);screen.disc(hotX,hotY,19.5,0x0075db);
    for(int i=0;i<n;i++){
        double a=tau*i/n;
        int x=cx+int(lround(163*sin(a))),y=cy-int(lround(163*cos(a)));
        bool on=i==c.cursor;
        char letter[]={chars[i],0};
        bool possible=c.suggestions.possible(chars[i]);
        if(chars[i]=='\b'){
            unsigned color=on?white:c.query[0]?blue:dim;
            auto edge=[&](int a,int b,int u,int v){screen.stroke(x+a,y+b,x+u,y+v,2,color);};
            edge(-13,0,-6,-8);edge(-13,0,-6,8);edge(-6,-8,11,-8);edge(-6,8,11,8);edge(11,-8,11,8);
            edge(-2,-4,6,4);edge(-2,4,6,-4);
        }else if(chars[i]==' '){
            unsigned color=on?white:dim;
            screen.stroke(x-9,y+4,x+9,y+4,2.5,color);
            for(int dx:{-9,9})screen.stroke(x+dx,y-3,x+dx,y+5,2.5,color);
        }else centre(x,y+9,on?5:3,on?white:possible?0xd8edff:0x63809f,letter);
    }
    centre(cx,cy-65,12,blue,c.digits?"NUMBERS":"LETTERS");
    char chosen[]={chars[c.cursor],0};
    if(chosen[0]=='\b')centre(cx,cy+14,6,white,"Delete");
    else if(chosen[0]==' ')centre(cx,cy+14,6,white,"Space");
    else centre(cx,cy+19,15,white,chosen);
    rect(cx-41,cy+43,82,1,0x396289);
    centre(cx,cy+77,1,dim,chosen[0]=='\b'?(c.query[0]?"Press to delete":"Field empty"):"Press to add");
}
void tiltLabel(int y,int dx,int dy,const char* label,bool active=true){
    int x=473;
    unsigned color=active?blue:0x43607b;
    screen.stroke(x-10*dx,y-10*dy,x+10*dx,y+10*dy,2.4,color);
    head(x+10*dx,y+10*dy,dx,dy,7,2.4,color);
    text(505,y+8,2,active?white:dim,"%s",label);
}
void enterPlace(const State& t){
    const auto& c=t.remote;
    selector(c);
    text(449,147,5,white,t.choosingPin?"Chargers near":c.postal?"Postcode":"Place or address");
    halo(609,217,197,54,0x1b68c2,64);
    activeLine(449,247,329);
    char typed[49];c.displayQuery(typed,sizeof typed);
    const char* tail=typed;
    int font=c.postal?7:5;
    while(width(tail,font)>297)tail++;
    int end=text(465,224,font,white,"%s",tail);
    rect(end+5,193,2,36,blue);
    if(!typed[0])text(482,221,2,dim,c.postal?"UK postcode":"Start typing");
    tiltLabel(297,0,-1,"Top menu");
    tiltLabel(348,-1,0,t.choosingPin?"Back to chargers":"Back to Places");
    tiltLabel(399,0,1,c.digits?"Letters":"Numbers");
    tiltLabel(450,1,0,c.suggestions.count?"Choose match":t.choosingPin||(c.postal&&strlen(c.query)<2)?"Find matches":t.controlsReady()?"Search on phone":"Phone setup",
        strlen(c.query)>1||(!c.postal&&!t.controlsReady()&&!t.demo));
    text(449,505,1,blue,c.digits?"Delete before 0":"Delete before A");
    title(Pin,c.postal?"Postcode matches":"Phone search");
    if(c.suggestions.count){
        rowLabel(Mark::Files,197,1,mint,t.demo?"Offline sample":"Offline   /   Great Britain");
        for(unsigned i=0;i<c.suggestions.count;i++){
            char code[10];
            Controls::displayCode(code,sizeof code,c.suggestions.first[i].code);
            int y=251+50*i;
            rowLabel(Mark::Location,y,5,white,"%s",code);
            if(i+1<c.suggestions.count)rect(915,y+14,406,1,0x29455f);
        }
        rowLabel(Mark::Knob,508,1,blue,c.suggestions.more?"Keep typing to narrow the list":"Tilt right to choose");
    }else{
        if(t.choosingPin){
            rowLabel(Mark::Map,212,2,mint,"Offline   /   Great Britain");rule(251);
            rowLabel(Mark::Search,309,3,white,c.query[0]?"No matches yet":"Enter a postcode");
            text(911,363,2,dim,"Choose a match to see chargers");
            text(911,397,2,dim,"near that postcode.");
            rowLabel(Mark::Station,468,1,blue,"BACK to chargers");return;
        }
        linkStatus(t,213,false);rule(251);
        if(c.postal&&t.postcodes.count&&strlen(c.query)<2){
            rowLabel(Mark::Search,306,3,white,"Matches as you type");
            rowLabel(Mark::Map,353,2,dim,t.demo?"Sample areas   OX, SW1, W1, HP1":"England, Scotland and Wales");
            rowLabel(Mark::Phone,422,2,dim,"For Northern Ireland, enter a");
            text(948,457,2,dim,"postcode and search on the phone.");
        }else{
            rowLabel(Mark::Search,307,3,white,c.postal?(t.postcodes.count?"No local match":"Postcodes not installed"):"Find a town, street or business");
            bool ready=strlen(c.query)>=2;
            text(911,355,2,dim,ready?"Try searching on your phone.":"Type two or more characters.");
            if(ready||(!c.postal&&!t.controlsReady()&&!t.demo))
                cue(911,406,Control::Right,t.controlsReady()?"Ask Wayline Auto":"Phone setup",2);
            rowLabel(Mark::Phone,462,1,blue,"Open Wayline Auto on your phone.");
        }
    }
}
void destinationDetail(const State& t){
    const auto& c=t.remote;
    title(Pin,c.local?"Postcode area":"Selected place");
    if(unsigned(c.row)>=c.hits.count)return;
    const Pick& p=c.hits.items[c.row];
    if(t.placeNeedsLink()&&c.local&&!t.demo){
        rowLabel(Mark::Map,207,3,mint,"Offline postcode");
    }else linkStatus(t,207,false);
    legend(274,Mark::Goal,p.label,390,5,white);
    rowLabel(Mark::Location,319,2,dim,"%.5f, %.5f",p.p.lat/1e6,p.p.lon/1e6);
    rule(355);
    if(t.routing()){
        rowLabel(Mark::Route,408,2,white,t.localSearch()?"Using the UK road network":"Requesting a route preview");
        text(910,451,2,blue,"BACK to cancel the preview");
    }else if(t.choosingPin){
        cue(910,414,Control::Press,"Find chargers here",2);
        text(910,466,1,dim,c.mode==Controls::Preview?"BACK to matches":"Tilt right to preview on map");
    }else if(t.placeNeedsLink()){
        rowLabel(Mark::Phone,405,2,white,t.manager.source==State::Manager::Phone?"Routes need Wayline Auto":"Use the phone or add uk.wlg");
        text(910,448,2,blue,"Press for phone setup");
        if(c.mode==Controls::Preview&&c.local&&t.sites.count)cue(911,499,Control::Right,"Chargers near here");
        else text(910,499,1,dim,c.mode==Controls::Preview?"BACK to matches":"Tilt right to see the map");
    }else{
        if(c.mode==Controls::Preview&&c.local&&t.sites.count)cue(911,408,Control::Right,"Chargers near here");
        else text(910,408,2,white,c.mode==Controls::Preview?"BACK to matches":"Tilt right to see the map");
        rowLabel(Mark::RouteOn,451,2,blue,t.canRequestRoute(p.p)?"Press to calculate route":
             t.reviewOnly()?"Press to review on your phone":replyText(t.routeRequirement(p.p)));
        if(c.local)rowLabel(Mark::Info,499,12,dim,"Check the exact entrance before routing.");
    }
}
void places(State& t){
    const auto& c=t.remote;
    if(c.mode==Controls::Offer){
        road::draw(t);
        title(RouteIcon,t.localOffer?"Offline preview":"Route preview");
        legend(211,Mark::Goal,t.offer.name,390,6,white);
        rowLabel(Mark::Road,272,7,blue,"%.1f mi    /    %u min",t.offer.length*kMiles,(t.offer.seconds+59)/60);
        rule(306);
        rowLabel(Mark::Energy,353,2,dim,"%.2f kWh   /   %.2f mi/kWh",t.offer.capacity,t.offer.efficiency);
        if(t.localOffer&&t.planner.info.to>=25)
            rowLabel(Mark::Warning,391,2,amber,"Road ends %.0f m from pin",t.planner.info.to);
        else rowLabel(Mark::Traffic,391,2,dim,t.localOffer?"Test route   /   No traffic or stops":t.remote.incidents(t.book.utc)?"Traffic checked after you start":"No live updates or planned stops.");
        cue(910,453,Control::Press,"Use this route",3);
        text(910,506,1,dim,"BACK to cancel");
        return;
    }
    if(c.mode==Controls::Keyboard){enterPlace(t);return;}
    if(c.mode==Controls::Preview){
        road::draw(t);destinationDetail(t);return;
    }
    const bool results=c.mode==Controls::Results,saved=c.mode==Controls::Saved;
    const char* homes[]={"Postcode","Place or address","BMW destination","Saved routes","Nearby chargers","End guidance"};
    const int icons[]={Pin,Pin,Nav,Clock,Plug,Flag};
    const char* actions[]={t.postcodes.count?"Offline + phone":"Phone","Phone",
                          t.car.hasDestination(t.now)?"Review":"No pin","Recent","Browse","Free drive"};
    text(55,134,6,white,results?"Search results":saved?"Saved routes":"Choose a destination");
    text(-779,133,1,blue,results?(c.local?"GB postcodes":"Android"):saved?"On this unit":"iDrive");
    const int count=results?int(c.hits.count):saved?3:t.canEnd()?6:5;
    const int step=count==6?54:63;
    focusBand(48,154+motion.dy(step),738,step-5);
    for(int i=0;i<count;i++){
        int y=154+i*step+(step-63)/2;
        bool on=i==((results||saved)?c.row:c.home);
        bool has=saved?t.book.entries[i].valid:results||i!=2||t.car.hasDestination(t.now);
        if(!on)rect(67,y+(step+57)/2,695,1,0x193451);
        const char* label=results?c.hits.items[i].label:saved?(has?t.book.entries[i].name:"Empty route slot"):homes[i];
        icon(results?Pin:saved?Clock:icons[i],69,y+10,on?blue:dim);
        fit(128,y+37,3,has?white:dim,results?625:444,label);
        if(saved)text(-764,y+37,1,on?blue:dim,"Slot %d",i+1);
        else if(!results)text(-764,y+37,1,on?blue:dim,"%s",actions[i]);
    }
    cue(54,510,Control::Turn,"Choose");
    if(results)cue(268,510,Control::Right,"Preview map");
    else if(saved&&!t.book.entries[c.row].valid)cue(268,510,Control::Press,"Phone setup");
    else if(c.home==Controls::FromBMW&&!saved&&!t.car.hasDestination(t.now))text(268,510,1,dim,"No BMW pin");
    else cue(268,510,Control::Press,c.home==Controls::End&&!saved?"End guidance":"Open");
    if(results||saved)text(548,510,1,dim,results?"BACK to edit":"BACK to Places");
    else if(t.canStepBack())cue(532,510,Control::Left,"Back");
    if(results){destinationDetail(t);return;}
    if(!saved&&c.home==Controls::End&&t.canEnd()){
        title(Flag,"End guidance");
        legend(228,Mark::Goal,t.book.active()->name,390,5,white);
        rowLabel(Mark::Map,288,2,dim,"Return to the 3D map.");
        rowLabel(Mark::Files,327,2,dim,"Your saved routes stay here.");
        rule(367);
        cue(910,421,Control::Press,"End on iDrive",3);
        rowLabel(Mark::Phone,475,1,dim,"Phone guidance is separate.");
        return;
    }
    title(Pin,c.home==Controls::Postcode?"Postcode search":c.home==Controls::FromBMW?"BMW Navigation":
          c.home==Controls::Recent?"Route history":c.home==Controls::Nearby?"Charging stops":"Wayline Auto");
    linkStatus(t,206,false);
    if(c.home==Controls::Postcode){
        rowLabel(Mark::Search,275,4,white,t.demo?"Offline sample":t.postcodes.count?"Offline in Great Britain":"Search on the phone");
        if(t.postcodes.count)rowLabel(Mark::Location,320,2,dim,"%u postcode locations",t.postcodes.count);
        else rowLabel(Mark::Files,320,2,dim,"Install gb.wlx for offline matches.");
        rule(365);
        rowLabel(Mark::Knob,417,2,white,t.postcodes.count?"Preview offline with the dial.":"Search in Wayline Auto.");
        rowLabel(Mark::Road,457,2,dim,t.localRoute()?"Routes use UK roads on iDrive.":t.manager.source==State::Manager::Offline?"Add uk.wlg in Manager.":t.manager.source==State::Manager::Phone?"Routes need Wayline Auto.":"Routes use the phone or uk.wlg.");
    }else if(c.home==Controls::FromBMW){
        rowLabel(Mark::Navigation,275,4,white,"From BMW Navigation");
        if(t.car.hasDestination(t.now))
            rowLabel(Mark::Location,325,2,blue,"%.5f, %.5f",t.car.destination.lat,t.car.destination.lon);
        else rowLabel(Mark::Location,325,2,dim,"No reported destination");
        rule(367);rowLabel(Mark::Route,420,2,dim,!t.car.hasDestination(t.now)?"Set a BMW destination first.":
            t.placeNeedsLink()?"Press for phone setup.":t.canRequestRoute(Geo::degrees(t.car.destination.lon,t.car.destination.lat))?
            t.localRoute()?"Press for an offline route.":"Press to calculate route.":
            t.reviewOnly()?"Check the pin on your phone.":replyText(t.routeRequirement(Geo::degrees(t.car.destination.lon,t.car.destination.lat))));
        rowLabel(Mark::Info,462,2,dim,"A saved BMW pin may be old.");
    }else if(c.home==Controls::Recent){
        if(saved)rowLabel(Mark::Route,275,5,white,"%s",t.book.entries[c.row].valid?t.book.entries[c.row].name:"No saved route");
        else rowLabel(Mark::History,275,5,white,"Recent destinations");
        if(saved&&!t.book.entries[c.row].valid){
            rowLabel(Mark::Phone,327,2,dim,"Save a trip in Wayline Auto.");
            rule(365);
            text(910,421,2,white,"Press for phone setup.");
            text(910,470,1,blue,"BACK keeps your selection");return;
        }
        rowLabel(Mark::Files,324,2,dim,"Three route slots are available.");
        rule(365);rowLabel(Mark::Settings,415,2,dim,"Use Settings / Stored routes");
        text(948,455,2,dim,"to follow the latest phone trip.");
    }else if(c.home==Controls::Nearby){
        rowLabel(Mark::Location,275,5,white,"%u locations",t.sites.count);
        rowLabel(Mark::Station,324,2,dim,"Offline UK charger directory");
        rule(365);rowLabel(Mark::Road,415,2,dim,"Distances are straight line.");
        rowLabel(Mark::Wireless,455,2,dim,"Check availability on the phone.");
    }else{
        rowLabel(Mark::Phone,271,3,white,"On your phone");
        text(948,317,2,dim,"Open BMW iDrive and allow");
        text(948,350,2,dim,"search and music controls.");
        rule(384);
        rowLabel(Mark::Send,430,2,white,"Or share from Maps and review");
        text(948,464,2,white,"the destination in Wayline.");
    }
}
void ring(int cx,int cy,int r,double amount,unsigned col){
    const double start=2.29,sweep=4.84;
    for(int i=0;i<290;i++){
        double a=start+sweep*i/290;
        double x=cos(a),y=sin(a);
        for(int j=-4;j<=4;j++)screen.disc(cx+(r+j)*x,cy+(r+j)*y,1.9,
             i<amount*290?blend(0x166af6,col,255*i/290):0x1b3957);
        if(i%29==0)screen.stroke(cx+(r+15)*x,cy+(r+15)*y,cx+(r+24)*x,cy+(r+24)*y,2,0x7397b9);
    }
}
void cabin(const State& t){
    if(!t.tripView){
        const bool liveDemo=t.demo&&t.scenario!=Dropped;
        const double inner=liveDemo?21.:t.car.value(Car::Cabin,t.now);
        const double target=liveDemo?22.:t.car.value(Car::SetDriver,t.now);
        const double seat=liveDemo?2.:t.car.value(Car::HeatDriver,t.now);
        const double example[]={0,0,0,0,0,0};
        const double* doors=liveDemo?example:t.doorsFresh()?t.car.inputs.doors:nullptr;
        bool open=t.doorsFresh()&&t.car.inputs.openCount();
        const float view=float(motion.orbit.value(t.now));
        halo(425,285,417,238,0x1056b5,135);
        halo(426,393,300,65,0x1989ef,56);
        if(!bodyModel.cutaway(screen,31,96,view,seat,doors,t.doorView,t.now))
            centre(426,271,3,dim,"Cutaway unavailable");
        // The same illuminated detent moves as the camera crosses the roof.
        for(int i=0;i<=24;i+=3){
            const int pos=425+(i-12)*9;
            rect(pos,453,i==12?2:1,i%12?5:9,0x426b91);
        }
        const int px=425+int(lround((view-12)*9));
        halo(px,456,33,14,blue,124);
        screen.disc(px,456,4,blue);screen.disc(px,456,2,white);
        cue(44,509,Control::Turn,"Tilt");
        cue(193,509,Control::Down,t.cabinView<12?"Top":"Side");
        cue(320,509,Control::Press,t.doorView?"Climate":"Doors");
        cue(635,509,Control::Right,"Drive");
        if(t.doorView){
            title(Mark::Door,"Doors and boot");
            const char* const name[]={"Driver","Passenger","Rear driver side","Rear pass. side","Boot","Bonnet"};
            for(int i=0;i<6;i++){
                double d=doors?doors[i]:NAN;
                if(i==4)rule(376);
                statusLine(192+i*50+(i>=4?8:0),Mark::Door,name[i],d==0?"Closed":d==1?"Open":"--",
                           d==1?amber:d==0?mint:dim);
            }
            if(!liveDemo&&!t.enabled())rowLabel(Mark::Settings,512,1,blue,"OPTION   /   Car readings");
            else cue(910,512,Control::Press,"Back to climate");
        }else{
            title(Mark::Climate,"Cabin air");
            metric(inner,"\177C",1,10);
            rule(303);
            stat(346,Mark::Adjust,"Set temperature",target,1,"\177C",blue);
            stat(395,Mark::Outside,"Outside",t.air(),1,"\177C");
            rowLabel(Mark::Warm,448,2,dim,"Driver seat heat");
            const unsigned warm=0xffab51;
            for(int i=0;i<3;i++){
                int x=1127+i*40;
                if(seat>i)activeLine(x,441,30,warm);
                else rect(x,440,28,3,0x3b566d);
            }
            if(std::isfinite(seat))text(-1335,448,2,seat?warm:white,seat?"Lv %.0f":"Off",seat);
            else text(-1335,448,2,dim,"--");
            if(open){
                rowLabel(Mark::Door,507,2,amber,"%s",t.car.inputs.summary());
                cue(1198,507,Control::Press,"Doors");
            }else if(std::isfinite(t.sample.aux))
                stat(507,Mark::Aux,"Auxiliary load",t.sample.aux,2," kW",blue);
            else rowLabel(Mark::Climate,507,1,dim,"Use the BMW climate controls");
        }
    }else{
        const Moving m=t.tripTotals();
        text(55,137,6,white,"Moving time");text(306,137,1,dim,"h:mm");
        if(m.hours>0)text(54,241,9,white,"%02d:%02d",int(m.hours),int(m.hours*60)%60);
        else text(54,241,9,dim,"--:--");
        text(410,139,2,dim,"Average speed");
        value(408,224,14,white,m.hours>0?m.miles/m.hours:NAN,1," mph");
        text(56,309,3,dim,"Energy used");text(421,309,3,dim,"Recovered");
        value(56,364,7,white,m.hours?m.used:NAN,2," kWh");
        value(420,364,7,mint,m.hours?m.recovered:NAN,2," kWh");
        rect(57,399,705,8,0x22384c);
        if(m.used>0){
            // Start from gross use. The returning portion reduces it.
            int w=int(705*limit(1.-m.recovered/m.used,0.,1.));
            rect(57,399,w,8,blue);rect(57+w,399,705-w,8,mint);
            if(w<686){
                screen.stroke(57+w,403,66+w,395,2.5,mint);
                screen.stroke(57+w,403,66+w,411,2.5,mint);
            }
        }
        text(56,453,12,dim,"Since monitoring started   /   Moving intervals with fresh readings");
        title(Mark::Efficiency,"Trip efficiency");
        value(908,250,15,white,m.efficiency(),2);
        text(910,300,5,dim,"mi/kWh");
        rule(347);
        stat(403,Mark::Road,"Distance",m.hours?m.miles:NAN,1," mi");
        stat(467,Mark::Energy,"Net energy",m.hours?m.used-m.recovered:NAN,2," kWh",blue);
        hint(t);
    }
    if(t.tripView){
        cue(54,510,Control::Press,"Return to Drive");
        text(-785,510,12,dim,t.demo?"Illustrative readings":"Read-only vehicle data");
    }
}
