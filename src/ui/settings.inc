const char* const names[]={"Diagnostics","Arrival reserve","Charge target","Stored routes",
    "Pressure units","Speed band","Display","Map marker","Map files","Clear learning","BMW CDS level","Send car data","Phone battery","How to use"};
const char* const modes[]={"Route","Arrival reserve","Playback speed","Scenario","Map marker","Restart demo","How to use"};
const int settingsIcons[]={CarIcon,Flag,Plug,RouteIcon,CarIcon,Graph,Tiles,Nav,Pin,Sliders,Cell,CarIcon,Cell,Tiles};
const int demoIcons[]={RouteIcon,Cell,Clock,CarIcon,Nav,Flag,Tiles};
void settingLabel(const State& t,int i,char* dst,size_t size){
    if(i==(t.demo?6:int(Guide))){snprintf(dst,size,"%d / 6",t.guide+1);return;}
    if(t.demo){
        switch(i){
        case 0:snprintf(dst,size,"London to Oxford");break;
        case 1:snprintf(dst,size,"%d%%",t.reserve);break;
        case 2:snprintf(dst,size,"%dx",t.rate);break;
        case 3:snprintf(dst,size,"%s",cases[t.scenario]);break;
        case 4:snprintf(dst,size,t.showArrow()?"Arrow":"BMW i3");break;
        default:snprintf(dst,size,">");break;
        }
        return;
    }
    switch(i){
        case VerifyCDS:snprintf(dst,size,"%s",t.verifiedCDS?"Verified":t.menu==VerifyCDS&&t.resetArmed?"Confirm":"Off");break;
        case ShareEV:
        if(t.sharing())snprintf(dst,size,"Sharing");
        else snprintf(dst,size,"%s",t.relayAvailable()?"Off":"No link");
        break;
        case PhoneBattery:snprintf(dst,size,"%s",!t.relayAvailable()?"No link":!t.fromPhone()?"Off":t.sample.any?"Receiving":"Waiting");break;
        case Diagnostics:snprintf(dst,size,"%s",t.diagText());break;
        case Reserve:snprintf(dst,size,"%d%%",t.reserve);break;
        case Target:snprintf(dst,size,"%d%%",t.targetPct);break;
        case RouteSlot:snprintf(dst,size,"%s",t.book.preview&&!t.editing?"Dial route":t.slot<0?"Latest":t.book.entries[t.slot].name);break;
        case TyreUnits:snprintf(dst,size,"%s",t.psi?"psi":"bar");break;
        case Ambient:snprintf(dst,size,"%s",bands[t.band]);break;
        case Layout:snprintf(dst,size,t.layout?"Left 2/3":"Automatic");break;
        case MapMarker:snprintf(dst,size,t.showArrow()?"Arrow":"BMW i3");break;
        case MapFiles:snprintf(dst,size,"Reload");break;
        case Forget:snprintf(dst,size,t.menu==Forget&&t.resetArmed?"Confirm":"%.0f mi",t.climate.total());break;
    }
}
void settings(State& t){
    const auto* labels=t.demo?modes:names;
    const int* syms=t.demo?demoIcons:settingsIcons;
    int top=std::min(t.rows()-5,std::max(0,t.menu-2));
    for(int i=top;i<top+5;i++){
        int y=101+82*(i-top);
        bool selected=t.menu==i;
        if(selected)glass(43,y,748,67,9,true);
        else rect(65,y+72,714,1,0x2f4661);
        icon(syms[i],75,y+14,selected?blue:dim);
        text(136,y+43,4,white,"%s",labels[i]);
        char tmp[90]={},label[93]={};settingLabel(t,i,tmp,sizeof tmp);cut(label,sizeof label,tmp,3,261);
        text(-759,y+43,3,selected?blue:dim,selected&&t.editing?"<  %s  >":"%s",label);
    }
    if(t.rows()>5){
        rect(810,106,2,387,0x213a56);
        rect(810,106+top*387/t.rows(),2,387*5/t.rows(),blue);
    }
    title(syms[t.menu],labels[t.menu]);
    const char* hintLine=t.editing?"Turn to adjust. Press to save.":"Press to edit. Back to return.";
    if(t.guideMenu()){
        static const char* const help[6][6]={
            {"iDrive controller","Turn to browse. Press to select.","OPTION opens settings.","BACK cancels or goes back.","MENU closes Wayline.","Use only while parked."},
            {"Journey","MAP opens Journey.","Press for 3D or north up.","Tilt up or down to zoom.","Tilt right for destinations.","OPTION changes the map marker."},
            {"Destinations","NAV opens Places.","Turn and press to type.","Tilt up for ABC or 123.","Left deletes. Right finds matches.","Right again previews the pin."},
            {"Vehicle","Tilt to change the view.","Press to see the four tyres.","Tilt to switch bar and psi.","Press Battery for Charging.","Enable diagnostics while parked."},
            {"Android Auto","Pair Wayline Auto on the phone.","Use Send car data for up to 2 hours.","Turn on Diagnostics for pack data.","Sharing continues with Service.","Turn off sharing here to stop."},
            {"Map data","~ OpenStreetMap contributors","openstreetmap.org/copyright","GB postcodes contain OS, Royal Mail","and National Statistics data ~ 2026.","See Maps.md for full credits."}
        };
        const auto& tip=help[t.guide];
        text(910,204,4,blue,"%s",tip[0]);
        for(int j=1;j<=5;j++)fit(910,210+j*33,1,white,444,tip[j]);
        hintLine="Press for the next page.";
        text(910,498,12,blue,"Wayline   /   0.5.3   /   %d of 6",t.guide+1);
    }else if(t.markerMenu()){
        for(int i=0;i<2;i++){
            bool on=t.showArrow()==bool(i);
            int x=908+223*i,mid=x+102;
            glass(x,187,205,167,14,on);
            if(on)rect(x+46,349,113,3,blue);
            halo(mid,283,75,18,0x02152a,194);
            if(i)road::arrowMarker(screen,mid,247,0,-1,.92);
            else paint(rearCar,mid-rearCar.w/2,206);
            centre(mid,328,3,on?white:dim,i?"Arrow":"BMW i3");
        }
        text(908,386,1,dim,"Journey map and suggested lanes");
        hintLine=t.editing?"Turn to choose. Press to save.":"Press to change your marker.";
        if(t.editing)text(910,498,12,blue,"Back to cancel");
        else if(t.saveFailed)text(910,498,12,amber,"Unable to save settings");
    }else if(t.demo){
        switch(t.menu){
            case 0:text(910,237,7,white,"London to Oxford");
                text(910,296,4,dim,"54.2 mi via M40");hintLine="Press to open Journey.";break;
            case 1:metric(t.reserve,"%");
                stat(360,"Equivalent range",t.capacity()*t.efficiency()*t.reserve/100,0," mi",blue);break;
            case 2:metric(t.rate,"x");break;
            case 3:text(910,250,8,white,"%s",cases[t.scenario]);
                text(910,312,4,dim,"Simulated readings");break;
            case 5:text(910,240,6,white,"Reset elapsed time");
                text(910,296,2,dim,"Keeps the selected reserve.");hintLine="Press to restart.";break;
        }
    }else switch(t.menu){
        case VerifyCDS:{
            double v=t.car.value(Car::Reported,t.now);
            metric(v,"%",1,9);
            text(910,337,2,dim,"Check this against the dashboard");
            text(910,373,2,dim,"at several levels before using it.");
            hintLine=t.verifiedCDS?"Press to revoke CDS verification.":
                !std::isfinite(v)?"No current BMW CDS reading.":!t.parkedEntry()?"Park and wait for speed data.":
                t.resetArmed?"Press again to confirm the match.":"Press if the readings agree.";
            text(910,498,12,t.verifiedCDS?mint:blue,t.verifiedCDS?"Fallback only   /   SME preferred":"Excluded from predictions");
            break;
        }
        case ShareEV:
            text(910,217,6,t.sharing()?blue:white,t.sharing()?"Sharing with phone":"Wayline Auto");
            text(910,265,2,dim,"All paired Manager phones can");
            text(910,300,2,dim,t.sharing()?"read EV and tyre data.":"read EV and tyre data for 2 hours.");
            if(t.sharing())text(910,335,2,t.shareMinutes()<=10?amber:mint,"%u min left   /   Stops automatically",t.shareMinutes());
        else text(910,335,2,dim,"No location or vehicle ID.");
            hintLine=!t.relayAvailable()?"Manager Companion unavailable.":t.fromPhone()?"Turn off Phone battery first.":
                t.sharing()?"Press to stop sharing.":!t.parkedEntry()?"Park and wait for speed data.":"Press to share car readings.";
            text(910,496,12,blue,t.nativeActive()?"Includes diagnostics":"Turn on Diagnostics for pack data");
            break;
        case PhoneBattery:
            text(910,217,6,t.fromPhone()?blue:white,t.fromPhone()?t.sample.any?"Receiving":"Waiting for OBD":"Android OBD");
            text(910,268,2,dim,"On Android, share OBD readings");
            text(910,307,2,dim,"and open the battery monitor.");
            text(910,346,2,dim,"Use one reader at a time.");
            hintLine=!t.relayAvailable()?"Manager Companion unavailable.":t.sharing()?"Stop sending car data first.":t.nativeActive()?"Stop diagnostics first.":
                t.fromPhone()?"Press to stop reception.":!t.parkedEntry()?"Park and wait for speed data.":"Press to allow for up to two hours.";
            text(910,498,12,blue,"Read-only   /   No tyre readings");
            break;
        case Diagnostics:
            text(910,222,7,t.enabled()?blue:white,"%s",t.diagText());
            text(910,277,2,dim,"Read-only battery and tyre data.");
            text(910,317,2,dim,"Use while parked. Stop other");
            text(910,353,2,dim,"diagnostic tools first.");
            hintLine=t.fromPhone()?"Turn off Phone battery first.":!t.granted()?"Requires bridge 1.26 and permission.":
                      t.enabled()?"Press to stop monitoring.":!t.parkedEntry()?"Park and wait for speed data.":"Press to start monitoring.";
            break;
        case Reserve:case Target:
            metric(t.menu==Reserve?t.reserve:t.targetPct,"%");
            text(910,354,2,dim,t.menu==Reserve?"Applies to this route.":"Estimate only. No vehicle control.");break;
        case RouteSlot:
            for(int i=0;i<3;i++){
                text(911,232+59*i,3,blue,"%d",i+1);
                fit(958,232+59*i,3,i==t.book.selected?white:dim,370,t.book.entries[i].valid?t.book.entries[i].name:"Empty");
            }
            hintLine=t.editing?"Turn to choose. Press to load.":"Latest follows the Android route.";break;
        case TyreUnits:text(910,246,13,white,t.psi?"psi":"bar");
            text(910,313,2,dim,"Applies to all four wheels.");break;
        case Ambient:text(910,245,7,white,"%s",bands[t.band]);
            text(910,305,2,dim,"Compare efficiency at similar speeds.");break;
        case Layout:text(910,239,7,white,t.compact()?"Compact":"Wide");
            text(910,298,2,dim,"Automatic fits the window.");
            text(910,336,2,dim,"Left 2/3 keeps the right clear.");break;
        case MapFiles:{
            bool invalid=false;
            unsigned date=t.painter.date(invalid);
            if(date)text(910,230,5,white,"UK   %02u / %02u / %04u",date%100,date/100%100,date/10000);
            else text(910,230,5,dim,"No UK pack");
            text(910,279,2,dim,"%u charger locations",t.sites.count);
            text(910,319,2,dim,"%u GB postcodes",t.postcodes.count);
            if(invalid||t.sites.rejected||t.postcodes.rejected)text(910,364,2,amber,"Pack rejected");
            hintLine="Auto refresh   /   Press to reload.";break;
        }
        case Forget:
            text(910,231,6,white,"%.1f miles",t.climate.total());
            text(910,291,2,dim,"Removes temperature history.");
            if(t.saveFailed)text(910,351,2,amber,"Unable to save profile");
            hintLine=t.resetArmed?"Press again to clear. Back cancels.":"Press to review.";break;
    }
    rule(394);
    text(908,451,1,white,"%s",hintLine);
    if(!t.demo&&t.menu==Diagnostics)text(908,496,12,blue,t.service.attached?"Background   /   Until service stops":"Monitoring stops on exit.");
}
