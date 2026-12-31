// A guide to the current page, including nested views. It never clicks the
// underlying selection. The driver can try a turn or jog here without risk.
namespace controls {
struct Actions {
    const char* turn="--";
    const char* push="Open";
    const char* left="Go back";
    const char* right="--";
    const char* up="Top menu";
    const char* down="--";
    explicit Actions(const State& t,bool underlying=false){
        if(t.inShortcuts()){
            turn="Choose tab";push=destinationName(t.highlighted());
            left="Return";
            right=t.quick+1==t.quickCount()?"--":"Next tab";
            down=t.directory?"All pages":"Return to page";
            return;
        }
        if(t.directory){
            turn="Choose a page";
            if(t.minimiseFocus){push="Minimise";left=right="All pages";return;}
            push=destinationName(t.highlighted());
            left="Close menu";right="Next group";
            down=t.toIndex(t.cursorPage)%4==3||t.toIndex(t.cursorPage)==t.pageCount()-1?"Minimise":"Next row";
            return;
        }
        if(!t.canStepBack())left="At start page";
        if(t.choices())turn="Choose action";
        if(t.carView.open){
            using V=vehicle3d::Inspector;
            left="Close 3D";turn=t.carView.view==V::Wheels?"Choose wheel":"Rotate car";
            push=right=down=t.carView.view==V::Body?"Show battery":t.carView.view==V::Pack?"Show tyres":"Show body";
            return;
        }
        switch(t.page){
        case Vehicle:push="Tyre readings";right="3D view";down=t.side?"Front view":"Side view";break;
        case Tyres:push="Vehicle";right="3D wheels";down=t.psi?"Use bar":"Use psi";break;
        case Drive:
            if(t.comparing()){
                turn="Preview layouts";push="Save layout";right=t.driveMap()?"Full screen":"Share with map";left=down="Cancel";break;
            }
            if(!t.tripView)turn="Graph duration";
            push=t.tripView?"Live power":"Trip figures";
            right=t.tripView?"Efficiency":!t.fullDrive()?"Charging":t.driveMap()?"Full screen":"Share with map";
            down=t.tripView?"Cabin":"Drive layouts";break;
        case Cabin:
            turn="Tilt cabin";push=t.doorView?"Climate":"Doors and boot";
            right="Drive";down=t.cabinView<12?"Top view":"Side view";break;
        case Overview:case Journey:
            if(t.mapZoomable()){turn="Zoom map";down="Zoom out";}
            if(t.page==Overview)down="Energy plan";
            push=t.mapZoomable()?(t.perspective()?"2D map":"3D map"):!t.book.active()?"Places":t.page==Overview?"Journey":
                !t.book.ready(t.now)?"Overview":t.chase?"2D map":"3D map";
            if(t.directRouting())push="Cancel route";
            else if(t.canRecalculate())push="Recalculate";
            if(t.demo&&!t.followingDemo())push=t.active().paused?"Play demo":"Pause demo";
            right=!t.book.active()&&!t.mapZoomable()?"Chargers":"Places";break;
        case Efficiency:
            turn=t.speedAxis()?"Speed band":"Outside air";push=right="Next chart";
            if(t.plot!=State::Contours)left="Contours";
            down=t.speedAxis()?"Dial outside air":"Dial speed";
            break;
        case Plan:push="Chargers";right="Overview";down="Edit reserve";break;
        case Battery:turn="Graph duration";push="Charging";right="3D battery";down="Graph duration";break;
        case Charge:
            push=t.chargeSummary?"Charge graph":t.hasSession()?"Session summary":"Charge settings";
            right="Battery";down=t.demo?"Edit reserve":"Edit target";break;
        case Places:{
            const auto& c=t.remote;
            if(t.routing()){turn=right=push="--";left="Cancel route";break;}
            turn="Choose";right="--";
            if(c.mode==Controls::Keyboard){
                turn="Choose character";push=c.alphabet()[c.cursor]=='\b'?"Delete last":"Add character";
                left="Return";right="Find matches";
                down=c.digits?"Letters":"Numbers";
            }else if(c.mode==Controls::Results||c.mode==Controls::Preview){
                bool map=c.mode==Controls::Preview;
                turn=map?"Zoom preview":"Choose a match";down=turn;
                push=t.choosingPin?"Find chargers":t.placeNeedsLink()?"Phone setup":
                    t.reviewOnly()?"Review on phone":t.localRoute()?"Offline route":"Calculate route";
                if(!map)right="Preview map";
                else if(c.local&&t.sites.count)right="Local chargers";
            }else if(c.mode==Controls::Offer){turn="--";push="Use this route";}
            else if(c.mode==Controls::Saved){push=t.book.entries[c.row].valid?"Route overview":"Phone setup";down=turn;}
            else{
                const char* actions[]={"Enter postcode","Enter a place","Use BMW pin","Saved routes","Chargers","End guidance"};
                push=actions[c.home];down=turn;
                if(c.home==Controls::End)right="--";
                else if(c.home!=Controls::FromBMW)right=push;
                else if(!t.car.hasDestination(t.now))push="No BMW pin";
                else if(t.placeNeedsLink())push="Phone setup";
            }
            break;
        }
        case Media:
            if(t.player.panel==Player::Sources){turn="Choose audio";push="Show controls";right="--";}
            else if(t.player.source==Player::Factory){turn=push=right="Audio controls";}
            else{
                turn="Choose control";right="Audio controls";
                push=!t.demo&&(!t.remote.musicReady(t.book.utc)||t.player.track.waiting(t.book.utc))?
                    "Phone setup":t.player.key==0?"Previous":t.player.key==1?"Play / pause":"Next track";
            }
            down=turn;break;
        case Chargers:
            if(t.count())turn="Next charger";
            right=t.canPick()?"Search postcode":!t.sites.count?"Map files":"Places";
            push=t.count()?t.stationAction():right;
            down=t.chargerAction();
            break;
        case Link:push=t.linkReturn>=0?"Return":t.demo?"Help":"EV sharing";
            right=t.demo?"Guide":"Map files";down=t.demo?"Reserve":"Data status";break;
        case Faults:
            turn=t.faults.unit<0?"Select unit":"Select code";down=turn;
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
                m==SpokenTurns?t.prefs.speech?"Mute turns":"Spoken turns":
                m==MusicSetting?t.musicShown()?"Hide music":"Show music":
                m==AutoViews?t.autoViews()?"Keep view":"Auto switch":
                m==Learn?t.learning().enabled?"Pause learning":"Learn and save":m==Forget?"Review reset":"Reload";
            right=!t.editing&&editable?"Edit":"--";
            if(t.parkedSetting()&&!t.parkedEntry()){push="Park first";right="--";}
            if(t.managed(m)){push="Set in Manager";right="--";}
            if(t.editing||t.resetArmed)left="Cancel";
            down=t.editing||t.demo?turn:"Next group";break;
        }
        }
        if(!underlying&&t.choosingAction()){
            if(t.choice==1)push=right;
            if(t.choice==2)push=down;
            left="Close actions";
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
// Same short action strip for every page with no scrollable content.
void actionStrip(const State& t){
    if(!t.choosingAction())return;
    const int edge=t.compact()?CW:W;
    const int y=424+int((1.-motion.actionOpen.value(t.now))*15);
    const int top=y-(t.compact()?38:94);
    for(int row=top;row<y;row++)
        screen.span(0,edge,row,0x061529,unsigned(255*ease(double(row-top)/(y-top-12))));
    for(int row=y;row<H;row++)
        rect(0,row,edge,1,blend(0x0c2644,0x030d1a,unsigned(255*ease((row-y)/90.))));
    rect(0,y,edge,1,0x31597b);
    controls::Actions a(t,true);
    const char* captions[]={a.push,a.right,a.down};
    const Control keys[]={Control::Press,Control::Right,Control::Down};
    const int n=t.choices();
    const int size=std::min((edge-60)/n,t.compact()?310:364);
    const int start=(edge-n*size)/2;
    int center=start+int(lround(size*motion.actionCursor.value(t.now)));
    focusBand(center+5,y+9,size-10,53);
    for(int i=0;i<n;++i){
        const bool active=i==t.choice;
        const int font=t.compact()?2:3;
        const int x=start+i*size;
        const int margin=std::max(20,(size-width(captions[i],font)-45)/2);
        glyph(keys[i],x+margin+14,y+35,active?white:blue);
        fit(x+margin+43,y+44,font,active?white:dim,size-margin-59,captions[i]);
    }
    int left=edge/2;
    cue(left-287,y+89,Control::Turn,"Choose");
    cue(left-78,y+89,Control::Press,"Select");
    cue(left+119,y+89,Control::Left,"Back");
    if(t.page==Overview||t.page==Journey)
        text(20,y-16,0,white,"~ OpenStreetMap contributors");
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
    if(t.musicShown())key(-1,101,"MEDIA",t.page==Media&&!t.directory&&!t.inShortcuts()?"Audio":"Music");
    key(0,101,"MENU",t.directory&&!t.inShortcuts()?"Minimise":"All pages");
    key(1,101,"MAP","Journey");
    key(-1,172,"COM","Phone link");
    key(1,172,"NAV","Places");
    key(-1,439,"BACK","Return");key(1,439,"OPTION",t.directory?"Guide":t.page==Options?"Close":t.page==Efficiency&&!t.demo?"Learning":"Settings");
    if(!small){
        centre(centreX,462,12,dim,"Hold OPTION");
        centre(centreX,487,12,blue,"Control guide");
    }
    const char* where=t.inShortcuts()?"Top menu":t.directory?"All pages":t.carView.open?"3D view":t.tripView?"Trip data":destinationName(t.destinationIndex());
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
