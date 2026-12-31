// Distinct shapes let the driver recognise adjacent entries without reading
// the caption. The line weight and 36px grid match the shared icon atlas.
void directoryIcon(int slot,int x,int y,unsigned c){
    auto segment=[&](int a,int b,int u,int v){screen.stroke(x+a,y+b,x+u,y+v,2,c);};
    auto ring=[&](int cx,int cy,int r){
        for(int i=0;i<40;++i){
            double a=i*.15707963268,b=(i+1)*.15707963268;
            screen.stroke(x+cx+r*cos(a),y+cy+r*sin(a),x+cx+r*cos(b),y+cy+r*sin(b),2,c);
        }
    };
    if(slot==TyrePage){
        ring(18,18,14);ring(18,18,9);
        for(int i=0;i<5;++i){
            double a=i*1.2566370614;
            segment(18,18,18+int(lround(9*sin(a))),18-int(lround(9*cos(a))));
        }
    }else if(slot==LinkPage){
        segment(11,3,25,3);segment(11,33,25,33);
        for(int u:{9,27}){
            segment(u,5,u,31);
            segment(u,5,u==9?11:25,3);segment(u,31,u==9?11:25,33);
        }
        segment(15,7,21,7);screen.disc(x+18,y+28,1.6,c);
    }else if(slot==DiagPage){
        ring(18,18,14);segment(18,15,18,25);segment(15,15,18,15);
        segment(15,25,21,25);screen.disc(x+18,y+10,1.6,c);
    }else if(slot==ChargerPage){
        segment(5,31,5,5);segment(5,5,21,5);segment(21,5,21,31);segment(2,31,24,31);
        segment(21,14,26,14);segment(26,14,26,25);segment(26,25,31,25);segment(31,25,31,10);
        segment(31,10,27,6);segment(15,9,10,17);segment(10,17,16,17);segment(16,17,11,25);
    }else if(slot==DrivePage){
        for(int i=0;i<33;i++){
            double a=2.49+.135*i,b=a+.135;
            screen.stroke(x+18+15*cos(a),y+19+15*sin(a),x+18+15*cos(b),y+19+15*sin(b),2,c);
        }
        segment(18,19,26,12);screen.disc(x+18,y+19,2.6,c);
        segment(11,28,25,28);
    }else icon(destinationIcon(slot),x,y,c);
}

// Render the directory in display pixels. The narrow surface keeps the same
// order and touch-free geometry without shrinking a picture of the wide one.
void directoryPage(const State& t){
    const bool small=t.compact();
    const int end=small?CW:W,margin=small?16:32,space=small?8:16;
    const int step=(end-2*margin+space)/4,w=step-space;
    const int selected=t.highlighted(),current=t.destinationIndex();
    const bool leaving=t.minimiseFocus&&!t.inShortcuts();
    const bool grid=!t.inShortcuts()&&!leaving;
    const int top=151,rh=76;
    static const char* const descriptions[PageCount]={
        "Range, charge and odometer", "Pressure and temperature at each wheel",
        "Cabin air, climate and seat heat", "Live power, energy recovery and trip data",
        "Route guidance and map", "Arrival, reserve and route summary",
        "Search postcodes, addresses and recent routes", "Nearby and along-route charge points",
        "Live pack power, voltage and cell temperatures", "Charge curve and time to target",
        "Forecast charge along the route", "Compare energy use across temperatures",
        "Set up Wayline Auto and check the connection", "BMW radio and YouTube Music",
        "Readings, display, maps, data sharing and help", "Read fault codes while parked"
    };
    for(int y=74;y<H;++y){
        double u=(y-74.)/(H-74.);
        rect(0,y,end,1,blend(skin(0x091f38),0x020c19,unsigned(255*ease(u))));
    }
    if(small)rect(CW,0,W-CW,H,0);
    const int fx=margin+motion.dx(step),fy=top+motion.dy(rh);
    if(grid)halo(fx+w/2,fy+34,step*4/5,160,skin(0x1166c8),94);
    for(int c=0;c<4;++c){
        int x=margin+c*step;
        bool active=(selected/4==c);
        icon(sectionIcons[c],x+11,95,active?accent:dim);
        text(x+60,122,small?3:5,active?white:dim,"%s",sections[c]);
        rect(x+12,138,w-24,1,skin(0x294660));
        for(int i=1;i<4&&c*4+i<t.pageCount();i++)rect(x+15,top+i*rh-5,w-30,1,skin(0x152f48));
    }
    if(grid)focusBand(fx,fy,w,67);
    // The small dot marks the page behind the directory.
    for(int pos=0;pos<t.pageCount();++pos){
        const int k=t.toSlot(pos);
        const int x=margin+pos/4*step,y=top+(pos%4)*rh;
        const bool on=grid&&k==selected;
        if(!small)directoryIcon(k,x+14,y+15,on?accent:k==current?mint:skin(0x86a7c9));
        text(x+(small?16:64),y+(small?41:43),small?2:4,on?white:k==current?mint:skin(0xd6e4f4),"%s",destinationName(k));
        const char* key=k==MapPage?"MAP":k==PlacesPage?"NAV":k==MusicPage?"MEDIA":k==LinkPage?"COM":nullptr;
        if(key){
            const int tag=width(key,12)+17,edge=x+w-(small?31:39);
            optic::key(edge-tag,y+18,tag,30,on);
            centre(edge-tag/2,y+39,12,on?accent:dim,key);
        }
        if(on){
            int ax=x+w-21;
            screen.stroke(ax-6,y+26,ax+1,y+33,2.4,accent);
            screen.stroke(ax+1,y+33,ax-6,y+40,2.4,accent);
        }else if(k==current)screen.disc(x+w-24,y+33,4.6,mint);
    }
    rect(margin+12,465,end-margin*2-24,1,skin(0x213954));
    // Releasing a managed `show` surface returns to Manager. This is an
    // actual controller target, not a pretend launcher for a sibling app.
    const int exitX=end-(small?250:339),exitWidth=small?231:304;
    if(leaving)focusBand(exitX,474,exitWidth,56);
    else optic::pane(exitX,474,exitWidth,56,15,skin(0x268fdb),3,.65);
    optic::key(exitX+16,486,small?72:81,32,leaving);
    centre(exitX+(small?52:56),508,12,white,"MENU");
    text(exitX+(small?100:117),511,small?2:4,white,"Minimise");
    if(leaving){
        text(margin+11,492,small?1:2,white,"NBT Manager    /    Choose Android Auto or press BACK for iDrive");
        text(margin+11,522,12,dim,"%s",t.service.alive&&t.enabled()?
             "Car readings continue in the service.":"Only the Wayline screen closes.");
    }else{
        if(!small)text(margin+14,490,1,white,"%s",descriptions[selected]);
        int y=small?510:523;
        cue(margin+14,y,Control::Turn,"Choose",12);
        cue(margin+145,y,Control::Press,"Open",12);
        if(t.inShortcuts())cue(margin+267,y,Control::Down,"All pages",12);
        else{
            cue(margin+267,y,Control::Right,"Group",12);
            cue(margin+391,y,Control::Up,"Top menu",12);
        }
        int key=exitX-(small?168:319);
        optic::key(key,484,86,36);
        centre(key+43,508,12,white,"OPTION");
        text(key+98,508,small?12:1,white,small?"Guide":"Control guide");
    }
    header(t);
}

void linkPage(const State& t){
    const int mode=t.demo?0:int(t.remote.available(t.book.utc));
    const bool music=t.linkReturn==Media,places=t.linkReturn==Places;
    const bool ready=mode>=2||(mode==1&&t.musicShown());
    directoryIcon(LinkPage,55,103,accent);
    text(111,134,6,white,"Wayline Auto");
    text(-787,132,1,accent,"Android phone");
    const char* steps[]={"In NBT Manager","On the phone, tap Pair Wayline",
        music?"Car link > YouTube Music":places?"Car link > Navigate from iDrive":"Car link > Car readings"};
    const char* hints[]={"Open Settings > Pair a phone and leave it open.",
                         "Join car Wi-Fi. Tap Request code and match the digits.",
                         music?"Set up track details, then tap Link YouTube Music.":
                         places?"Tap Start iDrive navigation. Keep mobile data on.":
                         t.sharing()?"On the phone, tap Read from iDrive.":
                         "Turn on Send car data here, then tap Read from iDrive."};
    for(int i=0;i<3;i++){
        const int y=183+i*100;
        screen.disc(80,y+14,21,mode>=3?0x0b5c56:skin(0x11427a));
        char num[]={char('1'+i),0};centre(80,y+22,3,white,num);
        text(127,y+12,5,white,"%s",steps[i]);
        text(128,y+47,2,dim,"%s",hints[i]);
        if(i<2)rect(127,y+67,659,1,skin(0x263e58));
    }
    text(56,509,1,accent,music?"Play music over BMW Bluetooth. Track details are optional.":
        !places?"For address search, open Car link > Navigate from iDrive.":
        t.localRoute()?"Offline routing ready. Use the phone for address search.":"On the phone, use Offline maps or Trip > Send to iDrive.");
    title(Mark::Link,"Connection");
    statusLine(221,Mark::Diagnostics,"Car readings",t.demo?"Demo":t.diagText());
    statusLine(274,Mark::Knob,"Dial controls",mode>=5?"Nav + traffic":mode>=3?"Navigation":mode==2?t.musicShown()?"Search + music":"Search":mode==1&&t.musicShown()?"Music only":"No session",ready?mint:dim);
    statusLine(327,Mark::Send,"Send car data",t.sharing()?"Sharing":"Off",t.sharing()?mint:dim);
    rule(354);
    rowLabel(Mark::Car,398,1,dim,"Local readings work without a phone.");
    rowLabel(Mark::Send,428,1,dim,"Pairing leaves car data sharing off.");
    cue(909,490,Control::Press,t.linkReturn>=0?"Return":t.demo?"Help":"Send car data",3);
}
