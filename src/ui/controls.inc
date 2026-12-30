// A guide to the current page, including nested views. It never clicks the
// underlying selection. The driver can try a turn or jog here without risk.
namespace controls {
struct Actions {
    const char* turn="Browse pages";
    const char* push="Open";
    const char* left="All pages";
    const char* right="Next group";
    const char* up="--";
    const char* down="--";
    void vertical(const char* v){up=down=v;}
    explicit Actions(const State& t){
        if(t.directory){
            if(t.minimiseFocus){turn="Choose a page";push="Minimise";left=right=up="All pages";return;}
            turn=t.inShortcuts()?"Choose shortcut":"Choose a page";
            push=destinationName(t.highlighted());
            if(t.inShortcuts()){left="Previous";right="Next";down="All pages";}
            else{left="Previous group";right="Next group";up=t.cursorPage%4?"Previous row":"Shortcuts";down=t.cursorPage%4==3?"Minimise":"Next row";}
            return;
        }
        if(t.leftReturns())left="Go back";
        if(t.carView.open){
            using V=vehicle3d::Inspector;
            left="Close 3D";turn=t.carView.view==V::Wheels?"Choose wheel":"Rotate car";
            push=right=down=t.carView.view==V::Body?"Show battery":t.carView.view==V::Pack?"Show tyres":"Show body";
            up=t.carView.view==V::Body?"Show tyres":t.carView.view==V::Pack?"Show body":"Show battery";
            return;
        }
        switch(t.page){
        case Vehicle:push="Tyre readings";right="3D view";vertical(t.side?"Front view":"Side view");break;
        case Tyres:push="Vehicle";right="3D wheels";vertical(t.psi?"Use bar":"Use psi");break;
        case Drive:
            if(!t.tripView)turn="Graph duration";
            push=t.tripView?"Live power":"Trip figures";
            right=t.tripView?"Live power":t.drivePack?"Show body":"Energy flow";vertical(push);break;
        case Cabin:
            turn="Tilt cabin";push=t.doorView?"Climate":"Doors and boot";
            right="Drive";up="Top view";down="Other side";break;
        case Overview:case Journey:
            if(t.mapZoomable()){turn="Zoom map";up="Zoom in";down="Zoom out";}
            if(t.page==Overview&&t.book.active())vertical("Journey");
            push=!t.book.active()?"Places":t.page==Overview?"Journey":
                !t.book.ready(t.now)?"Overview":t.chase?"2D map":"3D map";
            if(t.demo&&!t.followingDemo())push=t.active().paused?"Play demo":"Pause demo";
            right="Places";break;
        case Efficiency:
            turn=t.speedAxis()?"Speed band":"Outside air";push=right="Next chart";
            if(t.plot!=State::Bars)left="Previous chart";
            if(t.speedAxis()){up="Warmer air";down="Colder air";}else vertical("Speed band");
            break;
        case Plan:push=right="Chargers";up="Raise reserve";down="Lower reserve";break;
        case Battery:turn="Graph duration";push="Charging";right="3D battery";vertical("Graph duration");break;
        case Charge:
            push=t.chargeSummary?"Charge graph":t.hasSession()?"Session summary":"Charge settings";
            right="Battery";up=t.demo?"Raise reserve":"Raise target";down=t.demo?"Lower reserve":"Lower target";break;
        case Places:{
            const auto& c=t.remote;
            turn="Choose";right="--";
            if(c.mode==Controls::Keyboard){
                turn="Choose character";push="Add character";
                left=c.query[0]?"Delete":"Cancel entry";right="Find matches";
                up=c.digits?"Letters":"Numbers";down=c.postal?"Show matches":"Space";
            }else if(c.mode==Controls::Results||c.mode==Controls::Preview){
                bool map=c.mode==Controls::Preview;
                turn=map?"Zoom preview":"Choose a match";vertical(turn);
                push=t.choosingPin?"Find chargers":t.controlsReady()?"Review on phone":"Phone setup";
                if(!map)right="Preview map";
                else if(c.local&&t.sites.count)right="Local chargers";
            }else if(c.mode==Controls::Offer){turn="Browse pages";push="Use this route";}
            else if(c.mode==Controls::Saved){push=t.book.entries[c.row].valid?"Route overview":"Phone setup";vertical(turn);}
            else{
                const char* actions[]={"Enter postcode","Enter a place","Use BMW route","Saved routes","Chargers"};
                push=actions[c.home];vertical(turn);
                if(c.home!=Controls::FromBMW)right=push;
                else if(!t.car.hasDestination(t.now))push="No BMW route";
            }
            if(t.entryPaused()){turn="All pages";push="Park first";left="Cancel entry";right="All pages";vertical("--");}
            else if(!t.parkedEntry()&&!(c.mode==Controls::Home&&c.home==Controls::Nearby)){
                push="Park first";if(c.mode==Controls::Home||c.mode==Controls::Preview)right="--";
            }
            break;
        }
        case Media:
            if(t.player.panel==Player::Sources){turn="Choose audio";push="Show controls";right="--";}
            else if(t.player.source==Player::Factory){turn=push=right="Audio controls";}
            else{
                turn="Choose control";right="Audio controls";
                push=!t.demo&&(!t.remote.available(t.book.utc)||t.player.track.waiting(t.book.utc))?
                    "Phone setup":t.player.key==0?"Previous":t.player.key==1?"Play / pause":"Next track";
            }
            vertical(turn);break;
        case Chargers:
            if(t.count())turn="Next charger";
            right=t.canPick()?"Search postcode":!t.sites.count?"Map files":"Places";
            push=!t.count()?right:!t.parkedEntry()?"Park first":t.controlsReady()?"Review on phone":"Phone setup";
            up=t.phoneSite(0)&&!t.useLocal()?"Offline sites":"Change plug";
            down=t.phoneSite(0)?t.useLocal()?"Route sites":"Nearby":"Change plug";
            if(t.byPin){Geo pos;if(t.position(pos)&&!t.phoneSite(0))down="Near car";}
            break;
        case Link:push=t.linkReturn>=0?"Return":t.demo?"Help":"EV sharing";break;
        case Faults:
            turn=t.faults.unit<0?"Select unit":"Select code";vertical(turn);
            push=t.faults.busy()?"Stop scan":t.faults.unit<0&&t.faults.cursor?"Unit details":
                t.faults.unit>=0&&t.faults.detail?"Return to units":!t.demo&&!t.nativeActive()?"Car readings":
                t.parkedEntry()?"Read faults":"Park first";
            right=t.faults.unit<0&&t.faults.cursor&&!t.faults.busy()?"Unit details":"--";break;
        case Options:{
            int m=t.menu;
            bool editable=t.markerMenu()||t.cockpitMenu()||(t.demo?(m>=1&&m<=3):
                m==Reserve||m==Target||m==RouteSlot||m==Ambient||m==Layout||m==TyreUnits);
            turn=t.editing?"Adjust value":"Choose setting";
            push=t.guideMenu()?"Next help page":t.editing?"Save":t.resetArmed?"Confirm":editable?"Edit":
                t.demo?"Select":m==Diagnostics?t.fromPhone()?"Phone active":t.readingSwitch()?"Turn off":t.granted()&&t.car.connected?"Turn on":"Setup help":
                m==VerifyCDS?t.roadSensors()?"Car readings":"Verify level":
                m==ShareEV?t.sharing()?"Stop sharing":"Share EV data":
                m==PhoneBattery?t.fromPhone()?"Stop receiving":"Allow phone":
                m==Forget?"Review reset":"Reload";
            right=!t.editing&&editable?"Edit":"--";
            if(t.parkedSetting()&&!t.parkedEntry()){push="Park first";right="--";}
            if(t.editing||t.resetArmed)left="Cancel";
            vertical(t.editing||t.demo?turn:"Skip group");break;
        }
        }
    }
};
void button(int x,int y,int w,const char* name,const char* action){
    optic::key(x,y,w,59);
    centre(x+w/2,y+24,1,white,name);
    centre(x+w/2,y+47,12,blue,action);
}
void wheel(int x,int y,int active){
    const double pi=3.14159265359;
    halo(x,y,216,154,0x127ad4,109);
    screen.disc(x,y+9,111,0x020817);
    // One antialiased annulus. A radial reflection avoids the sawtooth
    // edges produced by fanning thick line segments around the rim.
    for(int j=-110;j<=110;j++)for(int i=-110;i<=110;i++){
        double r=sqrt(double(j*j+i*i));
        if(r>109.5)continue;
        double d=(i*.63-j*.776)/109.;
        double light=d*d;light*=light;light*=light;
        unsigned c=blend(0x071328,0x183654,unsigned(206*ease(r/94.)));
        if(r>86)c=blend(c,active==0?0x6ce6ff:0x406a8a,unsigned(255*ease(1.-fabs(r-88)/2.)));
        if(r>=90)c=r<92?0x456583:0x061325;
        if(r>100.5){
            double shine=limit(.08+.76*light+.17*ease(1.-fabs(r-103)/2.7),0.,1.);
            unsigned rim=blend(0x294967,0xf2fcff,unsigned(255*shine));
            c=blend(c,rim,unsigned(255*limit(std::min(r-100.5,109.-r),0.,1.)));
        }
        screen.pixel(x+i,y+j,c,unsigned(255*limit(109.5-r,0.,1.)));
    }
    for(int i=0;i<92;i++){
        double a=cos(i*pi/46.),b=sin(i*pi/46.);
        screen.stroke(x+94*a,y+94*b,x+99*a,y+99*b,1.6,0xb0d8ff,99);
    }
    int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
    Control keys[]={Control::Left,Control::Right,Control::Up,Control::Down};
    for(int i=0;i<4;i++){
        int cx=x+dx[i]*67,cy=y+dy[i]*67;
        if(active==i+2)halo(cx,cy,47,42,0x239cff,223);
        glyph(keys[i],cx,cy,active==i+2?white:blue);
    }
    if(active==1)halo(x,y-7,57,49,0x138eff,172);
    glyph(Control::Press,x,y-10,white);
    centre(x,y+25,1,white,"Press");
}
}
void controlsPage(const State& t){
    const bool small=t.compact();
    const int end=small?CW:W,centreX=small?246:399,panel=small?503:813;
    const int wing=small?143:189;
    if(small)rect(CW,0,W-CW,H,0);
    for(int y=75;y<H;y++)rect(0,y,end,1,blend(0x091f38,0x020c19,unsigned(255*ease((y-74.)/(H-74.)))));
    glass(18,86,panel-36,433,25);
    controls::wheel(centreX,295,t.controlFocus);
    auto key=[&](int dx,int y,const char* name,const char* action){
        controls::button(centreX+dx*wing-65,y,130,name,action);
    };
    key(-1,101,"MEDIA",t.page==Media&&!t.directory?"Audio":"Music");
    key(0,101,"MENU",t.directory?"Minimise":"All pages");
    key(1,101,"MAP","Journey");
    key(-1,172,"COM","Phone link");
    key(1,172,"NAV","Places");
    key(-1,439,"BACK","Return");key(1,439,"OPTION",t.directory?"Guide":t.page==Options?"Close":"Settings");
    if(!small){
        centre(centreX,462,12,dim,"Hold OPTION");
        centre(centreX,487,12,blue,"Control guide");
    }
    const char* where=t.directory?"All pages":t.carView.open?"3D view":t.tripView?"Trip data":destinationName(t.destinationIndex());
    text(panel+14,125,small?3:6,white,"%s",where);
    text(-(end-39),124,1,blue,"Actions");
    controls::Actions a(t);
    const char* labels[]={"Turn","Press","Left","Right","Up","Down"};
    const char* action[]={a.turn,a.push,a.left,a.right,a.up,a.down};
    focusBand(panel,144+motion.dy(60),end-panel-22,54);
    Control type[]={Control::Turn,Control::Press,Control::Left,Control::Right,Control::Up,Control::Down};
    for(int i=0;i<6;++i){
        int y=177+i*60;
        bool on=t.controlFocus==i;
        if(i&&!on)rect(panel+16,y-38,end-panel-65,1,0x1d344c);
        cue(panel+21,y+4,type[i],labels[i],small?1:2,on?white:dim);
        fit(-(end-44),y+4,small?2:4,on?white:0xd9efff,small?251:350,action[i]);
    }
    header(t);
}
