const char* const names[]={"Car readings","Arrival reserve","Charge target","Stored routes",
    "Pressure units","Speed band","Display","Map marker","Map files","Spoken turns","Music","Auto views","Learn and save","Clear learning","BMW battery %","Send car data","Phone battery",
    "Vehicle model","Start page","Power graph","Charge tariff","Selection","Control markers","How to use"};
const char* const modes[]={"Route","Arrival reserve","Playback speed","Scenario","Map marker","Restart demo","How to use","Vehicle model"};
const int settingsIcons[]={CarIcon,Flag,Plug,RouteIcon,CarIcon,Graph,Tiles,Nav,Pin,Nav,Music,Graph,Graph,Sliders,Cell,CarIcon,Cell,CarIcon,Tiles,Graph,Plug,Tiles,Sliders,Tiles};
const int demoIcons[]={RouteIcon,Cell,Clock,CarIcon,Nav,Flag,Tiles,CarIcon};
static_assert(sizeof(names)/sizeof(*names)==SettingCount&&sizeof(settingsIcons)/sizeof(int)==SettingCount,"Settings rows");
const char* const focusNames[]={"Glacier","Prism","Halo","Clear"};
const char* const buttonNames[]={"Sapphire","Lens","Crystal","Clear"};
void settingLabel(const State& t,int i,char* dst,size_t size){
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
        else snprintf(dst,size,"%s",t.relayAvailable()?"Off":"No link");
        break;
        case PhoneBattery:snprintf(dst,size,"%s",!t.relayAvailable()?"No link":!t.fromPhone()?"Off":t.sample.any?"Receiving":"Waiting");break;
        case Diagnostics:
            snprintf(dst,size,"%s",!t.roadSensors()||t.fromPhone()||!t.granted()||!t.car.connected||
                     t.readSettingError()||t.service.awaiting?t.diagText():t.readingSwitch()?"On":"Off");
            break;
        case Reserve:snprintf(dst,size,"%d%%",t.reserve);break;
        case Target:snprintf(dst,size,"%d%%",t.targetPct);break;
        case RouteSlot:snprintf(dst,size,"%s",t.book.preview&&!t.editing?(t.book.onboard?"Offline route":"Dial route"):t.book.dismissedThrough&&!t.editing?"Free drive":t.slot<0?"Latest":t.book.entries[t.slot].name);break;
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
void settings(State& t){
    const auto* labels=t.demo?modes:names;
    const int* syms=t.demo?demoIcons:settingsIcons;
    int top=std::min(t.rows()-5,std::max(0,t.menu-2));
    focusBand(43,101+motion.dy(82),748,67,t.editing);
    for(int i=top;i<top+5;i++){
        int y=101+82*(i-top);
        bool selected=t.menu==i;
        if(!selected)rect(65,y+72,714,1,0x2f4661);
        if(!t.demo&&i==SpokenTurns)mark(Mark::Voice,75,y+14,selected?blue:dim,true);
        else icon(syms[i],75,y+14,selected?blue:dim);
        text(136,y+43,4,white,"%s",t.roadSensors()&&i==VerifyCDS?"Data status":labels[i]);
        char tmp[90]={},label[93]={};settingLabel(t,i,tmp,sizeof tmp);cut(label,sizeof label,tmp,3,261);
        text(-759,y+43,3,selected?blue:dim,selected&&t.editing?"<  %s  >":"%s",label);
    }
    if(t.rows()>5){
        if(!t.demo){
            if(t.editing){
                cue(55,522,Control::Turn,"Adjust");
                cue(259,522,Control::Press,"Save");
                cue(460,522,Control::Left,"Cancel");
            }else{
                cue(55,522,Control::Turn,"Browse");
                cue(248,522,Control::Down,"Next group");
                text(421,522,12,dim,"Hold OPTION for controls");
            }
            text(-760,522,1,dim,"%d  /  %d",t.menu+1,t.rows());
        }
        rect(810,106,2,387,0x213a56);
        rect(810,106+top*387/t.rows(),2,387*5/t.rows(),blue);
    }
    title(!t.demo&&t.menu==SpokenTurns?Mark::Voice:symbol(syms[t.menu]),t.roadSensors()&&t.menu==VerifyCDS?"Data status":labels[t.menu]);
    const char* hintLine=t.editing?"Turn to adjust. Press to save.":"Press to edit. Back to return.";
    if(t.guideMenu()){
        static const char* const help[State::HelpPages][6]={
            {"Top menu","Jog up from any page.","Turn to choose. Press to open.","Turn past Car for All pages.","Jog down or BACK to return.","MENU twice minimises."},
            {"Journey","MAP opens Journey.","Press for 3D or north up.","Turn to zoom. Right for Places.","MENU opens All pages.","OPTION changes the map marker."},
            {"Destinations","NAV opens Places.","Turn and press to type.","Jog down for ABC or 123.","Delete is before A or 0.","Right finds or previews a pin."},
            {"Vehicle","Jog down to change the view.","Press to see the four tyres.","Jog down to switch bar and psi.","Press Battery for Charging.","Turn on Car readings in Settings."},
            {"Phone link","Use NBT Manager to install files.","Pair Wayline Auto for routes.","See More  /  Phone link for help.","Shares until Stop or shutdown.","Local learning needs no phone."},
            {"Drive","Down opens Drive layouts.","Turn to preview. Press to save.","Right shows or hides the map.","Press Drive for trip totals.","Peaks cover the last 60 seconds."},
            {"Efficiency","Press to change chart.","Turn for outside temperature.","Down switches the dial axis.","Mint tracks you. White selects.","OPTION opens Learn and save."},
            {"Controller","Turn to select. Press to open.","Turn on a reading for its actions.","Left or BACK returns a level.","OPTION opens page settings.","Hold OPTION for Control guide."},
            {"UK updates","Park first. In Wayline Auto, open","Settings / BMW iDrive.","Select Send UK files to iDrive.","Send the ZIP, then uk.wlg.","Check the dates under Map files."},
            {"Knob touchpad test","While parked, trace on the knob.","Watch the two activity counts.","No touch gestures are assigned.","Counts alone do not prove touch.","No strokes are saved."},
            {"Map data","~ OpenStreetMap contributors","openstreetmap.org/copyright","GB postcodes contain OS, Royal Mail","and National Statistics data ~ 2026.","See Maps.md for full credits."}
        };
        const auto& tip=help[t.guide];
        rowLabel(Mark::Info,204,4,blue,"%s",tip[0]);
        for(int j=1;j<=5;j++)fit(948,210+j*33,1,white,393,tip[j]);
        if(t.guide==State::HelpPages-2){
            if(t.radio.fd<0)hintLine="No controller activity channel";
            else{
                rowLabel(Mark::Data,451,2,blue,"C41   %u       C4C   %u",t.radio.pad41,t.radio.pad4c);
                hintLine="";
            }
        }else hintLine="Press for the next page.";
        rowLabel(Mark::Info,498,12,blue,"NBT   /   0.5.9   /   %d of %d",t.guide+1,int(State::HelpPages));
    }else if(t.modelMenu()){
        halo(1125,270,217,100,0x2369bf,135);
        if(!bodyModel.preview(screen,931,167))centre(1123,267,3,dim,"Preview unavailable");
        centre(1124,375,2,blue,t.prefs.sport?"i3s   /   Double spokes   /   Wide arches":"i3   /   Five-spoke alloys");
        hintLine=t.editing?"Turn to compare. Press to save.":"Press to compare the two cars.";
        rowLabel(Mark::Warning,498,12,t.saveFailed?amber:dim,t.saveFailed?"Settings could not be saved":"Display only   /   No coding");
    }else if(t.markerMenu()){
        for(int i=0;i<2;i++){
            bool on=t.showArrow()==bool(i);
            int x=908+223*i,mid=x+102;
            if(on){
                halo(mid,263,122,104,0x0b84fb,106);
                activeLine(x+41,348,123);
            }
            if(i){
                halo(mid,283,75,18,0x02152a,194);
                road::arrowMarker(screen,mid,247,0,-1,.92);
            }else road::projectedCar(roadCars[t.prefs.sport][0],mid,283);
            centre(mid,328,3,on?white:dim,i?"Arrow":t.prefs.carName());
        }
        text(908,386,1,dim,"Journey map and suggested lanes");
        hintLine=t.editing?"Turn to choose. Press to save.":"Press to change your marker.";
        if(t.editing)text(910,498,12,blue,"Back to cancel");
        else if(t.saveFailed)rowLabel(Mark::Warning,498,12,amber,"Unable to save settings");
    }else if(t.demo){
        switch(t.menu){
            case 0:rowLabel(Mark::Goal,237,7,white,"London to Oxford");
                rowLabel(Mark::Road,296,4,dim,"54.2 mi via M40");hintLine="Press to open Journey.";break;
            case 1:metric(t.reserve,"%");
                stat(360,Mark::Range,"Equivalent range",t.capacity()*t.efficiency()*t.reserve/100,0," mi",blue);break;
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
            focusBand(906,259,433,67);
            cue(930,300,Control::Turn,"Preview",3);
            cue(1140,300,Control::Press,"Save",3);
            cue(930,373,Control::Left,"Cancel",2,dim);
            rowLabel(Mark::Screen,499,1,dim,"Applies across the app.");
            hintLine=t.editing?"Press to save. BACK cancels.":"Press to try four finishes.";
            break;
        }
        case StartPage:
            text(910,240,7,white,"%s",t.startLabel());
            rowLabel(Mark::Refresh,300,2,dim,"Open this page at launch.");
            rowLabel(Mark::Menu,345,2,dim,t.editing?"Tilt left to cancel.":"MENU for all pages.");
            break;
        case PowerRate:{
            const auto& h=t.health;
            const bool active=t.nativeActive(),live=active&&t.sample.powerAt&&t.now>=t.sample.powerAt;
            const bool waiting=active&&h.last&&t.now>h.last+5500;
            rowLabel(Mark::Refresh,211,6,white,"%s",rates[t.prefs.rate]);
            text(-1342,210,2,blue,"%s target",t.prefs.rate==2?"3-4 Hz":t.prefs.rate==1?"1 Hz":"0.5 Hz");
            const double seconds=t.sessions.period(t.now),speed=t.speedRate.hz(t.now);
            rowLabel(Mark::Power,254,2,dim,"Power");
            if(t.fromPhone())text(-1342,254,2,blue,"Phone");
            else if(live&&seconds>0&&t.now-t.sample.powerAt<6000)
                text(-1342,254,2,mint,"%.2f Hz   /   %s",1./seconds,h.combined?"Paired":"Separate");
            else text(-1342,254,2,dim,active?"Waiting for readings":"Inactive");
            rowLabel(Mark::Speed,295,2,dim,"Speed");
            const char* source=t.broadcastSpeed()?"MOST":t.speedRate.assisted(t.now)?"CDS + cluster":"CDS";
            if(std::isfinite(speed))text(-1342,295,2,blue,"%.1f Hz   /   %s",speed,source);
            else text(-1342,295,2,dim,std::isfinite(t.kph())?"Measuring":"No signal");
            rowLabel(Mark::Time,336,2,dim,"Last power");
            if(live)text(-1342,336,3,mint,"%.1f s ago",(t.now-t.sample.powerAt)*.001);
            else fit(-1342,336,2,active?amber:white,242,t.diagText());
            rowLabel(Mark::Warning,377,2,dim,"Last issue");
            fit(-1342,377,2,h.issueAt?amber:white,252,h.reason());
            if(!t.editing)hintLine="Press to change graph speed.";
            if(t.fromPhone())rowLabel(Mark::Phone,498,12,blue,"Applies to native readings only");
            else{
                rowLabel(Mark::History,498,1,dim,"Gaps over 5.5 s");
                const unsigned gaps=h.gaps+waiting;
                if(waiting||h.gap)text(-1342,498,1,waiting?amber:blue,"%u   /   %s %.1f s",
                                       gaps,waiting?"Now":"Last",.001*(waiting?t.now-h.last:h.gap));
                else text(-1342,498,1,blue,"%u",gaps);
            }
            break;
        }
        case Tariff:
            if(t.prefs.tariff)metric(t.prefs.tariff,"p/kWh",0,9);
            else text(910,250,8,white,"Off");
            rowLabel(Mark::Energy,334,2,dim,"Uses energy added to the pack.");
            rowLabel(Mark::Info,371,1,dim,"Excludes charging losses and fees.");
            rowLabel(Mark::Knob,498,12,dim,"Turn to zero to switch off");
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
                age(296,Mark::Heat,"Cell temperature",t.sample.tempAt);
                age(339,Mark::Voltage,"Cell voltages",t.sample.cellAt);
                unsigned wheels=0;
                for(const auto& tyre:t.sample.tyres)
                    if(std::isfinite(tyre.bar)||std::isfinite(tyre.degrees))++wheels;
                rowLabel(Mark::Wheels,378,2,dim,"Tyre readings");
                text(-1344,378,3,wheels==4?mint:white,"%u / 4",wheels);
                hintLine="Press to go to Car readings.";
                rowLabel(Mark::Connection,496,12,blue,t.fromPhone()?"Phone reader":t.service.attached&&t.service.alive?
                    "Manager service connected":"This screen only");
                break;
            }
            double v=t.car.value(Car::Reported,t.now);
            metric(v,"%",1,9);
            rowLabel(Mark::Warning,337,2,dim,"Check this against the dashboard");
            text(948,373,2,dim,"at several levels before using it.");
            hintLine=t.verifiedCDS?"Press to revoke CDS verification.":
                !std::isfinite(v)?"No current BMW CDS reading.":!t.parkedEntry()?"Park and wait for speed data.":
                t.resetArmed?"Press again to confirm the match.":"Press if the readings agree.";
            rowLabel(Mark::Data,498,12,t.verifiedCDS?mint:blue,t.verifiedCDS?"Fallback only   /   SME preferred":"Excluded from predictions");
            break;
        }
        case ShareEV:
            rowLabel(Mark::Phone,217,6,t.sharing()?blue:white,t.sharing()?"Sharing with phone":"Wayline Auto");
            text(910,265,2,dim,"All paired Manager phones can");
            text(910,300,2,dim,"read EV and tyre data until");
            text(910,335,2,t.sharing()?mint:dim,"you stop or the service exits.");
            rowLabel(Mark::Lock,371,1,dim,"No location or vehicle ID in this feed.");
            hintLine=!t.relayAvailable()?"Manager Companion unavailable.":t.fromPhone()?"Turn off Phone battery first.":
                t.sharing()?"Press to stop sharing.":!t.parkedEntry()?"Park and wait for speed data.":"Press to share car readings.";
            rowLabel(Mark::Diagnostics,496,12,blue,t.nativeActive()?"Includes diagnostics":"Enable Car readings for pack data");
            break;
        case PhoneBattery:
            rowLabel(Mark::Phone,217,6,t.fromPhone()?blue:white,t.fromPhone()?t.sample.any?"Receiving":"Waiting for OBD":"Android OBD");
            text(910,268,2,dim,"On Android, share OBD readings");
            text(910,307,2,dim,"and open the battery monitor.");
            rowLabel(Mark::Info,346,2,dim,"Use one reader at a time.");
            hintLine=!t.relayAvailable()?"Manager Companion unavailable.":t.sharing()?"Stop sending car data first.":(t.nativeActive()||t.automatic())?"Stop car readings first.":
                t.fromPhone()?"Press to stop reception.":!t.parkedEntry()?"Park and wait for speed data.":"Press to allow this session.";
            rowLabel(Mark::Wheels,498,12,blue,"Read-only   /   No tyre readings");
            break;
        case Diagnostics:
            if(t.inputHelp&&(!t.granted()||!t.car.connected)){
                text(910,216,5,white,"In NBT Manager");
                text(910,272,2,dim,"1   Check the Wayline service.");
                fit(910,313,2,dim,433,"2   Allow Car data and Diagnostics.");
                text(910,354,2,dim,"3   Reopen while parked.");
                hintLine="Press or BACK to return.";
            }else{
                fit(908,219,6,t.readSettingError()?amber:t.enabled()?mint:white,433,t.diagText());
                if(t.readSettingError()){
                    rowLabel(Mark::Files,270,2,amber,"Check storage in Manager.");
                    text(910,312,2,dim,"The setting was not saved.");
                    text(910,349,2,dim,"Check it again after restart.");
                }else{
                    rowLabel(Mark::Refresh,270,2,dim,!t.granted()||!t.car.connected?"Check Manager access.":t.automatic()?"Automatic on every trip.":t.enabled()?"Reading this session.":"Automatic start is off.");
                    rowLabel(Mark::Speed,312,2,dim,t.automatic()?"Needs a live speed signal.":"Stop other diagnostic tools.");
                    rowLabel(Mark::Phone,349,2,dim,t.sharing()?"Phone sharing is active.":"Phone sharing is off.");
                }
                hintLine=t.fromPhone()?"Turn off Phone battery first.":!t.granted()||!t.car.connected?"Press for setup instructions.":
                    t.readingSwitch()?"Press to turn off for all trips.":"Press to enable for all trips.";
            }
            break;
        case Reserve:case Target:
            metric(t.menu==Reserve?t.reserve:t.targetPct,"%");
            rowLabel(Mark::Goal,354,2,dim,t.menu==Reserve?"Applies to this route.":"Estimate only. No vehicle control.");break;
        case RouteSlot:
            for(int i=0;i<3;i++){
                mark(Mark::Route,909,208+59*i,i==t.book.selected?blue:dim);
                text(948,232+59*i,3,blue,"%d",i+1);
                fit(982,232+59*i,3,i==t.book.selected?white:dim,358,t.book.entries[i].valid?t.book.entries[i].name:"Empty");
            }
            hintLine=t.editing?"Turn to choose. Press to load.":t.book.dismissedThrough?"Select Latest to resume guidance.":"Latest follows the Android route.";break;
        case TyreUnits:text(910,246,13,white,t.psi?"psi":"bar");
            rowLabel(Mark::Wheels,313,2,dim,"Applies to all four wheels.");break;
        case Ambient:text(910,245,7,white,"%s",bands[t.band]);
            rowLabel(Mark::Speed,305,2,dim,"Default band while stationary.");
            rowLabel(Mark::Study,342,2,dim,"Compare speeds in Efficiency.");break;
        case Layout:text(910,239,7,white,t.compact()?"Compact":"Wide");
            rowLabel(Mark::Screen,298,2,dim,"Automatic fits the window.");
            rowLabel(Mark::Layers,336,2,dim,"Left 2/3 keeps the right clear.");break;
        case MapFiles:{
            bool invalid=false;
            unsigned date=t.painter.date(invalid);
            if(date)rowLabel(Mark::Date,230,5,white,"UK   %02u / %02u / %04u",date%100,date/100%100,date/10000);
            else rowLabel(Mark::Map,230,5,dim,"No UK pack");
            rowLabel(Mark::Station,279,2,dim,"%u charger location%s",t.sites.count,t.sites.count==1?"":"s");
            rowLabel(Mark::Location,319,2,dim,"%u GB postcodes",t.postcodes.count);
            if(invalid||t.sites.rejected||t.postcodes.rejected)rowLabel(Mark::Warning,364,2,amber,"Pack rejected");
            else if(t.hasGraph()){
                unsigned d=t.planner.info.date;
                rowLabel(Mark::Road,364,2,mint,"Offline roads   %02u / %02u / %04u",d%100,d/100%100,d/10000);
            }else rowLabel(Mark::Road,364,2,t.planner.installed==offline::Bad?amber:blue,
                 t.planner.installed==offline::Bad?"Check uk.wlg":"Add uk.wlg for offline routes");
            rowLabel(Mark::Source,496,1,blue,"Manager   /   %s",t.manager.source==State::Manager::Offline?"Offline only":
                t.manager.source==State::Manager::Phone?"Phone only":"Phone first");
            hintLine="Auto refresh   /   Press to reload.";break;
        }
        case SpokenTurns:
            statusLine(219,Mark::Voice,"English (UK)",t.prefs.speech?"On":"Off",t.prefs.speech?mint:dim);
            legend(270,Mark::RouteOn,"Routes started in Wayline",390,2);
            legend(320,Mark::Sound,"May interrupt radio or music",390,2);
            legend(366,t.voiceFailed?Mark::Warning:Mark::Info,
                t.voiceFailed?"Audio output unavailable":t.saveFailed?"Unable to save settings":"While the app is open",390,1,
                t.voiceFailed||t.saveFailed?amber:dim);
            hintLine=t.prefs.speech?"Press to mute spoken turns.":t.parkedEntry()?
                "Press to turn on and hear a sample.":"Press to turn on spoken turns.";
            break;
        case AutoViews:
            text(910,218,6,white,"Drive and Charging");
            text(910,269,2,dim,"Switch after sustained charging");
            text(910,309,2,dim,"and when you drive away.");
            rowLabel(Mark::Menu,349,2,dim,"Other pages stay in place.");
            hintLine=t.autoViews()?"Press to keep your chosen page.":"Press to switch automatically.";
            rowLabel(Mark::Refresh,498,1,t.saveFailed?amber:blue,t.saveFailed?"Unable to save settings":"No change at traffic lights");
            break;
        case MusicSetting:
            text(910,218,6,white,"Music on iDrive");
            text(910,269,2,dim,"Show the Music page, top tab");
            text(910,309,2,dim,"and MEDIA shortcut in Wayline.");
            rowLabel(Mark::Sound,349,2,dim,"BMW sound stays on.");
            hintLine=t.musicShown()?"Press to hide music and controls.":"Press to enable music controls.";
            rowLabel(Mark::Phone,498,1,t.saveFailed?amber:blue,t.saveFailed?"Unable to save settings":"Phone music sharing is separate");
            break;
        case Learn:{
            const auto& l=t.learning();
            const bool waiting=t.service.attached&&(!t.service.alive||t.service.awaiting);
            const bool problem=l.settingError||l.saveError;
            const char* desc=waiting?"Connecting":problem?"Check storage":!l.enabled?"Paused":
                !t.enabled()?t.automatic()?"Waiting for speed":"No readings":
                !std::isfinite(t.kph())?"Waiting for speed":!std::isfinite(t.air())?"Waiting for air":
                !std::isfinite(t.sample.pack.kw())?"Waiting for power":
                FineGrid::band(t.kph()/1.609344)<0?"Outside speed band":"Recording";
            rowLabel(Mark::Study,219,6,problem?amber:l.enabled&&!waiting?mint:white,"%s",desc);
            rowLabel(Mark::Study,270,2,dim,"5 mph   /   2\177C outside");
            rowLabel(Mark::Trip,312,2,dim,"%.1f mi in detailed cells",t.climate.fine.total());
            rowLabel(Mark::Save,355,2,dim,problem?"Check the saved setting on restart.":!l.enabled?"History stays available.":
                !t.enabled()&&!t.automatic()?"Enable Car readings for new data.":"Saves locally as you drive.");
            hintLine=waiting?"Waiting for the service.":l.enabled?"Press to pause learning.":"Press to learn and save.";
            rowLabel(Mark::Save,498,12,blue,t.service.attached&&t.manager.background?"Background service":"While Wayline is open");
            break;
        }
        case Forget:
            rowLabel(Mark::Trip,231,6,white,"%.1f miles",t.climate.total());
            rowLabel(Mark::History,291,2,dim,"Removes temperature history.");
            if(t.saveFailed)rowLabel(Mark::Warning,351,2,amber,"Unable to save profile");
            hintLine=t.resetArmed?"Press again to clear. Back cancels.":"Press to review.";break;
    }
    rule(394);
    if(t.managed(t.menu))hintLine="Choose app in Manager to edit here.";
    if(t.parkedSetting()&&!t.parkedEntry())hintLine="Park and wait for speed data.";
    if(*hintLine){
        if(!strncmp(hintLine,"Press ",6)||!strncmp(hintLine,"Turn to ",8)){
            glyph(*hintLine=='P'?Control::Press:Control::Turn,923,444,blue);
            fit(948,451,1,white,393,hintLine);
        }else legend(451,Mark::Info,hintLine,393,1,white);
    }
    if(!t.demo&&t.menu==Diagnostics)rowLabel(Mark::Connection,496,12,blue,!t.granted()?"Check Manager grants and bridge 1.26":
        t.service.attached&&!t.manager.background?"Manager background readings off":t.automatic()&&t.service.attached?"For boot, enable Start with the car":t.service.attached&&t.service.alive?"Manager service connected":"Monitoring stops on exit");
}
