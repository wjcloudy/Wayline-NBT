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
        case Controls::NotParked:return "Park and wait for speed data";
        default:return "";
    }
}
void linkStatus(const State& t,int y,bool media){
    const auto& remote=t.remote;
    unsigned mode=remote.available(t.book.utc);
    const bool ready=mode>=2||(mode&&media);
    bool relevant=remote.status!=Controls::Idle&&
        (remote.status>=Controls::NoLink||!remote.sent.type||
         (media==(strchr("BTN",remote.sent.type)!=nullptr)));
    bool routing=remote.sent.type=='R'&&remote.status==Controls::Sent;
    const char* label=t.demo?"Desktop demo":routing?"Calculating route":relevant?replyText(remote.status):
        ready?"Phone connected":mode?"Music controls only":"Connect your phone";
    unsigned c=t.demo?blue:relevant&&remote.status>=Controls::Empty&&remote.status!=Controls::Review?
        amber:ready?mint:blue;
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
    for(int i=0;i<n;i++){
        double a=tau*i/n;
        int x=cx+int(lround(163*sin(a))),y=cy-int(lround(163*cos(a)));
        bool on=i==c.cursor;
        char letter[]={chars[i],0};
        if(on){
            halo(x,y,43,43,0x0084ff,201);
            screen.disc(x,y,21,0x93e2ff);screen.disc(x,y,19.5,0x0075db);
        }
        bool possible=c.suggestions.possible(chars[i]);
        centre(x,y+9,on?5:3,on?white:possible?0xd8edff:0x63809f,letter);
    }
    centre(cx,cy-65,12,blue,c.digits?"NUMBERS":"LETTERS");
    char chosen[]={chars[c.cursor],0};
    centre(cx,cy+19,15,white,chosen);
    rect(cx-41,cy+43,82,1,0x396289);
    centre(cx,cy+77,1,dim,"Press to add");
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
    text(449,147,5,white,c.postal?"Postcode":"Place or address");
    glass(445,175,353,75,12,true);
    char typed[49];c.displayQuery(typed,sizeof typed);
    const char* tail=typed;
    int font=c.postal?7:5;
    while(width(tail,font)>297)tail++;
    int end=text(465,224,font,white,"%s",tail);
    rect(end+5,193,2,36,blue);
    if(!typed[0])text(482,221,2,dim,c.postal?"UK postcode":"Start typing");
    tiltLabel(297,0,-1,c.digits?"Letters":"Numbers");
    tiltLabel(348,-1,0,"Delete",typed[0]);
    tiltLabel(399,0,1,c.postal?"Clear":"Space",typed[0]);
    tiltLabel(450,1,0,c.suggestions.count?"Choose match":"Search on phone",strlen(c.query)>1);
    text(449,505,1,blue,"Back to destinations");
    title(Pin,c.postal?"Postcode matches":"Phone search");
    if(c.suggestions.count){
        text(912,197,1,mint,t.demo?"Offline sample":"Offline   /   Great Britain");
        for(unsigned i=0;i<c.suggestions.count;i++){
            char code[10];
            Controls::displayCode(code,sizeof code,c.suggestions.first[i].code);
            int y=251+50*i;
            text(915,y,5,white,"%s",code);
            if(i+1<c.suggestions.count)rect(915,y+14,406,1,0x29455f);
        }
        text(912,508,1,blue,c.suggestions.more?"Keep typing to narrow the list":"Tilt right to choose");
    }else{
        linkStatus(t,213,false);rule(251);
        if(c.postal&&t.postcodes.count&&strlen(c.query)<2){
            text(911,306,3,white,"Matches as you type");
            text(911,353,2,dim,t.demo?"Sample areas   OX, SW1, W1, HP1":"England, Scotland and Wales");
            text(911,422,2,dim,"For Northern Ireland, enter a");
            text(911,457,2,dim,"postcode and search on the phone.");
        }else{
            text(911,307,3,white,c.postal?(t.postcodes.count?"No local match":"Postcodes not installed"):"Find a town, street or business");
            text(911,355,2,dim,"Enter at least two characters.");
            text(911,395,2,dim,"Tilt right to ask Wayline Auto.");
            text(911,463,1,blue,"Keep BMW iDrive open on your phone.");
        }
    }
}
void destinationDetail(const State& t){
    const auto& c=t.remote;
    title(Pin,c.local?"Postcode area":"Selected place");
    if(unsigned(c.row)>=c.hits.count)return;
    const Pick& p=c.hits.items[c.row];
    linkStatus(t,207,false);
    fit(910,274,5,white,422,p.label);
    text(910,319,2,dim,"%.5f, %.5f",p.p.lat/1e6,p.p.lon/1e6);
    rule(355);
    text(910,408,2,white,c.mode==Controls::Preview?"Back to matches":"Tilt right to see the map");
    text(910,451,2,blue,t.canRequestRoute(p.p)?"Press to calculate route":"Press to review on your phone");
    if(c.local)text(910,499,12,dim,"Check the exact entrance before routing.");
}
void places(State& t){
    const auto& c=t.remote;
    if(c.mode==Controls::Offer){
        road::draw(t);
        title(RouteIcon,"Route preview");
        fit(908,211,6,white,427,t.offer.name);
        text(908,272,7,blue,"%.1f mi    /    %u min",t.offer.length*kMiles,(t.offer.seconds+59)/60);
        rule(306);
        text(909,353,2,dim,"%.2f kWh   /   %.2f mi/kWh",t.offer.capacity,t.offer.efficiency);
        text(909,391,2,dim,"No live updates or planned stops.");
        glass(907,421,425,60,10,true);
        centre(1119,459,3,white,"Press to use this route");
        text(910,515,1,blue,"Back to cancel");
        return;
    }
    if(c.mode==Controls::Keyboard){enterPlace(t);return;}
    if(c.mode==Controls::Preview){
        road::draw(t);destinationDetail(t);return;
    }
    const bool results=c.mode==Controls::Results,saved=c.mode==Controls::Saved;
    const char* homes[]={"Postcode","Place or address","BMW destination","Saved routes","Nearby chargers"};
    const int icons[]={Pin,Pin,Nav,Clock,Plug};
    const char* actions[]={t.postcodes.count?"Offline + phone":"Phone","Phone",
                          t.car.hasDestination(t.now)?"Review":"No pin","Recent","Browse"};
    text(55,134,6,white,results?"Search results":saved?"Saved routes":"Choose a destination");
    text(-779,133,1,blue,results?(c.local?"GB postcodes":"Android"):saved?"On this unit":"iDrive");
    int count=results?int(c.hits.count):saved?3:5;
    for(int i=0;i<count;i++){
        int y=154+i*63;
        bool on=i==((results||saved)?c.row:c.home);
        bool has=saved?t.book.entries[i].valid:results||i!=2||t.car.hasDestination(t.now);
        if(on)glass(48,y,738,58,9,c.focused);
        else rect(67,y+60,695,1,0x193451);
        const char* label=results?c.hits.items[i].label:saved?(has?t.book.entries[i].name:"Empty route slot"):homes[i];
        icon(results?Pin:saved?Clock:icons[i],69,y+10,on?blue:dim);
        fit(128,y+37,3,has?white:dim,results?625:444,label);
        if(saved)text(-764,y+37,1,on?blue:dim,"Slot %d",i+1);
        else if(!results)text(-764,y+37,1,on?blue:dim,"%s",actions[i]);
    }
    text(54,510,1,blue,!c.focused?"Press to choose   /   Turn to change page":
         results?"Turn to choose   /   Tilt right for map   /   Back to edit":"Turn to choose   /   Press to open   /   Back to leave");
    if(results){destinationDetail(t);return;}
    title(Pin,c.home==Controls::Postcode?"Postcode search":c.home==Controls::FromBMW?"BMW Navigation":
          c.home==Controls::Recent?"Route history":c.home==Controls::Nearby?"Charging stops":"Wayline Auto");
    linkStatus(t,206,false);
    if(c.home==Controls::Postcode){
        text(910,275,4,white,t.demo?"Offline sample":t.postcodes.count?"Offline in Great Britain":"Search on the phone");
        if(t.postcodes.count)text(910,320,2,dim,"%u postcode locations",t.postcodes.count);
        else text(910,320,2,dim,"Install gb.wlx for offline matches.");
        rule(365);
        text(910,417,2,white,"Turn the dial. Press to enter.");
        text(910,457,2,dim,"Tilt right to choose a match.");
    }else if(c.home==Controls::FromBMW){
        text(910,275,4,white,"From BMW Navigation");
        if(t.car.hasDestination(t.now))
            text(910,325,2,blue,"%.5f, %.5f",t.car.destination.lat,t.car.destination.lon);
        else text(910,325,2,dim,"No reported destination");
        rule(367);text(910,420,2,dim,t.car.hasDestination(t.now)&&t.canRequestRoute(Geo::degrees(t.car.destination.lon,t.car.destination.lat))?"Press to calculate route.":"Check the pin on your phone.");
        text(910,462,2,dim,"A saved BMW pin may be old.");
    }else if(c.home==Controls::Recent){
        if(saved)fit(910,275,5,white,422,t.book.entries[c.row].valid?t.book.entries[c.row].name:"No saved route");
        else text(910,275,5,white,"Recent destinations");
        text(910,324,2,dim,"Three route slots are available.");
        rule(365);text(910,415,2,dim,"Use Settings / Stored routes");
        text(910,455,2,dim,"to follow the latest phone trip.");
    }else if(c.home==Controls::Nearby){
        text(910,275,5,white,"%u locations",t.sites.count);
        text(910,324,2,dim,"Offline UK charger directory");
        rule(365);text(910,415,2,dim,"Distances are straight line.");
        text(910,455,2,dim,"Check availability on the phone.");
    }else{
        text(910,271,3,white,"On your phone");
        text(910,317,2,dim,"Open BMW iDrive and allow");
        text(910,350,2,dim,"search and music controls.");
        rule(384);
        text(910,430,2,white,"Or share from Maps and review");
        text(910,464,2,white,"the destination in Wayline.");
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
    bool real=!t.demo;
    const double inner=real?t.car.value(Car::Cabin,t.now):t.scenario==Dropped?NAN:21.;
    const double target=real?t.car.value(Car::SetDriver,t.now):t.scenario==Dropped?NAN:20.;
    const double seat=real?t.car.value(Car::HeatDriver,t.now):t.scenario==Dropped?NAN:2.;
    if(!t.tripView){
        halo(261,307,336,239,0x0c6fe8,97);
        ring(249,309,157,std::isfinite(inner)?limit((inner+10)/50.,0.,1.):0,blue);
        centre(249,256,3,dim,"Inside");
        char temp[30];
        if(std::isfinite(inner))snprintf(temp,sizeof temp,"%.1f",inner);
        else snprintf(temp,sizeof temp,"--");
        centre(249,346,width(temp,9)>241?15:9,white,temp);
        centre(249,389,5,blue,"\177C");
        centre(248,454,2,dim,"Cabin air");
        glass(476,141,303,132);
        icon(Sun,497,158);text(546,186,2,dim,"Outside");
        value(505,246,13,white,t.air(),1,"\177C");
        glass(476,295,303,131);
        icon(Thermo,497,312);text(546,340,2,dim,"Set temperature");
        value(505,401,13,white,target,1,"\177C");
        title(Thermo,"Driver seat heat");
        for(int i=0;i<3;i++){
            int x=917+i*140;
            bool on=std::isfinite(seat)&&seat>i;
            glass(x,197,122,64,11,on);
            rect(x+18,226,86,5,on?blue:0x34506d);
        }
        if(std::isfinite(seat))
            text(915,319,6,white,seat?"Level %.0f":"Off",seat);
        else text(915,319,6,dim,"No reading");
        rule(355);
        stat(410,"Cell average",t.sample.pack.temp,1,"\177C");
        stat(474,"Cell spread",t.sample.pack.delta(),0," mV",blue);
    }else{
        Moving m=t.moving;
        if(t.demo&&t.scenario!=Dropped){
            m.miles=29.62;m.hours=.65;m.used=9.8;m.recovered=1.68;
        }
        text(55,137,6,white,"Moving time");
        if(m.hours>0)text(54,241,9,white,"%02d:%02d",int(m.hours),int(m.hours*60)%60);
        else text(54,241,9,dim,"--:--");
        text(410,139,2,dim,"Average speed");
        value(408,224,14,white,m.hours>0?m.miles/m.hours:NAN,1," mph");
        text(56,309,3,dim,"Used");text(421,309,3,dim,"Recovered");
        value(56,364,7,white,m.hours?m.used:NAN,2," kWh");
        value(420,364,7,mint,m.hours?m.recovered:NAN,2," kWh");
        rect(57,399,705,8,0x22384c);
        if(m.used+m.recovered>0){
            int w=int(705*m.used/(m.used+m.recovered));
            rect(57,399,w,8,blue);rect(57+w,399,705-w,8,mint);
        }
        text(56,453,12,dim,"Since monitoring started   /   Moving intervals with fresh readings");
        title(Graph,"Trip efficiency");
        value(908,250,15,white,m.efficiency(),2);
        text(910,300,5,dim,"mi/kWh");
        rule(347);
        stat(403,"Distance",m.hours?m.miles:NAN,1," mi");
        stat(467,"Net energy",m.hours?m.used-m.recovered:NAN,2," kWh",blue);
        hint(t);
    }
    text(54,510,1,blue,t.tripView?"Press for cabin":"Press for trip data");
    text(-785,510,12,dim,t.demo?"Illustrative readings":"Read-only vehicle data");
}
void music(const State& t){
    const auto& c=t.remote;
    halo(413,244,426,202,0x065eed,101);
    // No guessed track title or connection status. The player remains on the
    // paired phone. The three explicit media keys are the full command set.
    for(int i=0;i<65;i++){
        double k=sin(i*.63)+.65*cos(i*.30)+.22*sin(i*1.4);
        int h=int(4+36*(1-fabs(i-32)/34.)*(1+k*.41));
        int x=95+i*10;
        if(abs(x-415)<96)continue;
        rect(x,226-h,4,2*h,blend(0x133f70,0x54bdfa,190-abs(i-32)*5));
    }
    screen.disc(414,226,86,0x092e5d);screen.disc(414,226,84,0x071931);
    screen.disc(414,226,75,0x0c305e);
    screen.stroke(398,248,398,207,6,blue);screen.stroke(439,240,439,198,6,blue);
    screen.stroke(395,208,442,196,9,white);
    screen.disc(387,252,13,white);screen.disc(428,243,13,white);
    centre(413,353,6,white,"Bluetooth audio");
    for(int i=0;i<3;i++){
        int x=74+i*231,mid=x+110;bool on=i==c.key&&c.focused;
        glass(x,392,218,75,13,on);
        centre(mid,438,3,on?white:blue,i==0?"Previous":i==2?"Next":"Play / pause");
    }
    text(74,512,1,blue,c.focused?"Turn to choose   /   Press to send   /   Back to leave":"Press for player controls");
    title(Music,"Phone player");
    linkStatus(t,215,true);rule(250);
    text(910,305,3,white,"Select BMW Bluetooth audio");
    text(910,347,2,dim,"and open a player on your phone.");
    text(910,406,2,dim,"Allow music controls in");
    text(910,442,2,dim,"Wayline Auto under BMW iDrive.");
    text(910,505,12,blue,"Playback depends on the phone app.");
}
