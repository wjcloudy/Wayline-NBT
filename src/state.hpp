#pragma once
#include "estimate.hpp"
#include "background.hpp"
#include "painter.hpp"
#include "updates.hpp"
#include "nbt/app/companion.hpp"
#include "nbt/app/car_data.hpp"

namespace wayline {
enum Page {Vehicle,Overview,Journey,Battery,Charge,Plan,Tyres,Chargers,Efficiency,Places,Cabin,Media,Options};
enum Icon {CarIcon,Tiles,Nav,Cell,Plug,RouteIcon,Sliders,Clock,Pin,Thermo,Flag,Graph,Bolt,Sun,Music};
enum Setting {Diagnostics,Reserve,Target,RouteSlot,TyreUnits,Ambient,Layout,MapMarker,MapFiles,Forget,VerifyCDS,ShareEV,PhoneBattery,Guide,SettingCount};
static const char* const titles[]={"Vehicle","Overview","Journey","Battery","Charging",
                                  "Energy plan","Tyres","Chargers","Efficiency","Places","Cabin","Music","Settings"};
static const int symbols[]={CarIcon,Tiles,Nav,Cell,Plug,RouteIcon,CarIcon,Pin,Graph,Pin,Thermo,Music,Sliders};
static const char* const cases[]={"Motorway","Winter","DC charging","Signal lost"};
static const char* const bands[]={"5 - 29 mph","30 - 49 mph","50 - 64 mph","65 - 100 mph"};
inline int minute(double seconds){return 9*60+36+int(seconds/60);}
struct State:Trip {
    Car car;
    Controls remote;
    Postcodes postcodes;
    Board board;
    BatteryRelay relay;
    bool tripView=false,wasMoving=false,verifiedCDS=false;
    int guide=0;
    int priorValue=0,priorPage=Vehicle;
    Trip priorDemo;
    bool parkedEntry()const{
        // Consent and text entry need affirmative, recent evidence of rest.
        // This cannot establish that the car is in Park.
        return demo||(!wasMoving&&kph()==0);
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
    atlas::Painter painter;
    nbt::app::Companion phone;
    nbt::app::CarData cds;
    const char *files=nullptr,*storage=nullptr;
    uint64_t now=0,nextScan=0,nextRead=0,nextSave=0,nextSites=0;
    int status=0,menu=0,previous=Vehicle,rate=30,targetPct=80,band=2;
    int slot=-1,site=0,nearCount=0,zoom=1,layout=0;
    bool narrow=false,chase=true,replay=false;
    bool arrow=true,markerChoice=true;
    bool guideMenu()const{return menu==(demo?6:int(Guide));}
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
    bool demo=false,editing=false,psi=false,side=false,detail=false,offline=false,ccs=true;
    bool saveFailed=false,resetArmed=false,diagFailed=false;
    State(){station.scenario=Charging;station.seconds=station.duration()*.80;}
    bool separate()const{return page==Charge && scenario!=Charging && scenario!=Dropped;}
    Trip& active(){return separate()?station:*static_cast<Trip*>(this);}
    const Trip& active()const{return separate()?station:*static_cast<const Trip*>(this);}
    double air()const{
        if(!demo)return car.outside(now);
        return scenario==Dropped?NAN:scenario==Winter?-3.:8.5;
    }
    double kph()const{return demo?active().speed()*1.609344:car.speed(now);}
    bool charging()const{
        return demo?(active().scenario==Charging&&active().seconds<active().duration()):sessions.charging(now);
    }
    bool followingDemo()const{return replay&&scenario!=Dropped&&scenario!=Charging;}
    int clock()const{return demo&&(!followingDemo()||separate())?minute(active().seconds):ukMinute(book.utc);}
    double carLevel()const{
        if(demo||std::isfinite(sample.pack.soc))return sample.pack.soc;
        return verifiedCDS?car.value(Car::Reported,now):NAN;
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
        else e.calculate(book,now,climate,air(),kph(),routeLevel(),reserve);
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
    bool useLocal()const{return offline||!phoneSite(0);}
    int count()const{
        if(useLocal())return nearCount;
        int i=0;while(phoneSite(i))i++;
        return i;
    }
    bool granted()const{return service.attached?service.alive&&service.state.available:monitor.available();}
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
        if(!granted())return "No channel";
        if(diagFailed)return "Cannot start";
        if(!enabled())return "Off";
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
                climate.bins[i][b].add(miles,miles/(e[i]+.12*(2-b)));
            }
        }else{
            page=Vehicle;
            car.connected=cds.init();
            if(background)service.init(storage);
            else monitor.init();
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
        saveFailed=(!service.attached&&!climate.save(storage))||!storeFile(storage,"settings.bin",p,sizeof p);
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
            site=0;detail=false;nextSites=0;
        }
        if(!r)routeId=0;
        nextScan=now+3000;
    }
    void tick(uint64_t ms){
        now=ms;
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
            if(car.connected&&now>=nextRead){car.poll(cds,now);nextRead=now+500;}
            // A lost speed signal must not unlock a previously moving car.
            if(std::isfinite(kph()))wasMoving=kph()>0;
            if(menu==VerifyCDS&&!parkedEntry())resetArmed=false;
            book.locate(car.position(now),now);
            if(phone.available()){
                nbt::app::Companion::Event event;
                for(int i=0;i<8&&phone.next(&event);i++){
                    if(!strcmp(event.id,"battery"))relay.accept(event.value,now,book.utc);
                    if(!strcmp(event.id,"progress"))book.event(event.value,book.utc,now);
                    if(!strcmp(event.id,"desk"))board.receipt.parse(event.value,book.utc);
                }
                remote.receipt=board.receipt;
                board.tick(phone,book.utc);
            }
            if(service.attached){
                service.tick(now,book,sample,sessions,climate);
                if(service.alive)moving=service.state.moving;
                remote.receipt=service.alive?service.state.receipt:Receipt();
                status=int(service.state.status);diagFailed=service.state.failed;
                saveFailed=service.fault||service.state.profileError;
            }else{
            if(relay.end&&!relay.active(now)){
                relay.stop();sessions.pause();moving.pause();climate.resetStep();
            }
            sample=fromPhone()?relay.sample(now):monitor.snapshot(now,&status);
            if(!fromPhone())board.refresh(phone,now,book.utc,car,sample);
            if(sample.powerAt&&sample.powerAt!=sessions.last)
                climate.step(sample.powerAt,kph(),sample.pack.kw(),air());
            if(!sample.powerAt)climate.resetStep();
            moving.step(sample.powerAt,kph(),sample.pack.kw());
            sessions.step(sample,kph(),now);
            if(!nextSave)nextSave=now+180000;
            if(now>=nextSave){
                saveFailed=!climate.save(storage);nextSave=now+180000;
            }
            }
            remote.update(files,book.utc,now);
            updateOffer();
        }
        if(page==Chargers){
            Geo p;
            if(!position(p))nearCount=0;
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
        if(page!=Places)return;
        offered=now;c.focused=true;c.resume=c.mode;c.mode=Controls::Offer;
    }
    void go(int target){
        if(page==Options)options();
        if(page==Places&&remote.status==Controls::Sent&&remote.sent.type=='R')remote.status=Controls::Idle;
        if(page==Places&&target!=Places&&remote.mode!=Controls::Home)remote.mode=Controls::Home;
        detail=false;page=target;
        remote.focused=page==Places||page==Media;
        if(page==Places)remote.mode=Controls::Home;
    }
    void submitSearch(){
        auto& c=remote;
        if(!parkedEntry()){c.status=Controls::NotParked;return;}
        if(c.status==Controls::Sent||strlen(c.query)<2||c.shortlist())return;
        char term[49];c.displayQuery(term,sizeof term);
        request('F',term);
    }
    void placesPress(){
        auto& c=remote;
        if(!c.focused){c.focused=true;return;}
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
            if(unsigned(c.row)<c.hits.count)share(c.hits.items[c.row].p,c.hits.items[c.row].label);
            return;
        }
        if(c.mode==Controls::Saved){
            if(book.entries[c.row].valid){
                if(!demo){book.choose(c.row,files);routeId=0;scan();}
                go(Overview);
            }
            return;
        }
        if(c.status==Controls::Sent)return;
        c.status=Controls::Idle;
        if(c.home==Controls::Postcode||c.home==Controls::Address){
            c.edit(c.home==Controls::Postcode);c.suggest(postcodes);
        }else if(c.home==Controls::FromBMW){
            if(car.hasDestination(now))share(Geo::degrees(car.destination.lon,car.destination.lat),"BMW destination");
            else c.status=Controls::Unavailable;
        }else if(c.home==Controls::Recent){c.mode=Controls::Saved;c.row=0;}
        else go(Chargers);
    }
    void horizontal(int d){
        auto& c=remote;
        if(page==Places&&c.focused){
            if(c.mode==Controls::Keyboard){
                if(!parkedEntry()){c.status=Controls::NotParked;return;}
                if(d<0)c.type(postcodes,0);
                else submitSearch();
            }else if(d<0)back();
            else if(c.mode==Controls::Results)c.mode=Controls::Preview;
            else if(c.mode!=Controls::Preview&&c.mode!=Controls::Offer)placesPress();
        }else if((page==Journey||page==Overview)&&d>0)go(Places);
        else if(d<0&&((page==Media&&c.focused)||(page==Chargers&&detail)||page==Options))back();
        else dial(d);
    }
    void musicPress(){
        if(!remote.focused){remote.focused=true;return;}
        request("BTN"[remote.key],"MEDIA");
    }
    int rows()const{return demo?7:SettingCount;}
    void beginEdit(){
        editing=true;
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
        if(page==Places&&remote.focused){
            if(remote.status==Controls::Sent&&remote.sent.type=='R')remote.status=Controls::Idle;
            if(remote.mode==Controls::Offer)remote.mode=remote.resume;
            else if(remote.mode==Controls::Preview)remote.mode=Controls::Results;
            else if(remote.mode==Controls::Results)remote.mode=Controls::Keyboard;
            else if(remote.mode==Controls::Keyboard||remote.mode==Controls::Saved){
                remote.mode=Controls::Home;
                if(remote.status==Controls::Sent&&remote.sent.type=='F')remote.status=Controls::Idle;
            }
            else remote.focused=false;
        }else if(page==Media&&remote.focused)remote.focused=false;
        else if(resetArmed)resetArmed=false;
        else if(editing)cancelEdit();
        else if(page==Options){page=previous;persist();}
        else if(detail)detail=false;
        else if(page==Vehicle)quit=true;
        else page=Vehicle;
    }
    void options(){
        cancelEdit();resetArmed=detail=false;guide=0;
        if(page==Options){page=previous;persist();}
        else {
            previous=page;page=Options;
            menu=(previous==Journey||previous==Overview)?(demo?4:int(MapMarker)):(demo?1:0);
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
        if(page==Places&&remote.focused){
            if(remote.status==Controls::Sent&&remote.sent.type=='R')return;
            if(remote.mode==Controls::Preview)zoom=std::max(0,std::min(4,zoom+(d>0?1:-1)));
            else remote.rotate(d);
            return;
        }
        if(page==Media&&remote.focused){remote.key=(remote.key+3+d%3)%3;return;}
        if(page==Chargers&&detail){browse(d);return;}
        if(page!=Options){
            page=(page+Options+d%Options)%Options;detail=remote.focused=false;
            return;
        }
        resetArmed=false;
        if(!editing){menu=(menu+rows()+d%rows())%rows();return;}
        if(markerMenu()){if(d%2)markerChoice=!markerChoice;return;}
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
        if(page==Options){dial(d);return;}
        if(page==Vehicle){side=!side;return;}
        if(page==Places){
            remote.focused=true;
            if(remote.mode==Controls::Keyboard){
                if(!parkedEntry()){remote.status=Controls::NotParked;return;}
                if(d<0)remote.bank(!remote.digits);
                else if(!remote.postal)remote.type(postcodes,' ');
                else if(remote.status!=Controls::Sent){
                    remote.query[0]=0;remote.cursor=remote.lastAlpha=remote.lastDigit=0;
                    remote.status=Controls::Idle;remote.suggest(postcodes);
                }
            }else dial(d);
            return;
        }
        if(page==Cabin){tripView=!tripView;return;}
        if(page==Media){remote.focused=true;remote.key=(remote.key+3+d)%3;return;}
        if(page==Tyres){psi=!psi;return;}
        if(page==Efficiency){band=(band+4+d)%4;return;}
        if(page==Chargers){
            if(detail){browse(d);return;}
            if(d>0&&phoneSite(0))offline=!offline;
            else ccs=!ccs;
            site=0;nextSites=0;return;
        }
        if(demo&&(!followingDemo()||(page!=Journey&&page!=Overview))){adjust(-d);return;}
        if(page==Journey||page==Overview)zoom=(zoom+5+d)%5;
        if(page==Charge)targetPct=std::max(5,std::min(100,targetPct-d));
        if(page==Plan)reserve=std::max(0,std::min(100,reserve-d));
    }
    void restart(){active().seconds=0;active().paused=false;}
    void press(){
        if(page==Options){
            if(guideMenu()){guide=(guide+1)%6;return;}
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
                if(!relayAvailable()||nativeActive()||sharing()||(!fromPhone()&&!parkedEntry()))return;
                if(service.attached){
                    if(!service.awaiting)service.send(fromPhone()?bridge::StopRelay:bridge::AllowRelay);
                }else if(fromPhone()){
                    relay.stop();sessions.pause();moving.pause();climate.resetStep();sample=Sample();
                }else relay.allow(now,book.utc);
            }else if(menu==Diagnostics){
                if(fromPhone()||(!enabled()&&!parkedEntry()))return;
                if(service.attached){
                    if(granted()&&!service.awaiting)service.send(enabled()?bridge::Disable:bridge::Enable);
                }else if(monitor.active()){
                    monitor.pause();sessions.pause();moving.pause();climate.resetStep();diagFailed=false;
                }else if(monitor.available())diagFailed=!monitor.start();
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
        }else if(page==Places)placesPress();
        else if(page==Cabin)tripView=!tripView;
        else if(page==Media)musicPress();
        else if(page==Vehicle)page=Tyres;
        else if(page==Tyres)page=Vehicle;
        else if(page==Efficiency)band=(band+1)%4;
        else if(page==Chargers){
            if(detail&&count()){
                if(!demo){
                    Geo point=useLocal()?near[site%12].place.p:phoneSite(site)->p;
                    const char* label=useLocal()?near[site%12].place.name:phoneSite(site)->name;
                    go(Places);remote.home=Controls::Nearby;share(point,label);
                }else detail=false;
            }else detail=!detail;
        }
        else if((page==Journey||page==Overview)&&(!demo||followingDemo())){
            if(!book.active())go(Places);
            else if(page==Journey)chase=!chase;
            else page=Journey;
        }
        else if(page==Battery||page==Charge)page=page==Battery?Charge:Battery;
        else if(page==Plan)page=Chargers;
        else if(demo){
            if(active().seconds>=active().duration())restart();
            else active().paused=!active().paused;
        }
    }
};
}
