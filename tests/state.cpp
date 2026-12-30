#include <cassert>
#include <cstdio>
#include "state.hpp"

using namespace wayline;
static State s;
int main(){
    assert(s.arrow);
    s.now=100000;
    s.page=Places;
    s.remote.home=Controls::Postcode;
    s.placesPress();s.placesPress();
    assert(!s.parkedEntry()&&s.remote.mode!=Controls::Keyboard&&!s.remote.query[0]);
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
    s.book.phoneStamp=s.book.utc;s.book.levelCode=22;
    auto& generic=s.car.fields[Car::Reported];
    generic.value=93;generic.at=s.now;
    s.sample.pack.soc=22;
    assert(!s.phoneBattery()&&s.routeLevel()==22&&s.prediction().lowest<0);
    s.sample.pack.soc=NAN;
    assert(s.phoneBattery()&&s.routeLevel()==22);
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
    s.menu=RouteSlot;s.press();assert(!s.editing);
    speed.value=0;s.recheckMotion();s.press();assert(s.editing);
    s.now+=4100;s.recheckMotion();assert(!s.editing);
    speed.at=s.now;s.recheckMotion();
    s.go(Places);s.remote.home=Controls::Postcode;s.press();
    assert(s.remote.mode==Controls::Keyboard&&!s.entryPaused());
    speed.value=38;s.recheckMotion();assert(s.entryPaused());
    s.press();assert(!s.remote.query[0]);s.horizontal(1);assert(s.directory);
    s.back();s.horizontal(-1);assert(!s.entryPaused()&&s.remote.mode==Controls::Home);
    s.remote.home=Controls::Nearby;s.press();assert(s.page==Chargers);
    assert(!s.parkedEntry());
    s.go(Drive);s.press();assert(s.tripView);s.back();assert(!s.tripView);
    s.horizontal(1);assert(s.drivePack);
    assert(!s.directory);s.menuButton();assert(s.directory);
    puts("PASS speed loss cancels confirmation, pauses entry, keeps menu, Drive and charger browsing available");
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
}
