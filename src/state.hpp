#pragma once
#include "estimate.hpp"
#include "background.hpp"
#include "radio.hpp"
#include "i3.hpp"
#include "painter.hpp"
#include "updates.hpp"
#include "nbt/app/companion.hpp"
#include "nbt/app/car_data.hpp"

namespace wayline {
enum Page {Vehicle,Overview,Journey,Battery,Charge,Plan,Tyres,Chargers,Efficiency,Places,Cabin,Media,Options,Link,Faults,Drive};
enum Icon {CarIcon,Tiles,Nav,Cell,Plug,RouteIcon,Sliders,Clock,Pin,Thermo,Flag,Graph,Bolt,Sun,Music};
enum Setting {Diagnostics,Reserve,Target,RouteSlot,TyreUnits,Ambient,Layout,MapMarker,MapFiles,Forget,VerifyCDS,ShareEV,PhoneBattery,VehicleModel,StartPage,PowerRate,Tariff,FocusFinish,ButtonFinish,Guide,SettingCount};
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
    bool sport=false;
    int start=0,rate=0,tariff=0,focus=3,markers=3;
    const char* startLabel()const{return start==5?"All pages":titles[starts[start]];}
    const char* carName()const{return sport?"BMW i3s":"BMW i3";}
    bool load(const char* path){
        uint8_t b[14]={};
        size_t n=readFile(path,"cockpit.bin",b,sizeof b);
        const bool legacy=n==12&&!memcmp(b,"WLC1",4);
        if((!legacy&&(n!=sizeof b||memcmp(b,"WLC2",4)||b[8]>3||b[9]>3))||
           le32(b+n-4)!=crc(b,n-4)||b[4]>1||b[5]>=StartCount||b[6]>2||b[7]>200)return false;
        sport=b[4];start=b[5];rate=b[6];tariff=b[7];
        focus=legacy?3:b[8];markers=legacy?3:b[9];
        return true;
    }
    bool save(const char* path)const{
        uint8_t b[14]={'W','L','C','2',uint8_t(sport),uint8_t(start),uint8_t(rate),uint8_t(tariff),
                        uint8_t(focus),uint8_t(markers)};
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
static const char* const bands[]={"5 - 29 mph","30 - 49 mph","50 - 64 mph","65 - 100 mph"};
inline int minute(double seconds){return 9*60+36+int(seconds/60);}
struct State:Trip {
    Car car;
    Controls remote;
    Player player;
    Radio radio;
    vehicle3d::Inspector carView;
    FaultScan faults;
    Postcodes postcodes;
    Board board;
    BatteryRelay relay;
    bool tripView=false,wasMoving=false,verifiedCDS=false;
    bool directory=false,chargeSummary=false,drivePack=false,doorView=false;
    int quick=-1;
    bool minimiseFocus=false;
    // One-shot return position. The next app window must be talking to
    // the very same service instance. No permission, route, phone request,
    // editable control or diagnostic scan is ever restored.
    struct ReturnPoint {
        uint64_t instance=0;
        uint32_t screen=0,window=0,chart=0,flow=0;
    } resume;
    void cancelReturn(){resume.instance=0;}
    void minimise(){
        if(!demo&&service.alive&&service.instance&&storage){
            ReturnPoint r{};
            r.instance=service.instance;r.screen=page==Options?previous:page;
            r.window=driveWindow;r.chart=plot;r.flow=drivePack;
            bridge::write(storage,"resume.wlb",r);
        }
        quit=true;
    }
    void resumePage(){
        if(!resume.instance||!service.alive)return;
        if(resume.instance==service.instance&&resume.screen<PageCount&&resume.screen!=Options&&
           resume.window<=2&&resume.chart<PlotCount&&resume.flow<=1){
            go(int(resume.screen),false);
            driveWindow=int(resume.window);
            if(page==Efficiency)plot=Plot(resume.chart);
            drivePack=resume.flow!=0;
        }
        cancelReturn();
    }
    enum {QuickCount=6};
    static int shortcut(int i){
        static const int slots[QuickCount]={CarPage,DrivePage,MapPage,BatteryPage,MusicPage,SettingsPage};
        return slots[(i+QuickCount)%QuickCount];
    }
    static int quickIndex(int slot){
        return slot==DrivePage?1:slot<MapPage?0:slot<BatteryPage?2:slot<LinkPage?3:slot==MusicPage?4:5;
    }
    bool inShortcuts()const{return directory&&quick>=0;}
    void menuButton(){
        if(controlsVisible)toggleControls();
        if(!directory)showDirectory();
        else minimise();
    }
    int cabinView=2;
    bool inputHelp=false,controlsVisible=false;
    uint64_t heldOption=0,nextInputs=0;
    bool bodyView()const{
        return !demo&&!directory&&!controlsVisible&&nativeActive()&&
            (carView.open||page==Cabin||page==Vehicle||(page==Drive&&!tripView));
    }
    bool doorsFresh()const{
        return sample.accessAt&&now>=sample.accessAt&&now-sample.accessAt<5500;
    }
    double electricRange()const{
        double range=car.value(Car::Range,now);
        return (std::isfinite(range)?range:sample.rangeKm)/1.609344;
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
    int secondsShown()const{return 30<<driveWindow;}
    PeakPair drivePeaks()const{
        PeakPair r;
        if(charging()||!std::isfinite(sample.pack.kw())||!std::isfinite(kph()))return r;
        if(!demo){
            if(!sample.powerAt||now<sample.powerAt||now-sample.powerAt>=6000)return r;
            return service.attached?service.state.peaks:sessions.peaks.read(now);
        }
        const Trip& trip=active();
        if(trip.scenario==Charging||trip.scenario==Dropped)return r;
        for(int i=39;i>=0;--i){
            double s=trip.seconds-i*.25;
            if(s>=0&&s<trip.duration())r.take(now,trip.power(s));
        }
        return r;
    }
    int controlFocus=1;
    void toggleControls(){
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
    enum Plot {Bars,Contours,Surface,Curves,Coverage,CellTemp,PlotCount};
    Plot plot=Bars;
    int direction=1;
    uint64_t rootNotice=0,zoomNotice=0;
    int priorValue=0,priorPage=Vehicle;
    Trip priorDemo;
    bool parkedEntry()const{
        // Consent and text entry need affirmative, recent evidence of rest.
        // This cannot establish that the car is in Park.
        return demo||(!wasMoving&&kph()==0);
    }
    bool entryPaused()const{
        return page==Places&&remote.mode==Controls::Keyboard&&!parkedEntry();
    }
    bool parkedSetting()const{
        return !demo&&(menu==RouteSlot||menu==MapFiles||menu==Forget);
    }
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
    Geo origin{},destination{};
    char proposedName[53]={};
    uint64_t offered=0;
    Sample sample;
    Sessions sessions;
    Moving moving;
    Monitor monitor;
    bridge::Client service;
    Climate climate;
    atlas::Chargers sites;
    atlas::Signature vectorPack,pointPack,postalPack;
    uint64_t checkPacks=0;
    atlas::Nearby near[12]={};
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
    bool canPick()const{return sites.count&&postcodes.count&&parkedEntry();}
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
        if(!sites.count||!remote.local||unsigned(remote.row)>=remote.hits.count)return;
        chargerPin=remote.hits.items[remote.row];
        bool preview=remote.mode==Controls::Preview;
        go(Chargers,!choosingPin);
        byPin=true;returnToPin=preview;
    }
    atlas::Painter painter;
    nbt::app::Companion phone;
    nbt::app::CarData cds;
    const char *files=nullptr,*storage=nullptr;
    uint64_t now=0,nextScan=0,nextRead=0,nextSave=0,nextSites=0;
    int status=0,menu=0,previous=Vehicle,rate=30,targetPct=80,band=2;
    int slot=-1,site=0,nearCount=0,zoom=1,layout=0;
    bool narrow=false,chase=true,replay=false;
    bool arrow=true,markerChoice=true;
    Cockpit prefs,original;
    bool modelMenu()const{return menu==(demo?7:int(VehicleModel));}
    bool cockpitMenu()const{return modelMenu()||(!demo&&menu>=StartPage&&menu<=ButtonFinish);}
    bool wantStudio()const{
        return !directory&&(carView.open||page==Vehicle||page==Cabin||(page==Drive&&!tripView)||
                            (page==Options&&modelMenu()));
    }
    unsigned graphRate()const{
        return !demo&&!directory&&!fromPhone()&&nativeActive()&&
            (carView.open?carView.view==vehicle3d::Inspector::Pack:page==Battery||(page==Drive&&!tripView))?unsigned(prefs.rate):0;
    }
    enum {HelpPages=11};
    bool guideMenu()const{return menu==(demo?6:int(Guide));}
    int destinationIndex()const{
        for(int i=0;i<PageCount;++i)if(pages[i]==page)return i;
        return CarPage;
    }
    int highlighted()const{return inShortcuts()?shortcut(quick):directory?cursorPage:destinationIndex();}
    void showDirectory(int delta=0){
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        if(page==Options){cancelEdit();resetArmed=false;}
        cursorPage=(destinationIndex()+PageCount+delta%PageCount)%PageCount;
        directory=true;minimiseFocus=false;quick=-1;direction=-1;
    }
    void chooseDestination(){
        if(minimiseFocus){minimise();return;}
        int selected=highlighted();quick=-1;
        directory=false;
        if(pages[selected]==Options){
            if(page!=Options)options();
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
    uint32_t routeId=0;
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
    int clock()const{return demo&&(!followingDemo()||separate())?minute(active().seconds):ukMinute(book.utc);}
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
        return cdsOnly()?(verifiedCDS?"BMW battery":"Unverified"):fromPhone()?"Phone OBD":"Battery";
    }
    bool cdsOnly()const{
        return !demo&&!std::isfinite(sample.pack.soc)&&std::isfinite(car.value(Car::Reported,now));
    }
    bool unverified()const{return cdsOnly()&&!verifiedCDS&&!std::isfinite(book.phoneLevel());}
    const char* sourceLabel()const{
        return phoneBattery()?batterySource():cdsOnly()?(verifiedCDS?"BMW CDS":"Verify CDS"):fromPhone()?"Phone OBD":"Battery";
    }
    double routeLevel()const{return std::isfinite(carLevel())?carLevel():book.phoneLevel();}
    bool phoneBattery()const{return !std::isfinite(carLevel())&&std::isfinite(book.phoneLevel());}
    const char* batterySource()const{return book.levelCode>100?"Phone estimate":"Phone OBD";}
    Estimate prediction()const{
        Estimate e;
        if(demo&&!followingDemo())e.demo(*this,reserve,minute(seconds));
        else e.calculate(book,now,climate,air(),kph(),routeLevel(),reserve,sample.pack.temp);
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
    int count()const{
        if(useLocal())return nearCount;
        int i=0;while(phoneSite(i))i++;
        return i;
    }
    bool granted()const{return service.attached?service.alive&&service.state.available:monitor.available();}
    bool automatic()const{return service.attached?service.alive&&service.state.automatic:localAuto;}
    bool readSettingError()const{return service.attached?service.alive&&service.state.consentError:localWriteError;}
    bool readingSwitch()const{return automatic()||nativeActive();}
    bool freshStop()const{
        return parkedEntry()&&car.heartbeat&&now>=car.heartbeat&&now-car.heartbeat<4000;
    }
    void pauseLocal(){
        monitor.pause();sessions.pause();sessions.peaks.clear();moving.pause();climate.resetStep();
        sample=Sample();diagFailed=false;localRetry=0;
    }
    void followLocalSignal(bool stopped){
        // No Manager service. The viewer is the only poller. Do not join an
        // ongoing phone session or restart on a stale stationary snapshot.
        if(!localAuto||fromPhone())return;
        if(std::isfinite(car.speed(now)))localSignal=now;
        if(monitor.active()){
            if(localSignal&&now-localSignal>15000)pauseLocal();
        }else if(stopped&&car.speed(now)==0&&car.heartbeat==now&&now>=localRetry){
            diagFailed=!monitor.start();
            localRetry=diagFailed?now+5000:0;
        }
    }
    bool nativeActive()const{return service.attached?service.alive&&service.state.enabled:monitor.active();}
    bool fromPhone()const{return service.attached?service.alive&&service.state.phoneMode==2:relay.active(now);}
    unsigned shareMinutes()const{
        uint64_t end=service.attached?(service.alive&&service.state.sharing?service.state.shareUntil:0):board.share.until;
        return now<end&&end-now<=7200000?unsigned((end-now+59999)/60000):0;
    }
    bool sharing()const{return shareMinutes()>0;}
    bool relayAvailable()const{return service.attached?service.alive&&service.state.phoneMode!=0:phone.available();}
    bool enabled()const{return nativeActive()||fromPhone();}
    const char* diagText()const{
        if(service.attached&&!service.alive)return service.fault?"Service error":"Connecting";
        if(service.awaiting)return "Updating";
        using D=nbt::app::Diag;
        if(fromPhone())return sample.any?"Phone OBD":"Waiting for phone";
        if(!granted()||!car.connected)return "Setup needed";
        if(readSettingError())return "Check settings";
        if(diagFailed)return "Cannot start";
        if(!enabled())return automatic()?"Waiting for stop":"Off";
        if(status==D::kBusy)return "Gateway busy";
        if(status==D::kNoRoute)return "No gateway";
        if(status==D::kNoChannel)return "Unavailable";
        if(status==D::kRefused)return "Not granted";
        if(sample.any)return "Reading";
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
            // Clearly labelled, illustrative same-speed observations, never persisted.
            for(int i=0;i<8;i++)for(int b=0;b<4;b++){
                const double e[]={2.54,2.86,3.12,3.48,3.7,3.86,3.81,3.66};
                const double exposure[]={8,22,75,156,232,180,92,28};
                double miles=exposure[i]*(.8+.1*b);
                // A cold, short urban journey has a different heating
                // penalty from motorway cruising. Demo observations only.
                const double speedLoad[]={.33,.46,0.,-.57};
                const double coldLoad[]={.39,.19,0.,-.05};
                double eff=e[i]+speedLoad[b]-coldLoad[b]*std::max(0.,(4.-i)/4.);
                climate.bins[i][b].add(miles,miles/eff);
                // Paired demo buckets sum to the same miles and net kWh as
                // the ambient history. No examples ever go into live data.
                const double share[]={.10,.28,.38,.17,.07},factor[]={1.17,1.055,.965,.948,1.028};
                const double speed[]={23.,41.,57.,71.};
                double norm=0;
                for(int k=0;k<5;k++)norm+=share[k]*factor[k];
                for(int k=0;k<5;k++){
                    auto& pair=climate.paired[i][b][k];
                    pair.net.add(miles*share[k],miles*share[k]/eff*factor[k]/norm);
                    pair.auxHours=pair.net.miles/speed[b];
                    pair.auxKwh=pair.auxHours*(.4+.18*fabs(i-5.)+.095*fabs(k-2.));
                }
            }
        }else{
            prefs.load(storage);
            uint8_t source=0;
            if(readFile(storage,"audio.bin",&source,1)==1&&source<=1)
                player.source=Player::Source(source);
            directory=prefs.start==5;
            page=directory?Vehicle:starts[prefs.start];
            car.connected=cds.init();
            if(background){
                service.init(storage);
                if(bridge::read(storage,"resume.wlb",resume))bridge::clear(storage,"resume.wlb");
            }
            else {
                monitor.init();
                localAuto=monitor.available()&&car.connected&&roadSensors()&&
                    bridge::localReadDefault(storage,localWriteError);
            }
            if(!background&&phone.init())board.show(phone,Request());
            climate.load(storage);
            uint8_t prefs[12]={};
            if(readFile(storage,"settings.bin",prefs,sizeof prefs)==sizeof prefs&&!memcmp(prefs,"WLS1",4)&&
               le32(prefs+8)==crc(prefs,8)&&prefs[4]<=1&&prefs[5]<=1&&prefs[6]<4&&prefs[7]<=31){
                psi=prefs[4];side=prefs[5];band=prefs[6];ccs=prefs[7]&1;layout=(prefs[7]>>1)&1;chase=!(prefs[7]&4);arrow=prefs[7]&8;verifiedCDS=prefs[7]&16;
            }
        }
        vectorPack.changed(files,"uk.wlv");pointPack.changed(files,"uk.wlc");postalPack.changed(files,"gb.wlx");
        sites.open(files);postcodes.open(files);
        if(!demo||replay)painter.start(files);
    }
    void persist(){
        if(demo||!storage||!*storage)return;
        uint8_t p[12]={'W','L','S','1',uint8_t(psi),uint8_t(side),uint8_t(band),uint8_t(ccs+2*layout+4*(!chase)+8*arrow+16*verifiedCDS)};
        uint32_t sum=crc(p,8);memcpy(p+8,&sum,4);
        bool saved=prefs.save(storage);
        saved=storeFile(storage,"settings.bin",p,sizeof p)&&saved;
        saveFailed=(!service.attached&&!climate.save(storage))||!saved;
    }
    void shutdown(){cancelEdit();painter.stop();postcodes.close();service.close();if(board.share.until)board.revoke(phone);monitor.stop();persist();}
    void packs(bool force){
        if(force||!checkPacks||now>=checkPacks){
            if(vectorPack.changed(files,"uk.wlv")||force)painter.reload();
            if(pointPack.changed(files,"uk.wlc")||force){
                sites.open(files);nearCount=0;nextSites=0;
            }
            if(postalPack.changed(files,"gb.wlx")||force){
                postcodes.open(files);
                if(remote.mode==Controls::Keyboard)remote.suggest(postcodes);
            }
            checkPacks=now+15000;
        }
    }
    void scan(){
        packs(false);
        book.scan(files,book.utc);
        const Route* r=book.active();
        if(r&&r->id!=routeId){
            routeId=r->id;reserve=int(r->reserve);targetPct=int(r->target);
            site=0;nextSites=0;
        }
        if(!r)routeId=0;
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
        radio.readUpdates(now);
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
            if(scenario!=Dropped)for(int i=0;i<4;i++){
                sample.tyres[i].bar=(i<2?2.28:2.68)+.02*(i%2);
                sample.tyres[i].degrees=(i<2?17:19)+(i%2);
            }
        }else{
            book.utc=utcNow();
            if(now>=nextScan)scan();
            if(car.connected&&now>=nextRead){
                bool stopped=car.speed(now)==0;
                car.poll(cds,now);nextRead=now+500;
                if(!service.attached)followLocalSignal(stopped);
            }
            if(car.connected&&roadSensors()&&now>=nextInputs){
                car.inputs.read(cds,now);
                nextInputs=now+((page==Drive||carView.open)&&!directory?185:500);
            }
            // A lost speed signal must not unlock a previously moving car.
            recheckMotion();
            book.locate(car.position(now),now);
            if(phone.available()){
                nbt::app::Companion::Event event;
                for(int i=0;i<8&&phone.next(&event);i++){
                    if(player.track.receive(event.id,event.value,book.utc))continue;
                    if(!strcmp(event.id,"battery"))relay.accept(event.value,now,book.utc);
                    if(!strcmp(event.id,"progress"))book.event(event.value,book.utc,now);
                    if(!strcmp(event.id,"desk"))board.receipt.parse(event.value,book.utc);
                }
                remote.receipt=board.receipt;
                board.tick(phone,book.utc);
            }
            if(service.attached){
                service.foregroundRate(graphRate(),bodyView());
                service.tick(now,book,sample,sessions,climate);
                resumePage();
                if(service.alive)moving=service.state.moving;
                remote.receipt=service.alive?service.state.receipt:Receipt();
                player.track=service.alive?service.state.track:NowPlaying();
                status=int(service.state.status);diagFailed=service.state.failed;
                saveFailed=service.fault||service.state.profileError;
            }else{
            if(relay.end&&!relay.active(now)){
                relay.stop();sessions.pause();sessions.peaks.clear();moving.pause();climate.resetStep();
            }
            monitor.foregroundRate(graphRate(),now+1300,bodyView());
            sample=fromPhone()?relay.sample(now):monitor.snapshot(now,&status);
            if(!fromPhone())board.refresh(phone,now,book.utc,car,sample);
            if(sample.powerAt&&sample.powerAt!=sessions.last)
                climate.step(sample.powerAt,kph(),sample.pack.kw(),air(),
                             sample.tempAt?sample.pack.temp:NAN,sample.auxAt?sample.aux:NAN);
            if(!sample.powerAt)climate.resetStep();
            moving.step(sample.powerAt,kph(),sample.pack.kw());
            sessions.step(sample,kph(),now);
            if(!nextSave)nextSave=now+180000;
            if(now>=nextSave){
                saveFailed=!climate.save(storage);nextSave=now+180000;
            }
            }
            for(int i=0;i<DriveInputs::DoorCount;i++)
                car.inputs.doors[i]=doorsFresh()?sample.doors[i]:NAN;
            remote.update(files,book.utc,now);
            updateOffer();
        }
        updateFaults();
        if(page==Chargers){
            Geo p;
            if(!chargerCentre(p))nearCount=0;
            else if(now>=nextSites){
                nearCount=sites.nearby(p,near,12,ccs);nextSites=now+7000;
            }
            site=std::max(0,std::min(count()-1,site));
        }
    }
    void request(char cmd,const char* data){
        if(demo){remote.status=Controls::NoLink;return;}
        if((cmd=='F'||cmd=='G'||cmd=='R')&&!parkedEntry()){remote.status=Controls::NotParked;return;}
        if(!remote.start(cmd,data,now,book.utc))return;
        bool ok=service.attached?service.send(bridge::Handset,&remote.sent):board.show(phone,remote.sent);
        if(!ok)remote.status=Controls::Unavailable;
    }
    static bool covered(Geo p){
        return p.lat>=49000000&&p.lat<=62000000&&p.lon>=-10000000&&p.lon<=3000000;
    }
    bool canRequestRoute(Geo p)const{
        return !demo&&remote.available(book.utc)==3&&car.atRest(now)&&covered(p)&&
            covered(Geo::degrees(car.gps.lon,car.gps.lat));
    }
    bool atOrigin()const{
        return car.atRest(now)&&origin.metres(Geo::degrees(car.gps.lon,car.gps.lat))<80;
    }
    void share(Geo p,const char* label){
        char data[49];
        if(remote.status==Controls::Sent)return;
        if(canRequestRoute(p)){
            origin=Geo::degrees(car.gps.lon,car.gps.lat);destination=p;
            snprintf(proposedName,sizeof proposedName,"%.52s",label);
            snprintf(data,sizeof data,"%d,%d,%d,%d",int(origin.lat),int(origin.lon),int(p.lat),int(p.lon));
            request('R',data);return;
        }
        snprintf(data,sizeof data,"%d,%d",int(p.lat),int(p.lon));request('G',data);
    }
    void updateOffer(){
        auto& c=remote;
        if(c.mode==Controls::Offer&&(now-offered>120000||!atOrigin())){
            c.mode=c.resume;c.status=now-offered>120000?Controls::TimedOut:Controls::Unavailable;
        }
        if(c.status!=Controls::Sent||c.sent.type!='R'||now<c.checkAt)return;
        c.checkAt=now+600;
        if(!atOrigin()){c.status=Controls::Unavailable;return;}
        if(!book.loadOffer(files,offer,c.sent.id,c.sent.stamp,origin,destination,book.utc))return;
        snprintf(offer.name,sizeof offer.name,"%s",proposedName);
        c.status=Controls::Idle;
        if(page!=Places&&!(page==Options&&previous==Places))return;
        offered=now;c.resume=c.mode;c.mode=Controls::Offer;
    }
    void go(int target,bool record=true){
        // A shortcut from an overlay remembers the page under it.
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
            temperatureBin=-1;plot=Bars;
            // Freeze the speed bucket when the user enters the page, then
            // allow manual comparison without changing their saved default.
            inspectSpeed=Climate::band(kph()/1.609344);
        }
        directory=false;
        if(page==Options){cancelEdit();resetArmed=false;persist();}
        if(remote.status==Controls::Sent&&(remote.sent.type=='R'||remote.sent.type=='F'))remote.status=Controls::Idle;
        if(remote.status!=Controls::Sent)remote.status=Controls::Idle;
        remote.mode=Controls::Home;
        page=target;linkReturn=-1;
        if(target==Media)player.panel=Player::Controls;
        choosingPin=returnToPin=false;
        if(target==Chargers){
            Geo here;
            byPin=pinReady()&&!position(here)&&!phoneSite(0);
            nextSites=0;site=0;nearCount=0;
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
    int graphSpeed()const{return inspectSpeed<0?band:inspectSpeed;}
    int graphTemp()const{
        const int a=Climate::temp(air());
        return temperatureBin>=0?temperatureBin:a>=0?a:int(Climate::Reference);
    }
    bool speedAxis()const{return plot!=Bars&&plot!=CellTemp;}
    void switchPlot(int step=1){
        plot=Plot((int(plot)+step+PlotCount)%PlotCount);direction=step;
    }
    bool leftReturns()const{
        return carView.open||chargeSummary||(page==Cabin&&doorView)||(page==Drive&&tripView)||
             (page==Options&&(editing||resetArmed||inputHelp))||(page==Media&&player.panel==Player::Sources)||
             (page==Places&&remote.mode!=Controls::Home)||(page==Faults&&(faults.busy()||faults.unit>=0))||
             (page==Link&&linkReturn>=0);
    }
    void submitSearch(){
        auto& c=remote;
        if(!parkedEntry()){c.status=Controls::NotParked;return;}
        if(c.status==Controls::Sent)return;
        if(strlen(c.query)<2){
            if(!c.postal&&!controlsReady()&&!demo)linkHelp();
            return;
        }
        if(c.shortlist())return;
        if(choosingPin){c.status=Controls::Empty;return;}
        char term[49];c.displayQuery(term,sizeof term);
        if(!controlsReady()&&!demo){linkHelp();return;}
        request('F',term);
    }
    void placesPress(){
        auto& c=remote;
        if(c.mode==Controls::Home&&c.home==Controls::Nearby){go(Chargers);return;}
        if(!parkedEntry()){c.status=Controls::NotParked;return;}
        if(c.mode==Controls::Offer){
            if(!atOrigin()||now-offered>120000)return;
            book.accept(offer);routeId=offer.id;reserve=offer.reserve;targetPct=offer.target;
            site=0;nextSites=0;book.locate(car.position(now),now);
            c.status=Controls::Idle;go(Journey);return;
        }
        if(c.mode==Controls::Keyboard){
            c.type(postcodes,c.alphabet()[c.cursor]);return;
        }
        if(c.mode==Controls::Results||c.mode==Controls::Preview){
            if(unsigned(c.row)<c.hits.count){
                if(choosingPin){nearbyPin();return;}
                if(!controlsReady()&&!demo)linkHelp();
                else share(c.hits.items[c.row].p,c.hits.items[c.row].label);
            }
            return;
        }
        if(c.mode==Controls::Saved){
            if(book.entries[c.row].valid){
                if(!demo){book.choose(c.row,files);routeId=0;scan();}
                go(Overview);
            }else linkHelp();
            return;
        }
        if(c.status==Controls::Sent)return;
        c.status=Controls::Idle;
        if(c.home==Controls::Postcode||c.home==Controls::Address){
            c.edit(c.home==Controls::Postcode);c.suggest(postcodes);
        }else if(c.home==Controls::FromBMW){
            if(car.hasDestination(now)&&!controlsReady())linkHelp();
            else if(car.hasDestination(now))share(Geo::degrees(car.destination.lon,car.destination.lat),"BMW destination");
            else c.status=Controls::Unavailable;
        }else if(c.home==Controls::Recent){c.mode=Controls::Saved;c.row=0;}
        else go(Chargers);
    }
    void horizontal(int d){
        auto& c=remote;
        if(directory&&minimiseFocus){minimiseFocus=false;return;}
        if(inShortcuts()){dial(d);return;}
        if(directory){cursorPage=(cursorPage+PageCount+4*d)%PageCount;return;}
        if(page==Efficiency&&d<0&&plot!=Bars){switchPlot(-1);return;}
        if(entryPaused()){if(d<0)back();else showDirectory();return;}
        if(page==Places&&c.mode==Controls::Keyboard&&(d>0||c.query[0])){
            if(!parkedEntry()){c.status=Controls::NotParked;return;}
            if(d<0)c.type(postcodes,0);
            else submitSearch();
            return;
        }
        if(d<0){if(leftReturns())back();else showDirectory();return;}
        // Right reveals a panel. Only PUSH may initiate a diagnostic read,
        // select a route, send a phone command or change a permission.
        if(page==Faults){if(!faults.busy()&&faults.unit<0&&faults.cursor>0)faults.open();return;}
        if(carView.open){carView.cycle(1);return;}
        if(page==Drive){if(tripView)tripView=false;else drivePack=!drivePack;return;}
        if(page==Charge){go(Battery);return;}
        if(page==Plan){go(Chargers);return;}
        if(page==Chargers){
            if(canPick())findAround();
            else if(!sites.count){options();menu=demo?6:int(MapFiles);}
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
            }else if(c.mode==Controls::Preview&&c.local&&sites.count){
                if(!parkedEntry())c.status=Controls::NotParked;
                else nearbyPin();
            }
            else if(c.mode==Controls::Home&&c.home!=Controls::FromBMW)placesPress();
        }else if(page==Journey||page==Overview)go(Places);
        else if(page==Media){
            if(player.panel!=Player::Sources)player.sources();
        }
        else if(page==Options){
            if(!editing&&(markerMenu()||cockpitMenu()||(demo?(menu>=1&&menu<=3):
               (menu==Reserve||menu==Target||menu==RouteSlot||menu==Ambient||menu==Layout||menu==TyreUnits))))press();
        }
        else showDirectory(4);
    }
    void musicPress(){
        if(player.panel==Player::Sources){
            player.choose();
            uint8_t source=uint8_t(player.source);
            if(!demo&&storage&&*storage&&!storeFile(storage,"audio.bin",&source,1))saveFailed=true;
            return;
        }
        if(player.source==Player::Factory){player.sources();return;}
        if(!demo&&(!remote.available(book.utc)||player.track.waiting(book.utc))){linkHelp();return;}
        request("BTN"[player.key],"MEDIA");
    }
    void mediaShortcut(){
        if(!directory&&page==Media){
            if(player.panel==Player::Sources)player.panel=Player::Controls;
            else player.sources();
        }else go(Media);
    }
    int rows()const{return demo?8:SettingCount;}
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
        direction=-1;
        if(directory&&minimiseFocus){minimiseFocus=false;return;}
        if(inShortcuts()){quick=-1;return;}
        if(directory){directory=false;direction=1;return;}
        if(page==Options&&inputHelp){inputHelp=false;return;}
        if(page==Drive&&tripView){tripView=false;return;}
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
        if(page==Places&&remote.status==Controls::Sent&&remote.sent.type=='R'){
            remote.status=Controls::Idle;return;
        }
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
            const int landing=demo?Journey:starts[prefs.start];
            if(page!=landing)go(landing,false);
            else rootNotice=now+1700;
        }
    }
    void options(){
        const bool studio=carView.open;
        carView.open=false;
        if(faults.busy())faults.stop(FaultScan::Interrupted);
        directory=false;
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
            if(!demo&&previous==Drive&&enabled())menu=PowerRate;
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
        int n=count();
        if(n)site=(site+n+d%n)%n;
    }
    void dial(int d){
        if(!d)return;
        if(inShortcuts()){quick=(quick+QuickCount+d%QuickCount)%QuickCount;return;}
        if(directory){
            // Count every detent, including bursts across the wrap point.
            int position=minimiseFocus?int(PageCount):cursorPage;
            position=(position+PageCount+1+d%(PageCount+1))%(PageCount+1);
            minimiseFocus=position==PageCount;
            if(!minimiseFocus)cursorPage=position;
            return;
        }
        if(carView.open){carView.rotate(d);return;}
        if(page==Cabin){cabinView=int(limit(cabinView+limit(d,-12,12)*3,0.,24.));return;}
        if(page==Faults){faults.rotate(d);return;}
        if(mapZoomable()){changeZoom(zoom,-std::max(-4,std::min(4,d)));return;}
        if((page==Drive&&!tripView)||page==Battery){
            driveWindow=std::max(0,std::min(2,driveWindow+std::max(-2,std::min(2,d))));return;
        }
        if(page==Efficiency){
            if(speedAxis()){inspectSpeed=(graphSpeed()+4+d%4)%4;return;}
            int bin=graphTemp();
            temperatureBin=(std::max(0,bin)+Climate::Temps+d%Climate::Temps)%Climate::Temps;return;
        }
        if(page==Places){
            if(entryPaused()||remote.mode==Controls::Offer||(remote.status==Controls::Sent&&remote.sent.type=='R')){
                showDirectory(d);return;
            }
            if(remote.mode==Controls::Preview)changeZoom(pinZoom,-std::max(-4,std::min(4,d)));
            else remote.rotate(d);
            return;
        }
        if(page==Media){
            if(player.panel==Player::Controls&&player.source==Player::Phone&&!demo&&
                    (!remote.available(book.utc)||player.track.waiting(book.utc)))player.sources();
            player.rotate(d);return;
        }
        if(page==Chargers&&count()){browse(d);return;}
        if(page!=Options){showDirectory(d);return;}
        resetArmed=false;
        if(!editing){inputHelp=false;menu=(menu+rows()+d%rows())%rows();return;}
        if(markerMenu()){if(d%2)markerChoice=!markerChoice;return;}
        if(cockpitMenu()){
            if(modelMenu()){if(d%2)prefs.sport=!prefs.sport;}
            else if(menu==StartPage)prefs.start=(prefs.start+Cockpit::StartCount+d%Cockpit::StartCount)%Cockpit::StartCount;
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
            case Reserve:reserve=std::max(0,std::min(100,reserve+delta));break;
            case Target:targetPct=std::max(5,std::min(100,targetPct+delta));break;
            case RouteSlot:
                for(int i=0;i<4;i++){
                    slot=(slot+5+delta)%4-1;
                    if(slot<0||book.entries[slot].valid)break;
                }
                break;
            case TyreUnits:psi=!psi;break;
            case Layout:layout=1-layout;break;
            case Ambient:band=(band+4+delta)%4;break;
        }
    }
    void tilt(int d){
        if(directory&&minimiseFocus){if(d<0)minimiseFocus=false;return;}
        if(inShortcuts()){if(d>0)quick=-1;return;}
        if(directory&&cursorPage%4==3&&d>0){minimiseFocus=true;return;}
        if(directory&&cursorPage%4==0&&d<0){quick=quickIndex(cursorPage);return;}
        if(directory){cursorPage=cursorPage/4*4+(cursorPage%4+4+d)%4;return;}
        if(carView.open){carView.cycle(d);return;}
        if(page==Faults){faults.rotate(d);return;}
        if(page==Options){
            if(editing||demo)dial(d);
            else{
                // Skip groups in the settings list without changing any value.
                const int sections[]={Diagnostics,TyreUnits,MapMarker,VerifyCDS,VehicleModel,FocusFinish,Guide};
                int next=d<0?int(Guide):int(Diagnostics);
                for(int k:sections)if(d<0?(k<menu):(k>menu)){next=k;if(d>0)break;}
                menu=next;resetArmed=false;inputHelp=false;
            }
            return;
        }
        if(page==Vehicle){side=!side;return;}
        if(page==Places){
            if(remote.mode==Controls::Keyboard){
                if(!parkedEntry()){remote.status=Controls::NotParked;return;}
                if(d<0)remote.bank(!remote.digits);
                else if(!remote.postal)remote.type(postcodes,' ');
                else if(remote.suggestions.count&&remote.status!=Controls::Sent)remote.shortlist();
            }else dial(d);
            return;
        }
        if(page==Cabin){cabinView=d<0?12:cabinView<=12?24:0;return;}
        if(page==Drive){tripView=!tripView;return;}
        if(page==Battery){dial(d);return;}
        if(page==Media){dial(d);return;}
        if(page==Tyres){psi=!psi;return;}
        if(page==Efficiency){
            if(speedAxis())temperatureBin=(graphTemp()+Climate::Temps-d)%Climate::Temps;
            else inspectSpeed=(graphSpeed()+4+d)%4;
            return;
        }
        if(page==Chargers){
            Geo p;
            if(byPin&&d>0&&(position(p)||phoneSite(0))){byPin=false;offline=!phoneSite(0);}
            else if(!byPin&&phoneSite(0)&&(d>0||!useLocal()))offline=!offline;
            else ccs=!ccs;
            site=0;nextSites=0;return;
        }
        if(mapZoomable()){changeZoom(zoom,d);return;}
        if(page==Overview&&book.active()){go(Journey);return;}
        if(demo&&(!followingDemo()||(page!=Journey&&page!=Overview))){adjust(-d);return;}
        if(page==Charge)targetPct=std::max(5,std::min(100,targetPct-d));
        if(page==Plan)reserve=std::max(0,std::min(100,reserve-d));
    }
    void restart(){active().seconds=0;active().paused=false;}
    void press(){
        if(!directory&&carView.open){carView.cycle(1);return;}
        if(directory){chooseDestination();return;}
        if(page==Faults){faultPress();return;}
        if(page==Options){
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
                if(!relayAvailable()||fromPhone()||(!sharing()&&!parkedEntry()))return;
                if(service.attached){
                    if(!service.awaiting)service.send(sharing()?bridge::StopShare:bridge::AllowShare);
                }else if(sharing())board.revoke(phone);
                else board.share.allow(now);
            }else if(menu==PhoneBattery){
                if(!relayAvailable()||nativeActive()||automatic()||sharing()||(!fromPhone()&&!parkedEntry()))return;
                if(service.attached){
                    if(!service.awaiting)service.send(fromPhone()?bridge::StopRelay:bridge::AllowRelay);
                }else if(fromPhone()){
                    relay.stop();sessions.pause();sessions.peaks.clear();moving.pause();climate.resetStep();sample=Sample();
                }else relay.allow(now,book.utc);
            }else if(menu==Diagnostics){
                if(fromPhone()||service.awaiting)return;
                bool stop=readingSwitch();
                if(!stop&&(!granted()||!car.connected)){inputHelp=!inputHelp;return;}
                if(!stop&&!(roadSensors()?freshStop():parkedEntry()))return;
                if(service.attached){
                    service.send(stop?bridge::Disable:bridge::Enable);
                }else if(stop){
                    localAuto=false;pauseLocal();
                    if(roadSensors())localWriteError=!bridge::saveLocalReads(storage,false);
                }else{
                    if(roadSensors()){
                        localWriteError=!bridge::saveLocalReads(storage,true);
                        if(localWriteError)return;
                        localAuto=true;localSignal=now;
                    }
                    diagFailed=!monitor.start();
                    localRetry=diagFailed?now+5000:0;
                }
            }else if(menu==MapFiles){
                packs(true);nextScan=0;
            }else if(menu==Forget){
                if(!resetArmed){resetArmed=true;return;}
                if(service.attached)service.send(bridge::Clear);
                else{climate=Climate();climate.dirty=true;persist();}
                resetArmed=false;
            }else{
                if(editing&&menu==RouteSlot){
                    book.choose(slot,files);routeId=0;scan();
                }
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
            if(count()){
                if(!parkedEntry()){remote.status=Controls::NotParked;return;}
                if(!controlsReady()){linkHelp();return;}
                if(!demo){
                    Geo point=useLocal()?near[site%12].place.p:phoneSite(site)->p;
                    const char* label=useLocal()?near[site%12].place.name:phoneSite(site)->name;
                    go(Places);remote.home=Controls::Nearby;share(point,label);
                }
            }else if(canPick())findAround();
            else if(!sites.count){options();menu=demo?6:int(MapFiles);}
            else go(Places);
        }
        else if((page==Journey||page==Overview)&&(!demo||followingDemo())){
            if(!book.active())go(Places);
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
