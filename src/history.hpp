#pragma once
#include "diagnostics.hpp"
#include <algorithm>
#include <cmath>

namespace wayline {
inline double limit(double n,double a,double b){return std::max(a,std::min(n,b));}
constexpr double kMiles=1./1609.344;
// Moving intervals in this monitoring session only. A stop, stale read or
// interruption ends the trapezoid. Neither a charge nor a gap earns miles.
struct Moving {
    double hours=0,miles=0,used=0,recovered=0;
    double speed=0,power=0;
    uint64_t at=0;
    void pause(){at=0;}
    void step(uint64_t stamp,double kph,double kw){
        if(!stamp||!std::isfinite(kph)||kph<1||kph>250||!std::isfinite(kw)||fabs(kw)>180){
            pause();return;
        }
        if(stamp==at)return;
        if(at&&stamp>at&&stamp-at<=5500){
            const double interval=(stamp-at)/3600000.;
            hours+=interval;miles+=(speed+kph)*interval/(2*1.609344);
            // Split a sign change at its interpolated zero crossing.
            if((power>0&&kw<0)||(power<0&&kw>0)){
                const double part=interval*.5/(fabs(power)+fabs(kw));
                used+=part*std::min(kw,power)*std::min(kw,power);
                recovered+=part*std::max(kw,power)*std::max(kw,power);
            }else{
                used+=std::max(0.,-(kw+power)*.5)*interval;
                recovered+=std::max(0.,(kw+power)*.5)*interval;
            }
        }
        at=stamp;speed=kph;power=kw;
    }
    bool valid()const{
        return hours>=0&&hours<1e5&&miles>=0&&miles<=hours*156+.001&&
            used>=0&&recovered>=0&&used+recovered<=hours*181+.001;
    }
    double efficiency()const{return miles>.1&&used-recovered>.01?miles/(used-recovered):NAN;}
};
struct Bin {
    double miles=0,kwh=0;
    void add(double distance,double energy){
        miles+=distance;kwh+=energy;
    }
    double efficiency()const{
        if(miles<5||kwh<=0)return NAN;
        double e=miles/kwh;
        return e>=1&&e<=8?e:NAN;
    }
};
struct Climate {
    // Aggregate only, never a log of GPS fixes, journeys or sensor IDs.
    enum { Temps=8,Speeds=4,Reference=4 };
    Bin bins[Temps][Speeds];
    uint64_t at=0;
    double speed=NAN,power=NAN,air=NAN;
    bool dirty=false;
    static int temp(double c){
        if(!std::isfinite(c)||c < -60||c>80)return -1;
        return int(limit(1+floor(c/5),0,Temps-1));
    }
    static int band(double mph){
        return !std::isfinite(mph)||mph<5||mph>100?-1:mph<30?0:mph<50?1:mph<65?2:3;
    }
    void resetStep(){at=0;speed=power=air=NAN;}
    void step(uint64_t now,double kph,double kw,double c){
        const double mph=kph/1.609344;
        if(!now||band(mph)<0||temp(c)<0||!std::isfinite(kw)||fabs(kw)>180){
            resetStep();return;
        }
        if(at&&now>at&&now-at<=5500&&fabs(c-air)<=3){
            double hours=double(now-at)/3600000.;
            double avg=(speed+mph)*.5;
            // Current is positive into the battery. Regeneration reduces net use.
            bins[temp((air+c)*.5)][band(avg)].add(avg*hours,-(power+kw)*.5*hours);
            dirty=true;
        }
        at=now;speed=mph;power=kw;air=c;
    }
    double total()const{
        double m=0;
        for(auto& row:bins)for(auto& b:row)m+=b.miles;
        return m;
    }
    // Compare temperatures only within the same speed band. Require at least
    // 20 measured miles on each side. Limit the effect of early observations.
    double ratio(int bucket,int s)const{
        if(bucket<0||bucket>=Temps||s<0||s>=Speeds)return NAN;
        const Bin& a=bins[bucket][s];const Bin& b=bins[Reference][s];
        if(a.miles<20 || b.miles<20)return NAN;
        return a.efficiency()/b.efficiency();
    }
    double adjust(double base,double c,int s)const{
        int t=temp(c);
        double r=ratio(t,s);
        if(!std::isfinite(r))return base;
        double strength=limit(std::min(bins[t][s].miles,bins[Reference][s].miles)/100.,.2,1);
        return base*(1+(limit(r,.65,1.15)-1)*strength);
    }
    // Local-only profile. Atomically replace a complete validated snapshot.
    bool save(const char* dir){
        if(!dirty)return true;
        uint8_t bytes[12+sizeof bins]={};
        memcpy(bytes,"WLCLIM01",8);
        memcpy(bytes+12,bins,sizeof bins);
        uint32_t c=crc(bytes+12,sizeof bins);memcpy(bytes+8,&c,4);
        if(!storeFile(dir,"climate.bin",bytes,sizeof bytes))return false;
        dirty=false;return true;
    }
    bool load(const char* dir){
        uint8_t b[12+sizeof bins];
        if(readFile(dir,"climate.bin",b,sizeof b)!=sizeof b||memcmp(b,"WLCLIM01",8)||
            crc(b+12,sizeof bins)!=le32(b+8))return false;
        Bin test[Temps][Speeds];
        memcpy(test,b+12,sizeof test);
        for(auto& row:test)for(auto& v:row)
            if(!std::isfinite(v.miles)||!std::isfinite(v.kwh)||v.miles<0||v.miles>1e7||
                fabs(v.kwh)>40*v.miles)return false;
        memcpy(bins,test,sizeof bins);dirty=false;resetStep();return true;
    }
};
struct ReadingPoint {uint64_t time;float kw,deg;};
template<int N> struct Series {
    ReadingPoint values[N]={};
    int count=0,next=0;
    void clear(){count=next=0;}
    const ReadingPoint& operator[](int i)const{return values[(next+N-count+i)%N];}
    void add(uint64_t at,double kw,double deg){
        if(count&&at<=(*this)[count-1].time)return;
        values[next]={at,float(kw),float(deg)};
        next=(next+1)%N;if(count<N)count++;
    }
};
struct Sessions {
    Series<96> recent;
    // At five-second minimum spacing this covers an overnight 3-pin charge.
    Series<16000> trace;
    uint64_t last=0,start=0,lastPositive=0,firstPositive=0;
    int positiveSamples=0;
    double kwh=0,lastKw=NAN,startSoc=NAN;
    bool confirmed=false;
    bool charging(uint64_t now)const{
        return confirmed && now>=lastPositive && now-lastPositive<6000;
    }
    void pause(){
        firstPositive=0;positiveSamples=0;confirmed=false;lastKw=NAN;
    }
    void clear(){
        start=last=lastPositive=0;pause();
        kwh=0;startSoc=NAN;trace.clear();recent.clear();
    }
    void step(const Sample& s,double kph,uint64_t now){
        const double kw=s.pack.kw();
        if(!s.powerAt || now<s.powerAt || now-s.powerAt>=6000 || !std::isfinite(kw)){
            pause();return;
        }
        if(kph>0||!std::isfinite(kph))pause();
        if(s.powerAt<=last)return;
        if(last && s.powerAt-last>=6000)pause();
        last=s.powerAt;
        recent.add(last,kw,s.pack.temp);
        if(kph!=0||kw<.3||kw>65){
            pause();
            if(kph>=5)start=0;
            return;
        }
        if(!firstPositive)firstPositive=last;
        ++positiveSamples;
        if(positiveSamples<3||last-firstPositive<10000)return;
        confirmed=true;
        if(!start||last-lastPositive>120000){
            trace.clear();start=last;kwh=0;startSoc=s.pack.soc;lastKw=NAN;
        }
        if(std::isfinite(lastKw)&&last-lastPositive<6000)
            kwh+=(lastKw+kw)*.5*(last-lastPositive)/3600000.;
        lastPositive=last;lastKw=kw;
        if(!trace.count || last-trace[trace.count-1].time>=5000)trace.add(last,kw,s.pack.temp);
    }
};
inline double netCurve(double soc){
    return .95*(soc<=85?50.:soc<=90?50.-(soc-85)*4.2:soc<=95?29.-(soc-90)*2.6:
                std::max(5.,16.-(soc-95)*2.2));
}
inline double chargeMinutes(double soc,double target,double capacity,double rate){
    if(!std::isfinite(soc)||!std::isfinite(rate)||soc<0||soc>100||rate<.3||rate>65||
        !std::isfinite(target)||!std::isfinite(capacity)||
        target<1||target>100||capacity<10||capacity>50)return NAN;
    double minutes=0;
    // Match Wayline Android Itinerary. Integrate each taper segment, including
    // the crossing where pack input ceases to be limited by measured power.
    for(double p=soc;p<target;){
        double next=std::min(target,p<85?85.:p<90?90.:p<95?95.:target);
        double a=netCurve(p),b=netCurve(next),e=(next-p)*.6*capacity;
        if(rate<=b||a==b)minutes+=e/std::min(rate,b);
        else {
            double peak=std::min(rate,a);
            minutes+=e*((a-peak)/peak+log1p((peak-b)/b))/(a-b);
        }
        p=next;
    }
    return minutes;
}
}
