#include "history.hpp"
#include "live.hpp"
#include "car_share.hpp"
#include <cassert>
#include <cstdio>
using namespace wayline;

static void powerHealthTests(){
    PowerHealth h;
    h.paired(500);h.paired(6000);assert(!h.gaps);
    h.report(6500,nbt::app::Diag::kTimeout,1);
    h.paired(15500);
    assert(h.gap==9500&&h.gaps==1&&!strcmp(h.reason(),"Timeout"));
    h.paired(17000);assert(h.gaps==1&&h.gap==9500);
    h.paired(24000);
    assert(h.issue==PowerHealth::NoSample&&h.gaps==2&&h.gap==7000);
    h.report(27000,PowerHealth::LostSpeed,0);
    h.paired(66000);
    assert(h.issue==PowerHealth::LostSpeed&&h.gaps==3&&h.gap==42000);
    assert(h.valid(66000)&&!h.valid(65999));
    puts("PASS power gaps, last interruption, speed loss and recovery");
}

static void peakTests(){
    PeakHistory h;
    h.step(1000,-85,60,1000);h.step(2000,31,70,2000);
    h.step(2000,-120,72,2050); // same sample cannot raise the opposite peak
    h.step(5000,-42,58,5050);
    h.step(8000,18,20,8000);
    for(unsigned at=8500;at<=60500;at+=500)h.step(at,-6,70,at);
    auto a=h.read(60999);
    assert(a.power.held(60999)==85&&a.regen.held(60999)==31);
    assert(std::isnan(a.power.held(61000))&&h.read(61000).power.kw==42);
    assert(h.read(61999).regen.kw==31&&h.read(62000).regen.kw==18);
    h.step(62500,48,0,62500); // stationary charging can't count as recovery
    h.step(62500,48,32,62505);assert(h.read(62505).regen.kw==18);
    h.step(63000,-72,NAN,63000);h.step(63000,-72,36,63000);
    assert(!h.read(63000).power.at&&!h.read(63000).regen.at);
    h.step(64500,-72,87,64500);assert(h.read(64500).power.kw==72);
    assert(!h.read(70500).power.at); // 6 seconds without a sample
    h.step(71400,21,40,71400);
    assert(h.read(71400).regen.kw==21&&!h.read(71400).power.at);
    h.step(74000,40,35,73000);assert(!h.read(74000).regen.at);
    // Wrap the ring several times, check a repeated maximum resets its
    // own clock and the strongest remaining value is selected on expiry.
    for(unsigned at=75000;at<400000;at+=500)
        h.step(at,at==332000||at==340000?-100:at==395000?-80:12,40,at);
    assert(h.read(399999).power.held(399999)==100);
    assert(h.read(400000).power.held(400000)==80&&h.read(400000).regen.held(400000)==12);
    puts("PASS independent 60 s draw and regen peaks, ring wrap, duplicate samples, stationary charge and lost speed");
}
static void thermalTests(){
    Climate h;
    for(int i=0;i<=3600;i++)h.step(1000+i*1000,96.56064,-15,17,21,.6);
    for(int i=0;i<=3600;i++)h.step(5000000+i*1000,96.56064,-24,1,1,1.5);
    assert(h.cellWeight(1,2,0)==0);
    for(int i=0;i<=1100;i++)h.step(10000000+i*1000,96.56064,-15,1,20,1.25);
    assert(h.cellWeight(1,2,0)==0);
    for(int i=1101;i<=3600;i++)h.step(10000000+i*1000,96.56064,-15,1,20,1.25);
    const auto& cold=h.paired[1][2][0];
    assert(fabs(cold.net.kwh-24)<.00001&&fabs(cold.meanAux()-1.5)<.00001);
    assert(fabs(h.bins[1][2].kwh-39)<.00001); // never add the auxiliary reading again
    assert(fabs(h.cellWeight(1,2,0)-.6)<.00001);
    const double outside=h.adjust(4,1,2);
    assert(fabs(h.adjust(4,1,2,1)-(.4*outside+.6*.65*4))<.0001);
    assert(h.adjust(4,1,2,20)>outside&&h.adjust(4,1,2,39)==outside);
    assert(h.adjust(4,1,0,20)==4&&h.cellWeight(1,2,-1)==0);
    double miles=h.total();
    h.step(14000000,96.56064,-55,1,1,0);
    h.step(14001000,96.56064,18,NAN,1,0);
    h.step(14002000,0,40,1,1,0);
    assert(h.total()==miles);
    const char* dir="build/test-files-profile";
    Climate restored;
    assert(h.save(dir)&&restored.load(dir));
    assert(restored.paired[1][2][0].net.kwh==cold.net.kwh);
    assert(fabs(restored.fine.total()-miles)<1e-6);
    assert(FineGrid::band(5)==0&&FineGrid::band(9.99)==0&&FineGrid::band(10)==1);
    assert(FineGrid::band(29.9)==4&&FineGrid::band(30)==5&&FineGrid::band(100)==18);
    assert(FineGrid::band(100.1)<0&&FineGrid::band(4.9)<0&&FineGrid::temp(-6.1)==0);
    assert(FineGrid::temp(-6)==1&&FineGrid::temp(34)==21&&FineGrid::temp(16)==FineGrid::Reference);
    // A v3 installation has raw 5 mph observations and no learned fit.
    static uint8_t v3[Climate::V3]={};
    memcpy(v3,"WLCLIM03",8);memcpy(v3+12,h.bins,sizeof h.bins);
    memcpy(v3+Climate::V1,h.paired,sizeof h.paired);
    memcpy(v3+Climate::V2,&h.fine,sizeof h.fine);
    uint32_t v3sum=crc(v3+12,sizeof v3-12);memcpy(v3+8,&v3sum,4);
    assert(storeFile(dir,"climate.bin",v3,sizeof v3)&&restored.load(dir));
    assert(fabs(restored.fine.total()-miles)<1e-5&&restored.validFits());
    static uint8_t upgraded[Climate::V4];
    restored.step(2000,45,-11,12,23,.65,40);
    restored.step(3000,45,-11,12,23,.65,40);
    assert(restored.dirty&&restored.save(dir));
    assert(readFile(dir,"climate.bin",upgraded,sizeof upgraded)==sizeof upgraded&&!memcmp(upgraded,"WLCLIM04",8));
    assert(restored.load(dir)&&restored.validFits()&&restored.fine.total()>miles);
    v3[sizeof v3-1]^=1;
    assert(storeFile(dir,"climate.bin",v3,sizeof v3)&&!restored.load(dir));
    // Do not fan coarse legacy miles out across unmeasured fine cells.
    uint8_t v2[Climate::V2]={};
    memcpy(v2,"WLCLIM02",8);
    memcpy(v2+12,h.bins,sizeof h.bins);
    memcpy(v2+Climate::V1,h.paired,sizeof h.paired);
    uint32_t sum=crc(v2+12,sizeof v2-12);memcpy(v2+8,&sum,4);
    assert(storeFile(dir,"climate.bin",v2,sizeof v2)&&restored.load(dir));
    assert(restored.total()==miles&&restored.fine.total()==0);
    assert(restored.paired[1][2][0].net.kwh==cold.net.kwh);
    restored.step(16000000,1.609344*17,-12,7,18,.6);
    restored.step(16003600,1.609344*17,-12,7,18,.6);
    const double m=restored.fine.bins[7][2].miles;
    assert(fabs(m-.017)<1e-7&&fabs(restored.total()-miles-m)<1e-6);
    assert(restored.save(dir)&&restored.load(dir)&&fabs(restored.fine.total()-m)<1e-6);
    uint8_t old[12+sizeof h.bins]={};memcpy(old,"WLCLIM01",8);
    memcpy(old+12,h.bins,sizeof h.bins);
    uint32_t check=crc(old+12,sizeof h.bins);memcpy(old+8,&check,4);
    assert(storeFile(dir,"climate.bin",old,sizeof old)&&restored.load(dir));
    assert(restored.total()==miles&&restored.paired[1][2][0].net.miles==0);
    assert(restored.adjust(4,1,2,1)==outside);
    old[18]^=1;assert(storeFile(dir,"climate.bin",old,sizeof old)&&!restored.load(dir));
    assert(restored.total()==miles);
    puts("PASS air/cell matched comparisons, confidence, auxiliary energy, old profiles and corruption");
}
static void learningModelTests(){
    Moving m;
    assert(!m.showEfficiency()&&std::isnan(m.reading()));
    m.step(1000,80,5);m.step(2000,80,12);
    assert(!m.showEfficiency()&&m.reading()<0&&!strcmp(m.unit()," kWh"));
    for(int j=3;j<=40;++j)m.step(j*1000,80,-15);
    assert(m.showEfficiency()&&m.reading()>3&&!strcmp(m.unit()," mi/kWh"));
    Climate p;
    for(int i=0;i<FineGrid::Temps;i++)for(int j=0;j<FineGrid::Speeds;j++){
        auto cell=p.estimate(i,j);
        assert(cell.direct==0&&cell.nearby==0&&cell.efficiency()>1&&cell.efficiency()<8);
    }
    assert(p.fine.total()==0&&p.total()==0&&!p.dirty);
    int i=FineGrid::temp(11),j=FineGrid::band(52);
    const double start=p.estimate(i,j).efficiency(),near=p.estimate(i+1,j).efficiency();
    const double far=p.estimate(i+4,j).efficiency();
    assert(p.estimate(i-7,j).efficiency()<start&&p.estimate(i,j+5).efficiency()<start);
    const double actual=1.24*RoadModel::prior(52,11);
    for(unsigned n=0;n<=1800;n++)p.step(1000+1000*n,52*1.609344,-52*actual,11,20,.8,225);
    assert(p.validFits()&&p.estimate(i,j).direct>.74&&p.estimate(i,j).efficiency()<start*.86);
    assert(p.fine.bins[i+1][j].miles==0&&p.estimate(i+1,j).efficiency()<near);
    assert(p.estimate(i+1,j).nearby<=.50&&p.estimate(i+1,j).direct==0);
    assert(p.estimate(i+4,j).efficiency()==far&&fabs(p.total()-26)<1e-6);
    const auto earlier=p.fit[i][j];
    p.step(1802000,52*1.609344,90,11,20,.8,226);
    p.step(1832000,52*1.609344,-100,11,20,.8,225);
    assert(p.fit[i][j].miles==earlier.miles&&!p.window.count);
    p.clear();assert(!p.total()&&!p.fit[i][j].miles&&p.estimate(i,j).efficiency()==start);
    // Equivalent flat-road draw should be invariant to acceleration and
    // elevation when the pack sees exactly the corresponding mechanical work.
    const double aux=.7;
    for(double dv:{-16.,0.,16.})for(double hill:{-9.,0.,9.}){
        RoadModel::Window w;
        const double a=50.-dv/2,b=50.+dv/2,seconds=10.,hours=seconds/3600.;
        const double road=RoadModel::prior(50,14)*50;
        const double wheel=(road-aux)*.87+(RoadModel::kinetic(a,b)+RoadModel::hill(hill))/hours;
        const double pack=aux+(wheel>=0?wheel/.87:wheel*.65);
        w.add(0,seconds,a,b,14,-pack,-pack,aux,100);
        double weight;
        assert(w.ready()&&fabs(w.residual(b,100+hill,weight)-1)<1e-8&&weight>0);
    }
    // A sustained climb at an implausibly low draw still earns raw miles.
    // It must not teach the model to expect that much range on level roads.
    for(const double draw:{15.12,20.50}){
        Climate hill;
        for(unsigned n=0;n<=5;++n)hill.step(1000+n*2000,88,-draw,27,24,.75,26.4+1.14*n,true);
        const int row=FineGrid::temp(27),col=FineGrid::band(88/1.609344);
        assert(hill.fine.bins[row][col].miles>.15);
        const auto& fit=hill.fit[row][col];
        if(draw<16)assert(!fit.miles);
        else assert(fit.miles>.14&&fit.ratio()>.74&&fit.ratio()<.80);
    }
    RoadModel::Window outlier;
    outlier.add(0,10,55,55,8,45,45,.6,100);
    double confidence;
    outlier.residual(55,900,confidence);assert(confidence==0);
    assert(Elevation::parse(R"({"GPSExtendedInfo":{"speed":50,"quality":2,"altitude":-21,"heading":54.8}})")==-21);
    for(auto invalid:{"",R"({"GPSExtendedInfo":{"speed":32768,"quality":443,"altitude":65530,"heading":144}})",
        R"({"GPSExtendedInfo":{"speed":55,"quality":0,"altitude":95,"heading":144}})",
        R"({"GPSExtendedInfo":{"speed":55,"quality":2,"altitude":95,"altitude":44}})"})
        assert(std::isnan(Elevation::parse(invalid)));
    puts("PASS 418 estimates, residual convergence, unfilled mileage, temperature borrowing, grade, kinetic work, regen, gaps and GPS sentinels");
}
static void intervalTests(){
    Moving trip;
    // Speed changes faster than power. Leaving a charge site must not
    // turn a cached charging sample into moving regeneration.
    trip.step(1000,0,42);
    trip.step(1000,12,42);
    trip.step(3000,18,-9);
    assert(!trip.hours&&!trip.recovered&&!trip.used);
    trip.step(5000,18,-9);
    assert(fabs(trip.hours-2./3600.)<1e-10&&fabs(trip.used-.005)<1e-10);
    trip.step(5000,0,-9);
    trip.step(5000,18,-9);
    trip.step(7000,18,-9);
    trip.step(9000,NAN,16);
    trip.step(9000,18,16);
    trip.step(11000,18,-9);
    assert(fabs(trip.hours-2./3600.)<1e-10&&!trip.recovered);
    trip.step(13000,18,9);
    assert(fabs(trip.hours-4./3600.)<1e-10&&fabs(trip.recovered-.00125)<1e-10);
    puts("PASS trip ignores repeated charging and interrupted power stamps across speed changes");
}
static void cacheTests(){
    struct Cache {
        unsigned speedSeq=1,fixSeq=1;
        bool missing=false;
        int speed=0;
        bool read(const char* key,char* out,size_t n,uint64_t* seq){
            if(missing)return false;
            *seq=fixSeq;
            if(!strcmp(key,"driving.speedActual")){
                *seq=speedSeq;
                snprintf(out,n,"{\"speedActual\":%d}",speed);
            }else if(!strcmp(key,"navigation.GPSPosition")){
                snprintf(out,n,R"({"GPSPosition":{"latitude":51.75,"longitude":-1.25}})");
            }else if(!strcmp(key,"navigation.GPSExtendedInfo")){
                snprintf(out,n,R"({"GPSExtendedInfo":{"speed":20,"quality":2,"altitude":100,"heading":0}})");
            }else return false;
            return true;
        }
    } cache;
    Car car;car.inputs.enabled=true;
    const unsigned feeds=ReadingPlan::Location|ReadingPlan::Altitude;
    auto poll=[&](unsigned at,unsigned show){
        car.poll(cache,at,false,false,show);
    };
    poll(1000,feeds);
    cache.missing=true;
    poll(2000,feeds);
    assert(std::isnan(car.speed(2000)));
    cache.missing=false;
    poll(3000,feeds);
    assert(car.fields[Car::Speed].at==1000&&!car.heartbeat);
    poll(5000,feeds);
    assert(std::isnan(car.speed(5000))&&!car.atRest(5000));
    // A valid parked fix can survive a page change on a continuous
    // zero-speed heartbeat, without polling location on the hidden page.
    ++cache.fixSeq;
    for(int t=6000;t<=16000;t+=1000){
        ++cache.speedSeq;
        poll(t,t==6000||t==16000?feeds:0);
    }
    assert(car.atRest(16000)&&car.position(16000).valid(16000)&&car.gps.at==6000);
    cache.speed=60;
    ++cache.speedSeq;
    poll(17000,feeds);
    assert(!car.position(17000).valid(17000)&&car.altitude.fresh(17000)==100);
    // Do not stamp an old GPS fix or altitude as fresh after leaving Map
    // or losing a subscription file.
    for(int t=18000;t<=21000;t+=1000){
        ++cache.speedSeq;
        poll(t,t==21000?feeds:0);
    }
    assert(!car.position(21000).valid(21000)&&std::isnan(car.altitude.fresh(21000)));
    cache.missing=true;
    poll(22000,feeds);
    cache.missing=false;
    ++cache.speedSeq;
    poll(23000,feeds);
    assert(!car.position(23000).valid(23000));
    ++cache.fixSeq;
    poll(24000,feeds);
    assert(car.position(24000).valid(24000)&&car.altitude.fresh(24000)==100);
    puts("PASS file gaps and page changes retain original speed, GPS and height ages until new BMW samples");
}
static void accelerationTests(){
    const char* first=R"({"acceleration":{"lateral":-1.96,"longitudinal":0.98}})";
    const char* absent=R"({"acceleration":{"longitudinal":65535.00,"lateral":-0.19}})";
    Force g=Dynamics::decode(first);
    assert(g.both()&&!g.inferred&&fabs(g.lateral+.2)<.001&&fabs(g.along-.1)<.001);
    g=Dynamics::decode(absent);
    assert(!g.both()&&std::isfinite(g.lateral)&&std::isnan(g.along));
    for(const char* json:{R"({"acceleration":{"longitudinal":0,"longitudinal":2}})",
        R"({"acceleration":{"lateral":-65,"longitudinal":65535}})",R"({"error":400})",
        R"({"acceleration":{"lateral":1,"longitudinal":0}}X)",R"({"acceleration":{"lateral":1}})",
        R"({"acceleration":{"lateral":null,"longitudinal":2}})"}){
        g=Dynamics::decode(json);assert(std::isnan(g.lateral)&&std::isnan(g.along));
    }
    Dynamics d;Reading speed;
    speed.at=1000;speed.value=72;d.observe(speed);d.receive(first,1,1000);
    assert(d.view(2200).both());d.receive(first,1,2300);
    assert(!d.view(2350).both()&&std::isnan(d.view(2350).along)); // cached seq
    speed.at=2500;speed.value=66.6;d.observe(speed);d.receive(absent,2,2500);
    g=d.view(2501);
    assert(g.both()&&g.inferred&&fabs(g.along+1/9.80665)<.0001);
    assert(!d.view(3850).both()&&d.view(3850).inferred);
    assert(std::isnan(d.view(4700).along)&&!d.view(4700).inferred);
    speed.at=5300;speed.value=180;d.observe(speed); // large gap
    assert(std::isnan(d.view(5300).along));
    speed.at=6300;speed.value=180;d.observe(speed);
    assert(d.view(6300).along==0&&d.view(6300).inferred);
    d.receive(first,3,6400);assert(!d.view(6401).inferred&&d.view(6401).both());
    d.receive(nullptr,0,6500);assert(!d.view(6500).both());
    speed.value=NAN;d.observe(speed);assert(std::isnan(d.view(6600).along));
    puts("PASS CDS lateral and longitudinal g, signed axes, independent sentinel, cached sequence and speed estimate expiry");
}
static void bodyTests(){
    using B=BusReadings;
    B bus;
    const uint8_t entry[]={0x62,0xdc,0xdd,1,0,2,0,0,1,0,0,0,0,0,0};
    assert(bus.accept(B::Access,entry,sizeof entry,500));
    Sample active=bus.view(5999);
    assert(active.doors[0]==1&&active.doors[1]==0&&std::isnan(active.doors[2]));
    assert(active.doors[DriveInputs::Boot]==1&&active.doors[DriveInputs::Bonnet]==0);
    assert(!bus.view(6000).accessAt&&!bus.accept(B::Access,entry,sizeof entry-1,6000));
    uint8_t aux[]={0x62,0xd1,0x11,6,24,0,0,0,0,0,0,0,0,0,96};
    assert(bus.accept(B::Auxiliary,aux,sizeof aux,500));
    assert(bus.view(501).rangeKm==156&&bus.view(501).aux==.96);
    assert(!bus.view(24500).auxAt);
    aux[3]=aux[4]=aux[13]=aux[14]=255;
    assert(!bus.accept(B::Auxiliary,aux,sizeof aux,700));
    uint8_t odo[]={0x62,0xd1,0x0d,0,0,200,0,0,0,200,0};
    assert(bus.accept(B::Mileage,odo,sizeof odo,500));
    assert(bus.view(501).odoKm==51200&&!bus.view(130500).odoAt);
    odo[10]++;assert(!bus.accept(B::Mileage,odo,sizeof odo,520)&&!bus.view(525).odoAt);
    double out[2]={};
    const char* keys[]={"\"position\"","\"ecoPosition\""};
    auto parse=[&](const char* s){return DriveInputs::object(s,"\"acceleratorPedal\"",keys,2,out);};
    assert(parse(R"({"acceleratorPedal":{"ecoPosition":12,"position":68}})")&&out[0]==68&&out[1]==12);
    assert(!parse(R"({"acceleratorPedal":{"position":12,"position":68}})"));
    assert(!parse(R"({"acceleratorPedal":{"ecoPosition":12,"position":73.7}})"));
    assert(!parse(R"({"acceleratorPedal":{"ecoPosition":0,"position":23}}x)"));
    puts("PASS body door states, independent timeouts, duplicate odometer, auxiliary load and pedal fields");
}
int main(int argc,char** argv){
    powerHealthTests();peakTests();thermalTests();learningModelTests();bodyTests();accelerationTests();
    intervalTests();cacheTests();
    {
        Car car;Sample sample;
        car.fields[Car::Reported].receive("{\"SOCBatteryHybrid\":44.2}","sensors.SOCBatteryHybrid",0,100,1,7000);
        car.fields[Car::Outside].receive("{\"temperatureExterior\":-3.5}","sensors.temperatureExterior",-40,80,1,7000);
        CarShare out;
        assert(!out.update(8000,1800000000,car,sample)&&!out.energy[0]);
        out.allow(8000);
        assert(out.update(8000,1800000000,car,sample));
        assert(strstr(out.energy,"Wayline EV1 1800000000 C 442 1 -9999 -35 "));
        assert(!out.update(9000,1800000001,car,sample));
        sample.auxAt=10000;sample.rangeKm=156.2;
        sample.levelAt=sample.powerAt=10000;
        sample.pack.soc=0;sample.pack.volts=404.18;sample.pack.amps=-8.7;
        assert(out.update(10500,1800000002,car,sample));
        assert(strstr(out.energy," S 0 0 1562 -35 40418 -87 0 10000 "));
        assert(out.update(16000,1800000008,car,sample));
        assert(strstr(out.energy," S 0 6 1562 -35 -9999 -9999 -1 0 "));
        assert(out.update(68000,1800000060,car,sample));
        assert(strstr(out.energy," X -9999 -1 -9999 -9999 "));
        assert(out.update(7208000,1800007200,car,sample));
        assert(out.active(7208000)&&strstr(out.energy," X -9999 -1 -9999 -9999 "));
        sample.powerAt=sample.levelAt=14408000;
        assert(out.update(14408000,1800014400,car,sample));
        assert(strstr(out.energy," S 0 0 -9999 -9999 40418 -87 0 14408000 "));
        sample.powerAt=sample.levelAt=93608000;
        assert(out.update(93608000,1800093600,car,sample));
        assert(out.active(93608000)&&strstr(out.energy," S 0 0 -9999 -9999 40418 -87 0 93608000 "));
        assert(!strstr(out.energy,"LS1")&&!strstr(out.wheels,"LS1"));
        out.stop();assert(!out.active(93608000)&&!out.energy[0]&&!out.wheels[0]);
        out.allow(10000);assert(!out.update(9999,1800000002,car,sample)&&!out.began);
        puts("PASS HU opt-in, fresh signed power after 26 hours, stale masking, revocation and clock rollback");
    }
    using R=BusReadings;
    R r;
    {
        const uint8_t combined[]={0x62,0xdd,0x68,0x90,0x3c,0xdd,0x69,0xff,0xff,0xf0,0x01};
        assert(r.acceptPair(combined,sizeof combined,990));
        auto p=r.view(1000);
        assert(p.powerAt==990&&fabs(p.pack.volts-369.24)<.001&&fabs(p.pack.amps+40.95)<.001);
        assert(!r.acceptPair(combined,10,1100)&&r.view(1110).powerAt==990);
        uint8_t damaged[11];memcpy(damaged,combined,11);damaged[6]=0x68;
        assert(!r.acceptPair(damaged,11,1200));
        damaged[6]=0x69;damaged[7]=0x7f;
        assert(!r.acceptPair(damaged,11,1200)&&r.view(1300).powerAt==990);
        assert(!r.stamp[R::Voltage]);
        const uint8_t shaft[]={0x62,0xde,0xa7,0x2c,0xa9,0xff,0x6d,0xff,0x71,5};
        assert(r.accept(R::Shaft,shaft,sizeof shaft,3000));
        assert(r.view(6499).drive.rpm==716.5&&r.view(3001).drive.torque==-73.5);
        assert(std::isnan(r.view(2999).drive.rpm)&&std::isnan(r.view(6500).drive.torque));
        assert(!r.accept(R::Shaft,shaft,sizeof shaft-1,3100)&&!r.view(3101).drive.shaftAt);
        for(int i=R::Access;i<=R::Health;i++){
            assert(!R::wanted(i,0)&&R::wanted(i,1u<<(i-R::Access)));
            assert(!r.accept(i,shaft,3,3100));
        }
        assert(R::ecu(R::RoadVelocity)==0x60&&R::did(R::RoadVelocity)==0xd107);
        assert(!R::wanted(R::RoadVelocity,0)&&R::wanted(R::RoadVelocity,R::SpeedDial));
        assert(R::spareSpeedSlot(1110,1250,1000,40,2150));
        assert(!R::spareSpeedSlot(1110,1250,1000,85,2150));
        assert(!R::spareSpeedSlot(1110,1250,1000,1,1100));
        assert(!R::spareSpeedSlot(1110,1850,1000,1,1900));
        assert(!R::spareSpeedSlot(1230,1250,1000,10,2150));
        const uint8_t vss[]={0x62,0xd1,0x07,0x01,0xfe};
        assert(r.accept(R::RoadVelocity,vss,sizeof vss,3300));
        auto speed=r.view(3390).drive;
        assert(speed.speedKph==51&&speed.speedAgrees(3390,51.4,3200));
        assert(!speed.speedAgrees(3390,0,3300)&&!speed.speedAgrees(3390,68,3300));
        assert(!speed.speedAgrees(3390,NAN,0)&&!speed.speedAgrees(3650,52,3550));
        assert(!speed.speedAgrees(4020,51,3300)&&std::isnan(r.view(4020).drive.speedKph));
        const uint8_t badSpeed[]={0x62,0xd1,0x07,0xff,0xff};
        assert(!r.accept(R::RoadVelocity,badSpeed,sizeof badSpeed,3400));
        assert(!r.accept(R::RoadVelocity,vss,4,3401)&&!r.view(3402).drive.speedAt);
        puts("PASS spare-slot cluster speed, invalid, stale, contradictory and stationary fallbacks");
        assert(!R::wanted(R::Temperature,0)&&R::wanted(R::Current,0)&&!R::wanted(R::RearR,0));
        unsigned train=R::ongoing(true,false,false),share=R::ongoing(false,false,true);
        for(int j=0;j<R::Count;j++){
            assert(R::wanted(j,train)==(j==R::Voltage||j==R::Current||j==R::Temperature||j==R::Auxiliary));
            assert(R::wanted(j,share)==(j<R::Mileage));
        }
        assert(R::ecu(R::Shaft)==0x1a&&R::ecu(R::Inverter)==0x1a&&R::ecu(R::Supply)==0x15&&R::ecu(R::Health)==7);
        r=R();
    }
    if(argc==2){
        FILE* f=fopen(argv[1],"r");assert(f);
        int index; char hex[194]; double a,b; unsigned total=0,bad=0;
        char line[512];
        while(fgets(line,sizeof line,f)){
            double c=NAN,d=NAN;
            int fields=sscanf(line,"%d %192s %lf %lf %lf %lf",&index,hex,&a,&b,&c,&d);
            assert((fields==4||fields==6)&&index>=0&&index<R::Count);
            uint8_t data[96];size_t n=strlen(hex)/2;
            for(unsigned i=0;i<n;i++){
                unsigned v;assert(sscanf(hex+2*i,"%2x",&v)==1);data[i]=v;
            }
            if(index==R::Current){
                uint8_t volt[]={0x62,0xdd,0x68,0x89,0x89};assert(r.accept(R::Voltage,volt,sizeof volt,1000));
            }
            bool ok=r.accept(index,data,n,1050);
            Sample s=r.view(1060);
            assert(s.drive.valid(1060));
            if(index>=R::FrontL&&index<=R::RearR){
                Tyre t=s.tyres[index-R::FrontL];
                if(a>=6.3||b==127){assert(!ok&&std::isnan(t.bar)&&std::isnan(t.degrees));bad++;}
                else {
                    assert(ok&&fabs(t.bar-a)<.001&&t.degrees==b&&t.readAt==1050);
                    if(fields==6)assert(fabs(t.setBar-c)<.001&&t.months==d);
                    assert(t.fresh(91049)&&!t.fresh(91050)&&!t.fresh(1049));
                    assert(!r.view(91050).tyres[index-R::FrontL].readAt);
                }
            }else{
                assert(ok);
                const auto& m=s.drive;
                if(index==R::Auxiliary)assert(fabs(s.rangeKm-a)<.001&&fabs(s.aux-b)<.001);
                if(index==R::Shaft)assert(m.rpm==a&&m.torque==b&&m.request==c);
                if(index==R::Motor)assert(fabs(m.motor[0]-a)<.001&&fabs(m.motor[1]-b)<.001);
                if(index==R::Inverter)assert(fabs(m.phases[0]-a)<.001&&fabs(m.phases[1]-b)<.001&&
                                            fabs(m.phases[2]-c)<.001&&fabs(m.converter-d)<.001);
                if(index==R::Supply)assert(fabs(m.supply-a)<.001&&m.ac[0]==b&&m.ac[1]==c&&m.ac[2]==d);
                if(index==R::Health)assert(m.soh==a);
                if(index==R::RoadVelocity)assert(m.speedKph==a&&m.speedAt==1050);
                if(index==R::Level)assert(fabs(s.pack.soc-a)<.001);
                if(index==R::Voltage)assert(fabs(r.volts-a)<.001);
                if(index==R::Current)assert(fabs(s.pack.amps-a)<.001);
                if(index==R::Temperature)assert(fabs(s.pack.low-a)<.001&&fabs(s.pack.high-b)<.001);
                if(index==R::Spread)assert(fabs(s.pack.minMv-1000*a)<.01&&fabs(s.pack.maxMv-1000*b)<.01);
            }
            total++;
        }
        assert(feof(f)&&total>=40&&bad>=1);fclose(f);
        printf("PASS %u OBDb 2021 i3 recorded frames, including %u unavailable pairs\n",total,bad);
        r=R();
    }
    uint8_t volt[]={0x62,0xdd,0x68,0x89,0x89};
    uint8_t amp[]={0x62,0xdd,0x69,0,0,0x23,0x40};
    uint8_t cells[]={0x62,0xdd,0xbf,14,0xbb,14,0xc6};
    assert(!r.accept(R::Voltage,amp,sizeof amp,1000));
    assert(!r.accept(R::Current,amp,sizeof amp,1000));
    assert(r.accept(R::Voltage,volt,sizeof volt,1300));
    assert(!r.accept(R::Current,amp,sizeof amp,3400));
    assert(r.accept(R::Voltage,volt,sizeof volt,3500));
    assert(r.accept(R::Current,amp,sizeof amp,3600));
    assert(r.view(3600).pack.kw()>25&&!std::isfinite(r.view(9600).pack.kw()));
    const uint8_t level[]={0x62,0xdd,0xbc,2,161,3,197,0,80};
    assert(r.accept(R::Level,level,sizeof level,3700));
    for(uint8_t why:{0x21,0x22,0x78}){
        const uint8_t pending[]={0x7f,0x22,why};
        assert(!r.accept(R::Level,pending,sizeof pending,3800));
        assert(r.accept(R::Voltage,volt,sizeof volt,3800));
        assert(!r.accept(R::Current,pending,sizeof pending,3810));
        assert(!r.stamp[R::Voltage]&&r.view(3811).powerAt==3600);
        assert(r.view(18699).levelAt==3700&&r.view(18700).levelAt==0);
        assert(!r.view(9600).powerAt);
    }
    puts("PASS transient ECU replies preserve valid charge and paired power until their original expiries");
    assert(!r.accept(R::Current,amp,sizeof amp,3900));
    assert(r.accept(R::Spread,cells,sizeof cells,100));
    assert(r.view(200).pack.delta()==11);
    assert(!std::isfinite(r.view(25100).pack.delta()));
    cells[6]=1;
    assert(!r.accept(R::Spread,cells,sizeof cells,10000));
    for(int i=0;i<33;i++){
        uint8_t wheel[33]={0x62,0xdc,0x98,0,0,0,0,1,0x98,8,3};
        assert(!r.accept(R::FrontL,wheel,i,1234)); // wrong position or size
    }
    Fix f;
    f.receive("{\"GPSPosition\":{\"latitude\":51.75198,\"longitude\":-1.25762}}",12,1000);
    assert(f.valid(8999)&&!f.valid(9000)&&f.lat==51.75198);
    f.receive("{\"GPSPosition\":{\"longitude\":-1.25762,\"latitude\":51.75198}}",13,8000);
    assert(f.valid(9000)&&f.lon==-1.25762);
    f.receive("{\"GPSPosition\":{\"latitude\":0,\"longitude\":0}}",14,9001);
    assert(!f.valid(9002));
    int seq=20;
    for(const char* bad:{"", " {","{}","null","{\"GPSPosition\":{\"latitude\":1,\"longitude\":300}}",
             "{\"GPSPosition\":{\"latitude\":1,\"latitude\":5}}","{\"latitude\":50,\"longitude\":0}",
             "{\"GPSPosition\":{\"latitude\":1,\"longitude\":1}} garbage"})
        {f.receive(bad,seq++,9500);assert(!f.valid(9600));}
    for(bool imperial:{false,true}){
        Car car;Reading& road=car.fields[Car::Speed];road.value=96;
        for(unsigned i=1;i<=2;i++){
            const unsigned now=1000*i;road.at=car.dial.raw.at=now;
            car.dial.raw.value=imperial?62:100;
            car.dial.observe(road,now);
            if(i==1)assert(std::isnan(car.displayMph(now)));
        }
        assert(std::round(car.displayMph(2200))==62&&car.speed(2200)==96);
        for(unsigned i=3;i<=30;i++){road.at=i*1000;car.dial.observe(road,road.at);}
        assert(std::round(car.displayMph(30000))==62);
        assert(std::isnan(car.displayMph(31700)));
        road.value=0;
        assert(std::isnan(car.displayMph(30100)));
        road.value=40;
        assert(std::isnan(car.displayMph(30100)));
    }
    puts("PASS indicated mph and km/h require confirmation, remain separate from road speed and expire");
    struct Steady {
        uint64_t seconds=0;
        bool temp=true;
        bool read(const char* name,char* out,size_t size,uint64_t* seq){
            if(!strcmp(name,"sensors.temperatureExterior")&&temp){
                snprintf(out,size,"{\"temperatureExterior\":-3.5}");*seq=1;return true;
            }
            if(!strcmp(name,"driving.speedActual")){
                snprintf(out,size,"{\"speedActual\":96}");*seq=seconds;return true;
            }
            return false;
        }
    } feed;
    {
        DialRate display;
        for(unsigned i=0;i<17;i++){
            uint64_t at=5000+250*i;
            display.observe(at,at,(i%4)!=0);
            display.observe(at+16,at,false);
            display.observe(at+23,at-40,false);
        }
        assert(display.count==17&&display.hz(9000)==4&&display.assisted(9000));
        assert(!display.assisted(10900)&&std::isnan(display.hz(11100)));
        display.observe(12000,0,false);assert(!display.count);
        for(int i=1;i<=80;i++)display.observe(12000+i*100,12000+i*100,false);
        assert(display.count==40&&display.hz(20000)==10);
        display.observe(1010,1000,false);assert(display.count==1);
        puts("PASS measured dial frequency ignores redraws, repeated and older fallback samples");
        Car paced; paced.inputs.enabled=true;
        for(int n=1;n<=5;++n){
            feed.seconds=n;paced.poll(feed,2000+100*n,false,false,0);
        }
        assert(!paced.speedWindow(2520)); // CDS is already delivering rapidly
        assert(paced.speedWindow(2920)==4000&&!paced.speedWindow(4000));
        feed.seconds=6;paced.poll(feed,3500,false,false,0);
        assert(paced.speedWindow(3500)==5000);
        paced.fields[Car::Speed].value=0;
        assert(!paced.speedWindow(3500));
        feed.seconds=1;
    }
    struct Counts {
        int speed=0,outside=0,cabin=0,location=0,other=0;
        bool read(const char* key,char*,size_t,uint64_t*){
            if(!strcmp(key,"driving.speedActual"))++speed;
            else if(!strcmp(key,"sensors.temperatureExterior"))++outside;
            else if(!strcmp(key,"sensors.temperatureInterior"))++cabin;
            else if(!strcmp(key,"navigation.GPSPosition"))++location;
            else ++other;
            return false;
        }
    } counts;
    Car selected;selected.inputs.enabled=true;
    for(unsigned k=0;k<100;++k)selected.poll(counts,2000+k*100,false,false,ReadingPlan::Location);
    assert(counts.speed==100&&counts.outside==2&&counts.cabin==0&&counts.location==34&&!counts.other);
    for(unsigned k=0;k<100;++k)selected.poll(counts,12000+k*100,false,false,ReadingPlan::Interior);
    assert(counts.speed==200&&counts.outside==4&&counts.cabin==2&&counts.location==34&&!counts.other);
    puts("PASS missing speed cannot cause high-rate temperature reads, GPS and cabin follow the screen");
    Car car;
    for(int i=1;i<=3600;i++){
        feed.seconds=i;
        car.poll(feed,1000ULL*i);
        assert(car.outside(1000ULL*i)==-3.5);
    }
    car.poll(feed,3605000);
    assert(std::isnan(car.outside(3605000)));
    feed.seconds++;car.poll(feed,3606000);
    assert(car.outside(3606000)==-3.5);
    feed.temp=false;feed.seconds++;car.poll(feed,3607000);
    assert(std::isnan(car.outside(3607000)));
    puts("PASS 60 minutes of unchanged exterior temperature, speed heartbeat loss, recovery and missing sensor");
    Climate h;
    for(int j=0;j<=3600;j++){
        h.step(1000+1000*j,96.56064,-15,18);
        if(j<300)assert(std::isnan(h.bins[4][2].efficiency()));
    }
    assert(fabs(h.total()-60)<.001);
    h.step(4000000,96.56064,-70,18);
    assert(fabs(h.total()-60)<.001);
    for(int j=0;j<=3600;j++)h.step(5000000+1000*j,96.56064,-20,3);
    assert(fabs(h.ratio(1,2)-.75)<.0001);
    assert(fabs(h.adjust(4,3,2)-3.4)<.001 && h.adjust(4,3,0)==4);
    assert(std::isnan(h.ratio(1,0)) && h.adjust(4,NAN,2)==4);
    h.step(10000000,60,-20,11);h.step(10002000,60,10,11);
    assert(fabs(h.bins[3][1].kwh-10./3600)<.000001);
    assert(h.save("build/test-files-profile"));
    Climate loaded;assert(loaded.load("build/test-files-profile")&&loaded.total()==h.total());
    assert(storeFile("build/test-files-profile","climate.bin","bad",3));
    assert(!loaded.load("build/test-files-profile"));
    Sessions s;Sample a;a.pack.amps=100;a.pack.volts=400;a.pack.temp=12;
    for(int i=1;i<=8;i++){a.powerAt=i*2000;s.step(a,40,a.powerAt);}
    assert(!s.confirmed && !s.trace.count);
    a.pack.soc=60;
    for(int i=9;i<=13;i++){a.powerAt=i*2000;s.step(a,0,a.powerAt);}
    assert(!s.confirmed&&!s.kwh&&!s.trace.count);
    a.pack.soc=61;
    for(int i=14;i<=24;i++){a.powerAt=i*2000;s.step(a,0,a.powerAt);}
    assert(s.confirmed&&s.trace.count>=3&&s.start==18000&&s.trace[0].time==s.start&&s.startSoc==60);
    assert(fabs(s.kwh-40*30./3600)<1e-9);
    s.step(a,0,a.powerAt+6100);assert(!s.confirmed);
    // Ignore a brief false start after a signal gap. Once the charge
    // resumes, the new ramp counts, but the entire missing interval does not.
    for(int i=28;i<=30;i++){a.powerAt=i*2000;s.step(a,0,a.powerAt);}
    s.step(a,8,a.powerAt+100);
    assert(!s.confirmed&&fabs(s.kwh-40*30./3600)<1e-9);
    for(int i=31;i<=36;i++){
        a.powerAt=i*2000;a.pack.amps=25+10*(i-31);
        s.step(a,0,a.powerAt);s.step(a,0,a.powerAt+100);
    }
    assert(s.confirmed&&s.start==18000&&fabs(s.kwh-(40*30.+20*10.)/3600)<1e-9);
    puts("PASS confirmed session counts first ten seconds, interrupted ramps and no power during gaps");
    assert(fabs(chargeMinutes(40,80,34.11,43)-.4*34.11/43*60)<.0001);
    assert(chargeMinutes(85,100,34.11,43)>chargeMinutes(70,85,34.11,43));
    assert(std::isnan(chargeMinutes(NAN,80,34.11,43)));
    puts("PASS measured power pairing, GPS, stale data, tyre index, session detection, taper and temperature profile");
}
