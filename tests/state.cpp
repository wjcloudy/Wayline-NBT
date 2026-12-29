#include <cassert>
#include <cstdio>
#include "state.hpp"

using namespace wayline;
static State s;
int main(){
    assert(s.arrow);
    s.now=100000;
    s.page=Places;
    s.remote.focused=true;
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
}
