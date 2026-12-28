#include "model.hpp"
#include "live.hpp"
#include <cassert>
#include <cstdio>
using namespace wayline;
int main(){
    Reading reading;
    reading.receive("{\"SOCBatteryHybrid\":0}","sensors.SOCBatteryHybrid",0,100,1,1000);
    assert(reading.fresh(1000)==0);
    reading.receive("{\"SOCBatteryHybrid\":0}","sensors.SOCBatteryHybrid",0,100,1,60999);
    assert(reading.fresh(60999)==0 && std::isnan(reading.fresh(61000)));
    reading.receive("{\"SOCBatteryHybrid\":45.3}","sensors.SOCBatteryHybrid",0,100,2,62000);
    assert(reading.fresh(62000)==45.3);
    reading.receive(nullptr,"sensors.SOCBatteryHybrid",0,100,0,63000);
    assert(std::isnan(reading.fresh(63000)));
    for(const char* s:{"{}","{\"v\":null}","{\"v\":101}","{\"v\":NaN}","{\"v\":-1}","{\"v\":45}bad","{\"other\":23}"}){
        assert(std::isnan(Reading::parse(s,"v",0,100)));
    }
    puts("PASS iDrive parser, invalid data, expiry and reconnection");
    Trip t;
    auto p=t.sample();
    assert(p.soc==74 && p.kw()<0 && fabs(p.kw()-t.power(0))<.01);
    assert(fabs(p.temp-18.7)<.001);
    Energy e={t.capacity(), t.efficiency(),p.soc,double(t.reserve)};
    assert(e.arrival(t.left())>t.reserve && e.safeMiles()>t.left());
    t.step(600); assert(t.miles()==9 && t.sample().soc<p.soc);
    t.paused=true;t.step(55);assert(t.seconds==600);
    t.paused=false;t.step(9000);assert(t.left()==0 && t.speed()==0 && t.sample().kw()==0);
    t.change(1);assert(t.sample().temp<0);
    Energy winter={t.capacity(),t.efficiency(),t.sample().soc,double(t.reserve)};
    assert(winter.arrival(t.left())>0 && winter.arrival(t.left())<t.reserve);
    t.adjust(100);assert(t.reserve==40);t.adjust(-100);assert(t.reserve==5);
    t.change(1);assert(t.speed()==0 && fabs(t.sample().kw()-8)<.01);
    double integrated=0;
    for(int i=0;i<10000;i++)integrated+=t.power((i+.5)*t.duration()/10000.)*t.duration()/36e6;
    assert(fabs(integrated-.56*t.capacity())<.0001);
    t.step(100);assert(t.sample().soc>24);t.step(3600);
    assert(t.sample().soc==80 && t.sample().kw()==0);
    t.change(1);assert(!std::isfinite(t.sample().soc) && !std::isfinite(t.sample().kw()));
    uint8_t bad[]={0x62,0xdd,0xbc,3,233,3,200,0,20};
    Pack q; assert(!q.read(bad,sizeof bad) && !q.read(bad,5) && std::isnan(q.soc));
    bad[3]=bad[4]=0;assert(q.read(bad,sizeof bad) && q.soc==0);
    uint8_t low[]={0x62,0xdd,0x68,0,0};assert(!q.read(low,sizeof low));
    uint8_t neg[]={0x7f,0x22,0x31};assert(!q.read(neg,3));
    uint8_t invalid[]={0x62,0xdd,0xc0,255,255,255,255,255,255};
    assert(!q.read(invalid,9));
    for(int s=0;s<4;++s){
        t.scenario=s;
        for(int i=0;i<=1000;++i){
            t.seconds=t.duration()*i/1000.; Pack sample=t.sample();
            if(s==Dropped){assert(std::isnan(sample.volts));continue;}
            assert(fabs(sample.soc-t.level())<=.050001 && fabs(sample.kw()-t.power(t.seconds))<.003);
            assert(sample.low<=sample.temp && sample.temp<=sample.high);
        }
    }
    puts("PASS 4 scenarios, 4004 samples, bounds, invalid data, pause, arrival, charge target");
    FILE* f=fopen("build/parity.tsv","w");assert(f);
    for(int s=0;s<3;s++)for(int i=0;i<100;i++){
        t.scenario=s;t.seconds=t.duration()*i/100.;
        Energy a={t.capacity(),t.efficiency(),t.sample().soc,12.};
        fprintf(f,"%.12f %.12f %.12f %.12f %.12f %.12f\n",a.soc,a.efficiency,t.left(),a.range(),a.arrival(t.left()),a.safeMiles());
    }
    fclose(f);
}
