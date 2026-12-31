// The BMW widget flag is not available to the module. Reflow only when
// Manager grants a narrow surface or the user explicitly reserves the right.
// Map, illustrations and typography always use the same scale on both axes.
bool compactSurface(int w,int h){return w>0&&h>0&&100LL*w<225LL*h;}
void reducePanel(int origin,int first,int extent){
    // Uniform 3/4 with area sampling. Source and destination are top-down,
    // left to right and the destination never passes the source cursor.
    for(int j=0;j<348;j++){
        int top=75+j*4/3,alpha=(j%3+1)*64;
        const auto* row=pixels[top]+origin;
        const auto* next=pixels[top+1]+origin;
        unsigned* out=pixels[75+j]+first;
        for(int i=0;i<extent;i++){
            int x=i*4/3,a=(i%3+1)*64;
            out[i]=blend(blend(row[x],row[x+1],a),blend(next[x],next[x+1],a),alpha);
        }
    }
}
void footerItem(int i,int sym,const char* name,double v,int dp,const char* suffix){
    int x=31+i*312;
    icon(sym,x,453,blue);text(x+48,468,1,dim,"%s",name);
    value(x+47,510,6,white,v,dp,suffix);
}
void compact(const State& t){
    if(t.panorama())reducePanel(80,0,CW);
    else{reducePanel(8,0,612);reducePanel(890,612,348);}
    for(int y=423;y<H;y++)rect(0,y,CW,1,blend(0x0b233e,0x04101e,unsigned(255*ease((y-423.)/112.))));
    rect(0,423,CW,1,0x2a4d71);
    rect(CW,0,W-CW,H,0x000000);
    header(t);
    const Pack& p=t.sample.pack;
    if(t.page==Places&&t.remote.mode==Controls::Keyboard){
        text(31,469,3,white,"Turn to choose   /   Press to add   /   BACK to %s",t.choosingPin?"chargers":"destinations");
        text(31,510,2,blue,t.remote.postal?"Down for ABC or 123. Right to find matches.":"Down for ABC or 123. Space is at the end of the dial.");return;
    }
    if(t.page==Options){
        const char* action=t.parkedSetting()&&!t.parkedEntry()?"Park to change this setting.":t.guideMenu()?"Press for the next page. Back to return.":t.editing?"Turn to adjust. Press to save.":"Turn to browse. Press to select.";
        if(t.roadSensors()&&t.menu==Diagnostics)action=t.fromPhone()?"Turn off Phone battery first.":
            t.inputHelp?"Press or BACK to return.":!t.granted()||!t.car.connected?"Press for setup instructions.":
            t.readingSwitch()?"Press to turn off for all trips.":"Press to enable for all trips.";
        if(!t.demo&&t.menu==Learn)action=t.learning().enabled?"Press to pause learning.":"Press to learn and save.";
        if(t.roadSensors()&&t.menu==VerifyCDS)action="Press to go to Car readings.";
        if(t.managed(t.menu))action="Choose app in Manager to edit here.";
        text(32,470,3,white,action);
        text(32,509,1,dim,!t.demo&&t.menu==ShareEV?(t.sharing()?"Sharing with all paired phones":"All paired phones   /   This session"):t.editing?"Tilt left to cancel.":"Down for the next group. BACK returns.");
        text(-915,497,2,blue,"%d / %d",t.menu+1,t.rows());return;
    }
    rect(319,449,1,61,0x223a55);rect(631,449,1,61,0x223a55);
    if(t.page==Vehicle){
        footerItem(0,Bolt,"Pack power",p.kw(),1," kW");
        footerItem(1,Cell,"Pack voltage",p.volts,1," V");
        footerItem(2,Graph,"Cell delta",p.delta(),0," mV");
    }else if(t.page==Drive&&!t.tripView){
        Moving m=t.tripTotals();
        if(t.charging()){
            footerItem(0,Bolt,"Pack voltage",p.volts,1," V");
            footerItem(1,Plug,"Pack current",p.amps,1," A");
            footerItem(2,Cell,"Added",t.demo?(p.soc-t.startSoc())*.01*t.capacity():t.sessions.kwh,2," kWh");
        }else if(t.fullDrive()&&t.driveView()==Cockpit::Economy){
            footerItem(0,Clock,"Moving time",m.hours?60*m.hours:NAN,0," min");
            footerItem(1,Graph,"Average speed",m.hours?m.miles/m.hours:NAN,1," mph");
            footerItem(2,Cell,"Cell delta",p.delta(),0," mV");
        }else if(t.driveMap()||t.panorama()){
            footerItem(0,Thermo,"Cell average",p.temp,1,"\177C");
            footerItem(1,Graph,"Trip efficiency",m.efficiency(),2," mi/kWh");
            footerItem(2,Bolt,"Recovered",m.hours?m.recovered:NAN,2," kWh");
        }else{
            footerItem(0,RouteIcon,"Trip distance",m.hours?m.miles:NAN,1," mi");
            footerItem(1,Bolt,"Used",m.hours?m.used:NAN,2," kWh");
            footerItem(2,Cell,"Net energy",m.hours?m.used-m.recovered:NAN,2," kWh");
        }
    }else if(t.page==Efficiency){
        const auto& b=t.climate.fine.bins[t.graphTemp()][t.graphSpeed()];
        footerItem(0,RouteIcon,"Sampled",b.miles,1," mi");
        footerItem(1,Graph,"Net efficiency",b.efficiency(),2," mi/kWh");
        footerItem(2,Thermo,"Cell average",p.temp,1,"\177C");
    }else if(t.page==Cabin){
        const double in=t.demo&&t.scenario!=Dropped?21.:t.car.value(Car::Cabin,t.now);
        footerItem(0,Cell,"Cell average",p.temp,1,"\177C");
        footerItem(1,Thermo,"Inside vs outside",in-t.air(),1,"\177C");
        footerItem(2,Bolt,"Pack power",p.kw(),1," kW");
    }else if(t.page==Charge){
        footerItem(0,Bolt,"Pack voltage",p.volts,1," V");
        footerItem(1,Cell,"Pack current",p.amps,1," A");
        footerItem(2,Thermo,"Cabin",t.demo?(t.scenario==Dropped?NAN:21.):t.car.value(Car::Cabin,t.now),1,"\177C");
    }else if(t.page==Overview||t.page==Journey||t.page==Plan){
        Estimate e=t.prediction();
        bool lanes=t.page==Journey&&t.book.ready(t.now)&&t.book.active()->lanesAhead(t.book.progress);
        if(t.page==Journey&&!t.book.active()){
            footerItem(0,Cell,t.shownSource(),t.shownLevel(),1,"%");
            footerItem(1,Graph,"Speed",t.displayedKph()/1.609344,0," mph");
            footerItem(2,RouteIcon,"Range",t.electricRange(),0," mi");
            return;
        }
        if(t.page==Overview)footerItem(0,Cell,"Reserve",t.reserve,0,"%");
        else footerItem(0,Cell,t.sourceLabel(),t.routeLevel(),1,"%");
        if(lanes)footerItem(1,Flag,e.arrivalLabel(),e.arrival,0,"%");
        else footerItem(1,Bolt,"Pack power",p.kw(),1," kW");
        if(t.page==Overview)footerItem(2,Graph,"Efficiency",e.valid?e.energy.efficiency:NAN,2," mi/kWh");
        else footerItem(2,Clock,"Duration",e.valid?ceil(e.minutes):NAN,0," min");
    }else{
        double miles=t.demo?(t.scenario==Dropped?NAN:t.prediction().energy.range()):t.electricRange();
        footerItem(0,RouteIcon,"Range",miles,0," mi");
        if(t.page==Battery){
            footerItem(1,Thermo,"Cabin",t.demo?(t.scenario==Dropped?NAN:21.):t.car.value(Car::Cabin,t.now),1,"\177C");
            footerItem(2,Flag,"Reserve",t.reserve,0,"%");
        }else{
            footerItem(1,Cell,t.shownSource(),t.shownLevel(),1,"%");
            footerItem(2,Thermo,"Cell average",p.temp,1,"\177C");
        }
    }
}
