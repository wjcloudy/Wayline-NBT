#include "history.hpp"
#include "live.hpp"
#include "car_share.hpp"
#include <cassert>
#include <cstdio>
using namespace wayline;

int main(int argc,char** argv){
    {
        Car car;Sample sample;
        car.fields[Car::Reported].receive("{\"SOCBatteryHybrid\":44.2}","sensors.SOCBatteryHybrid",0,100,1,7000);
        car.fields[Car::Outside].receive("{\"temperatureExterior\":-3.5}","sensors.temperatureExterior",-40,80,1,7000);
        CarShare out;
        assert(!out.update(8000,1800000000,car,sample)&&!out.energy[0]);
        out.allow(8000);
        assert(out.update(8000,1800000000,car,sample));
        assert(strstr(out.energy,"Wayline EV1 1800000000 C 442 1 -9999 -35 "));
    assert(strstr(out.lease,"Wayline LS1 1800000000 7200"));
        assert(!out.update(9000,1800000001,car,sample));
        sample.levelAt=sample.powerAt=10000;
        sample.pack.soc=0;sample.pack.volts=404.18;sample.pack.amps=-8.7;
        assert(out.update(10500,1800000002,car,sample));
        assert(strstr(out.energy," S 0 0 -9999 -35 40418 -87 0 10000 "));
        assert(out.update(16000,1800000008,car,sample));
        assert(strstr(out.energy," S 0 6 -9999 -35 -9999 -9999 -1 0 "));
        assert(out.update(68000,1800000060,car,sample));
        assert(strstr(out.energy," X -9999 -1 -9999 -9999 "));
        assert(out.update(7208000,1800007200,car,sample));
        assert(!out.until&&!out.energy[0]&&!out.wheels[0]&&!out.lease[0]);
        out.allow(10000);assert(!out.update(9999,1800000002,car,sample)&&!out.until);
        puts("PASS HU export consent, source, signed power and temperature, missing data, expiry, clock rollback");
    }
    using R=BusReadings;
    R r;
    if(argc==2){
        FILE* f=fopen(argv[1],"r");assert(f);
        int index; char hex[194]; double a,b; unsigned total=0,bad=0;
        while(fscanf(f,"%d %192s %lf %lf",&index,hex,&a,&b)==4){
            uint8_t data[96];size_t n=strlen(hex)/2;
            for(unsigned i=0;i<n;i++){
                unsigned v;assert(sscanf(hex+2*i,"%2x",&v)==1);data[i]=v;
            }
            if(index==R::Current){
                uint8_t volt[]={0x62,0xdd,0x68,0x89,0x89};assert(r.accept(R::Voltage,volt,sizeof volt,1000));
            }
            bool ok=r.accept(index,data,n,1050);
            Sample s=r.view(1060);
            if(index>=R::FrontL){
                Tyre t=s.tyres[index-R::FrontL];
                if(a>=6.3||b==127){assert(!ok&&std::isnan(t.bar)&&std::isnan(t.degrees));bad++;}
                else assert(ok&&fabs(t.bar-a)<.001&&t.degrees==b);
            }else{
                assert(ok);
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
    for(int i=9;i<=13;i++){a.powerAt=i*2000;s.step(a,0,a.powerAt);}
    assert(!s.confirmed);
    for(int i=14;i<=24;i++){a.powerAt=i*2000;s.step(a,0,a.powerAt);}
    assert(s.confirmed&&s.trace.count>=3&&s.kwh>.2);
    s.step(a,0,a.powerAt+6100);assert(!s.confirmed);
    assert(fabs(chargeMinutes(40,80,34.11,43)-.4*34.11/43*60)<.0001);
    assert(chargeMinutes(85,100,34.11,43)>chargeMinutes(70,85,34.11,43));
    assert(std::isnan(chargeMinutes(NAN,80,34.11,43)));
    puts("PASS measured power pairing, GPS, stale data, tyre index, session detection, taper and temperature profile");
}
