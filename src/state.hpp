#pragma once
#include "estimate.hpp"
#include "chase.hpp"
#include "background.hpp"
#include "radio.hpp"
#include "i3.hpp"
#include "painter.hpp"
#include "planner.hpp"
#include "updates.hpp"
#include "nbt/app/companion.hpp"
#include "nbt/app/car_data.hpp"

namespace wayline {
enum Page {Vehicle,Overview,Journey,Battery,Charge,Plan,Tyres,Chargers,Efficiency,Places,Cabin,Media,Options,Link,Faults,Drive};
enum Icon {CarIcon,Tiles,Nav,Cell,Plug,RouteIcon,Sliders,Clock,Pin,Thermo,Flag,Graph,Bolt,Sun,Music};
enum Setting {Diagnostics,Reserve,Target,RouteSlot,TyreUnits,Ambient,Layout,MapMarker,MapFiles,SpokenTurns,MusicSetting,AutoViews,Learn,Forget,VerifyCDS,ShareEV,DialSpeed,VehicleModel,StartPage,PowerRate,InstrumentLayout,Tariff,FocusFinish,ButtonFinish,ControllerCues,ColourTheme,Guide,SettingCount};
static const char* const titles[]={"Vehicle","Overview","Journey","Battery","Charging",
                                  "Energy plan","Tyres","Chargers","Efficiency","Places","Cabin","Music","Settings","Phone link","Diagnostics","Drive"};
static const int symbols[]={CarIcon,Tiles,Nav,Cell,Plug,RouteIcon,CarIcon,Pin,Graph,Pin,Thermo,Music,Sliders,Tiles,Graph,Graph};
// One immutable, column-major layout for both display widths. A destination
// selects a view, never a setting or a command on the phone.
enum Destination {CarPage,TyrePage,CabinPage,DrivePage,MapPage,OverviewPage,PlacesPage,ChargerPage,
                  BatteryPage,ChargePage,PlanPage,EfficiencyPage,LinkPage,MusicPage,SettingsPage,DiagPage,PageCount};
static const int pages[PageCount]={Vehicle,Tyres,Cabin,Drive,Journey,Overview,Places,Chargers,
                                  Battery,Charge,Plan,Efficiency,Link,Media,Options,Faults};
static const char* const sections[]={"Car","Navigation","Energy","More"};
// Keep stored positions 0..5 from earlier builds. Slot 5 opens the directory.
constexpr int starts[]={Vehicle,Journey,Battery,Charge,Media,Vehicle,Drive};
static const char* const rates[]={"Normal","Faster","Live"};
struct Cockpit {
    enum {StartCount=7};
    bool wideInstruments=false,ember=false,rings=false;
    bool speech=false,shared=false,roadSpeed=false;
    bool sport=false,music=true,autoViews=true;
    int start=0,rate=0,tariff=0,focus=3,markers=3;
    const char* startLabel()const{return start==5?"All pages":titles[starts[start]];}
    const char* carName()const{return sport?"BMW i3s":"BMW i3";}
    bool load(const char* path){
        uint8_t b[14]={};
        size_t n=readFile(path,"cockpit.bin",b,sizeof b);
        const bool legacy=n==12&&!memcmp(b,"WLC1",4);
        const bool v3=n==sizeof b&&!memcmp(b,"WLC3",4);
        const bool v4=n==sizeof b&&!memcmp(b,"WLC4",4);
        const bool v5=n==sizeof b&&!memcmp(b,"WLC5",4);
        const bool v6=n==sizeof b&&!memcmp(b,"WLC6",4);
        const bool recent=v4||v5||v6;
        if(!legacy&&(n!=sizeof b||(!recent&&!v3&&memcmp(b,"WLC2",4))||b[8]>(recent?7:3)||b[9]>((v5||v6)?15:3)))return false;
        if(le32(b+n-4)!=crc(b,n-4)||b[4]>(v6?63:v5?31:v4?255:v3?7:1)||b[5]>=StartCount||b[6]>2||b[7]>200)return false;
        // WLC4 used the high nibble for sixteen experimental layouts. Keep
        // the map choice and all other settings, start instruments on Road.
        wideInstruments=(v5||v6)&&(b[4]&16);
        roadSpeed=v6&&(b[4]&32);
        speech=recent&&(b[4]&8);shared=recent&&(b[8]&4);
        sport=b[4]&1;start=b[5];rate=b[6];tariff=b[7];
        music=!(b[4]&2);autoViews=!(b[4]&4);
        if(!music&&starts[start]==Media)start=0;
        // WLC5 packs colour and cue choices above the marker-finish bits.
        // Legacy blue stays the default when reading any earlier layout.
        focus=legacy?3:(b[8]&3);markers=legacy?3:(b[9]&3);
        ember=(v5||v6)&&(b[9]&4);rings=(v5||v6)&&(b[9]&8);
        return true;
    }
    bool save(const char* path)const{
        uint8_t b[14]={'W','L','C','5',uint8_t(sport+2*!music+4*!autoViews+8*speech+16*wideInstruments),uint8_t(start),uint8_t(rate),uint8_t(tariff),
                        uint8_t(focus+4*shared),uint8_t(markers+4*ember+8*rings)};
        if(roadSpeed){b[3]='6';b[4]|=32;}
        const uint32_t sum=crc(b,10);
        memcpy(b+10,&sum,4);
        return storeFile(path,"cockpit.bin",b,sizeof b);
    }
};
static const int sectionIcons[]={CarIcon,Nav,Cell,Tiles};
inline const char* destinationName(int slot){
    return titles[pages[slot]];
}
inline int destinationIcon(int slot){
    return symbols[pages[slot]];
}
static const char* const cases[]={"Motorway","Winter","DC charging","Signal lost"};
static const char* const bands[]={"5 - 9 mph","10 - 14 mph","15 - 19 mph","20 - 24 mph","25 - 29 mph",
    "30 - 34 mph","35 - 39 mph","40 - 44 mph","45 - 49 mph","50 - 54 mph","55 - 59 mph","60 - 64 mph",
    "65 - 69 mph","70 - 74 mph","75 - 79 mph","80 - 84 mph","85 - 89 mph","90 - 94 mph","95 - 100 mph"};
static_assert(sizeof bands/sizeof *bands==FineGrid::Speeds,"speed labels");
inline int minute(double seconds){return 9*60+36+int(seconds/60);}
struct State:Trip {
    Car car;
    DialRate speedRate;
    Controls remote;
    Player player;
    bool audioChosen=false;
    Radio radio;
    vehicle3d::Inspector carView;
    FaultScan faults;
    Postcodes postcodes;
    Board board;
    bool tripView=false,wasMoving=false,verifiedCDS=false;
    bool directory=false,chargeSummary=false,doorView=false;
    int quick=-1;
    bool fullDrive()const{return page==Drive&&!tripView&&!charging();}
    bool driveMap()const{return fullDrive()&&prefs.shared;}
    bool panorama()const{return fullDrive()&&!prefs.shared&&prefs.wideInstruments;}
    const char* driveDown()const{
        return tripView?"Cabin":!fullDrive()?"Battery":prefs.wideInstruments?"Road":"Panorama";
    }
    void setDriveMap(bool shared){
        if(prefs.shared==shared)return;
        direction=shared?1:-1;
        prefs.shared=shared;
        if(!demo&&storage&&*storage&&!prefs.save(storage))saveFailed=true;
    }
    Force force()const{
        if(!demo)return inputsFresh()?car.inputs.forces.view(now):Force();
        Force f;
        if(scenario!=Dropped&&scenario!=Charging&&kph()>0){
            const double s=active().seconds;
            f.lateral=.18*cos(.37*s)+.095*sin(.68*s);
            f.along=-.009*sample.pack.kw();
        }
        return f;
    }
    // On an instrument with no list, dial or map to adjust, turning
    // exposes the same local actions as PUSH / RIGHT / DOWN. A detent
    // never leaves a page, sends a request or changes a setting.
    int choice=-1;
    int choices()const{
        if(carView.open||directory)return 0;
        if(page==Vehicle||page==Tyres||page==Charge||page==Plan||page==Link||
            (page==Drive&&tripView)||page==Overview)return 3;
        if(page==Cabin||(page==Journey&&!mapZoomable()&&!directRouting()))return 2;
        return 0;
    }
    bool choosingAction()const{return choice>=0&&choice<choices()&&!inShortcuts();}
    bool minimiseFocus=false;
    // One-shot return to the same service. Remember an accepted preview
    // by file identity only. Never restore a pending phone request, GPS fix,
    // editable control, permission or fault scan.
    struct ReturnPoint {
        uint64_t instance=0;
        // The last word was reserved. Keep the old record size.
        uint32_t screen=0,window=0,chart=0,stationTag=0;
        uint32_t id=0,stamp=0,checksum=0,onboard=0;
        Geo original{};
    } resume;
    uint32_t stationTag=0;
    static uint32_t chargerTag(const char* label){
        return crc(reinterpret_cast<const uint8_t*>(label),strlen(label));
    }
    void restoreStation(Geo endpoint,uint32_t tag){
        // The phone route file uses a generic name. Recover a public charger
        // title only from a matching nearby record, never store search text.
        stationTag=0;
        if(!tag)return;
        atlas::Nearby matches[12]={};
        int n=sites.nearby(endpoint,matches,12,false);
        n=fast.append(endpoint,matches,12,n);
        for(int i=0;i<n&&matches[i].dist<=150;++i){
            const auto& place=matches[i].place;
            if(chargerTag(place.name)!=tag)continue;
            Route& route=book.routes[book.front];
            snprintf(route.name,sizeof route.name,"%.44s",place.name);
            stationTag=tag;
            return;
        }
    }
    void cancelReturn(){resume.instance=0;}
    void rememberPage(){
        if(manager.resume&&!demo&&service.alive&&service.instance&&storage){
            ReturnPoint r{};
            r.instance=service.instance;r.screen=page==Options?previous:page;
            r.window=driveWindow;r.chart=plot;
            if(book.preview&&book.active()){
                r.id=book.active()->id;r.stamp=book.active()->stamp;r.checksum=book.activeCrc;
                if(book.onboard){
                    r.onboard=1;r.original=dialEnd;
                    if(!book.cacheLocal(storage,r.checksum))r.id=r.onboard=0;
                }else r.stationTag=stationTag;
            }
            bridge::write(storage,"resume.wlb",r);
        }
    }
    bool returningToManager=false;
    void minimise(){returningToManager=true;quit=true;}
    void resumePage(){
        if(!resume.instance||!service.alive)return;
        if(resume.instance==service.instance&&resume.screen<PageCount&&resume.screen!=Options&&
           resume.window<=2&&resume.chart<PlotCount){
            if(resume.id&&resume.onboard<=1&&book.restoreOffer(resume.onboard?storage:files,
                resume.id,resume.stamp,resume.checksum,resume.onboard)){
                const Route& restored=*book.active();
                useTripGoals(&restored);
                dialEnd=restored.line[restored.count-1].p;
                if(!resume.onboard)restoreStation(dialEnd,resume.stationTag);
                if(resume.onboard&&covered(resume.original)&&dialEnd.metres(resume.original)<121)dialEnd=resume.original;
                site=0;nextSites=0;
                book.locate(car.position(now),now);
            }
            go(int(resume.screen),false);
            driveWindow=int(resume.window);
            if(page==Efficiency)plot=Plot(resume.chart);
        }
        if(resume.onboard)bridge::clear(storage,"offline.wlb");
        cancelReturn();
    }
    enum {QuickCount=6};
    int quickCount()const{return musicShown()?QuickCount:QuickCount-1;}
    int tabNumber(int i)const{return !musicShown()&&i>=4?i+1:i;}
    int shortcut(int i)const{
        static const int slots[QuickCount]={CarPage,DrivePage,MapPage,BatteryPage,MusicPage,SettingsPage};
        return slots[tabNumber(i)];
    }
    int quickIndex(int slot)const{
        return slot==DrivePage?1:slot<MapPage?0:slot<BatteryPage?2:slot<LinkPage?3:
               slot==MusicPage&&musicShown()?4:quickCount()-1;
    }
    int pageCount()const{return musicShown()?PageCount:PageCount-1;}
    int toSlot(int index)const{return index+(!musicShown()&&index>=MusicPage);}
    int toIndex(int slot)const{return slot-(!musicShown()&&slot>MusicPage);}
    void turnColumn(int d){
        const int old=toIndex(cursorPage);
        const int column=(old/4+4+d%4)%4;
        cursorPage=toSlot(std::min(pageCount()-1,column*4+old%4));
    }
    // Manager choices are overlays. Switching to "app" restores the
    // in-app preference, even after a restart or an unrelated edit.
    struct Manager {
        enum Source {Automatic,Phone,Offline} source=Automatic;
        int start=-1,views=-1,music=-1;
        bool resume=true,background=true;
        void read(const nbt::app::Settings& s){
            auto flag=[&](const char* key){
                const char* v=s.get(key,"app");
                return !strcmp(v,"on")?1:!strcmp(v,"off")?0:-1;
            };
            views=flag("auto_views");music=flag("music");
            const char* routing=s.get("routing","auto");
            source=!strcmp(routing,"offline")?Offline:!strcmp(routing,"phone")?Phone:Automatic;
            background=flag("background")!=0;
            resume=strcmp(s.get("on_return","resume"),"start-page")!=0;
            const char* page=s.get("start_page","app");
            start=!strcmp(page,"car")?0:!strcmp(page,"drive")?6:!strcmp(page,"map")?1:
                  !strcmp(page,"charge")?3:!strcmp(page,"menu")?5:-1;
        }
    } manager;
    bool musicShown()const{return manager.music<0?prefs.music:manager.music!=0;}
    bool autoViews()const{return manager.views<0?prefs.autoViews:manager.views!=0;}
    int startup()const{
        const int slot=manager.start<0?prefs.start:manager.start;
        return !musicShown()&&slot==4?0:slot;
    }
    const char* startLabel()const{return startup()==5?"All pages":titles[starts[startup()]];}
    bool managed(int item)const{
        return !demo&&((item==MusicSetting&&manager.music>=0)||(item==AutoViews&&manager.views>=0)||
                       (item==StartPage&&manager.start>=0));
    }
    void applyManager(const nbt::app::Settings& settings){
        if(demo)return;
        const bool before=musicShown();
        const int focus=inShortcuts()?shortcut(quick):-1;
        auto source=manager.source;
        manager.read(settings);
        if(source!=manager.source){
            cancelDirect();
            if(remote.mode==Controls::Offer)remote.mode=remote.resume;
            if(remote.status!=Controls::Sent)remote.status=Controls::Idle;
        }
        if(!manager.resume)cancelReturn();
        if(page==Options&&editing&&managed(menu))cancelEdit();
        if(before!=musicShown()){
            musicVisibility(musicShown());
            if(focus>=0&&inShortcuts())quick=quickIndex(focus);
        }
    }
    void setMusic(bool on){
        prefs.music=on;
        if(!on&&starts[prefs.start]==Media)prefs.start=0;
        musicVisibility(musicShown());
    }
    void musicVisibility(bool on){
        if(!on){
            player=Player();audioChosen=false;radio.clear();radio.reports=0;
            if(previous==Media)previous=Vehicle;
            if(linkReturn==Media)linkReturn=-1;
            if(cursorPage==MusicPage)cursorPage=SettingsPage;
            int out=0;
            for(int i=0;i<depth;i++)if(trail[i]!=Media)trail[out++]=trail[i];
            depth=out;
            if(page==Media)go(Vehicle,false);
        }
        if(service.attached)service.listenForMusic(on);
    }
    // Change only the two live instruments, once per transition. A manual
    // selection, a red light or a missing sample cannot bounce the display.
    enum Activity {Uncertain,OnRoad,Plugged};
    Activity lastActivity=Uncertain;
    uint64_t droveSince=0;
    void followActivity(){
        if(demo)return;
        const double speed=kph();
        if(!(speed>=3))droveSince=0;
        else if(!droveSince||now<droveSince)droveSince=now;
        const Activity current=charging()&&speed==0?Plugged:
            droveSince&&now-droveSince>=1800&&car.fields[Car::Speed].at>droveSince?OnRoad:Uncertain;
        if(current==Uncertain||current==lastActivity)return;
        lastActivity=current;
        if(!autoViews()||choosingAction()||inShortcuts()||directory||controlsVisible||carView.open||tripView||chargeSummary||
           (page!=Drive&&page!=Charge))return;
        const int target=current==OnRoad?Drive:Charge;
        if(page==target)return;
        if(depth&&trail[depth-1]==target)--depth;
        go(target,false);direction=current==Plugged?1:-1;
    }
    // The top row is a focus layer. Browsing it never changes the page
    // underneath, including the directory cursor, unsaved edits and map zoom.
    bool inShortcuts()const{return quick>=0;}
    void focusShortcuts(){
        if(controlsVisible)toggleControls();
        cancelDirect();
        if(!inShortcuts())quick=quickIndex(directory?cursorPage:destinationIndex());
        resetArmed=false;
    }
    void moveShortcut(int steps){
        // Stop at Setup. The next detent left of Car lands on the first
        // item in All pages, even with a coalesced, high-speed turn.
        if(steps < -quick){
            showDirectory();
            cursorPage=CarPage;
        }else quick+=std::min(steps,quickCount()-1-quick);
    }
    void menuButton(){
        if(controlsVisible)toggleControls();
        if(inShortcuts()&&directory)quick=-1;
        else if(!directory)showDirectory();
        else minimise();
    }
    bool inputHelp=false,controlsVisible=false,voiceSample=false,voiceFailed=false;
    uint64_t heldOption=0,nextInputs=0;
    unsigned priorFeeds=0;
    bool doorsFresh()const{
        return sample.accessAt&&now>=sample.accessAt&&now-sample.accessAt<5500;
    }
    double electricRange()const{
        double range=car.value(Car::Range,now);
        return (std::isfinite(range)?range:sample.rangeKm)/1.609344;
    }
    double driveRange()const{
        if(!demo)return electricRange();
        return std::isfinite(sample.pack.soc)?prediction().energy.range():NAN;
    }
    double odometer()const{
        double odo=car.value(Car::Odometer,now);
        return (std::isfinite(odo)?odo:sample.odoKm)/1.609344;
    }
    bool inputsFresh()const{
        return car.inputs.fresh(now)&&std::isfinite(car.speed(now))&&car.polled&&
               now>=car.polled&&now-car.polled<1600;
    }
    int brakeVisual()const{
        return inputsFresh()&&std::isfinite(car.inputs.brake)?int(car.inputs.brake>0):-1;
    }
    bool roadSensors()const{return car.inputs.enabled&&!demo;}
    int secondsShown()const{return driveMap()?60:30<<driveWindow;}
    PeakPair drivePeaks()const{
        PeakPair r;
        if(charging()||!std::isfinite(sample.pack.kw())||!std::isfinite(kph()))return r;
        if(!demo){
            if(!sample.powerAt||now<sample.powerAt||now-sample.powerAt>=6000)return r;
            return service.attached?service.state.peaks:sessions.peaks.read(now);
        }
        const Trip& trip=active();
        if(trip.scenario==Charging||trip.scenario==Dropped)return r;
        for(int i=PeakPair::HoldMs/250-1;i>=0;--i){
            double s=trip.seconds-i*.25;
            if(s>=0&&s<trip.duration())r.take(now,trip.power(s));
        }
        return r;
    }
    int controlFocus=1;
    void toggleControls(){
        cancelDirect();
        controlsVisible=!controlsVisible;
        controlFocus=1;heldOption=0;
        direction=controlsVisible?1:-1;
        // Opening help cancels a pending double-confirmation.
        resetArmed=false;
    }
    void optionAction(){
        if(directory||controlsVisible)toggleControls();
        else options();
    }
    void optionDown(uint64_t ms){heldOption=ms?ms:1;}
    void optionUp(uint64_t ms){
        if(!heldOption)return;
        bool longHold=ms>=heldOption&&ms-heldOption>=560;
        heldOption=0;
        if(longHold){if(!controlsVisible)toggleControls();return;}
        optionAction();
    }
    int cursorPage=CarPage,linkReturn=-1;
    // Back only restores presentation state. Never replay a command, arm a
    // confirmation or restore a stale phone offer when retracing a visit.
    int trail[PageCount]={},depth=0;
    int guide=0,pinZoom=1,temperatureBin=-1,inspectSpeed=-1,driveWindow=1;
    enum Plot {Contours,Surface,Curves,Coverage,CellTemp,PlotCount};
    Plot plot=Contours;
    bool swapAxes=false;
    int direction=1;
    uint64_t rootNotice=0,zoomNotice=0;
    int priorValue=0,priorPage=Vehicle;
    Trip priorDemo;
    bool parkedEntry()const{
        // Destructive changes and fault scans need recent evidence of rest.
        // This cannot establish that the car is in Park.
        return demo||(!wasMoving&&kph()==0);
    }
    bool parkedSetting()const{return !demo&&menu==Forget;}
    void recheckMotion(){
        if(std::isfinite(kph()))wasMoving=kph()>0;
        if(parkedEntry())return;
        // An acknowledgement may never survive a speed timeout or a pull-away.
        resetArmed=false;
        if(page==Options&&editing&&parkedSetting())cancelEdit();
    }
    Trip station;
    RouteBook book{};
    Route offer{};
    offline::Planner planner;
    bool localOffer=false,tryLocal=false;
    uint32_t incidentRoute=0;
    uint64_t nextIncident=0;
    Geo origin{},destination{};
    char proposedName[53]={};
    uint64_t offered=0,requestedAt=0;
    uint32_t directId=0,offerCrc=0;
    Geo dialEnd{};
    Sample sample;
    PowerHealth health;
    Sessions sessions;
    Moving moving;
    Monitor monitor;
    bridge::Client service;
    Climate climate;
    bridge::Learning localLearning;
    const bridge::Learning& learning()const{return service.attached?service.state.learning:localLearning;}
    atlas::Chargers sites;
    atlas::FastChargers fast;
    atlas::Heights heights;
    atlas::RoadHeights terrain;
    atlas::Incline incline;
    unsigned chargerCount()const{return sites.count+fast.count();}
    atlas::Signature vectorPack,pointPack,postalPack;
    uint64_t checkPacks=0;
    atlas::Nearby near[12]={};
    // A detent selects a charger, not its (changing) rank by distance.
    Geo chosenStation{};
    bool holdStation=false,chosenLocal=false;
    // A postcode can be a search origin, never a vehicle fix, distance
    // along the active route, permission to send or estimate of arrival.
    Pick chargerPin{};
    bool byPin=false,choosingPin=false,returnToPin=false;
    // The temporary postcode editor borrows the search fields. Cancelling
    // restores the selection without rolling back a link receipt or request ID.
    struct PinContext {
        Matches hits;
        char query[49]={};
        int row=0,site=0,zoom=0;
        bool byPin=false,preview=false;
        Pick pin{};
    } savedPin;
    bool pinReady()const{return chargerPin.label[0]!=0;}
    bool canPick()const{return chargerCount()&&postcodes.count;}
    bool chargerCentre(Geo& p)const{
        if(byPin&&pinReady()){p=chargerPin.p;return true;}
        return position(p);
    }
    void findAround(){
        if(!canPick())return;
        savedPin.hits=remote.hits;savedPin.row=remote.row;
        memcpy(savedPin.query,remote.query,sizeof savedPin.query);
        savedPin.site=site;savedPin.zoom=pinZoom;savedPin.preview=returnToPin;
        savedPin.byPin=byPin;savedPin.pin=chargerPin;
        go(Places,false);
        choosingPin=true;remote.home=Controls::Postcode;remote.edit(true);remote.suggest(postcodes);
    }
    void nearbyPin(){
        if(!chargerCount()||!remote.local||unsigned(remote.row)>=remote.hits.count)return;
        chargerPin=remote.hits.items[remote.row];
        bool preview=remote.mode==Controls::Preview;
        go(Chargers,!choosingPin);
        byPin=true;returnToPin=preview;
    }
    atlas::Painter painter;
    nbt::app::Companion phone;
    nbt::app::CarData cds;
    const char *files=nullptr,*storage=nullptr;
    uint64_t now=0,nextScan=0,nextRead=0,nextSites=0;
    int status=0,menu=0,previous=Vehicle,rate=30,targetPct=80,band=10;
    int slot=-1,site=0,nearCount=0,zoom=1,layout=0;
    bool narrow=false,chase=true,freeChase=true,replay=false;
    TravelCourse course;
    MapTrack mapTrack;
    bool perspective()const{return book.active()?chase:freeChase;}
    bool arrow=true,markerChoice=true;
    Cockpit prefs,original;
    bool modelMenu()const{return menu==(demo?7:int(VehicleModel));}
    int instrumentRow()const{return demo?8:int(InstrumentLayout);}
    bool instrumentMenu()const{return menu==instrumentRow();}
    int themeRow()const{return demo?9:int(ColourTheme);}
    int cueRow()const{return demo?10:int(ControllerCues);}
    bool cueMenu()const{return menu==cueRow();}
    bool themeMenu()const{return menu==themeRow();}
    bool cockpitMenu()const{return modelMenu()||instrumentMenu()||themeMenu()||cueMenu()||(!demo&&(menu==DialSpeed||(menu>=StartPage&&menu<=ButtonFinish)));}
    bool wantStudio()const{
        return !directory&&(carView.open||page==Vehicle||page==Cabin||
                            (page==Options&&modelMenu()));
    }
    unsigned graphRate()const{
        return !demo&&!directory&&nativeActive()&&
            (carView.open?carView.view==vehicle3d::Inspector::Pack:page==Battery||(page==Drive&&!tripView)||(page==Options&&menu==PowerRate))?unsigned(prefs.rate):0;
    }
    enum {HelpPages=11};
    bool guideMenu()const{return menu==(demo?6:int(Guide));}
    int destinationIndex()const{
        for(int i=0;i<PageCount;++i)if(pages[i]==page)return i;
        return CarPage;
    }
    int highlighted()const{return inShortcuts()?shortcut(quick):directory?cursorPage:destinationIndex();}
    void showDirectory(int delta=0){
        cancelDirect();
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        if(page==Options){cancelEdit();resetArmed=false;}
        cursorPage=toSlot((toIndex(destinationIndex())+pageCount()+delta%pageCount())%pageCount());
        directory=true;minimiseFocus=false;quick=choice=-1;direction=-1;
    }
    void chooseDestination(){
        if(!inShortcuts()&&minimiseFocus){minimise();return;}
        int selected=highlighted();
        quick=-1;directory=minimiseFocus=false;
        if(pages[selected]==Options){
            if(page!=Options)options();
            else{cancelEdit();resetArmed=false;}
            menu=demo?1:int(Diagnostics);
            guide=0;inputHelp=false;
        }else go(pages[selected]);
    }
    // An offline pin is useful even without a handset. The help screen
    // borrows the viewport and restores the exact query, match and zoom.
    void linkHelp(){
        linkReturn=page;page=Link;direction=1;
    }
    bool controlsReady()const{return !demo&&remote.available(book.utc)>=2;}
    bool markerMenu()const{return menu==(demo?4:int(MapMarker));}
    bool showArrow()const{return page==Options&&markerMenu()&&editing?markerChoice:arrow;}
    void saveMarker(){
#ifndef WAYLINE_HEADUNIT
        if(demo){
            const char* prefs=getenv("WAYLINE_DESKTOP_PREFS");
            if(prefs&&*prefs){
                uint8_t marker=arrow?1:0;
                saveFailed=!storeFile(prefs,"map-marker.bin",&marker,1);
            }
            return;
        }
#endif
        persist();
    }
    bool compact()const{return narrow||layout==1;}
    // Only explicit saves become defaults. A downloaded route may supply its
    // own goals, but must not replace the driver's choices for free driving.
    struct ChargeGoals {
        uint32_t reserve=12,target=80,reserveTrip=0,targetTrip=0;
    } goals;
    bool goalsDirty=false;
    uint32_t routeId=0;
    void useTripGoals(const Route* r){
        if(page==Options&&editing&&(menu==Reserve||menu==Target))cancelEdit();
        routeId=r?r->id:0;
        reserve=r&&routeId!=goals.reserveTrip?r->reserve:goals.reserve;
        targetPct=r&&routeId!=goals.targetTrip?r->target:goals.target;
    }
    void loadGoals(){
        ChargeGoals saved;
        if(bridge::read(storage,"goals.wlb",saved)&&saved.reserve<=100&&saved.target>=5&&saved.target<=100)
            goals=saved;
        useTripGoals(nullptr);
    }
    bool demo=false,editing=false,psi=false,side=false,offline=false,ccs=true;
    bool saveFailed=false,resetArmed=false,diagFailed=false;
    bool localAuto=false,localWriteError=false;
    uint64_t localSignal=0,localRetry=0;
    State(){station.scenario=Charging;station.seconds=station.duration()*.80;}
    bool separate()const{return page==Charge && scenario!=Charging && scenario!=Dropped;}
    Trip& active(){return separate()?station:*static_cast<Trip*>(this);}
    const Trip& active()const{return separate()?station:*static_cast<const Trip*>(this);}
    double air()const{
        if(!demo)return car.outside(now);
        return scenario==Dropped?NAN:scenario==Winter?-3.:8.5;
    }
    double kph()const{return demo?active().speed()*1.609344:car.speed(now);}
    bool broadcastSpeed()const{return !demo&&radio.road.usable(now,kph());}
    bool speedView()const{
        return !directory&&!controlsVisible&&!carView.open&&
               (fullDrive()||(page==Options&&menu==PowerRate));
    }
    bool clusterSpeed()const{
        return !demo&&!broadcastSpeed()&&graphRate()==2&&
            speedView()&&sample.drive.speedAgrees(now,kph(),car.fields[Car::Speed].at);
    }
    double displayedKph()const{
        if(!demo&&!prefs.roadSpeed){
            const double mph=car.displayMph(now);
            if(std::isfinite(mph))return mph*1.609344;
        }
        return broadcastSpeed()?radio.road.kph:clusterSpeed()?sample.drive.speedKph:kph();
    }
    Moving tripTotals()const{
        if(!demo)return moving;
        Moving m;
        if(scenario==Dropped||scenario==Charging)return m;
        const double duration=std::min(seconds,Trip::duration());
        // Integrate only the positive lobes. Net energy comes from the
        // simulator's analytic SOC curve, so trip and graph agree.
        for(double s=0;s<duration;s+=.5){
            double dt=std::min(.5,duration-s);
            m.recovered+=std::max(0.,power(s+dt*.5))*dt/3600.;
        }
        m.used=m.recovered+(startSoc()-level())*.01*capacity();
        m.hours=duration/3600.;m.miles=miles();
        return m;
    }
    bool charging()const{
        return demo?(active().scenario==Charging&&active().seconds<active().duration()):sessions.charging(now);
    }
    bool followingDemo()const{return replay&&scenario!=Dropped&&scenario!=Charging;}
#ifndef WAYLINE_HEADUNIT
    // Only the README capture uses a fixed seat glow and example Settings
    // clock. Input, service deadlines and page transitions keep real time.
    bool guideStill=false;
#endif
    uint64_t seatLightTime()const{
#ifndef WAYLINE_HEADUNIT
        if(guideStill)return 650;
#endif
        return now;
    }
    int clock()const{
#ifndef WAYLINE_HEADUNIT
        if(guideStill&&!demo&&page==Options)return 14*60+19;
#endif
        return demo&&(!followingDemo()||separate())?minute(active().seconds):ukMinute(book.utc);
    }
    double carLevel()const{
        if(demo||std::isfinite(sample.pack.soc))return sample.pack.soc;
        return verifiedCDS?car.value(Car::Reported,now):NAN;
    }
    // Display-only fallback. A raw CDS percentage is never substituted into
    // the range model, charging estimates or EV export before verification.
    double shownLevel()const{
        if(std::isfinite(sample.pack.soc)||demo)return sample.pack.soc;
        return car.value(Car::Reported,now);
    }
    const char* shownSource()const{
        return cdsOnly()?(verifiedCDS?"BMW battery":"Unverified"):"Battery";
    }
    bool cdsOnly()const{
        return !demo&&!std::isfinite(sample.pack.soc)&&std::isfinite(car.value(Car::Reported,now));
    }
    bool unverifiedDisplay()const{return cdsOnly()&&!verifiedCDS;}
    bool unverified()const{return unverifiedDisplay()&&!std::isfinite(book.phoneLevel());}
    const char* sourceLabel()const{
        return phoneBattery()?batterySource():cdsOnly()?(verifiedCDS?"BMW CDS":"Verify CDS"):"Battery";
    }
    double routeLevel()const{return std::isfinite(carLevel())?carLevel():book.phoneLevel();}
    bool phoneBattery()const{return !std::isfinite(carLevel())&&std::isfinite(book.phoneLevel());}
    const char* batterySource()const{return book.levelCode>100?"Phone estimate":"Route charge";}
    Estimate prediction()const{
        Estimate e;
        if(demo&&!followingDemo())e.demo(*this,reserve,minute(seconds));
        else e.calculate(book,now,climate,air(),kph(),routeLevel(),reserve,sample.pack.temp,&terrain);
        return e;
    }
    bool position(Geo& p)const{
        if(demo&&!followingDemo()){p=Geo::degrees(-1.25762,51.75198);return scenario!=Dropped;}
        if(car.position(now).valid(now)){p=Geo::degrees(car.gps.lon,car.gps.lat);return true;}
        if(book.ready(now)){p=book.active()->point(book.progress);return true;}
        return false;
    }
    const Station* phoneSite(int index)const{
        if(const Feed* f=book.feed())for(unsigned i=0;i<f->nStops;i++){
            const Station& a=f->stops[i];
            if((book.ready(now)&&a.at+30<book.progress))continue;
            if(index--==0)return &a;
        }
        return nullptr;
    }
    bool useLocal()const{return (byPin&&page==Chargers)||offline||!phoneSite(0);}
    // One downward jog cycles the available filters. Never strand the driver
    // on an empty local filter when a route or a vehicle fix is available.
    enum ChargerView {LocalCCS,LocalAll,OnRoute,AtCar,ChargerFiles};
    ChargerView nextChargerView()const{
        if(!useLocal())return LocalCCS;
        if(ccs&&sites.count)return LocalAll;
        if(phoneSite(0))return OnRoute;
        Geo p;
        return byPin&&position(p)?AtCar:!sites.count?ChargerFiles:LocalCCS;
    }
    const char* chargerAction()const{
        switch(nextChargerView()){
            case LocalCCS:return useLocal()?"CCS only":"Nearby CCS";
            case LocalAll:return "All plugs";
            case OnRoute:return "Along route";
            case AtCar:return "Near car";
            case ChargerFiles:return "Map files";
        }
        return "";
    }
    int count()const{
        if(useLocal())return nearCount;
        int i=0;while(phoneSite(i))i++;
        return i;
    }
    bool granted()const{return service.attached?service.alive&&service.state.available:monitor.available();}
    bool automatic()const{return service.attached?service.alive&&service.state.automatic:localAuto;}
    bool readSettingError()const{return service.attached?service.alive&&service.state.consentError:localWriteError;}
    bool readingSwitch()const{return automatic()||nativeActive();}

    void pauseLocal(uint64_t lostSpeedAt=0){
        monitor.pause(lostSpeedAt);sessions.pause();sessions.peaks.clear();moving.pause();climate.resetStep();
        sample=Sample();diagFailed=false;localRetry=0;
    }
    void followLocalSignal(){
        // The viewer is the only poller. Never start on a cached speed snapshot.
        if(!localAuto)return;
        if(std::isfinite(car.speed(now)))localSignal=now;
        if(monitor.active()){
            if(localSignal&&now-localSignal>15000)pauseLocal(now);
        }else if(car.heartbeat==now&&now>=localRetry){
            diagFailed=!monitor.start();
            localRetry=diagFailed?now+5000:0;
        }
    }
    bool nativeActive()const{return service.attached?service.alive&&service.state.enabled:monitor.active();}
    bool sharing()const{return service.attached?service.alive&&service.state.sharing:board.share.active(now);}
    bool companionReady()const{return service.attached?service.alive&&service.state.companionReady:phone.available();}
    bool enabled()const{return nativeActive();}
    const char* diagText()const{
        if(service.attached&&!service.alive)return service.fault?"Service error":"Connecting";
        if(service.awaiting)return "Updating";
        using D=nbt::app::Diag;
        if(!granted()||!car.connected)return "Setup needed";
        if(readSettingError())return "Check settings";
        if(diagFailed)return "Cannot start";
        if(!enabled())return automatic()?"Waiting for speed":"Off";
        if(!sample.powerAt&&health.issue&&health.issueAt>=health.last&&nativeActive())return health.reason();
        if(sample.powerAt)return "Reading";
        if(status==D::kBusy)return "Gateway busy";
        if(status==D::kNoRoute)return "No gateway";
        if(status==D::kNoChannel)return "Unavailable";
        if(status==D::kRefused)return "Not granted";
        if(status==D::kTimeout)return "No reply";
        if(status==D::kMalformed)return "Unsupported";
        return "Waiting";
    }
    void start(const char* userFiles,const char* dataDir,bool simulation,bool background){
        files=userFiles;storage=dataDir;demo=simulation;
        if(demo){
            page=Journey;menu=1;
#ifndef WAYLINE_HEADUNIT
            uint8_t marker=0;
            if(readFile(getenv("WAYLINE_DESKTOP_PREFS"),"map-marker.bin",&marker,1)==1&&marker<=1)arrow=marker==1;
            book.scan(files,0);
            replay=book.active()!=nullptr;
#endif
            // Clearly labelled illustrative observations. Never saved to the
            // live profile. Sparse extremes still expose unsupported cells.
            for(int i=0;i<FineGrid::Temps;i++)for(int j=0;j<FineGrid::Speeds;j++){
                const double mph=FineGrid::mph(j)+2.5,c=FineGrid::degrees(i)+1;
                const double cold=std::max(0.,19.-c),hot=std::max(0.,c-22.);
                const double eff=4.72-.00054*(mph-32)*(mph-32)-4./mph-
                    cold*(.023+.52/(mph+6.))-.037*hot;
                const double exposure=exp(-.5*(pow((c-13.)/8.4,2)+pow((mph-52.)/29.,2)));
                const double miles=exposure*(105.+58.*cos(.21*mph)+17.*cos(.37*c));
                if(miles<2.)continue;
                const double share[]={.07,.22,.40,.24,.07},factor[]={1.21,1.09,1.,.99,1.07};
                double norm=0;
                for(int k=0;k<5;k++)norm+=share[k]*factor[k];
                for(int k=0;k<5;k++){
                    const double d=miles*share[k],energy=d/eff*factor[k]/norm;
                    const double aux=.4+.10*fabs(c-20.)+.095*fabs(k-2.);
                    climate.fine.add(i,j,d,energy,d/mph,k,aux);
                    climate.add(Climate::temp(c),Climate::band(mph),d,energy,d/mph,k,aux);
                }
            }
            climate.importFine();
        }else{
            prefs.load(storage);
            loadGoals();
            bridge::read(storage,"free-map.wlb",book.dismissedThrough);
            uint8_t source=0;
            if(musicShown()&&readFile(storage,"audio.bin",&source,1)==1&&source<=1){
                player.source=Player::Source(source);audioChosen=true;
            }
            directory=startup()==5;
            page=directory?Vehicle:starts[startup()];
            car.connected=cds.init();
            if(background){
                service.listenForMusic(musicShown());service.init(storage);
                if(bridge::read(storage,"resume.wlb",resume))bridge::clear(storage,"resume.wlb");
                if(!manager.resume)cancelReturn();
                if(!resume.instance||!resume.onboard)bridge::clear(storage,"offline.wlb");
            }
            else {
                monitor.init();
                localLearning.init(storage);
                localAuto=monitor.available()&&car.connected&&roadSensors()&&
                    bridge::localReadDefault(storage,localWriteError);
            }
            if(!background&&phone.init())board.show(phone,Request());
            climate.load(storage);
            uint8_t prefs[12]={};
            if(readFile(storage,"settings.bin",prefs,sizeof prefs)==sizeof prefs&&
               le32(prefs+8)==crc(prefs,8)&&prefs[4]<=1&&prefs[5]<=1&&prefs[7]<=31&&
               ((!memcmp(prefs,"WLS1",4)&&prefs[6]<4)||(!memcmp(prefs,"WLS2",4)&&prefs[6]<FineGrid::Speeds))){
                static const int legacy[]={3,7,10,13};
                band=prefs[3]=='1'?legacy[prefs[6]]:prefs[6];
                psi=prefs[4];side=prefs[5];ccs=prefs[7]&1;layout=(prefs[7]>>1)&1;chase=!(prefs[7]&4);arrow=prefs[7]&8;verifiedCDS=prefs[7]&16;
            }
        }
        packs(true);
        if(!demo||replay)painter.start(files);
    }
    void persist(){
        if(demo||!storage||!*storage)return;
        uint8_t p[12]={'W','L','S','2',uint8_t(psi),uint8_t(side),uint8_t(band),uint8_t(ccs+2*layout+4*(!chase)+8*arrow+16*verifiedCDS)};
        uint32_t sum=crc(p,8);memcpy(p+8,&sum,4);
        bool saved=prefs.save(storage);
        saved=storeFile(storage,"settings.bin",p,sizeof p)&&saved;
        if(goalsDirty&&bridge::write(storage,"goals.wlb",goals))goalsDirty=false;
        saveFailed=(!service.attached&&!localLearning.checkpoint(storage,climate))||!saved||goalsDirty;
    }
    void shown(){
        // iDrive can take focus between a key press and its release. Never
        // finish a long press, confirmation or parked scan on the way back.
        heldOption=0;resetArmed=false;voiceSample=false;
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        nextScan=nextRead=nextInputs=nextSites=0;
        mapTrack=MapTrack();
        service.shown();
    }
    void shutdown(){
        cancelEdit();planner.stop();painter.stop();postcodes.close();
        service.close();
        if(returningToManager)rememberPage();
        if(board.share.began)board.revoke(phone);
        monitor.stop();persist();
    }
    const atlas::Region* region()const{
        return atlas::identify(vectorPack.header,'V');
    }
    unsigned long long mapBytes()const{
        // Includes any leftover GB postcode or inactive network from a previous region.
        return (0ULL+std::max(0L,vectorPack.bytes)+std::max(0L,pointPack.bytes)+
            std::max(0L,postalPack.bytes)+fast.bytes()+heights.bytes()+std::max(0L,planner.diskBytes));
    }
    void packs(bool force){
        if(force||!checkPacks||now>=checkPacks){
            bool changed=vectorPack.changed(files,"uk.wlv");
            if(changed){planner.cancel();nearCount=site=0;nextSites=0;}
            if(changed||force)painter.reload();
            const atlas::Region* expected=region();
            if(pointPack.changed(files,"uk.wlc")||changed||force){
                sites.open(files,expected);nearCount=0;nextSites=0;
            }
            if(heights.refresh(files,force||changed,expected,expected?le32(vectorPack.header+8):0))
                climate.resetStep();
            if(fast.refresh(files,force)){nearCount=0;nextSites=0;}
            if(!expected&&sites.count)expected=sites.region;
            if(postalPack.changed(files,"gb.wlx")||changed||force){
                if(!expected||expected->uk())postcodes.open(files);
                else{postcodes.close();postcodes.rejected=false;}
                if(remote.mode==Controls::Keyboard)remote.suggest(postcodes);
            }
            if(!demo)planner.scan(files,expected,region()?le32(vectorPack.header+8):0);
            checkPacks=now+15000;
        }
    }
    void scan(){
        packs(false);
        uint32_t held=book.dismissedThrough;
        book.scan(files,book.utc);
        if(held&&!book.dismissedThrough)bridge::clear(storage,"free-map.wlb");
        if(!book.active()&&remote.home==Controls::End)remote.home=Controls::Postcode;
        const Route* r=book.active();
        if((r?r->id:0)!=routeId){
            useTripGoals(r);
            site=0;nextSites=0;
        }
        nextScan=now+3000;
    }
    void faultPress(){
        auto& f=faults;
        if(f.busy()){f.stop(FaultScan::Interrupted);return;}
        if(f.unit<0&&f.cursor>0){f.open();return;}
        if(f.unit>=0&&f.detail>0){f.unit=-1;return;}
        if(!demo&&!nativeActive()){
            options();menu=Diagnostics;
            return;
        }
        if(!parkedEntry()){f.note=FaultScan::NeedPark;return;}
        f.start();
    }
    void updateFaults(){
        auto& f=faults;
        bool ready=page==Faults&&!directory&&parkedEntry()&&(demo||nativeActive());
        if(!service.attached&&!demo)monitor.stationaryUntil(ready?car.fields[Car::Speed].at+4000:0);
        if(!f.busy())return;
        if(!ready){f.stop(!parkedEntry()?FaultScan::NeedPark:FaultScan::Interrupted);return;}
        if(f.pending){
            FaultResult reply=service.attached?service.state.codes:monitor.faultSnapshot();
            if(!f.accept(reply,now)&&now>=f.deadline)f.stop(FaultScan::Lost);
            return;
        }
        if(now<f.after)return;
        if(demo){
            FaultResult result;
            result.ticket=f.ticket(now);result.at=now;result.unit=uint8_t(f.job);
            if(f.job==2)result.status=nbt::app::Diag::kTimeout;
            if(f.job==5){
                const uint8_t example[]={0x59,2,0xff,0xe0,0xab,0x01,0x08,0xe0,0xab,0x02,0x04};
                result.decode(example,sizeof example);
            }
            f.accept(result,now);return;
        }
        unsigned ticket=f.ticket(now);
        bool sent=service.attached?service.send(bridge::ReadCodes,nullptr,ticket,unsigned(f.job)):
            monitor.readFaults(ticket,f.job,car.fields[Car::Speed].at+4000);
        if(!sent)f.stop(FaultScan::Busy);
    }
    void tick(uint64_t ms){
        now=ms;
        if(heldOption&&now>=heldOption&&now-heldOption>=560){
            if(!controlsVisible)toggleControls();else heldOption=0;
        }
        player.track.expire(book.utc);
        radio.readUpdates(now,musicShown());
        if(demo){
            if(replay){
                const auto& route=*book.active();
                book.utc=route.stamp+int64_t(seconds);
                book.progress=std::min(double(route.length),miles()/kMiles);
                if(seconds>=duration())book.progress=route.length;
                book.matched=followingDemo();book.fixAt=now;
            }
            sample=Sample();
            sample.pack=active().sample();
            if(scenario!=Dropped)sample.aux=.94+.08*sin(active().seconds*.023);
            if(scenario!=Dropped){
                auto& s=sample.drive;
                s.rpm=scenario==Charging?0:std::round(kph()*7.4*1000/(60*2.18));
                s.torque=s.rpm>10?std::max(-240.,std::min(240.,-9549.*sample.pack.kw()/s.rpm)):0;
                s.request=s.torque*1.02;
                s.motor[0]=scenario==Charging?30:62+.8*sin(active().seconds*.029);
                s.motor[1]=s.motor[0]+.8;
                s.phases[0]=42.5;s.phases[1]=42.2;s.phases[2]=43.7;s.converter=38.2;
                s.soh=96;s.supply=13.8;
                s.ac[0]=s.ac[1]=s.ac[2]=0;
                s.shaftAt=s.motorAt=s.inverterAt=s.chargerAt=s.healthAt=now;
            }
            if(scenario!=Dropped)for(int i=0;i<4;i++){
                sample.tyres[i].bar=(i<2?2.28:2.68)+.02*(i%2);
                sample.tyres[i].setBar=i<2?2.3:2.7;
                sample.tyres[i].months=45+i;
                sample.tyres[i].degrees=(i<2?17:19)+(i%2);
                sample.tyres[i].readAt=now>12000?now-9000-i*500:now;
            }
        }else{
            book.utc=utcNow();
            if(now>=nextScan)scan();
            const ReadingPlan plan=ReadingPlan::visible(*this);
            const bool changed=plan.feeds!=priorFeeds;
            priorFeeds=plan.feeds;
            if(car.connected&&(changed||now>=nextRead)){
                car.poll(cds,now,false,false,plan.feeds);
                nextRead=now+(speedView()?
                    int(ReadingPlan::SpeedPeriod):page==Journey||plan.rate?175:500);
                if(!service.attached)followLocalSignal();
            }
            if(car.connected&&roadSensors()&&(changed||now>=nextInputs)){
                car.inputs.read(cds,now,plan.feeds);
                nextInputs=now+ReadingPlan::DriverPeriod;
            }
            // A lost speed signal must not unlock a previously moving car.
            recheckMotion();
            course.observe(car.position(now),car.speed(now),now);
            const bool showGrade=((page==Journey||driveMap())&&!book.active())||(page==Efficiency&&plot==Coverage);
            if(showGrade&&!directory&&!controlsVisible)
                incline.observe(heights,car.gps,course.radians,course.at,car.speed(now),now);
            else incline=atlas::Incline();
            book.locate(car.position(now),now);
            if(phone.available()){
                nbt::app::Companion::Event event;
                for(int i=0;i<8&&phone.next(&event);i++){
                    if(musicShown()&&player.track.receive(event.id,event.value,book.utc))continue;
                    if(!strcmp(event.id,"progress"))book.event(event.value,book.utc,now);
                    if(!strcmp(event.id,"desk"))board.receipt.parse(event.value,book.utc);
                }
                remote.receipt=board.receipt;
                board.tick(phone,book.utc);
            }
            if(service.attached){
                service.foregroundRate(plan.rate,plan.panels);
                service.tick(now,book,sample,sessions,climate);
                resumePage();
                if(service.alive){moving=service.state.moving;health=service.state.powerHealth;}
                remote.receipt=service.alive?service.state.receipt:Receipt();
                player.track=musicShown()&&service.alive?service.state.track:NowPlaying();
                status=int(service.state.status);diagFailed=service.state.failed;
                saveFailed=goalsDirty||service.fault||service.state.profileError||learning().saveError;
            }else{
            monitor.backgroundReads(localLearning.enabled,sessions.firstPositive||charging(),board.share.active(now),
                                    broadcastSpeed()?0:car.speedWindow(now));
            monitor.foregroundRate(plan.rate,now+1300,plan.panels);
            sample=monitor.snapshot(now,&status,&health);
            board.refresh(phone,now,book.utc,car,sample);
            double h=localLearning.enabled?heights.atCar(car,now):NAN;
            localLearning.record(storage,climate,now,sample,sessions.last,kph(),air(),
                                 std::isfinite(h)?h:car.altitude.fresh(now),std::isfinite(h));
            moving.step(sample.powerAt,kph(),sample.pack.kw());
            sessions.step(sample,kph(),now);
            }
            if(speedView()&&std::isfinite(kph())){
                const bool assisted=clusterSpeed();
                speedRate.observe(now,broadcastSpeed()?radio.road.at:assisted?
                    sample.drive.speedAt:car.fields[Car::Speed].at,assisted);
            }else speedRate.clear();
            for(int i=0;i<DriveInputs::DoorCount;i++)
                car.inputs.doors[i]=doorsFresh()?sample.doors[i]:NAN;
            remote.update(files,book.utc,now);
            updateOffer();
            refreshIncidents();
            followActivity();
        }
        terrain.advance(heights,book);
        updateFaults();
        if(choice>=choices())choice=-1;
        if(page==Chargers)updateChargers();
    }
    void updateChargers(){
        if(!directRouting()){
            Geo p;
            if(!chargerCentre(p)){nearCount=0;nextSites=0;}
            else if(now>=nextSites){
                nearCount=sites.nearby(p,near,12,ccs);
                nearCount=fast.append(p,near,12,nearCount);
                nextSites=now+7000;
            }
        }
        // The phone's route feed can also change while a request is pending.
        // Never leave a stale row index for the renderer or a second press.
        const int n=count();
        site=std::max(0,std::min(n-1,site));
        if(!holdStation)return;
        if(n&&chosenLocal==useLocal()){
            const Geo current=stationPoint();
            if(current.lon==chosenStation.lon&&current.lat==chosenStation.lat)return;
            for(int i=0;i<n;i++){
                const Geo p=chosenLocal?near[i].place.p:phoneSite(i)->p;
                if(p.lon==chosenStation.lon&&p.lat==chosenStation.lat){site=i;return;}
            }
        }
        holdStation=false;
    }
    // The paired phone must explicitly offer traffic for this session.
    // Request a refresh for the accepted phone route only. The single
    // companion slot always gives interactive commands priority.
    bool incidentRequest(Request& msg){
        if(demo||manager.source==Manager::Offline||!remote.incidents(book.utc)||
           !book.preview||book.onboard||!book.ready(now)||!book.active()||
           remote.status==Controls::Sent||remote.mode==Controls::Offer||
           book.progress+40>=book.active()->length||!std::isfinite(book.progress)||
           book.progress<0||(incidentRoute==book.active()->id&&now<nextIncident))return false;
        msg.stamp=uint32_t(book.utc);
        msg.id=uint32_t(now*2654435761u)^(++remote.counter)^msg.stamp;
        if(!msg.id)msg.id=1;
        msg.type='I';
        // Round progress down to 100 m. No GPS coordinates or battery
        // readings are included in the refresh request.
        snprintf(msg.data,sizeof msg.data,"%08X,%u",book.active()->id,unsigned(book.progress/100.)*100);
        return msg.ok(book.utc);
    }
    void refreshIncidents(){
        Request msg;
        if(!incidentRequest(msg))return;
        bool ok=service.attached?service.send(bridge::Handset,&msg):board.show(phone,msg);
        incidentRoute=book.active()->id;nextIncident=now+(ok?240000:30000);
    }
    void request(char cmd,const char* data){
        if(demo){remote.status=Controls::NoLink;return;}
        if(!remote.start(cmd,data,now,book.utc))return;
        bool ok=service.attached?service.send(bridge::Handset,&remote.sent):board.show(phone,remote.sent);
        if(!ok)remote.status=Controls::Unavailable;
    }
    static bool covered(Geo p){
        return p.valid()&&(p.lon||p.lat);
    }
    bool canSnap(Geo p)const{
        return covered(p)&&(!planner.info.region||planner.info.region->roadBounds(p.lon,p.lat));
    }
    bool hasGraph()const{return !demo&&planner.installed==offline::Ready;}
    bool localRoute()const{
        return hasGraph()&&manager.source!=Manager::Phone&&
            (manager.source==Manager::Offline||remote.available(book.utc)<3);
    }
    bool placeNeedsLink()const{return !controlsReady()&&!localRoute()&&manager.source!=Manager::Offline;}
    bool reviewOnly()const{return !localRoute()&&manager.source!=Manager::Offline&&remote.available(book.utc)==2;}
    Controls::Status routeRequirement(Geo p)const{
        if(!localRoute()){
            if(manager.source==Manager::Offline)return Controls::NeedGraph;
            if(demo||!remote.available(book.utc))return Controls::NoLink;
            if(remote.available(book.utc)<3)return Controls::NeedRoutes;
        }
        const Fix f=car.position(now);
        if(!f.valid(now))return Controls::NeedGPS;
        const Geo start=Geo::degrees(f.lon,f.lat);
        if(!covered(p)||!covered(start)||(localRoute()&&(!canSnap(p)||!canSnap(start))))return Controls::OutsideMap;
        return Controls::Idle;
    }
    bool canRequestRoute(Geo p)const{return routeRequirement(p)==Controls::Idle;}
    bool routing()const{return remote.status==Controls::Sent&&(remote.sent.type=='R'||remote.sent.type=='L');}
    bool localSearch()const{return routing()&&remote.sent.type=='L';}
    bool directRouting()const{return directId&&directId==remote.sent.id&&routing();}
    bool offDialRoute()const{
        return page==Journey&&book.preview&&book.active()&&book.off&&!book.waiting;
    }
    bool canRecalculate()const{return offDialRoute()&&canRequestRoute(dialEnd);}
    void cancelDirect(){
        if(page!=Chargers&&!directId&&!routing()&&!tryLocal)return;
        if(localSearch())planner.cancel();
        tryLocal=false;
        if(routing()||remote.status!=Controls::Sent)remote.status=Controls::Idle;
        directId=0;
    }
    Geo stationPoint()const{
        if(useLocal()&&site>=0&&site<nearCount)return near[site%12].place.p;
        const Station* s=phoneSite(site);
        return s?s->p:Geo{};
    }
    const char* stationAction()const{
        if(directRouting())return "Cancel route";
        return canRequestRoute(stationPoint())?"Navigate":"Route details";
    }
    void calculateLocal(bool direct){
        auto& c=remote;
        tryLocal=false;localOffer=true;directId=0;
        const Fix fix=car.position(now);
        if(!fix.valid(now)){c.status=Controls::NeedGPS;return;}
        origin=Geo::degrees(fix.lon,fix.lat);
        if(!canSnap(origin)||!canSnap(destination)){c.status=Controls::OutsideMap;return;}
        offline::Query q;
        q.start=origin;q.end=destination;q.heading=course.radians;
        q.capacity=Trip::capacity();q.reserve=reserve;q.target=targetPct;
        q.stamp=uint32_t(book.utc);q.id=uint32_t(now*2654435761u)^(++c.counter)^q.stamp;
        if(!q.id)q.id=1;
        snprintf(q.name,sizeof q.name,"%s",proposedName);
        if(!planner.start(files,q)){c.status=Controls::GraphError;return;}
        c.sent=Request();c.sent.type='L';c.sent.id=q.id;c.sent.stamp=q.stamp;
        c.status=Controls::Sent;requestedAt=now;c.expires=now+60000;
        directId=direct?q.id:0;
    }
    void share(Geo p,const char* label,bool direct=false){
        char data[49];
        if(remote.status==Controls::Sent)return;
        Controls::Status need=routeRequirement(p);
        if(need==Controls::Idle){
            origin=Geo::degrees(car.gps.lon,car.gps.lat);destination=p;
            snprintf(proposedName,sizeof proposedName,"%.52s",label);
            if(localRoute()){calculateLocal(direct);return;}
            snprintf(data,sizeof data,"%d,%d,%d,%d",int(origin.lat),int(origin.lon),int(p.lat),int(p.lon));
            requestedAt=now;localOffer=false;
            request('R',data);
            tryLocal=manager.source==Manager::Automatic&&hasGraph();
            directId=direct&&routing()?remote.sent.id:0;
            if(tryLocal&&!routing())calculateLocal(direct);
            return;
        }
        // A charger is a Navigate action, never permission to open the
        // phone. Only a separately labelled place review uses G.
        if(direct||need!=Controls::NeedRoutes||!controlsReady()){remote.status=need;return;}
        snprintf(data,sizeof data,"%d,%d",int(p.lat),int(p.lon));request('G',data);
    }
    // The network round trip can take several seconds. Check a bounded
    // prefix of the returned road rather than distance from the old fix.
    // Do not snap onto a much later return leg that crosses the same road.
    double offerLimit()const{
        return 240.+.055*(now>=requestedAt?std::min<uint64_t>(now-requestedAt,180000):0);
    }
    Controls::Status checkOffer()const{
        if(now<offered||now-offered>120000)return Controls::TimedOut;
        const Fix f=car.position(now);
        if(!f.valid(now))return Controls::NeedGPS;
        Geo here=Geo::degrees(f.lon,f.lat);
        double away=0;
        offer.match(here,0,here.metres(offer.line[0].p)<75?240.:offerLimit(),away);
        return away<=65?Controls::Idle:Controls::OffRoute;
    }
    void useOffer(){
        remote.status=checkOffer();
        if(remote.status!=Controls::Idle){
            if(remote.mode==Controls::Offer)remote.mode=remote.resume;
            directId=0;return;
        }
        stationTag=page==Chargers&&useLocal()&&!localOffer?chargerTag(offer.name):0;
        book.accept(offer,offerCrc,localOffer);dialEnd=destination;useTripGoals(&offer);
        site=0;nextSites=0;book.locate(car.position(now),now,offerLimit());
        go(Journey);
    }
    void updateOffer(){
        auto& c=remote;
        offline::Result local=planner.poll(offer);
        if(c.mode==Controls::Offer){
            Controls::Status check=checkOffer();
            if(check!=Controls::Idle){c.mode=c.resume;c.status=check;}
        }
        if(directId&&page==Journey&&!offDialRoute()){cancelDirect();return;}
        if(tryLocal&&c.sent.type=='R'&&c.status!=Controls::Sent){
            tryLocal=false;
            if(c.status==Controls::Unavailable||c.status==Controls::TimedOut||c.status==Controls::Empty||
               c.status==Controls::NoLink||c.status==Controls::OpenPhone){
                calculateLocal(directId&&directId==c.sent.id);return;
            }
        }
        if(!routing())return;
        if(localSearch()){
            if(now>=c.expires){
                planner.cancel();c.status=Controls::TimedOut;directId=0;return;
            }
            if(local==offline::Searching)return;
            if(local!=offline::Ready||offer.id!=c.sent.id){
                c.status=Controls::GraphError;directId=0;return;
            }
            offerCrc=0;
        }else{
            if(now<c.checkAt)return;
            c.checkAt=now+600;
            if(!book.loadOffer(files,offer,c.sent.id,c.sent.stamp,origin,destination,book.utc))return;
            offerCrc=le32(book.bytes+8);tryLocal=false;
        }
        if(directRouting()&&destination.metres(offer.line[offer.count-1].p)>150){
            c.status=Controls::NeedAccess;directId=0;return;
        }
        snprintf(offer.name,sizeof offer.name,"%s",proposedName);
        offered=now;
        if(directRouting()){
            if((page!=Chargers&&!offDialRoute())||directory||inShortcuts()||controlsVisible){cancelDirect();return;}
            useOffer();return;
        }
        c.status=Controls::Idle;
        if(page!=Places&&!(page==Options&&previous==Places))return;
        c.resume=c.mode;c.mode=Controls::Offer;
        c.status=checkOffer();
        if(c.status!=Controls::Idle)c.mode=c.resume;
    }
    // Hardware keys open their primary page directly. Subsequent presses
    // step through the same column as All pages, without growing BACK history.
    int lastNavKey=-1;
    int nextNav(int key)const{
        const int slot=destinationIndex();
        if(directory||inShortcuts()||slot<MapPage||slot>ChargerPage||
           (key!=page&&lastNavKey!=key)||(page==Places&&remote.mode!=Controls::Home))return key;
        return pages[slot==ChargerPage?MapPage:slot+1];
    }
    void navigationKey(int key){
        const int target=nextNav(key);
        const bool step=target!=key||lastNavKey==key;
        go(target,!step);lastNavKey=key;direction=1;
    }
    bool phoneSettingsKey()const{return page==Link&&!directory&&!inShortcuts()&&!demo;}
    void communicationKey(){
        if(phoneSettingsKey()){options();menu=ShareEV;}
        else go(Link);
    }
    void go(int target,bool record=true){
        lastNavKey=-1;
        if(target==Media&&!musicShown())return;
        // A shortcut from an overlay remembers the page under it.
        cancelDirect();
        int from=page==Options?previous:page;
        if(from==Link&&linkReturn>=0)from=linkReturn;
        if(record&&target!=from){
            if(depth&&trail[depth-1]==target)--depth;
            else{
                if(depth==PageCount){
                    for(int i=1;i<depth;i++)trail[i-1]=trail[i];
                    --depth;
                }
                trail[depth++]=from;
            }
        }
        direction=record?1:-1;
        carView.open=false;chargeSummary=false;tripView=doorView=false;
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        if(target==Faults){faults.unit=-1;faults.cursor=faults.detail=0;}
        if(target==Efficiency){
            temperatureBin=inspectSpeed=-1;plot=Contours;swapAxes=false;
        }
        quick=choice=-1;directory=minimiseFocus=false;
        if(page==Options){cancelEdit();resetArmed=false;persist();}
        if(remote.status==Controls::Sent&&(remote.sent.type=='R'||remote.sent.type=='F'))remote.status=Controls::Idle;
        if(remote.status!=Controls::Sent)remote.status=Controls::Idle;
        remote.mode=Controls::Home;
        page=target;linkReturn=-1;
        if(target==Media){
            player.panel=Player::Controls;
            if(!audioChosen)player.source=!player.track.live(book.utc)&&(radio.serviceAt||radio.textAt)?Player::Factory:Player::Phone;
        }
        choosingPin=returnToPin=false;
        if(target==Chargers){
            Geo here;
            byPin=pinReady()&&!position(here)&&!phoneSite(0);
            nextSites=0;site=0;nearCount=0;holdStation=false;
        }
    }
    bool mapZoomable()const{
        return page==Journey&&(book.ready(now)||(!book.active()&&car.position(now).valid(now)));
    }
    void changeZoom(int& level,int amount){
        level=std::max(0,std::min(4,level+std::max(-4,std::min(4,amount))));
        zoomNotice=now+1200;
    }
    bool hasSession()const{
        return demo?std::isfinite(sample.pack.soc):sessions.trace.count>0;
    }
    int graphSpeed()const{
        const int s=FineGrid::band(kph()/1.609344);
        return inspectSpeed>=0?inspectSpeed:s>=0?s:band;
    }
    int graphTemp()const{
        const int a=FineGrid::temp(air());
        return temperatureBin>=0?temperatureBin:a>=0?a:int(FineGrid::Reference);
    }
    bool speedAxis()const{return swapAxes;}
    void switchPlot(int step=1){
        swapAxes=false;
        plot=Plot((int(plot)+step+PlotCount)%PlotCount);direction=step;
    }
    bool canStepBack()const{
        return choosingAction()||depth||page!=(demo?Journey:starts[startup()])||routing()||
               carView.open||chargeSummary||(page==Cabin&&doorView)||(page==Drive&&(tripView||driveMap()))||
               (page==Efficiency&&plot!=Contours)||(page==Media&&player.panel!=Player::Controls)||
               (page==Places&&remote.mode!=Controls::Home)||(page==Faults&&(faults.busy()||faults.unit>=0))||
               (page==Link&&linkReturn>=0);
    }
    bool canSubmitSearch()const{
        return remote.status!=Controls::Sent&&
            (strlen(remote.query)>=2||(!remote.postal&&!controlsReady()&&!demo));
    }
    const char* searchAction()const{
        if(remote.suggestions.count)return "Choose match";
        if(choosingPin||(remote.postal&&strlen(remote.query)<2))return "Find matches";
        return controlsReady()?"Search on phone":"Phone setup";
    }
    void submitSearch(){
        auto& c=remote;
        if(!canSubmitSearch())return;
        if(strlen(c.query)<2){linkHelp();return;}
        if(c.shortlist())return;
        if(choosingPin){c.status=Controls::Empty;return;}
        char term[49];c.displayQuery(term,sizeof term);
        if(!controlsReady()&&!demo){linkHelp();return;}
        request('F',term);
    }
    bool canEnd()const{return !demo&&book.active();}
    void selectRoute(int index){
        bridge::clear(storage,"free-map.wlb");book.choose(index,files);useTripGoals(nullptr);scan();
    }
    void endGuidance(){
        if(!canEnd())return;
        book.freeDrive();useTripGoals(nullptr);freeChase=true;nextSites=0;
        if(book.dismissedThrough&&!bridge::write(storage,"free-map.wlb",book.dismissedThrough))saveFailed=true;
        remote.home=Controls::Postcode;
        go(Journey);
    }
    void placesPress(){
        if(routing())return;
        auto& c=remote;
        if(c.mode==Controls::Home&&c.home==Controls::End){endGuidance();return;}
        if(c.mode==Controls::Home&&c.home==Controls::Nearby){go(Chargers);return;}
        if(c.mode==Controls::Offer){useOffer();return;}
        if(c.mode==Controls::Keyboard){
            c.type(postcodes,c.alphabet()[c.cursor]);return;
        }
        if(c.mode==Controls::Results||c.mode==Controls::Preview){
            if(unsigned(c.row)<c.hits.count){
                if(choosingPin){nearbyPin();return;}
                if(placeNeedsLink()&&!demo)linkHelp();
                else share(c.hits.items[c.row].p,c.hits.items[c.row].label);
            }
            return;
        }
        if(c.mode==Controls::Saved){
            if(book.entries[c.row].valid){
                if(!demo)selectRoute(c.row);
                go(Overview);
            }else linkHelp();
            return;
        }
        if(c.status==Controls::Sent)return;
        c.status=Controls::Idle;
        if(c.home==Controls::Postcode||c.home==Controls::Address){
            c.edit(c.home==Controls::Postcode);c.suggest(postcodes);
        }else if(c.home==Controls::FromBMW){
            if(car.hasDestination(now)&&placeNeedsLink())linkHelp();
            else if(car.hasDestination(now))share(Geo::degrees(car.destination.lon,car.destination.lat),"BMW destination");
            else c.status=Controls::Unavailable;
        }else if(c.home==Controls::Recent){c.mode=Controls::Saved;c.row=0;}
        else go(Chargers);
    }
    void horizontal(int d){
        // One path for both hardware keys, including modal views, edits,
        // the directory, top tabs, text entry and pending routes.
        if(d<0){back();return;}
        if(!d)return;
        auto& c=remote;
        if(inShortcuts()){moveShortcut(d);return;}
        if(directory&&minimiseFocus){minimiseFocus=false;return;}
        if(directory){turnColumn(d);return;}
        choice=-1;
        if(page==Chargers&&directRouting()){cancelDirect();return;}
        if(page==Places&&routing())return;
        if(page==Places&&c.mode==Controls::Keyboard){submitSearch();return;}
        // Right reveals a panel. Only PUSH may initiate a diagnostic read,
        // select a route, send a phone command or change a permission.
        if(page==Faults){if(!faults.busy()&&faults.unit<0&&faults.cursor>0)faults.open();return;}
        if(carView.open){carView.cycle(1);return;}
        if(page==Drive){
            if(tripView)go(Efficiency);
            else if(fullDrive())setDriveMap(!driveMap());
            else go(Charge);
            return;
        }
        if(page==Charge){go(Battery);return;}
        if(page==Plan){go(Overview);return;}
        if(page==Link){options();menu=demo?6:int(MapFiles);return;}
        if(page==Chargers){
            if(canPick())findAround();
            else if(!chargerCount()){options();menu=demo?6:int(MapFiles);}
            else go(Places);
            return;
        }
        if(page==Efficiency){switchPlot();return;}
        if(page==Cabin){go(Drive);return;}
        if(page==Vehicle||page==Tyres||page==Battery){
            using V=vehicle3d::Inspector;
            carView.enter(page==Vehicle?V::Body:page==Tyres?V::Wheels:V::Pack);
            return;
        }
        if(page==Places){
            if(c.mode==Controls::Results){
                c.mode=Controls::Preview;
                if(c.local&&unsigned(c.row)<c.hits.count)chargerPin=c.hits.items[c.row];
            }else if(c.mode==Controls::Preview&&c.local&&chargerCount()){
                nearbyPin();
            }
            else if(c.mode==Controls::Home&&c.home!=Controls::FromBMW&&c.home!=Controls::End)placesPress();
        }else if(page==Journey||page==Overview)go(!book.active()&&!mapZoomable()?Chargers:Places);
        else if(page==Media){
            if(player.panel!=Player::Sources)player.sources();
        }
        else if(page==Options){
            if(!editing&&(markerMenu()||cockpitMenu()||(demo?(menu>=1&&menu<=3):
               (menu==Reserve||menu==Target||menu==RouteSlot||menu==Ambient||menu==Layout||menu==TyreUnits))))press();
        }

    }
    void musicPress(){
        if(!musicShown())return;
        if(player.panel==Player::Sources){
            player.choose();audioChosen=true;
            uint8_t source=uint8_t(player.source);
            if(!demo&&storage&&*storage&&!storeFile(storage,"audio.bin",&source,1))saveFailed=true;
            return;
        }
        if(player.source==Player::Factory){player.sources();return;}
        if(!demo&&(!remote.musicReady(book.utc)||player.track.waiting(book.utc))){linkHelp();return;}
        request("BTN"[player.key],"MEDIA");
    }
    void mediaShortcut(){
        if(!musicShown())return;
        if(!inShortcuts()&&!directory&&page==Media){
            if(player.panel==Player::Sources)player.panel=Player::Controls;
            else player.sources();
        }else go(Media);
    }
    int rows()const{return demo?11:SettingCount;}
    void beginEdit(){
        editing=true;
        if(cockpitMenu()){original=prefs;return;}
        if(demo){
            priorDemo=static_cast<const Trip&>(*this);
            priorPage=previous;
            priorValue=rate;
            return;
        }
        switch(menu){
            case Reserve:priorValue=reserve;break;
            case Target:priorValue=targetPct;break;
            case TyreUnits:priorValue=psi;break;
            case Ambient:priorValue=band;break;
            case Layout:priorValue=layout;break;
        }
    }
    void cancelEdit(){
        if(!editing)return;
        editing=false;
        if(markerMenu())return;
        if(cockpitMenu()){prefs=original;return;}
        if(demo){
            if(menu==1)reserve=priorDemo.reserve;
            if(menu==2)rate=priorValue;
            if(menu==3){scenario=priorDemo.scenario;seconds=priorDemo.seconds;previous=priorPage;}
            return;
        }
        switch(menu){
            case Reserve:reserve=priorValue;break;
            case Target:targetPct=priorValue;break;
            case RouteSlot:slot=book.manual?book.selected:-1;break;
            case TyreUnits:psi=priorValue;break;
            case Ambient:band=priorValue;break;
            case Layout:layout=priorValue;break;
        }
    }
    void back(){
        if(controlsVisible){toggleControls();return;}
        if(inShortcuts()){quick=-1;return;}
        if(choosingAction()){choice=-1;return;}
        direction=-1;
        if(directory&&minimiseFocus){minimiseFocus=false;return;}
        if(directory){directory=false;direction=1;return;}
        if(page==Efficiency&&plot!=Contours){plot=Contours;swapAxes=false;return;}
        if(page==Options&&inputHelp){inputHelp=false;return;}
        if(page==Drive&&tripView){tripView=false;return;}
        if(driveMap()){setDriveMap(false);return;}
        if(page==Charge&&chargeSummary){chargeSummary=false;return;}
        if(page==Cabin&&doorView){doorView=false;return;}
        if(page==Faults){
            if(faults.busy()){faults.stop(FaultScan::Interrupted);return;}
            if(faults.unit>=0){faults.unit=-1;return;}
        }
        if(carView.open){carView.open=false;return;}
        if(page==Media&&player.panel!=Player::Controls){player.panel=Player::Controls;return;}
        if(page==Link&&linkReturn>=0){
            page=linkReturn;linkReturn=-1;
            if(remote.status!=Controls::Sent)remote.status=Controls::Idle;
            return;
        }
        if(directRouting()){cancelDirect();return;}
        if(page==Places&&routing()){cancelDirect();return;}
        if(page==Chargers&&returnToPin&&remote.local&&unsigned(remote.row)<remote.hits.count){
            if(depth&&trail[depth-1]==Places)--depth;
            go(Places,false);remote.mode=Controls::Preview;return;
        }
        if(page==Places&&choosingPin&&remote.mode==Controls::Keyboard){
            go(Chargers,false);
            chargerPin=savedPin.pin;byPin=savedPin.byPin;site=savedPin.site;
            returnToPin=savedPin.preview;
            if(returnToPin){
                remote.hits=savedPin.hits;remote.row=savedPin.row;remote.local=true;pinZoom=savedPin.zoom;
                memcpy(remote.query,savedPin.query,sizeof remote.query);
                remote.suggest(postcodes);
            }
            return;
        }
        if(page==Places&&remote.mode!=Controls::Home){
            if(remote.mode==Controls::Offer)remote.mode=remote.resume;
            else if(remote.mode==Controls::Preview)remote.mode=Controls::Results;
            else if(remote.mode==Controls::Results)remote.mode=Controls::Keyboard;
            else if(remote.mode==Controls::Keyboard||remote.mode==Controls::Saved){
                remote.mode=Controls::Home;
                if(remote.status==Controls::Sent&&remote.sent.type=='F')remote.status=Controls::Idle;
            }
            if(remote.status!=Controls::Sent)remote.status=Controls::Idle;
        }
        else if(resetArmed)resetArmed=false;
        else if(editing)cancelEdit();
        else if(page==Options)options();
        else if(depth)go(trail[--depth],false);
        else{
            const int landing=demo?Journey:starts[startup()];
            if(page!=landing)go(landing,false);
            else rootNotice=now+1700;
        }
    }
    void options(){
        cancelDirect();
        const bool studio=carView.open;
        carView.open=false;
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        quick=choice=-1;directory=minimiseFocus=false;
        cancelEdit();resetArmed=false;guide=0;inputHelp=false;
        if(page==Options){
            page=previous;persist();direction=-1;
        }
        else {
            previous=page;page=Options;direction=1;
            menu=studio?(demo?7:int(VehicleModel)):(previous==Journey||previous==Overview)?(demo?4:int(MapMarker)):(demo?1:0);
            if(!demo&&!studio&&previous==Tyres&&enabled())menu=TyreUnits;
            if(!demo&&!studio&&previous==Charge&&enabled())menu=Target;
            if(!demo&&previous==Plan)menu=Reserve;
            if(!demo&&previous==Efficiency)menu=Learn;
            if(!demo&&previous==Media)menu=MusicSetting;
            if(previous==Drive&&!studio)menu=demo?instrumentRow():enabled()?int(PowerRate):int(Diagnostics);
            if(!demo&&previous==Tyres&&!enabled())menu=Diagnostics;
            slot=book.manual?book.selected:-1;
        }
    }
    void cycle(int d){
        change(d);
        int& view=page==Options?previous:page;
        if(view==Charge && scenario!=Charging && scenario!=Dropped)view=Battery;
    }
    void browse(int d){
        cancelDirect();
        int n=count();
        if(n){
            site=(site+n+d%n)%n;
            chosenStation=stationPoint();chosenLocal=useLocal();holdStation=true;
        }
    }
    void dial(int d){
        if(!d)return;
        if(inShortcuts()){moveShortcut(d);return;}
        if(directory){
            // Left has a hard stop so successive packets from one long
            // turn cannot wrap from Vehicle onto Minimise.
            int position=minimiseFocus?pageCount():toIndex(cursorPage);
            position+=std::max(-position,std::min(pageCount()-position,d));
            minimiseFocus=position==pageCount();
            if(!minimiseFocus)cursorPage=toSlot(position);
            return;
        }
        if(choices()){
            const int from=choice<0?0:choice;
            choice=std::max(0,std::min(choices()-1,from+std::max(-3,std::min(3,d))));
            return;
        }
        if(carView.open){carView.rotate(d);return;}
        if(page==Faults){faults.rotate(d);return;}
        if(driveMap()||mapZoomable()){changeZoom(zoom,-std::max(-4,std::min(4,d)));return;}
        if((page==Drive&&!tripView)||page==Battery){
            driveWindow=std::max(0,std::min(2,driveWindow+std::max(-2,std::min(2,d))));return;
        }
        if(page==Efficiency){
            // The first turn pins both coordinates. A live crosshair keeps
            // following the car independently while the driver compares cells.
            inspectSpeed=graphSpeed();temperatureBin=graphTemp();
            if(speedAxis())inspectSpeed=(inspectSpeed+FineGrid::Speeds+d%FineGrid::Speeds)%FineGrid::Speeds;
            else temperatureBin=(temperatureBin+FineGrid::Temps+d%FineGrid::Temps)%FineGrid::Temps;
            return;
        }
        if(page==Places){
            if(remote.mode==Controls::Offer||routing())return;
            if(remote.mode==Controls::Preview)changeZoom(pinZoom,-std::max(-4,std::min(4,d)));
            else remote.rotate(d,canEnd());
            return;
        }
        if(page==Media){
            if(player.panel==Player::Controls&&player.source==Player::Phone&&!demo&&
                    (!remote.musicReady(book.utc)||player.track.waiting(book.utc)))player.sources();
            player.rotate(d);return;
        }
        if(page==Chargers&&count()){browse(d);return;}
        if(page!=Options)return;
        resetArmed=false;
        if(!editing){inputHelp=false;menu=(menu+rows()+d%rows())%rows();return;}
        if(markerMenu()){if(d%2)markerChoice=!markerChoice;return;}
        if(cockpitMenu()){
            if(modelMenu()){if(d%2)prefs.sport=!prefs.sport;}
            else if(instrumentMenu()){if(d%2)prefs.wideInstruments=!prefs.wideInstruments;}
            else if(!demo&&menu==DialSpeed){if(d%2)prefs.roadSpeed=!prefs.roadSpeed;}
            else if(themeMenu()){if(d%2)prefs.ember=!prefs.ember;}
            else if(cueMenu()){if(d%2)prefs.rings=!prefs.rings;}
            else if(menu==StartPage){
                int count=Cockpit::StartCount-int(!musicShown());
                int index=startup()-(!musicShown()&&startup()>4);
                index=(index+count+d%count)%count;
                prefs.start=index+(!musicShown()&&index>=4);
            }
            else if(menu==PowerRate)prefs.rate=(prefs.rate+3+d%3)%3;
            else if(menu==FocusFinish)prefs.focus=(prefs.focus+4+d%4)%4;
            else if(menu==ButtonFinish)prefs.markers=(prefs.markers+4+d%4)%4;
            else if(menu==Tariff)prefs.tariff=std::max(0,std::min(200,prefs.tariff+std::min(200,std::max(-200,d))));
            return;
        }
        int delta=d>0?1:-1;
        if(demo){
            if(menu==1)adjust(delta);
            if(menu==2)rate=rate==1?(delta>0?10:30):rate==10?(delta>0?30:1):(delta>0?1:10);
            if(menu==3)cycle(delta);
            return;
        }
        switch(menu){
            case Reserve:reserve=std::max(0,std::min(100,reserve+std::max(-100,std::min(100,d))));break;
            case Target:targetPct=std::max(5,std::min(100,targetPct+std::max(-100,std::min(100,d))));break;
            case RouteSlot:
                for(int i=0;i<4;i++){
                    slot=(slot+5+delta)%4-1;
                    if(slot<0||book.entries[slot].valid)break;
                }
                break;
            case TyreUnits:if(d%2)psi=!psi;break;
            case Layout:if(d%2)layout=1-layout;break;
            case Ambient:band=(band+FineGrid::Speeds+d%FineGrid::Speeds)%FineGrid::Speeds;break;
        }
    }
    void tilt(int d){
        if(d<0){focusShortcuts();return;}
        if(!d)return;
        if(inShortcuts()){quick=-1;return;}
        choice=-1;
        if(directory){
            if(!minimiseFocus){
                const int index=toIndex(cursorPage);
                if(index%4==3||index==pageCount()-1)minimiseFocus=true;
                else cursorPage=toSlot(index+1);
            }
            return;
        }
        if(carView.open){carView.cycle(1);return;}
        if(page==Faults){faults.rotate(1);return;}
        if(page==Options){
            if(editing||demo)dial(1);
            else{
                const int groups[]={Diagnostics,TyreUnits,MapMarker,MusicSetting,VerifyCDS,VehicleModel,FocusFinish,Guide};
                int next=Diagnostics;
                for(int k:groups)if(k>menu){next=k;break;}
                menu=next;resetArmed=false;inputHelp=false;
            }
            return;
        }
        if(page==Vehicle){side=!side;return;}
        if(page==Places){
            if(remote.mode==Controls::Keyboard){
                remote.bank(!remote.digits);
            }else dial(1);
            return;
        }
        if(page==Drive){
            if(tripView)go(Cabin);
            else if(!fullDrive())go(Battery);
            else{
                prefs.wideInstruments=!prefs.wideInstruments;
                prefs.shared=false;direction=prefs.wideInstruments?1:-1;
                if(!demo&&storage&&*storage&&!prefs.save(storage))saveFailed=true;
            }
            return;
        }
        if(page==Battery||page==Media||page==Cabin){dial(1);return;}
        if(page==Tyres){psi=!psi;return;}
        if(page==Efficiency){swapAxes=!swapAxes;return;}
        if(page==Chargers){
            cancelDirect();
            const ChargerView next=nextChargerView();
            if(next==ChargerFiles){options();menu=demo?6:int(MapFiles);return;}
            if(next==OnRoute||next==AtCar)byPin=false;
            offline=next!=OnRoute;
            if(next==LocalCCS||next==LocalAll)ccs=next==LocalCCS;
            site=0;nextSites=0;nearCount=0;holdStation=false;return;
        }
        if(mapZoomable()){changeZoom(zoom,1);return;}
        if(page==Overview){go(Plan);return;}
        if(page==Link){options();menu=demo?1:int(VerifyCDS);return;}
        if(page==Charge||page==Plan){
            // Adjust either way with the rotary control and retain Cancel.
            options();menu=demo?1:previous==Charge?int(Target):int(Reserve);
            beginEdit();
        }
    }
    void restart(){active().seconds=0;active().paused=false;}
    void press(){
        if(inShortcuts()||directory){choice=-1;chooseDestination();return;}
        if(choosingAction()){
            int action=choice;choice=-1;
            if(action==1){horizontal(1);return;}
            if(action==2){tilt(1);return;}
        }
        if(carView.open){carView.cycle(1);return;}
        if(page==Faults){faultPress();return;}
        if(page==Options){
            if(managed(menu))return;
            if(parkedSetting()&&!parkedEntry()){resetArmed=false;cancelEdit();return;}
            if(guideMenu()){guide=(guide+1)%HelpPages;return;}
            if(cockpitMenu()){
                if(editing){editing=false;persist();}
                else beginEdit();
                return;
            }
            if(markerMenu()){
                if(editing){arrow=markerChoice;editing=false;saveMarker();}
                else{markerChoice=arrow;editing=true;}
                return;
            }
            if(demo){
                if(menu==0){page=Journey;editing=false;}
                else if(menu==5){page=previous==Vehicle?Journey:previous;restart();}
                else if(editing)editing=false;
                else beginEdit();
            }else if(menu==VerifyCDS){
                if(roadSensors()){
                    // Data status is informational. Opening it must not change consent.
                    resetArmed=false;menu=Diagnostics;return;
                }
                if(verifiedCDS){verifiedCDS=false;resetArmed=false;persist();return;}
                if(!parkedEntry()||!std::isfinite(car.value(Car::Reported,now))){resetArmed=false;return;}
                if(!resetArmed){resetArmed=true;return;}
                verifiedCDS=true;resetArmed=false;persist();
            }else if(menu==ShareEV){
                if(!companionReady())return;
                if(service.attached){
                    if(!service.awaiting)service.send(sharing()?bridge::StopShare:bridge::AllowShare);
                }else if(sharing())board.revoke(phone);
                else board.share.allow(now);
            }else if(menu==Diagnostics){
                // Permissions or the service can recover while help is visible.
                // The promised Return action must never disable fresh readings.
                if(inputHelp){inputHelp=false;return;}
                if(service.awaiting)return;
                bool stop=readingSwitch();
                if(!stop&&(!granted()||!car.connected)){inputHelp=true;return;}
                if(!stop&&!roadSensors()&&!parkedEntry())return;
                if(service.attached){
                    service.send(stop?bridge::Disable:bridge::Enable);
                }else if(stop){
                    localAuto=false;pauseLocal();
                    if(roadSensors())localWriteError=!bridge::saveLocalReads(storage,false);
                }else{
                    if(roadSensors()){
                        localWriteError=!bridge::saveLocalReads(storage,true);
                        if(localWriteError)return;
                        localAuto=true;localRetry=nextRead=0;
                        return;
                    }
                    diagFailed=!monitor.start();
                    localRetry=diagFailed?now+5000:0;
                }
            }else if(menu==MapFiles){
                packs(true);nextScan=0;
            }else if(menu==SpokenTurns){
                prefs.speech=!prefs.speech;voiceFailed=false;
                voiceSample=prefs.speech&&parkedEntry();persist();
            }else if(menu==MusicSetting||menu==AutoViews){
                if(menu==MusicSetting)setMusic(!musicShown());
                else prefs.autoViews=!prefs.autoViews;
                persist();
            }else if(menu==Learn){
                bool on=!learning().enabled;
                if(service.attached){
                    if(service.alive&&!service.awaiting)service.send(on?bridge::StartLearning:bridge::PauseLearning);
                }else localLearning.set(storage,climate,on);
            }else if(menu==Forget){
                if(!resetArmed){resetArmed=true;return;}
                if(service.attached)service.send(bridge::Clear);
                else{climate.clear();persist();}
                resetArmed=false;
            }else{
                if(editing&&menu==RouteSlot){
                    selectRoute(slot);
                }
                if(editing&&menu==Reserve){goals.reserve=reserve;goals.reserveTrip=routeId;goalsDirty=true;}
                if(editing&&menu==Target){goals.target=targetPct;goals.targetTrip=routeId;goalsDirty=true;}
                if(editing){editing=false;persist();}
                else beginEdit();
            }
        }else if(page==Link){
            if(linkReturn>=0)back();
            else{options();menu=demo?6:int(ShareEV);}
        }
        else if(page==Places)placesPress();
        else if(page==Cabin){doorView=!doorView;direction=doorView?1:-1;}
        else if(page==Drive){tripView=!tripView;direction=tripView?1:-1;}
        else if(page==Media)musicPress();
        else if(page==Vehicle)go(Tyres);
        else if(page==Tyres)go(Vehicle);
        else if(page==Efficiency)switchPlot();
        else if(page==Chargers){
            if(directRouting()){cancelDirect();return;}
            const int n=count();
            if(n){
                if(site<0||site>=n)return;
                const char* label=useLocal()?near[site%12].place.name:phoneSite(site)->name;
                share(stationPoint(),label,true);
            }else if(canPick())findAround();
            else if(!chargerCount()){options();menu=demo?6:int(MapFiles);}
            else go(Places);
        }
        else if((page==Journey||page==Overview)&&(!demo||followingDemo())){
            if(directRouting()){cancelDirect();return;}
            if(canRecalculate()){share(dialEnd,book.active()->name,true);return;}
            if(!book.active()&&mapZoomable())freeChase=!freeChase;
            else if(!book.active())go(Places);
            else if(page==Journey){if(book.ready(now))chase=!chase;else go(Overview);}
            else go(Journey);
        }
        else if(page==Battery)go(Charge);
        else if(page==Charge){
            if(chargeSummary||hasSession()){chargeSummary=!chargeSummary;direction=chargeSummary?1:-1;}
            else {options();menu=enabled()?Target:Diagnostics;}
        }
        else if(page==Plan)go(Chargers);
        else if(demo){
            if(active().seconds>=active().duration())restart();
            else active().paused=!active().paused;
        }
    }
};
}
