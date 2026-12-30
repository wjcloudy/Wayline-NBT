// Synthetic graph built by the real compiler from tests/roads.osm.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include "state.hpp"
using namespace wayline;
using namespace wayline::offline;
static const char* files="tests/road-fixture",*scratch="build/road-check";
static Route route;
static State state;
static Stats stats;
static bool cancel(void*){return true;}
static Result path(Geo a,Geo b,Stop stop=nullptr,const char* path=files){
    Query q;
    q.start=a;q.end=b;q.id=814;q.stamp=1800000010;
    strcpy(q.name,"Test stop");
    int fd=openRead(path,"uk.wlg");
    Result r=calculate(fd,q,route,stats,stop);
    if(fd>=0)close(fd);
    return r;
}
static void waitForAnswer(){
    for(int i=0;i<5000&&state.routing();++i){
        usleep(1000);state.updateOffer();
    }
    assert(!state.routing());
}
int main(){
    const Geo a={-999500,52000000},b={-982500,52000000},park={-1000000,52017000};
    assert(path(a,b)==Ready&&route.length==2053&&route.nTurns==5);
    assert(!strcmp(route.turns[0].road,"North")&&!strcmp(route.turns[1].road,"East")&&
           !strcmp(route.turns[2].road,"South")&&!strcmp(route.turns[3].road,"Finish"));
    assert(path(b,a)==Ready&&route.length==1164&&!strcmp(route.turns[0].road,"Short cut"));
    assert(path(a,a)==TooClose&&path(a,park)==NoPath);
    assert(path({0,0},b)==OriginFar&&path(a,{0,0})==DestinationFar);
    assert(path(a,b,cancel)==Cancelled);
    for(int i=0;i<2;i++){
        Geo west={-999000,52009000+i*3000},east={-991000,west.lat};
        if(i)std::swap(west,east);
        assert(path(west,east)==Ready&&route.count==2&&route.length>540&&route.length<551);
        assert(path(east,west)==NoPath);
    }
    printf("PASS clipping in both directions, private roads, bollards, prohibited and mandatory turns, disconnected networks, cancellation\n");
    const Geo goals[]={{-1004500,52020000},{-1000000,52023000},{-995500,52020000}};
    for(unsigned i=0;i<3;i++){
        assert(path(park,goals[i])==Ready&&route.nTurns==2&&route.turns[0].action==Turn::Roundabout);
        assert(route.turns[0].exit==i+1&&route.next(0)==0&&route.next(305)==1);
    }
    assert(path({-999000,52030000},{-985000,52036000})==Ready);
    assert(stats.to>68&&stats.to<69&&!strcmp(route.turns[0].road,"A123"));
    assert(route.turns[0].action==Turn::SlightLeft&&!strcmp(route.turns[1].road,"68 m to pin"));
    assert(path({-999000,52030000},{-986100,52030000})==DestinationFar);
    puts("PASS roundabout exits 1-3, shallow motorway exit, reachable endpoint with distance, no motorway arrival");
    uint8_t bytes[8300];size_t n=readFile(files,"uk.wlg",bytes,sizeof bytes);
    assert(n==8260);
    for(int i:{0,8,63,64,8192,8259}){
        bytes[i]^=1;assert(storeFile(scratch,"uk.wlg",bytes,n));bytes[i]^=1;
        assert(path(a,b,nullptr,scratch)==Bad);
    }
    assert(storeFile(scratch,"uk.wlg",bytes,n-1)&&path(a,b,nullptr,scratch)==Bad);
    int fd=openRead(files,"uk.wlg");assert(inspect(fd,stats)==Ready&&stats.date==20261227);
    close(fd);assert(inspect(-1,stats)==Missing);
    puts("PASS bad magic, header, truncation, damaged page and checksum fail closed");
    State& t=state;t.files=files;t.storage=scratch;t.demo=false;
    t.book.utc=1800000010;t.now=100000;
    t.car.gps.lon=-.9995;t.car.gps.lat=52;t.car.gps.at=t.now;
    t.planner.scan(files);assert(t.hasGraph());
    t.go(Chargers);t.manager.source=State::Manager::Phone;
    assert(t.routeRequirement(b)==Controls::NoLink);
    t.manager.source=State::Manager::Automatic;
    assert(t.localRoute()&&t.routeRequirement(b)==Controls::Idle);
    t.remote.receipt.mode=4;t.remote.receipt.stamp=t.book.utc;
    assert(!t.localRoute()); // a connected phone has priority
    t.share(b,"First",true); // write fails, so immediately fall back
    assert(t.localSearch()&&t.directRouting());
    t.horizontal(-1);
    assert(!t.directRouting()&&!t.book.active());
    t.planner.stop();
    t.manager.source=State::Manager::Offline;
    t.go(Places);t.share(b,"Synthetic UK pin");
    assert(t.localSearch()&&!t.directRouting());
    waitForAnswer();assert(t.remote.mode==Controls::Offer&&!t.book.active());
    t.back();assert(t.remote.mode==Controls::Home);
    t.go(Chargers);t.manager.source=State::Manager::Automatic;
    t.origin=a;t.destination=b;strcpy(t.proposedName,"Direct charger");
    t.tryLocal=true;t.remote.sent.type='R';t.remote.sent.id=t.directId=15;
    t.remote.status=Controls::TimedOut;
    t.updateOffer();assert(t.localSearch()&&t.directRouting());
    waitForAnswer();
    assert(t.page==Journey&&t.book.onboard&&t.book.preview&&t.book.ready(t.now));
    assert(t.book.active()->length==2053&&!strcmp(t.book.active()->name,"Direct charger"));
    assert(!t.book.event("0000000100000001000000",t.book.utc,t.now));
    t.service.instance=785;t.service.alive=true;
    t.rememberPage();assert(bridge::read(scratch,"resume.wlb",t.resume)&&t.resume.onboard);
    t.book.freeDrive();assert(!t.book.active());
    t.resumePage();assert(t.book.active()&&t.book.onboard&&t.book.active()->length==2053);
    assert(!t.resume.instance&&!t.book.feed());
    t.rememberPage();assert(bridge::read(scratch,"resume.wlb",t.resume));
    t.book.freeDrive();t.service.instance++;t.resumePage();assert(!t.book.active());
    t.go(Chargers);t.share(b,"Expired",true);t.now+=20000;
    waitForAnswer();assert(t.remote.status==Controls::NeedGPS&&!t.book.active());
    t.planner.stop();
    puts("PASS Auto and offline source selection, failed link, timeout, preview, charger, cancel, same-service resume, fresh GPS gate");
}
