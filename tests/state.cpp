#include <cassert>
#include <cstdio>
#include "state.hpp"
#include "motion.hpp"

using namespace wayline;
static State s;
static void chargerTests(){
    auto& t=s;
    t.page=Chargers;t.offline=true;t.nextSites=t.now+3500;
    t.nearCount=2;t.site=0;
    t.near[0].place.p=Geo::degrees(-1.24,51.71);
    t.near[1].place.p=Geo::degrees(-1.26,51.73);
    t.browse(1);assert(t.site==1);
    std::swap(t.near[0],t.near[1]);
    t.updateChargers();assert(t.site==0);
    std::swap(t.near[0],t.near[1]);
    t.updateChargers();assert(t.site==1);
    t.offline=false;t.site=0;
    assert(t.count()==2);
    t.browse(1);assert(t.site==1);
    t.directId=t.remote.sent.id=9;t.remote.sent.type='R';t.remote.status=Controls::Sent;
    t.book.progress=t.book.feed()->stops[0].at+31;
    t.updateChargers();assert(t.count()==1&&t.site==0);
    t.press();assert(!t.directRouting());
    t.book.progress=0;
    t.book.matched=false;t.updateChargers();
    assert(!t.nearCount&&!t.nextSites);
    t.book.matched=true;t.updateChargers();
    assert(t.nextSites==t.now+7000);
    t.holdStation=false;t.remote=Controls();t.page=Places;
    puts("PASS selected charger follows reordered results, shrinking route list, immediate GPS recovery");
}
static void chargeGoalTests(){
    auto& t=s;
    t.go(Vehicle);
    t.options();
    t.useTripGoals(nullptr);
    assert(t.reserve==12&&t.targetPct==80);
    t.menu=Reserve;t.press();t.dial(-1000);t.press();
    t.menu=Target;t.press();t.dial(-1000);assert(t.targetPct==5);
    t.dial(1000);assert(t.targetPct==100);t.dial(-13);t.press();
    assert(!t.goalsDirty&&t.reserve==0&&t.targetPct==87);
    t.goals=State::ChargeGoals();
    t.loadGoals();
    assert(t.reserve==0&&t.targetPct==87);
    // An arriving route cancels an unsaved preview. It must not overwrite
    // the saved defaults or undo a later, explicit edit to the same trip.
    t.press();t.dial(6);assert(t.editing&&t.targetPct==93);
    auto& route=t.offer;
    route.id=9;route.reserve=19;route.target=83;
    t.useTripGoals(&route);assert(!t.editing&&t.reserve==19&&t.targetPct==83);
    t.press();t.dial(-6);t.press();assert(t.targetPct==77);
    t.menu=Reserve;t.press();t.dial(51);t.back();
    t.goals=State::ChargeGoals();t.loadGoals();t.useTripGoals(&route);
    assert(t.reserve==19&&t.targetPct==77);
    route.id=10;t.useTripGoals(&route);
    assert(t.reserve==19&&t.targetPct==83);
    t.useTripGoals(nullptr);
    assert(t.reserve==0&&t.targetPct==77);
    State::ChargeGoals bad;
    bad.target=101;
    assert(bridge::write(t.storage,"goals.wlb",bad));
    t.goals=State::ChargeGoals();t.loadGoals();
    assert(t.reserve==12&&t.targetPct==80);
    bridge::clear(t.storage,"goals.wlb");
    puts("PASS charge goals, grouped detents, cancelled edits, relaunch, new routes and invalid settings");
}
static void controllerTests(){
    State& t=s;
    t.go(Vehicle);
    for(bool audio:{true,false}){
        t.setMusic(audio);
        assert(t.quickCount()==(audio?6:5));
        for(int index=0;index<t.pageCount();++index){
            int slot=t.toSlot(index),view=pages[slot];
            assert(t.toIndex(slot)==index&&(view!=Media||audio));
            for(int k=0;k<t.quickCount();k++){
                if(view==Options){t.go(Vehicle,false);t.options();}
                else t.go(view,false);
                t.tilt(-1);
                assert(t.page==view&&t.inShortcuts()&&t.quick==t.quickIndex(slot));
                t.dial(k-t.quick);assert(t.highlighted()==t.shortcut(k));
                t.tilt(1);assert(t.page==view&&!t.inShortcuts());
                t.tilt(-1);t.horizontal(1);t.back();assert(t.page==view&&!t.inShortcuts());
                t.tilt(-1);t.dial(k-t.quick);t.press();
                assert(t.page==pages[t.shortcut(k)]&&!t.inShortcuts()&&!t.directory);
            }
        }
        t.tilt(-1);t.dial(300);assert(t.quick==t.quickCount()-1);
        t.dial(-300);t.dial(-100);assert(t.directory&&t.cursorPage==CarPage&&!t.minimiseFocus);
        for(int i=1;i<t.pageCount();i++){t.dial(1);assert(t.cursorPage==t.toSlot(i));}
        t.dial(100);assert(t.minimiseFocus);
        t.tilt(-1);t.dial(-t.quick);t.press();
        assert(!t.quit&&t.page==Vehicle);
        t.horizontal(1);assert(t.carView.open);
        t.tilt(-1);t.back();assert(t.carView.open);t.back();
        t.toggleControls();t.tilt(-1);assert(t.inShortcuts()&&!t.controlsVisible);
        t.dial(-1);t.press();
        assert(t.page==Vehicle&&!t.directory);
        t.options();t.menu=Target;int old=t.targetPct;
        t.press();t.dial(-1);t.tilt(-1);t.back();assert(t.editing);
        t.back();assert(t.targetPct==old&&!t.editing);
        t.menu=Forget;t.resetArmed=true;t.tilt(-1);assert(!t.resetArmed);
        t.back();t.go(Places);t.remote.home=Controls::Address;t.press();
        t.press();char a=t.remote.query[0];assert(a);
        t.tilt(-1);t.dial(2);t.tilt(1);assert(t.remote.query[0]==a&&t.remote.mode==Controls::Keyboard);
        t.go(Vehicle);
        for(int plot=1;plot<State::PlotCount;plot++){
            t.go(Efficiency);
            for(int i=0;i<plot;i++)t.press();
            assert(t.plot==plot&&!t.speedAxis());
            t.tilt(1);assert(t.speedAxis());
            if(audio)t.horizontal(-1);else t.back();
            assert(t.page==Efficiency&&t.plot==State::Contours&&!t.swapAxes);
            t.back();assert(t.page==Vehicle);
        }
    }
    t.mediaShortcut();t.go(Media);assert(t.page==Vehicle);
    t.options();t.menu=StartPage;t.press();t.prefs.start=3;
    t.dial(1);assert(t.prefs.start==5);t.dial(-1);assert(t.prefs.start==3);
    t.back();t.back();t.setMusic(true);t.mediaShortcut();t.options();
    assert(t.menu==MusicSetting);
    t.prefs.start=4;t.press();t.back();
    assert(t.page==Vehicle&&!t.prefs.music&&t.prefs.start==0);
    Cockpit options;assert(options.load(t.storage)&&!options.music);
    t.setMusic(true);
    puts("PASS every tab from every page, directory hard stops, keyboard, editor, inspector, hidden Music and persisted startup fallback");
}
static void autoViewTests(){
    State& t=s;
    auto& speed=t.car.fields[Car::Speed];
    t.sessions.clear();t.go(Drive);
    auto motion=[&](double kph,int elapsed,bool charging){
        t.now+=elapsed;speed.at=t.now;speed.value=kph;
        t.sessions.lastPositive=t.now;t.sessions.confirmed=charging;t.followActivity();
    };
    motion(50,1000,false);motion(50,2000,false);
    motion(0,3500,false);assert(t.page==Drive);
    motion(0,15000,true);assert(t.page==Charge);
    motion(NAN,9000,false);motion(0,2000,false);assert(t.page==Charge);
    motion(30,1000,false);assert(t.page==Charge);
    motion(31,2100,false);assert(t.page==Drive);
    t.go(Charge);motion(41,4000,false);assert(t.page==Charge);
    t.go(Journey);motion(0,21000,true);assert(t.page==Journey);
    t.go(Charge);t.tilt(-1);motion(20,1000,false);motion(30,2000,false);
    assert(t.page==Charge&&t.inShortcuts());t.back();
    t.go(Drive);t.prefs.autoViews=false;motion(0,20000,true);assert(t.page==Drive);
    t.persist();Cockpit cp;assert(cp.load(t.storage)&&!cp.autoViews);
    puts("PASS automatic Drive and Charging transitions, stops, manual override, missing data and menu protection");
}
static void curveTests(){
    for(int j=0;j<500;j++){
        double p=sin(j*.54)*43,a=sin(j*.45)*130,b=cos(j*.54)*130,n=cos(j*.33)*47;
        TraceCurve::Span span(a,b,.15+(j%24)*.11,p,n,.24+(j%11)*.22,.83);
        assert(span.value(0)==a&&span.value(1)==b);
        double last=a;
        for(int k=1;k<=120;k++){
            const double v=span.value(k/120.);
            assert(v>=std::min(a,b)&&v<=std::max(a,b));
            assert((v-last)*(b-a)>=-1e-9);last=v;
        }
    }
    assert(!TraceCurve::contiguous(3,.25,.33,false));
    assert(!TraceCurve::contiguous(6,2,2,false));
    assert(TraceCurve::contiguous(2,.25,2,false));
    assert(!TraceCurve::contiguous(11,5,5,true));
    assert(!std::isfinite(TraceCurve::Span(NAN,2,3,4,6,7,8).value(.5)));
    Glide dial;dial.instrument=true;dial.target(-32,1000,true);
    dial.target(14,1100,false,200);assert(dial.value(1200)==-9);
    dial.target(-20,1200,false,200);
    assert(dial.value(1200)==-9&&dial.value(1400)==-20);
    dial.observe(NAN,1420,false,190);
    dial.observe(41,1510,false,190);
    assert(dial.value(1510)==41); // No made-up zero after a dropout.
    dial.observe(50,1550,false,200);
    double v=dial.value(1621),before=v-dial.value(1620);
    dial.observe(56,1621,false,200);
    assert(fabs(dial.value(1622)-v-before)<.002);
    for(int j=0;j<300;++j){
        uint64_t at=1900+j*19;
        double start=dial.value(at),target=70.*sin(.1*j);
        dial.observe(target,at,false,135);
        for(int i=0;i<=135;++i){
            double k=dial.value(at+i);
            assert(k>=std::min(start,target)-.000001&&k<=std::max(start,target)+.000001);
        }
    }
    // 25 s of deliberately uneven delivery, with a switch from the paired
    // read to separate requests. Scroll forward, never infer a missing point.
    TraceClock clock;
    double lastEnd=0,interval=.25;
    for(unsigned i=0;i<1500;i++){
        unsigned now=5000+17*i;
        if(i==650)interval=.333;
        if(i==1100)interval=.25;
        clock.follow(now,interval+.015*sin(i*.47),true,i==0);
        double edge=clock.end();
        assert(edge>lastEnd&&edge<=now*.001&&edge>=now*.001-.451);
        if(i)assert(edge-lastEnd>.012&&edge-lastEnd<.022);
        lastEnd=edge;
    }
    assert(TraceClock::fraction(1,2,3)==0&&TraceClock::fraction(2.5,2,3)==.5);
    assert(TraceClock::fraction(4,2,3)==1&&TraceClock::fraction(2,2,2)==0);
    clock.follow(50000,2,false,true);assert(clock.end()==50);
    puts("PASS 60000 curve positions, 40800 interrupted gauge positions, 1500 monotonic scroll frames and recovery");
}
static void instrumentTests(){
    s.demo=false;s.directory=s.controlsVisible=false;s.sessions.clear();s.prefs=Cockpit();
    s.narrow=false;s.layout=0;
    s.go(Drive);assert(s.fullDrive()&&!s.panorama()&&!s.driveMap());
    const unsigned sensors=ReadingPlan::Windings|ReadingPlan::Electronics|ReadingPlan::Rotation|
                           ReadingPlan::Cells|ReadingPlan::Wheels|ReadingPlan::ChargeLevel;
    for(bool narrow:{false,true}){
        s.narrow=narrow;
        for(bool wide:{false,true}){
            s.tilt(1);assert(s.panorama()&&s.page==Drive);
            s.tilt(1);assert(!s.panorama()&&s.page==Drive);
            s.options();s.menu=InstrumentLayout;
            s.press();assert(s.editing);
            s.dial(1);s.back();assert(!s.editing&&!s.prefs.wideInstruments);
            s.press();s.dial(wide?-1:2);s.press();s.back();
            assert(s.page==Drive&&s.panorama()==wide&&!s.driveMap());
            auto p=ReadingPlan::visible(s);
            assert(p.panels==(sensors|ReadingPlan::Cluster)&&!(p.feeds&ReadingPlan::AllInputs));
            s.horizontal(1);assert(s.driveMap()&&!s.panorama());
            p=ReadingPlan::visible(s);
            assert(p.panels==(sensors|(narrow?unsigned(ReadingPlan::Cluster):0u)));
            assert((p.feeds&ReadingPlan::Location)&&!(p.feeds&ReadingPlan::AllInputs)&&!p.rate);
            Cockpit saved;
            assert(saved.load(s.storage)&&saved.wideInstruments==wide&&saved.shared);
            s.tilt(1);assert(!s.driveMap()&&s.panorama()!=wide);
            s.tilt(1);s.horizontal(1);
            assert(s.driveMap()&&s.prefs.wideInstruments==wide);
            s.press();assert(s.tripView&&!s.driveMap()&&!s.panorama());
            s.back();assert(s.driveMap());
            if(narrow)s.horizontal(-1);else s.horizontal(1);
            assert(s.page==Drive&&!s.driveMap()&&s.panorama()==wide);
            assert(saved.load(s.storage)&&!saved.shared&&saved.wideInstruments==wide);
            s.tilt(-1);assert(s.inShortcuts());s.back();assert(!s.inShortcuts());
        }
        s.prefs=Cockpit();
    }
    s.menuButton();auto p=ReadingPlan::visible(s);
    assert(!p.rate&&p.panels==ReadingPlan::ChargeLevel);
    puts("PASS Road and Panorama, map, split, trip, cancel, save, shortcuts and sensor demand");

    // Exercise every former high nibble, including 1, which was not A4.
    for(unsigned old=0;old<16;old++){
        uint8_t b[14]={'W','L','C','4',uint8_t(old*16+15),6,2,39,5,2};
        uint32_t sum=crc(b,10);memcpy(b+10,&sum,4);
        assert(storeFile(s.storage,"cockpit.bin",b,sizeof b));
        Cockpit migrated;assert(migrated.load(s.storage));
        assert(!migrated.wideInstruments&&migrated.shared&&migrated.sport&&migrated.speech);
        assert(!migrated.autoViews&&!migrated.music&&migrated.start==6&&migrated.rate==2);
        assert(migrated.tariff==39&&migrated.focus==1&&migrated.markers==2);
        assert(!migrated.ember&&!migrated.rings);
        migrated.ember=(old&1)!=0;migrated.rings=(old&2)!=0;
        assert(!migrated.roadSpeed);migrated.roadSpeed=old&4;
        migrated.wideInstruments=true;assert(migrated.save(s.storage));
        Cockpit verify;assert(verify.load(s.storage)&&verify.wideInstruments&&verify.shared&&verify.speech);
        assert(verify.roadSpeed==migrated.roadSpeed);
        assert(verify.ember==migrated.ember&&verify.rings==migrated.rings&&verify.markers==2);
        b[3]='5';b[4]=32;sum=crc(b,10);memcpy(b+10,&sum,4);
        assert(storeFile(s.storage,"cockpit.bin",b,sizeof b));
        assert(!verify.load(s.storage)&&verify.wideInstruments);
    }
    puts("PASS WLC4 layouts, WLC5 theme, WLC6 speed and ring round trips and reserved bit refusal");
    s.go(Vehicle);s.depth=0;
    for(int key:{Journey,Places}){
        s.navigationKey(key);assert(s.page==key);
        for(int i=0;i<12;i++){
            int next=s.nextNav(key);
            assert(next==pages[s.page==Chargers?MapPage:s.destinationIndex()+1]);
            s.navigationKey(key);assert(s.page==next&&s.depth==1);
        }
        s.back();assert(s.page==Vehicle&&!s.depth);
    }
    s.navigationKey(Journey);s.navigationKey(Places);assert(s.page==Places);
    s.navigationKey(Journey);assert(s.page==Journey);
    s.communicationKey();assert(s.page==Link);
    s.communicationKey();assert(s.page==Options&&s.menu==ShareEV&&!s.editing);
    s.communicationKey();assert(s.page==Link);
    puts("PASS MAP, NAV and COM cycle without stacking, sending or changing consent");
}
static void radioTests(){
    Radio r;uint8_t buffer[512]={};
    auto status=[&](int block,int function,const char* name,bool on=true){
        nbt_most_wire_message m{};
        m.fblock=uint8_t(block);m.fkt=uint16_t(function);m.op=0xc;
        m.data=reinterpret_cast<const uint8_t*>(name);m.length=strlen(name);
        long n=nbt_most_wire_encode_message(NBT_MOST_WIRE_MESSAGE,&m,buffer,sizeof buffer);
        assert(n>0);r.packet(buffer,size_t(n),3000,on);
    };
    status(0x05,0x221,"\x15\xe0",false);
    assert(r.road.kph==87.5&&!r.road.usable(3000,88));
    uint8_t speed[]={0x16,0x08};
    r.road.receive(speed,2,3080);
    assert(r.road.kph==88.125&&r.road.usable(3230,88));
    assert(!r.road.usable(3530,88)&&!r.road.usable(3090,0)&&!r.road.usable(3090,NAN)&&
           !r.road.usable(3090,56)&&!r.road.usable(3079,88));
    status(5,0x221,"\xff\xff",false);assert(!r.road.at);
    r.road.receive(speed,1,3100);assert(!r.road.at);
    puts("PASS passive CarSpeed scale, confirmation, disagreement, missing CDS and expiry");
    status(0x40,0xc0f,"Local Radio",false);
    status(0xe5,0xc41,"pad",false);
    assert(!r.serviceAt&&!r.reports&&r.pad41==1);
    status(0x40,0xc0f,"Local Radio");status(0x40,0xc2b,"Now on FM");
    assert(!r.dab&&!strcmp(r.service,"Local Radio")&&!strcmp(r.info,"Now on FM"));
    status(0x43,0xc13,"Test DAB");status(0x43,0xc2b,"Radio text");status(0x43,0xc2b,"@");
    assert(r.dab&&!strcmp(r.service,"Test DAB")&&!strcmp(r.info,"Radio text"));
    r.expire(34000);assert(!r.info[0]&&r.serviceAt);
    r.expire(64000);assert(!r.serviceAt);
    Controls c;c.receipt.mode=4;c.receipt.stamp=1800000000;
    assert(!c.start('T',"MEDIA",200,1800000000)&&!c.musicReady(1800000000));
    assert(c.start('R',"51000000,1000,53000000,1200",200,1800000000));
    puts("PASS FM/DAB, RadioText+, independent expiry, touch counts without Music and navigation-only consent");
}
static void enduranceTest(){
    // Exercise the same producer, checkpoint and reader used by the service.
    // Accelerated elapsed time spans the 32-bit millisecond boundary.
    const char* dir="build/test-files-profile";
    Climate p,restored;
    bridge::Learning learn;
    Sample value;
    value.pack.volts=400;value.pack.amps=-30;value.pack.temp=21;value.aux=2.;
    const uint64_t start=0xffffffffull-7200000;
    uint64_t last=0;
    const int hours=8;
    for(int tick=0;tick<=hours*1800;tick++){
        uint64_t at=start+uint64_t(tick)*2000;
        value.powerAt=value.tempAt=value.auxAt=at;
        learn.record(dir,p,at,value,last,48*1.609344,13);
        assert(learn.valid()&&!learn.saveError);
        // Polling the same pair twice cannot count the interval twice.
        last=at;learn.record(dir,p,at+200,value,last,48*1.609344,13);
        if(tick&&tick%1800==0){
            assert(restored.load(dir));
            learn.apply(restored);
            auto& measured=restored.fine.bins[FineGrid::temp(13)][FineGrid::band(48)];
            assert(fabs(measured.miles-48.*tick/1800)<.00001);
            assert(fabs(measured.efficiency()-4.)<.00001);
            assert(restored.validFits());
            auto fit=restored.estimate(FineGrid::temp(13),FineGrid::band(48));
            assert(fit.direct>.7&&fit.direct<=1&&fit.nearby==0);
        }
    }
    assert(learn.checkpoint(dir,p)&&learn.revision==hours*60+1);
    assert(restored.load(dir)&&restored.fine.valid()&&restored.valid());
    assert(fabs(restored.total()-hours*48)<.00001&&fabs(restored.fine.total()-hours*48)<.00001);
    puts("PASS simulated 8 h with repeated observations, 384 mi, 96 kWh, 481 checkpoints and 32-bit time rollover");
}
int main(){
    enduranceTest();
    assert(s.arrow);
    s.now=100000;
    s.page=Places;
    s.remote.mode=Controls::Results;s.remote.local=true;
    for(char kind:{'L','R'}){
        s.remote.sent.type=kind;s.remote.status=Controls::Sent;
        s.dial(1);s.tilt(1);s.horizontal(1);s.placesPress();
        assert(s.remote.mode==Controls::Results&&s.routing());
        s.horizontal(-1);assert(!s.routing()&&s.remote.mode==Controls::Results);
    }
    s.remote=Controls();
    s.remote.home=Controls::Postcode;
    s.placesPress();s.placesPress();
    assert(!s.parkedEntry()&&s.remote.mode==Controls::Keyboard&&s.remote.query[0]);
    s.horizontal(-1);assert(s.remote.mode==Controls::Home&&s.remote.query[0]);
    s.press();assert(s.remote.mode==Controls::Keyboard&&s.remote.query[0]);
    s.dial(-1);s.press();assert(!s.remote.query[0]);s.back();
    auto& speed=s.car.fields[Car::Speed];
    speed.at=s.now;speed.value=0;
    assert(s.parkedEntry());
    s.now+=5000;
    assert(!s.parkedEntry());
    s.wasMoving=true;
    assert(!s.parkedEntry());
    s.wasMoving=false;
    s.book.scan("assets/replay",1800000000);
    assert(s.book.active());
    s.book.utc=s.book.active()->stamp;s.book.fixAt=s.now;s.book.matched=true;
    chargerTests();
    s.book.phoneStamp=s.book.utc;s.book.levelCode=22;
    auto& generic=s.car.fields[Car::Reported];
    generic.value=93;generic.at=s.now;
    s.sample.pack.soc=22;
    assert(!s.phoneBattery()&&s.routeLevel()==22&&s.prediction().lowest<0);
    s.sample.pack.soc=NAN;
    assert(s.phoneBattery()&&s.routeLevel()==22);
    assert(s.unverifiedDisplay()&&s.shownLevel()==93&&!s.unverified());
    for(unsigned value:{0u,101u}){
        s.book.levelCode=value;
        assert(s.phoneBattery()&&s.routeLevel()==0&&s.prediction().hasPower);
    }
    s.book.levelCode=255;
    assert(s.unverified()&&!s.prediction().hasPower&&!std::isfinite(s.routeLevel()));
    s.page=Options;s.menu=VerifyCDS;
    s.press();s.press();
    assert(!s.resetArmed&&!s.verifiedCDS);
    speed.at=s.now;
    s.storage="build/test-settings";
    s.press();
    assert(s.resetArmed&&!s.verifiedCDS);
    s.press();
    assert(!s.saveFailed&&s.verifiedCDS&&s.routeLevel()==93);
    uint8_t prefs[12]={};
    assert(readFile(s.storage,"settings.bin",prefs,12)==12&&(prefs[7]&16));
    s.sample.pack.soc=0;
    assert(s.routeLevel()==0&&!s.cdsOnly());
    s.sample.pack.soc=22;
    assert(s.routeLevel()==22);
    s.sample.pack.soc=NAN;
    generic.value=NAN;
    assert(!s.prediction().hasPower);
    generic.value=93;
    speed.value=42;
    s.press(); // Revocation must never require stationary confirmation.
    assert(s.unverified()&&!s.verifiedCDS&&!s.prediction().hasPower);
    assert(readFile(s.storage,"settings.bin",prefs,12)==12&&!(prefs[7]&16));
    s.sample.pack.soc=44;
    assert(s.book.feed()&&s.prediction().dwell>0);
    s.book.utc+=86400;
    auto old=s.prediction();
    assert(old.valid&&old.first&&old.cachedStops&&old.dwell==0);
    s.book.feeds[s.book.feedFront].id=0;
    assert(fabs(old.arrival-s.prediction().arrival)<.001);
    puts("PASS parked actions, CDS confirmation and withdrawal, genuine zero, SME recovery, expired stops");
    s.page=Options;s.menu=Forget;
    speed.value=0;speed.at=s.now;s.recheckMotion();s.press();assert(s.resetArmed);
    speed.value=40;s.recheckMotion();s.press();assert(!s.resetArmed);
    s.menu=RouteSlot;s.press();assert(s.editing);
    s.now+=4100;s.recheckMotion();assert(s.editing);s.back();assert(!s.editing);
    speed.at=s.now;s.recheckMotion();
    s.go(Places);s.remote.home=Controls::Postcode;s.press();
    assert(s.remote.mode==Controls::Keyboard);
    speed.value=38;s.recheckMotion();
    s.press();assert(s.remote.query[0]);s.horizontal(-1);
    assert(!s.directory&&s.remote.mode==Controls::Home&&s.remote.query[0]);
    s.press();s.tilt(-1);s.horizontal(-1);assert(s.remote.mode==Controls::Keyboard&&!s.inShortcuts());
    s.menuButton();s.horizontal(-1);assert(!s.directory&&s.remote.mode==Controls::Keyboard);
    s.back();assert(s.remote.mode==Controls::Home);
    s.remote.home=Controls::Nearby;s.press();assert(s.page==Chargers);
    assert(!s.parkedEntry());
    s.go(Drive);s.press();assert(s.tripView);s.back();assert(!s.tripView);
    s.horizontal(1);assert(s.driveMap());s.horizontal(-1);assert(!s.driveMap());
    assert(!s.directory);s.menuButton();assert(s.directory);
    puts("PASS confirmation cancelled on speed change, navigation and Drive work on the move");
    uint8_t prior[12]={'W','L','C','1',1,4,1,37};
    const uint32_t sum=crc(prior,8);memcpy(prior+8,&sum,4);
    assert(storeFile(s.storage,"cockpit.bin",prior,sizeof prior));
    Cockpit saved;assert(saved.load(s.storage));
    assert(saved.focus==3&&saved.markers==3&&saved.sport&&saved.start==4&&saved.rate==1&&saved.tariff==37);
    saved.focus=1;saved.markers=0;assert(saved.save(s.storage));
    Cockpit again;assert(again.load(s.storage)&&again.focus==1&&again.markers==0);
    prior[4]=0;assert(storeFile(s.storage,"cockpit.bin",prior,sizeof prior));
    assert(!again.load(s.storage)&&again.sport);
    puts("PASS prior i3s preferences migrate to Clear, separate focus and key choices persist");
    controllerTests();autoViewTests();radioTests();curveTests();instrumentTests();chargeGoalTests();
    s.menu=Diagnostics;s.inputHelp=true;s.localAuto=true;
    s.press();assert(s.localAuto&&!s.inputHelp);
    s.go(Places);s.remote=Controls();s.remote.home=Controls::Address;
    s.press();assert(s.canSubmitSearch()&&!strcmp(s.searchAction(),"Phone setup"));
    s.horizontal(1);assert(s.page==Link);
    s.back();assert(s.page==Places&&s.remote.mode==Controls::Keyboard);
    puts("PASS recovered readings survive closing setup and phone link restores place entry");
}
