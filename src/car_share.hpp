#pragma once
#include "live.hpp"
#include "diagnostics.hpp"
#include <cstdio>

namespace wayline {
// Opt-in for the lifetime of this service. All Manager-paired phones
// can read this page. Restart, clock rollback and Stop revoke the grant.
struct CarShare {
    char energy[121]={},wheels[121]={};
    uint64_t began=0,next=0;
    void allow(uint64_t now){began=now;next=0;}
    bool active(uint64_t now)const{return began&&now>=began;}
    void stop(){began=next=0;energy[0]=wheels[0]=0;}
    static int number(double value,int scale){
        return std::isfinite(value)?int(std::lround(value*scale)):-9999;
    }
    static int age(uint64_t now,uint64_t stamp,unsigned timeout){
        return stamp&&now>=stamp&&now-stamp<timeout?int((now-stamp)/1000):-1;
    }
    // Only local CDS and read-only diagnostics. No location, VIN, tyre IDs,
    // destinations or data received from a handset. Unknown is never zero.
    bool update(uint64_t now,int64_t wall,const Car& car,const Sample& s){
        if(!active(now)||wall<1609459200||wall>4294967295LL){
            bool clear=energy[0]!=0;
            stop();return clear;
        }
        if(now<next)return false;
        next=now+1500;
        const Pack& p=s.pack;
        int level=age(now,s.levelAt,15000),power=age(now,s.powerAt,6000);
        int temp=age(now,s.tempAt,30000),spread=age(now,s.cellAt,25000);
        double soc=level>=0?p.soc:NAN;
        char source='S';
        if(!std::isfinite(soc)){
            soc=car.value(Car::Reported,now);
            level=age(now,car.fields[Car::Reported].at,60000);
            source='C';
            if(!std::isfinite(soc)||level<0){soc=NAN;level=-1;source='X';}
        }
        if(!std::isfinite(p.volts)||!std::isfinite(p.amps))power=-1;
        if(!std::isfinite(p.delta()))spread=-1;
        const double cdsRange=car.value(Car::Range,now);
        // Reuse the same BMW range field. Never infer range from a stale
        // cluster reply or apply the app's weather estimates to this figure.
        const double range=std::isfinite(cdsRange)?cdsRange:
            age(now,s.auxAt,24000)>=0?s.rangeKm:NAN;
        // powerAt is a boot-relative sample identifier, used for deduplication.
        int n=snprintf(energy,sizeof energy,
            "Wayline EV1 %u %c %d %d %d %d %d %d %d %u %d %d %d %d %d %d",
            unsigned(wall),source,number(soc,10),level,
            number(range,10),number(car.outside(now),10),
            number(power<0?NAN:p.volts,100),number(power<0?NAN:p.amps,10),power,
            power<0?0:unsigned(s.powerAt),number(temp<0?NAN:p.low,10),
            number(temp<0?NAN:p.temp,10),number(temp<0?NAN:p.high,10),temp,
            number(spread<0?NAN:p.delta(),1),spread);
        if(n<=0||n>=int(sizeof energy)){stop();return true;}
        const Tyre* t=s.tyres;
        n=snprintf(wheels,sizeof wheels,"Wayline TY1 %u %d %d %d %d %d %d %d %d",
            unsigned(wall),number(t[0].bar,1000),number(t[0].degrees,1),
            number(t[1].bar,1000),number(t[1].degrees,1),number(t[2].bar,1000),
            number(t[2].degrees,1),number(t[3].bar,1000),number(t[3].degrees,1));
        if(n<=0||n>=int(sizeof wheels))wheels[0]=0;
        // No fixed-duration LS1 record. Each EV1 sample still expires.
        return true;
    }
};
}
