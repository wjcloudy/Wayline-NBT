const char* const names[]={"Car readings","Arrival reserve","Charge target","Stored routes",
    "Tyre pressure","Speed on chart","Screen layout","Map marker","Map files","Spoken turns","Music","Auto switching","Learn and save","Clear learning","Backup charge %","Send car data","Phone OBD",
    "Vehicle model","Start page","Power updates","Instruments","Charging price","Highlight style","Button finish","Control icons","Colour theme","How to use"};
const char* const modes[]={"Route","Arrival reserve","Playback speed","Scenario","Map marker","Restart demo","How to use","Vehicle model","Instruments","Colour theme","Control icons"};
const int settingsIcons[]={CarIcon,Flag,Plug,RouteIcon,CarIcon,Graph,Tiles,Nav,Pin,Nav,Music,Graph,Graph,Sliders,Cell,CarIcon,Cell,CarIcon,Tiles,Graph,Graph,Plug,Tiles,Sliders,Graph,Sliders,Tiles};
const int demoIcons[]={RouteIcon,Cell,Clock,CarIcon,Nav,Flag,Tiles,CarIcon,Graph,Sliders,Graph};
static_assert(sizeof(modes)/sizeof(*modes)==11&&sizeof(demoIcons)/sizeof(int)==11,"Demo settings rows");
static_assert(sizeof(names)/sizeof(*names)==SettingCount&&sizeof(settingsIcons)/sizeof(int)==SettingCount,"Settings rows");
const char* const focusNames[]={"Glacier","Prism","Halo","Clear"};
const char* const buttonNames[]={"Sapphire","Lens","Crystal","Clear"};
void settingLabel(const State& t,int i,char* dst,size_t size){
    if(i==t.cueRow()){snprintf(dst,size,"%s",t.prefs.rings?"Clear ring":"Frost");return;}
    if(i==t.themeRow()){snprintf(dst,size,"%s",t.prefs.ember?"Ember":"Ice blue");return;}
    if(i==t.instrumentRow()){snprintf(dst,size,"%s",t.prefs.wideInstruments?"A4   Panorama":"A1   Road");return;}
    if(i==(t.demo?7:int(VehicleModel))){snprintf(dst,size,"%s",t.prefs.carName());return;}
    if(i==(t.demo?6:int(Guide))){snprintf(dst,size,"%d / %d",t.guide+1,int(State::HelpPages));return;}
    if(t.demo){
        switch(i){
        case 0:snprintf(dst,size,"London to Oxford");break;
        case 1:snprintf(dst,size,"%d%%",t.reserve);break;
        case 2:snprintf(dst,size,"%dx",t.rate);break;
        case 3:snprintf(dst,size,"%s",cases[t.scenario]);break;
        case 4:snprintf(dst,size,"%s",t.showArrow()?"Arrow":t.prefs.carName());break;
        default:snprintf(dst,size,">");break;
        }
        return;
    }
    switch(i){
        case StartPage:snprintf(dst,size,"%s",t.startLabel());break;
        case FocusFinish:snprintf(dst,size,"%s",focusNames[t.prefs.focus]);break;
        case ButtonFinish:snprintf(dst,size,"%s",buttonNames[t.prefs.markers]);break;
        case PowerRate:snprintf(dst,size,"%s",rates[t.prefs.rate]);break;
        case Tariff:
            if(t.prefs.tariff)snprintf(dst,size,"%dp / kWh",t.prefs.tariff);
            else snprintf(dst,size,"Off");
            break;
        case VerifyCDS:snprintf(dst,size,"%s",t.roadSensors()?t.diagText():
            t.verifiedCDS?"Verified":t.menu==VerifyCDS&&t.resetArmed?"Confirm":"Off");break;
        case ShareEV:
        if(t.sharing())snprintf(dst,size,"Sharing");
        else snprintf(dst,size,"%s",t.relayAvailable()?"Off":"Unavailable");
        break;
        case PhoneBattery:snprintf(dst,size,"%s",!t.relayAvailable()?"Unavailable":!t.fromPhone()?"Off":t.sample.any?"Receiving":"Waiting");break;
        case Diagnostics:
            snprintf(dst,size,"%s",!t.roadSensors()||t.fromPhone()||!t.granted()||!t.car.connected||
                     t.readSettingError()||t.service.awaiting?t.diagText():t.readingSwitch()?"On":"Off");
            break;
        case Reserve:snprintf(dst,size,"%d%%",t.reserve);break;
        case Target:snprintf(dst,size,"%d%%",t.targetPct);break;
        case RouteSlot:snprintf(dst,size,"%s",t.book.preview&&!t.editing?(t.book.onboard?"Offline route":"iDrive route"):t.book.dismissedThrough&&!t.editing?"Free drive":t.slot<0?"Latest":t.book.entries[t.slot].name);break;
        case TyreUnits:snprintf(dst,size,"%s",t.psi?"psi":"bar");break;
        case Ambient:snprintf(dst,size,"%s",bands[t.band]);break;
        case Layout:snprintf(dst,size,t.layout?"Left 2/3":"Automatic");break;
        case MapMarker:snprintf(dst,size,"%s",t.showArrow()?"Arrow":t.prefs.carName());break;
        case MusicSetting:snprintf(dst,size,"%s",t.musicShown()?"On":"Off");break;
        case AutoViews:snprintf(dst,size,"%s",t.autoViews()?"On":"Off");break;
        case MapFiles:snprintf(dst,size,"Reload");break;
        case SpokenTurns:snprintf(dst,size,"%s",t.prefs.speech?"On":"Off");break;
        case Learn:snprintf(dst,size,"%s",t.service.attached&&!t.service.alive?"Connecting":
            t.service.awaiting?"Updating":t.learning().settingError?"Check storage":t.learning().enabled?"On":"Off");break;
        case Forget:snprintf(dst,size,t.menu==Forget&&t.resetArmed?"Confirm":"%.0f mi",t.climate.total());break;
    }
}
// A static layout preview in Setup. It must never start a Drive polling
// session or mix illustrative measurements into the live data path.
void instrumentPreview(bool wide){
    const int x=910,y=181;
    glass(x,y,430,155,14);
    halo(x+108,y+55,137,77,skin(0x1869b7),73);
    auto bar=[&](int l,int top,int w,unsigned c,int h=4){rect(x+l,y+top,w,h,c);};
    const unsigned steel=skin(0x47729a);
    for(int i=-23;i<23;i++){
        const double a=i*.097,b=a+.097;
        screen.stroke(x+54+32*sin(a),y+57-32*cos(a),x+54+32*sin(b),y+57-32*cos(b),3.6,
                      i>=0&&i<14?accent:i<0?skin(0x337374):steel);
    }
    bar(40,54,28,white,7);bar(46,68,16,steel);
    const int tyres=wide?304:127;
    for(int i=0;i<4;i++){
        const int u=tyres+(i%2)*53,v=24+(i/2)*34;
        bar(u,v,25,white,6);bar(u,v+12,20,accent);
    }
    const int speed=wide?192:283;
    bar(speed,34,48,white,17);bar(speed+9,59,30,steel);
    if(wide){
        bar(112,29,34,steel);bar(112,40,25,white,6);
        bar(112,61,34,steel);bar(112,72,24,accent,6);
        for(int i=0;i<5;i++)bar(30+i*80,132,45,i==4?mint:white,5);
    }else{
        bar(254,14,1,steel,127);
        for(int i=0;i<2;i++)bar(362,27+26*i,43,i?white:accent,6);
        for(int i=0;i<3;i++)bar(279+46*i,85,32,steel);
        for(int i=0;i<2;i++){
            bar(279,108+i*19,52,steel);
            bar(360,108+i*19,45,i?mint:white,6);
        }
    }
    const int len=wide?388:212;
    const int trace[]={7,12,7,0,2,9,14,12,5,3,6,13,18,10,1,-2,-7,-3,3,7,9};
    const int floor=y+(wide?108:119);
    screen.stroke(x+21,floor,x+21+len,floor,1,steel);
    for(int i=0;i<20;i++)
        screen.stroke(x+21+i*len/20.,floor-trace[i],x+21+(i+1)*len/20.,floor-trace[i+1],2.7,
                      trace[i]+trace[i+1]<0?mint:accent);
}
// The compact footer and the control guide must describe the same press.
const char* settingPress(const State& t){
    if(t.guideMenu())return "Next tip";
    if(t.editing)return !t.demo&&t.menu==RouteSlot?"Load route":"Save";
    if(t.demo)return t.menu==0?"Open map":t.menu==5?"Restart":"Edit";
    if(t.managed(t.menu))return "Set in Manager";
    if(t.parkedSetting()&&!t.parkedEntry())return "Park first";
    if(t.resetArmed)return "Confirm";
    switch(t.menu){
        case Diagnostics:
            if(t.inputHelp)return "Return";
            if(t.fromPhone())return "Phone OBD on";
            if(t.service.awaiting)return "Updating";
            if(t.readingSwitch())return "Turn off";
            if(!t.granted()||!t.car.connected)return "Setup help";
            return !t.roadSensors()&&!t.parkedEntry()?"Park first":"Turn on";
        case ShareEV:
            if(!t.relayAvailable())return "No connection";
            if(t.fromPhone())return "Phone OBD on";
            return t.sharing()?"Stop sharing":t.parkedEntry()?"Share car data":"Park first";
        case PhoneBattery:
            if(!t.relayAvailable())return "No connection";
            if(t.sharing())return "Sharing on";
            if(t.readingSwitch())return "Car reader on";
            return t.fromPhone()?"Stop receiving":t.parkedEntry()?"Use phone OBD":"Park first";
        case VerifyCDS:
            if(t.roadSensors())return "Car readings";
            if(t.verifiedCDS)return "Stop using";
            if(!std::isfinite(t.car.value(Car::Reported,t.now)))return "No reading";
            return t.parkedEntry()?"Check level":"Park first";
        case MapFiles:return "Reload";
        case SpokenTurns:return t.prefs.speech?"Mute turns":"Spoken turns";
        case MusicSetting:return t.musicShown()?"Hide Music":"Show Music";
        case AutoViews:return t.autoViews()?"Keep page":"Auto switch";
        case Learn:return t.learning().enabled?"Pause learning":"Learn and save";
        case Forget:return "Review reset";
        case RouteSlot:return "Choose route";
        default:return "Edit";
    }
}
// The compact display has room for a short explanation beneath the controls.
const char* settingPurpose(const State& t){
    if(t.demo)return "Demo data only. BACK returns to the previous page.";
    if(t.managed(t.menu))return "Select 'app' for this setting in NBT Manager to change it here.";
    if(t.menu==VerifyCDS&&!t.roadSensors())return "Check the backup percentage against the dashboard at several charge levels.";
    if(t.menu==ShareEV&&t.sharing())return "All paired Manager phones can read battery and tyre data.";
    if(t.menu==Forget&&t.resetArmed)return "Clears learned efficiency at every speed and temperature. BACK cancels.";
    static const char* const help[]={
        "Starts with fresh speed data. Sharing with the phone is separate.",
        "Charge you want left when you reach your destination.",
        "Used to estimate charging time. The car still controls charging.",
        "Latest uses the newest phone route. Choose a saved route to load it.",
        "Choose bar or psi for all four tyres.",
        "Speed to show on the Efficiency chart when parked.",
        "Automatic fits the screen. Left two thirds leaves room for a widget.",
        "Choose the arrow or the car for the map and lane view.",
        "Check the map date after sending files from the phone.",
        "Play turn directions for routes in Wayline on iDrive.",
        "Hide the Music page and MEDIA shortcut without stopping playback.",
        "Only Drive and Charging switch when you charge or move off.",
        "Save efficiency by speed and outside temperature on iDrive.",
        "Clear the saved speed and temperature history. You will be asked twice.",
        "See when each value last arrived from the car.",
        "Share battery and tyre data with all paired Manager phones.",
        "For a separate OBD adapter app. Leave off for Wayline Auto.",
        "Choose the i3 or i3s shown in Wayline.",
        "Page to open when Wayline starts.",
        "How often Wayline asks for battery power. Actual rates vary.",
        "In Drive, jog right to switch between the map and instruments.",
        "Price per kWh added to the battery. Set zero to hide cost.",
        "Highlight for the selected row in menus.",
        "Finish for the labelled MENU, NAV and OPTION buttons.",
        "Choose Frost or Clear ring for the controller symbols.",
        "Ice blue or Ember changes the whole app, including the map.",
        "Press for the next tip. BACK returns to Settings."
    };
    static_assert(sizeof(help)/sizeof(*help)==SettingCount,"One explanation for each setting");
    return help[t.menu];
}
void settings(State& t){
    const auto* labels=t.demo?modes:names;
    const int* syms=t.demo?demoIcons:settingsIcons;
    int top=std::min(t.rows()-5,std::max(0,t.menu-2));
    focusBand(43,101+motion.dy(82),748,67,t.editing);
    for(int i=top;i<top+5;i++){
        int y=101+82*(i-top);
        bool selected=t.menu==i;
        if(!selected&&i!=top+4)rect(65,y+72,714,1,skin(0x2f4661));
        if(!t.demo&&i==SpokenTurns)mark(Mark::Voice,75,y+14,selected?accent:dim,true);
        else icon(syms[i],75,y+14,selected?accent:dim);
        text(136,y+43,4,white,"%s",t.roadSensors()&&i==VerifyCDS?"Data status":labels[i]);
        char tmp[90]={},label[93]={};settingLabel(t,i,tmp,sizeof tmp);cut(label,sizeof label,tmp,3,261);
        if(selected&&t.editing)glyph(Control::Turn,731-width(label,3),y+34,mint);
        text(-759,y+43,3,selected?accent:dim,"%s",label);
    }
    if(t.rows()>5){
        if(!t.compact()){
            if(t.editing){
                cue(55,522,Control::Turn,"Adjust");
                cue(259,522,Control::Press,"Save");
                cue(460,522,Control::Left,"Cancel");
            }else{
                cue(55,522,Control::Turn,"Browse");
                cue(248,522,Control::Down,t.demo?"Next row":"Next group");
                text(421,522,12,dim,"Hold OPTION for the guide");
            }
            text(-760,522,1,dim,"%d  /  %d",t.menu+1,t.rows());
        }
        rect(810,106,2,387,skin(0x213a56));
        rect(810,106+top*387/t.rows(),2,387*5/t.rows(),accent);
    }
    title(!t.demo&&t.menu==SpokenTurns?Mark::Voice:symbol(syms[t.menu]),t.roadSensors()&&t.menu==VerifyCDS?"Data status":labels[t.menu]);
    const char* hintLine=t.editing?"Turn to adjust. Press to save.":"Press to change. BACK returns.";
    if(t.guideMenu()){
        static const char* const help[State::HelpPages][6]={
            {"Top menu","Jog up to reach the menu.","Turn to choose. Press to open.","Turn left past Car for All pages.","Jog down or BACK to return.","Press MENU twice to minimise."},
            {"Journey","MAP opens Journey.","Press to switch 3D and north up.","Turn to zoom. Jog right for Places.","MENU opens All pages.","OPTION changes the map marker."},
            {"Destinations","NAV opens Places.","Turn and press to type.","Jog down for ABC or 123.","Delete is before A or 0.","Jog right to search or preview."},
            {"Vehicle","Jog down to change the view.","Press to see tyre readings.","On Tyres, jog down for bar or psi.","On Battery, press for Charging.","Turn on Car readings in Settings."},
            {"Phone link","On the phone, tap Pair car.","Match the code in NBT Manager.","Here, choose Send car data.","On the phone, open Car link.","Car readings > Read from iDrive."},
            {"Drive","Jog right for Map or Instruments.","On the map, turn to zoom.","On dials, turn for power history.","Press for Trip. Jog down for layout.","Peak marks last 60 seconds."},
            {"Efficiency","Press to change the chart.","Turn to compare temperatures.","Jog down to select speed instead.","Mint is live. White is your pick.","OPTION opens Learn and save."},
            {"Controller","Turn to select. Press to open.","Turn to see available actions.","Jog left or press BACK to return.","OPTION opens page settings.","Hold OPTION for the control guide."},
            {"Map updates","Park and keep iDrive awake.","On your phone, tap Offline maps.","Choose the ZIP and optional WLG.","Tap Send to iDrive.","Check the date under Map files."},
            {"Touchpad test","Park, then draw on the controller.","Watch the counters below.","Touch gestures are off.","Other inputs may count too.","No strokes are saved."},
            {"Map data","~ OpenStreetMap contributors","openstreetmap.org/copyright","GB postcodes contain OS, Royal Mail","and National Statistics data ~ 2026.","See Maps.md for full credits."}
        };
        const auto& tip=help[t.guide];
        rowLabel(Mark::Info,204,4,accent,"%s",tip[0]);
        for(int j=1;j<=5;j++)fit(948,210+j*33,1,white,393,tip[j]);
        if(t.guide==State::HelpPages-2){
            if(t.radio.fd<0)hintLine="No controller signal available";
            else{
                rowLabel(Mark::Data,451,2,accent,"C41   %u       C4C   %u",t.radio.pad41,t.radio.pad4c);
                hintLine="";
            }
        }else hintLine="Press for the next page.";
        rowLabel(Mark::Info,498,12,accent,"NBT   /   0.5.11   /   %d of %d",t.guide+1,int(State::HelpPages));
    }else if(t.cueMenu()){
        text(910,216,6,white,"%s",t.prefs.rings?"Clear ring":"Frost");
        cue(911,271,Control::Turn,"Turn",2);
        cue(1058,271,Control::Press,"Press",2);
        cue(1206,271,Control::Left,"Back",2);
        cue(911,340,Control::Up,"Menu",2);
        cue(1058,340,Control::Right,"Right",2);
        cue(1206,340,Control::Down,"Down",2);
        hintLine=t.editing?"Turn to preview. Press to save.":"Press to compare icons.";
        rowLabel(Mark::Info,498,12,t.saveFailed?amber:dim,t.saveFailed?"Settings could not be saved":"Also changes the control guide.");
    }else if(t.themeMenu()){
        text(910,222,6,white,"%s",t.prefs.ember?"Ember":"Ice blue");
        focusBand(906,256,430,68);
        cue(929,299,Control::Turn,"Preview",3);
        cue(1142,299,Control::Press,"Save",3);
        rowLabel(Mark::Screen,371,2,dim,t.prefs.ember?"Orange controls and red roads":"Blue controls and road colours");
        hintLine=t.editing?"Turn to preview. Press to save.":"Press to compare colours.";
        rowLabel(Mark::Info,498,12,t.saveFailed?amber:dim,t.saveFailed?"Settings could not be saved":"Changes all Wayline pages on iDrive.");
    }else if(t.instrumentMenu()){
        instrumentPreview(t.prefs.wideInstruments);
        centre(1125,373,3,white,t.prefs.wideInstruments?"A4   /   Panorama":"A1   /   Road");
        hintLine=t.compact()?(t.prefs.wideInstruments?"Speed in the centre, wider graph.":"Speed and trip data on the right."):
            t.editing?"Turn to compare. Press to save.":"Press to compare layouts.";
        rowLabel(Mark::Info,498,12,t.saveFailed?amber:dim,t.saveFailed?"Settings could not be saved":"In Drive, jog right to swap views.");
    }else if(t.modelMenu()){
        halo(1125,270,217,100,skin(0x2369bf),135);
        if(!bodyModel.preview(screen,931,167))centre(1123,267,3,dim,"Preview unavailable");
        centre(1124,375,2,accent,t.prefs.sport?"i3s   /   Double spokes   /   Wide arches":"i3   /   Five-spoke alloys");
        hintLine=t.editing?"Turn to compare. Press to save.":"Press to compare the two cars.";
        rowLabel(Mark::Warning,498,12,t.saveFailed?amber:dim,t.saveFailed?"Settings could not be saved":"Only changes the pictures in Wayline.");
    }else if(t.markerMenu()){
        for(int i=0;i<2;i++){
            bool on=t.showArrow()==bool(i);
            int x=908+223*i,mid=x+102;
            if(on){
                halo(mid,263,122,104,skin(0x0b84fb),106);
                activeLine(x+41,348,123);
            }
            if(i){
                halo(mid,283,75,18,skin(0x02152a),194);
                road::arrowMarker(screen,mid,247,0,-1,.92);
            }else road::projectedCar(roadCars[t.prefs.sport][0],mid,283);
            centre(mid,328,3,on?white:dim,i?"Arrow":t.prefs.carName());
        }
        text(908,386,1,dim,"Shown on the map and lane view");
        hintLine=t.editing?"Turn to choose. Press to save.":"Press to change your marker.";
        if(t.editing)text(910,498,12,accent,"BACK cancels");
        else if(t.saveFailed)rowLabel(Mark::Warning,498,12,amber,"Unable to save settings");
    }else if(t.demo){
        switch(t.menu){
            case 0:rowLabel(Mark::Goal,237,7,white,"London to Oxford");
                rowLabel(Mark::Road,296,4,dim,"54.2 mi via M40");hintLine="Press to open Journey.";break;
            case 1:metric(t.reserve,"%");
                stat(360,Mark::Range,"Equivalent range",t.capacity()*t.efficiency()*t.reserve/100,0," mi",accent);break;
            case 2:metric(t.rate,"x");break;
            case 3:text(910,250,8,white,"%s",cases[t.scenario]);
                rowLabel(Mark::Data,312,4,dim,"Simulated readings");break;
            case 5:text(910,240,6,white,"Reset elapsed time");
                rowLabel(Mark::Settings,296,2,dim,"Keeps the selected reserve.");hintLine="Press to restart.";break;
        }
    }else switch(t.menu){
        case FocusFinish:case ButtonFinish:{
            const bool focus=t.menu==FocusFinish;
            text(910,221,6,white,"%s",focus?focusNames[t.prefs.focus]:buttonNames[t.prefs.markers]);
            if(focus){
                focusBand(906,259,433,67);
                cue(930,300,Control::Turn,"Preview",3);
                cue(1140,300,Control::Press,"Save",3);
            }else{
                const char* keys[]={"MENU","NAV","OPTION"};
                for(int i=0;i<3;i++){
                    optic::key(910+i*146,262,134,60);
                    centre(977+i*146,301,3,white,keys[i]);
                }
            }
            cue(930,373,Control::Left,"Cancel",2,dim);
            rowLabel(Mark::Screen,499,1,dim,focus?"Highlights the selected row.":"Style for MENU, NAV and OPTION.");
            hintLine=t.editing?"Press to save. BACK cancels.":"Press to compare finishes.";
            break;
        }
        case StartPage:
            text(910,240,7,white,"%s",t.startLabel());
            rowLabel(Mark::Refresh,300,2,dim,"First page when Wayline starts.");
            rowLabel(Mark::Menu,345,2,dim,t.editing?"Jog left to cancel.":"Press MENU to see all pages.");
            break;
        case PowerRate:{
            const auto& h=t.health;
            const bool active=t.nativeActive(),live=active&&t.sample.powerAt&&t.now>=t.sample.powerAt;
            const bool waiting=active&&h.last&&t.now>h.last+5500;
            rowLabel(Mark::Refresh,211,6,white,"%s",rates[t.prefs.rate]);
            text(-1342,210,2,accent,"%s target",t.prefs.rate==2?"3-4 Hz":t.prefs.rate==1?"1 Hz":"0.5 Hz");
            const double seconds=t.sessions.period(t.now),speed=t.speedRate.hz(t.now);
            rowLabel(Mark::Power,254,2,dim,"Power");
            if(t.fromPhone())text(-1342,254,2,accent,"Phone");
            else if(live&&seconds>0&&t.now-t.sample.powerAt<6000)
                text(-1342,254,2,mint,"%.2f Hz   /   %s",1./seconds,h.combined?"Paired":"Separate");
            else text(-1342,254,2,dim,active?"Waiting for readings":"Inactive");
            rowLabel(Mark::Speed,295,2,dim,"Speed");
            const char* source=t.broadcastSpeed()?"MOST":t.speedRate.assisted(t.now)?"CDS + cluster":"CDS";
            if(std::isfinite(speed))text(-1342,295,2,accent,"%.1f Hz   /   %s",speed,source);
            else text(-1342,295,2,dim,std::isfinite(t.kph())?"Measuring":"No signal");
            rowLabel(Mark::Time,336,2,dim,"Power reading");
            if(live)text(-1342,336,3,mint,"%.1f s ago",(t.now-t.sample.powerAt)*.001);
            else fit(-1342,336,2,active?amber:white,242,t.diagText());
            rowLabel(Mark::Warning,377,2,dim,"Last issue");
            fit(-1342,377,2,h.issueAt?amber:white,252,h.reason());
            if(!t.editing)hintLine="Press to change the update rate.";
            if(t.fromPhone())rowLabel(Mark::Phone,498,12,accent,"Only changes the car reader.");
            else{
                rowLabel(Mark::History,498,1,dim,"Gaps over 5.5 s");
                const unsigned gaps=h.gaps+waiting;
                if(waiting||h.gap)text(-1342,498,1,waiting?amber:accent,"%u   /   %s %.1f s",
                                       gaps,waiting?"Now":"Last",.001*(waiting?t.now-h.last:h.gap));
                else text(-1342,498,1,accent,"%u",gaps);
            }
            break;
        }
        case Tariff:
            if(t.prefs.tariff)metric(t.prefs.tariff,"p/kWh",0,9);
            else text(910,250,8,white,"Off");
            rowLabel(Mark::Energy,334,2,dim,"Price per kWh added to the car.");
            rowLabel(Mark::Info,371,1,dim,"Excludes charging losses and fees.");
            rowLabel(Mark::Knob,498,12,dim,"Set to zero to hide the cost.");
            break;
        case VerifyCDS:{
            if(t.roadSensors()){
                auto age=[&](int y,Mark shape,const char* name,uint64_t at){
                    legend(y,shape,name,225);
                    if(!at||at>t.now)text(-1344,y,3,dim,"Waiting");
                    else if(t.now-at<1000)text(-1344,y,3,mint,"Now");
                    else text(-1344,y,3,white,"%u s ago",unsigned((t.now-at)/1000));
                };
                age(210,Mark::Charge,"Charge",t.sample.levelAt);
                age(253,Mark::Power,"Power",t.sample.powerAt);
                age(296,Mark::Heat,"Battery temperature",t.sample.tempAt);
                age(339,Mark::Voltage,"Cell voltages",t.sample.cellAt);
                unsigned wheels=0;
                for(const auto& tyre:t.sample.tyres)
                    if(std::isfinite(tyre.bar)||std::isfinite(tyre.degrees))++wheels;
                rowLabel(Mark::Wheels,378,2,dim,"Tyre readings");
                text(-1344,378,3,wheels==4?mint:white,"%u / 4",wheels);
                hintLine="Press to go to Car readings.";
                rowLabel(Mark::Connection,496,12,accent,t.fromPhone()?"Readings from phone":t.service.attached&&t.service.alive?
                    "Manager service running":"While Wayline is open");
                break;
            }
            double v=t.car.value(Car::Reported,t.now);
            metric(v,"%",1,9);
            rowLabel(Mark::Warning,337,2,dim,"Check this against the dashboard");
            text(948,373,2,dim,"at several levels before using it.");
            hintLine=t.verifiedCDS?"Press to stop using this value.":
                !std::isfinite(v)?"No backup percentage available.":!t.parkedEntry()?"Park and wait for speed data.":
                t.resetArmed?"Press again to confirm the match.":"Press if the readings agree.";
            rowLabel(Mark::Data,498,12,t.verifiedCDS?mint:accent,t.verifiedCDS?"Used only if the battery signal drops.":"Ignored in range estimates.");
            break;
        }
        case ShareEV:
            rowLabel(Mark::Phone,217,6,t.sharing()?accent:white,t.sharing()?"Sharing car data":"Wayline Auto");
            text(910,265,2,dim,"All phones paired in Manager");
            text(910,300,2,dim,"can read battery and tyre data.");
            text(910,335,2,t.sharing()?mint:dim,"No timer. Stop here or end service.");
            rowLabel(Mark::Lock,371,1,dim,"Location and vehicle ID stay private.");
            hintLine=!t.relayAvailable()?"Check Companion in NBT Manager.":t.fromPhone()?"Turn off Phone OBD first.":
                t.sharing()?"Press to stop sharing.":!t.parkedEntry()?"Park and wait for speed data.":"Press to share car readings.";
            rowLabel(Mark::Diagnostics,496,12,accent,t.nativeActive()?"Uses the car battery controller.":"Turn on Car readings for battery data.");
            break;
        case PhoneBattery:
            rowLabel(Mark::Phone,217,6,t.fromPhone()?accent:white,t.fromPhone()?t.sample.any?"Receiving":"Waiting for OBD":"Phone OBD");
            text(910,268,2,dim,"Requires a separate OBD app");
            text(910,307,2,dim,"with a Bluetooth adapter.");
            rowLabel(Mark::Info,346,2,dim,"Leave off for the i3 car link.");
            hintLine=!t.relayAvailable()?"Check Companion in NBT Manager.":t.sharing()?"Stop sending car data first.":(t.nativeActive()||t.automatic())?"Stop car readings first.":
                t.fromPhone()?"Press to stop phone readings.":!t.parkedEntry()?"Park and wait for speed data.":"Press to use OBD for this session.";
            rowLabel(Mark::Wheels,498,12,accent,"Battery only. Tyres are unavailable.");
            break;
        case Diagnostics:
            if(t.inputHelp&&(!t.granted()||!t.car.connected)){
                text(910,216,5,white,"In NBT Manager");
                text(910,272,2,dim,"1   Open Wayline permissions.");
                fit(910,313,2,dim,433,"2   Allow Car data and Diagnostics.");
                text(910,354,2,dim,"3   Reopen Wayline while parked.");
                hintLine="Press or BACK to return.";
            }else{
                fit(908,219,6,t.readSettingError()?amber:t.enabled()?mint:white,433,t.diagText());
                if(t.readSettingError()){
                    rowLabel(Mark::Files,270,2,amber,"Check storage in Manager.");
                    text(910,312,2,dim,"The setting was not saved.");
                    text(910,349,2,dim,"Check again after restarting.");
                }else{
                    rowLabel(Mark::Refresh,270,2,dim,!t.granted()||!t.car.connected?"Check NBT Manager permissions.":t.automatic()?"Starts automatically each trip.":t.enabled()?"Active until Wayline closes.":"Stays off until you turn it on.");
                    rowLabel(Mark::Speed,312,2,dim,t.automatic()?"Waits for fresh speed data.":"Close other diagnostic tools.");
                    rowLabel(Mark::Phone,349,2,dim,t.sharing()?"Sharing with paired phones.":"Phone sharing is off.");
                }
                hintLine=t.fromPhone()?"Turn off Phone OBD first.":!t.granted()||!t.car.connected?"Press for setup instructions.":
                    t.readingSwitch()?"Press to turn off for all trips.":"Press to turn on for every trip.";
            }
            break;
        case Reserve:case Target:
            metric(t.menu==Reserve?t.reserve:t.targetPct,"%");
            rowLabel(Mark::Goal,331,2,dim,t.menu==Reserve?"Charge to keep on arrival.":"Target for charging estimates.");
            rowLabel(Mark::Info,371,1,dim,t.menu==Reserve?"Used for the route range estimate.":"The car still controls charging.");break;
        case RouteSlot:
            for(int i=0;i<3;i++){
                mark(Mark::Route,909,208+59*i,i==t.book.selected?accent:dim);
                text(948,232+59*i,3,accent,"%d",i+1);
                fit(982,232+59*i,3,i==t.book.selected?white:dim,358,t.book.entries[i].valid?t.book.entries[i].name:"Empty");
            }
            rowLabel(Mark::Phone,498,1,accent,"Latest follows the newest phone route.");
            hintLine=t.editing?"Turn to choose. Press to load.":t.book.dismissedThrough?"Select Latest to resume guidance.":"Press to choose a route.";break;
        case TyreUnits:text(910,246,13,white,t.psi?"psi":"bar");
            rowLabel(Mark::Wheels,313,2,dim,"Units for all four tyre pressures.");break;
        case Ambient:text(910,245,7,white,"%s",bands[t.band]);
            rowLabel(Mark::Speed,305,2,dim,"Speed shown when parked.");
            rowLabel(Mark::Study,342,2,dim,"Used on the Efficiency chart.");break;
        case Layout:text(910,239,7,white,t.compact()?"Compact":"Wide");
            rowLabel(Mark::Screen,298,2,dim,"Auto fits the available space.");
            rowLabel(Mark::Layers,336,2,dim,"Left 2/3 leaves room for a widget.");break;
        case MapFiles:{
            bool invalid=false;
            const atlas::Region* area=nullptr;
            unsigned date=t.painter.date(invalid,&area);
            if(date)rowLabel(Mark::Date,230,5,white,"%s   %02u / %02u / %04u",area->code,date%100,date/100%100,date/10000);
            else rowLabel(Mark::Map,230,5,dim,"No map installed");
            rowLabel(Mark::Station,279,2,dim,"%u charger location%s",t.sites.count,t.sites.count==1?"":"s");
            if(date&&!area->uk())rowLabel(Mark::Location,319,2,dim,"%s   /   Keep %s",area->name,area->left?"left":"right");
            else rowLabel(Mark::Location,319,2,dim,"%u GB postcodes",t.postcodes.count);
            if(invalid||t.sites.rejected||t.postcodes.rejected)rowLabel(Mark::Warning,364,2,amber,"Map files failed validation");
            else if(t.hasGraph()){
                unsigned d=t.planner.info.date;
                rowLabel(Mark::Road,364,2,mint,"Offline roads   %02u / %02u / %04u",d%100,d/100%100,d/10000);
            }else rowLabel(Mark::Road,364,2,t.planner.installed==offline::Bad?amber:accent,
                 t.planner.installed==offline::Bad?"Check the routing area and date":"Add uk.wlg for offline routes");
            rowLabel(Mark::Layers,405,1,white,"Maps %u MiB   /   Manager cap 1536 MiB",
                     unsigned((t.mapBytes()+1048575)/1048576));
            rowLabel(Mark::Source,496,1,accent,"Routing   /   %s",t.manager.source==State::Manager::Offline?"Offline only":
                t.manager.source==State::Manager::Phone?"Phone only":"Phone first");
            hintLine="Press to check for new files now.";break;
        }
        case SpokenTurns:
            statusLine(219,Mark::Voice,"English (UK)",t.prefs.speech?"On":"Off",t.prefs.speech?mint:dim);
            legend(270,Mark::RouteOn,"Turn prompts for Wayline routes",390,2);
            legend(320,Mark::Sound,"May interrupt radio or music",390,2);
            legend(366,t.voiceFailed?Mark::Warning:Mark::Info,
                t.voiceFailed?"Audio output unavailable":t.saveFailed?"Unable to save settings":"Plays while Wayline is open",390,1,
                t.voiceFailed||t.saveFailed?amber:dim);
            hintLine=t.prefs.speech?"Press to mute spoken turns.":t.parkedEntry()?
                "Press to turn on and hear a sample.":"Press to turn on spoken turns.";
            break;
        case AutoViews:
            text(910,218,6,white,"Drive and Charging");
            text(910,269,2,dim,"When the car starts charging,");
            text(910,309,2,dim,"switch from Drive to Charging.");
            rowLabel(Mark::Menu,349,2,dim,"Other pages stay open.");
            hintLine=t.autoViews()?"Press to keep your chosen page.":"Press to switch automatically.";
            rowLabel(Mark::Refresh,498,1,t.saveFailed?amber:accent,t.saveFailed?"Unable to save settings":"Returns to Drive when you move off.");
            break;
        case MusicSetting:
            text(910,218,6,white,"Music controls");
            text(910,269,2,dim,"Show the Music page, its tab");
            text(910,309,2,dim,"and MEDIA shortcut in Wayline.");
            rowLabel(Mark::Sound,349,2,dim,"Playback continues if hidden.");
            hintLine=t.musicShown()?"Press to hide music and controls.":"Press to enable music controls.";
            rowLabel(Mark::Phone,498,1,t.saveFailed?amber:accent,t.saveFailed?"Unable to save settings":"Link YouTube Music on the phone.");
            break;
        case Learn:{
            const auto& l=t.learning();
            const bool waiting=t.service.attached&&(!t.service.alive||t.service.awaiting);
            const bool problem=l.settingError||l.saveError;
            const char* desc=waiting?"Connecting":problem?"Check storage":!l.enabled?"Paused":
                !t.enabled()?t.automatic()?"Waiting for speed":"No readings":
                !std::isfinite(t.kph())?"Waiting for speed":!std::isfinite(t.air())?"Waiting for temp":
                !std::isfinite(t.sample.pack.kw())?"Waiting for power":
                FineGrid::band(t.kph()/1.609344)<0?"Outside chart":"Recording";
            rowLabel(Mark::Study,219,6,problem?amber:!strcmp(desc,"Recording")?mint:white,"%s",desc);
            rowLabel(Mark::Study,270,2,dim,"By speed and outside temperature");
            rowLabel(Mark::Trip,312,2,dim,"%.1f mi   /   5 mph and 2\177C bands",t.climate.fine.total());
            rowLabel(Mark::Save,355,2,dim,problem?"Check the saved setting on restart.":!l.enabled?"Your saved history is kept.":
                !t.enabled()&&!t.automatic()?"Turn on Car readings to start.":"Saves automatically on iDrive.");
            hintLine=waiting?"Waiting for the service.":l.enabled?"Press to pause learning.":"Press to learn and save.";
            rowLabel(Mark::Save,498,12,accent,t.service.attached&&t.manager.background?"Also records when minimised.":"While Wayline is open");
            break;
        }
        case Forget:
            rowLabel(Mark::Trip,231,6,white,"%.1f miles",t.climate.total());
            rowLabel(Mark::History,291,2,dim,"Erase learned efficiency?");
            rowLabel(Mark::Study,330,1,dim,"All speeds and temperatures.");
            if(t.saveFailed)rowLabel(Mark::Warning,373,1,amber,"Unable to save profile");
            hintLine=t.resetArmed?"Press again to clear. Back cancels.":"Press to review before clearing.";break;
    }
    // The storage panel has a fifth line. Keep the separator clear of both
    // its file total and the reload hint below it.
    rule(!t.demo&&t.menu==MapFiles?420:394);
    if(t.managed(t.menu))hintLine="Set this to 'app' in NBT Manager.";
    if(t.parkedSetting()&&!t.parkedEntry())hintLine="Park and wait for speed data.";
    if(*hintLine){
        if(!strncmp(hintLine,"Press ",6)||!strncmp(hintLine,"Turn to ",8)){
            glyph(*hintLine=='P'?Control::Press:Control::Turn,923,444,accent);
            fit(948,451,1,white,393,hintLine);
        }else legend(451,Mark::Info,hintLine,393,1,white);
    }
    if(!t.demo&&t.menu==Diagnostics)rowLabel(Mark::Connection,496,12,accent,!t.granted()?"Allow Car data and Diagnostics.":
        t.service.attached&&!t.manager.background?"Background readings are off.":t.automatic()&&t.service.attached?"Start with the car in Manager":t.service.attached&&t.service.alive?"Manager service running":"Readings stop when you exit.");
}
