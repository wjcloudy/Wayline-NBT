#include "estimate.hpp"
#include "battery_relay.hpp"
#include <cassert>
#include <cstdio>
using namespace wayline;
static RouteBook book;
static Route route;
static uint8_t bytes[Route::FileLimit];
static void testMeter(){
    FILE* file=fopen("build/link/meter.txt","rb");
    char a[25]={},b[25]={};
    assert(file&&fscanf(file,"%24s %24s",a,b)==2);
    fclose(file);
    const int64_t t=1800000000;
    BatteryRelay r;
    assert(!r.accept(a,10000,t));
    r.allow(10000,t);
    assert(!r.accept("not-a-reading",10000,t));
    assert(!r.accept(a,10000,t-1)&&!r.accept(a,10000,t+4));
    assert(r.accept(a,10000,t)&&!r.accept(a,10500,t));
    Pack p=r.sample(10001).pack;
    assert(fabs(p.volts-369.24)<.001&&fabs(p.amps-111.3)<.01&&fabs(p.soc-67.3)<.01);
    assert(fabs(p.low-19.2)<.01&&fabs(p.high-21.1)<.01&&fabs(p.temp-20.2)<.01);
    assert(p.delta()==15&&p.minMv==3836&&p.maxMv==3851);
    assert(!r.sample(16000).powerAt&&std::isnan(r.sample(16000).pack.soc));
    assert(r.accept(b,12000,t+1));
    p=r.sample(12001).pack;
    assert(fabs(p.amps+122.8)<.01&&p.kw()<0&&std::isnan(p.temp)&&std::isnan(p.delta())&&std::isnan(p.soc));
    assert(!r.accept(a,13000,t+1)&&r.active(7210000)&&r.active(28810000));
    assert(!r.sample(7210000).powerAt&&!r.active(9999));
    r.stop();assert(!r.active(28810000)&&!r.sample(12001).powerAt);
    r.allow(14000,t+1);assert(!r.accept(a,14000,t+1));
    for(size_t i=0;i<24;i++){
        char save=b[i];b[i]='!';assert(!r.accept(b,14000,t+1));b[i]=save;
    }
    r.stop();
    puts("PASS Android battery meter decoder, consent, precision, sign, 8-hour session, stale sample, out-of-order and malformed events");
}
static void parallelRoads(){
    book.reset();
    book.selected=0;
    Route& r=book.routes[book.front];r.count=4;r.length=21011;
    r.line[0]={Geo::degrees(-1,51),0};
    r.line[1]={Geo::degrees(-.85,51),10500};
    r.line[2]={Geo::degrees(-.85,51.0001),10511};
    r.line[3]={Geo::degrees(-1,51.0001),21011};
    Fix f;f.lon=-.9999;f.lat=51.00009;f.at=1000;
    book.locate(f,f.at);assert(book.ready(f.at)&&book.progress<30);
    f.lon=-.99;f.lat=51;f.at=16000;
    book.locate(f,f.at);assert(book.ready(f.at)&&fabs(book.progress-700)<2);
    f.at=56000;f.lat=51.00008;
    book.locate(f,f.at);assert(book.ready(f.at)&&fabs(book.progress-700)<2);
    f.at=55000;f.lon=-.85;
    book.locate(f,56001);assert(book.ready(56001)&&book.lastGPS==56000);
    f.at=146000;f.lon=-.94;f.lat=51;
    book.locate(f,f.at);assert(!book.ready(f.at));
    f.at+=1000;f.lon=-.9399;
    book.locate(f,f.at);assert(book.ready(f.at)&&fabs(book.progress-4207)<2);
    puts("PASS NBT parallel-road continuity, reordered GPS and confirmed long-gap recovery");
}
int main(){
    testMeter();
    size_t n=readFile("build/link","route0.wlr",bytes,sizeof bytes);
    assert(n>1000);
    for(size_t i=0;i<n;i+=379)assert(!route.parse(bytes,i));
    assert(route.parse(bytes,n));
    assert(route.count==1200&&route.nLanes==9&&route.length==87287&&route.nTurns>8&&route.target==80);
    assert(route.capacity>34.10&&route.capacity<34.12);
    assert(route.lanesAhead(66800)==nullptr);
    const LaneGroup* lane=route.lanesAhead(76000);
    assert(lane&&lane->lanes==2&&lane->mask==1);
    for(unsigned i=0;i<route.nLanes;i++){
        const LaneGroup& l=route.junctions[i];assert(route.lanesAhead(l.at)!=&l);
        printf("Lane sample %u m, %d lanes, mask %d\n",l.at,l.lanes,l.mask);
    }
    assert(route.duration(route.length)==0&&route.duration(0)>3000);
    double last=route.seconds;
    for(int i=1;i<800;i++){
        double m=i*route.length/800.,away=0;
        double p=route.match(route.point(m),std::max(0.,m-100),m+100,away);
        assert(fabs(p-m)<1.1&&away<1.);
        assert(route.duration(m)<=last);last=route.duration(m);
    }
    uint8_t save=bytes[21];bytes[21]^=1;assert(!route.parse(bytes,n));bytes[21]=save;
    const char* dir="build/route-checks";
    assert(storeFile(dir,"route0.wlr",bytes,n));
    uint8_t unknown=bytes[26];
    bytes[26]=255;bytes[27]=255;
    uint32_t hash=crc(bytes+12,n-12);memcpy(bytes+8,&hash,4);
    assert(!route.parse(bytes,n));bytes[26]=unknown;
    n=readFile("build/link","updates.wlf",bytes,sizeof bytes);
    assert(n>50 && storeFile(dir,"updates.wlf",bytes,n));
    int64_t epoch=le32(bytes+16);
    book.scan(dir,epoch);
    assert(book.active()&&book.feed()&&!book.problem&&!book.feedProblem);
    assert(book.feed()->sections>100&&book.feed()->forecastCurrent(epoch));
    assert(!book.feed()->forecastCurrent(epoch+43200));
    assert(book.feed()->nStops==2&&book.feed()->nReports==2);
    assert(fabs(book.feed()->delay(0,epoch)-180)<1.);
    assert(!book.feed()->trafficFresh(epoch+310));
    assert(book.feed()->delay(0,epoch+310)==0);
    assert(book.feed()->delay(0,epoch-1)==0);
    assert(book.feed()->stops[0].known(epoch)&&!book.feed()->stops[1].known(epoch));
    assert(!book.feed()->stops[0].known(epoch+900));
    assert(book.feed()->dwell(0)==19&&book.feed()->upcoming(0)->target==80);
    assert(book.feed()->dwell(70200)==0);
    assert(!book.ready(1));
    char value[23]={};
    assert(readFile("build/link","progress.txt",(uint8_t*)value,22)==22);
    assert(!book.event(value,epoch+10,100));
    assert(book.event(value,epoch+7,8100));
    assert(book.ready(9099)&&!book.ready(9100));
    book.matched=book.phone=false;book.fixAt=book.phoneStamp=0;book.progress=0;
    assert(book.event(value,epoch+1,100)&&book.progress==100&&book.ready(101));
    assert(!book.event(value,epoch+2,500));
    assert(!book.ready(8200));
    char soc[25]={};
    assert(readFile("build/link","battery.txt",(uint8_t*)soc,24)==24);
    assert(std::isnan(book.phoneLevel()));
    assert(book.event(soc,epoch+2,150));
    book.utc=epoch+2;assert(book.phoneLevel()==74&&book.levelCode==74);
    book.utc=epoch+11;assert(std::isnan(book.phoneLevel()));
    book.utc=epoch+2;
    Climate history;
    double net;
    FILE* expected=fopen("build/link/net.txt","r");
    assert(expected&&fscanf(expected,"%lf",&net)==1);fclose(expected);
    book.progress=0;
    Estimate estimate;
    estimate.calculate(book,200,history,5.,70.,74.,12);
    assert(estimate.profiled&&estimate.valid&&estimate.hasPower&&estimate.stops==1);
    assert(fabs(estimate.draw-net)<.0012&&estimate.n>100&&estimate.arrival>60);
    assert(estimate.lowest<50&&estimate.surplus>0);
    printf("PASS Android to native route model %.3f vs %.3f kWh\n",net,estimate.draw);
    Estimate stranded;
    stranded.calculate(book,200,history,5.,70.,5.,12);
    assert(std::isnan(stranded.arrival)&&stranded.surplus<0);
    for(int i=0;i<4;i++){history.bins[4][i].add(100,25);history.bins[2][i].add(100,33);}
    Estimate winter;winter.calculate(book,300,history,5.,70.,74.,12);
    assert(!winter.adjusted&&winter.draw==estimate.draw&&winter.arrival==estimate.arrival);
    assert(winter.topUp&&!winter.cachedStops);
    auto savedTime=book.utc;
    book.utc=book.feed()->stamp+900;
    Estimate cached;cached.calculate(book,300,history,5.,70.,74.,12);
    assert(cached.cachedStops&&!cached.topUp&&!cached.dwell&&cached.first&&cached.stops==1);
    assert(fabs(cached.arrival-(74.-cached.draw*100/route.capacity))<.01);
    book.utc=book.feed()->stamp+43200;
    Estimate offline;offline.calculate(book,300,history,5.,70.,74.,12);
    assert(offline.adjusted&&!offline.profiled&&!offline.topUp&&offline.dwell==0);
    book.utc=savedTime;
    puts("PASS authoritative section energy, expired stop credits and local temperature fallback");
    book.feeds[book.feedFront].profile=1;
    Estimate weather;weather.calculate(book,300,history,5.,70.,74.,12);
    assert(!weather.adjusted&&weather.draw==estimate.draw);
    book.progress=100;
    Fix f;Geo p=book.active()->point(198);
    f.lon=p.lon*1e-6;f.lat=p.lat*1e-6;f.at=4000;
    book.locate(f,4010);assert(book.ready(4010)&&!book.phone&&fabs(book.progress-198)<1);
    f.at=5000;f.lat+=.05;book.locate(f,5000);assert(book.off&&!book.ready(5000));
    f.at=6500;f.lat-=.05;book.locate(f,6500);assert(book.ready(6500));
    // Android's single-use proposal must match both endpoints and the
    // initiating request, even if a different valid file is already present.
    Geo from=Geo::degrees(-.261426,51.509122),to=Geo::degrees(-1.258836,51.751023);
    unsigned req=0x7ab5def0u;
    assert(!book.loadOffer("build/link",route,req+1,epoch,from,to,epoch));
    assert(!book.loadOffer("build/link",route,req,epoch,from,to,epoch+63));
    assert(!book.loadOffer("build/link",route,req,epoch+8,from,to,epoch+10));
    assert(!book.loadOffer("build/link",route,req,epoch,to,to,epoch));
    assert(!book.loadOffer("build/link",route,req,epoch,from,from,epoch));
    assert(book.loadOffer("build/link",route,req,epoch,from,to,epoch+8));
    assert(route.count==1200&&route.id==req);
    assert(fabs(route.capacity-30.32)<.001&&fabs(route.efficiency-3.1)<.001);
    assert(route.reserve==15&&route.target==85);
    puts("PASS route preview ID, origin, destination, time window and Android geometry");
    const uint32_t checksum=le32(book.bytes+8);
    book.freeDrive();book.scan(dir,epoch+15);
    assert(!book.active()&&!book.feed()&&!book.ready(6500)&&book.entries[0].valid&&book.dismissedThrough);
    assert(!book.restoreOffer("build/link",req+1,epoch,checksum));
    assert(!book.restoreOffer("build/link",req,epoch-1,checksum));
    assert(!book.restoreOffer("build/link",req,epoch,checksum^1));
    assert(book.restoreOffer("build/link",req,epoch,checksum));
    assert(book.active()&&book.preview&&book.active()->id==req&&!book.ready(6500));
    book.choose(-1,dir);
    assert(book.active()&&book.feed()&&!book.dismissedThrough);
    puts("PASS ended route stays dismissed on scan and can be reselected from disk");
    bytes[8]^=80;
    assert(storeFile(dir,"updates.wlf",bytes,n));
    book.scan(dir,epoch+2);assert(book.feedProblem&&book.feed()->nStops==2);
    assert(storeFile(dir,"route0.wlr",bytes,100));
    book.scan(dir,epoch+2);assert(book.problem&&book.active()->length==87287);
    puts("PASS native Android route, TTLs, overlapping delay, stale occupancy, GPS, off-route, recovery, malformed files");
    parallelRoads();
}
