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
    enum { Temps=8,Speeds=4,Reference=4,Cells=5 };
    struct Paired {
        Bin net;
        // Time-weighted KOMBI auxiliary indication only. It is already
        // part of the net pack reading and never added to energy use.
        double auxHours=0,auxKwh=0;
        double meanAux()const{return auxHours>0?auxKwh/auxHours:NAN;}
        bool valid()const{
            return net.miles>=0&&net.miles<=1e7&&fabs(net.kwh)<=40*net.miles&&
                auxHours>=0&&auxHours<=net.miles/5.+1e-6&&auxKwh>=0&&auxKwh<=30*auxHours+1e-6;
        }
    };
    using Thermal=Paired[Temps][Speeds][Cells];
    Thermal paired{};
    Bin bins[Temps][Speeds];
    uint64_t at=0;
    double speed=NAN,power=NAN,air=NAN,packTemp=NAN,aux=NAN;
    bool dirty=false;
    static int temp(double c){
        if(!std::isfinite(c)||c < -60||c>80)return -1;
        return int(limit(1+floor(c/5),0,Temps-1));
    }
    static int band(double mph){
        return !std::isfinite(mph)||mph<5||mph>100?-1:mph<30?0:mph<50?1:mph<65?2:3;
    }
    static int cell(double c){
        if(!std::isfinite(c)||c< -60||c>120)return -1;
        return int(limit(floor((c+5.)/10.),0.,Cells-1));
    }
    void resetStep(){at=0;speed=power=air=packTemp=aux=NAN;}
    void step(uint64_t now,double kph,double kw,double c,double cells=NAN,double extra=NAN){
        if(at&&now<=at)return;
        const double mph=kph/1.609344;
        if(!now||band(mph)<0||temp(c)<0||!std::isfinite(kw)||fabs(kw)>180){
            resetStep();return;
        }
        if(at&&now>at&&now-at<=5500&&fabs(c-air)<=3){
            double hours=double(now-at)/3600000.;
            double avg=(speed+mph)*.5;
            // Current is positive into the battery. Regeneration reduces net use.
            int i=temp((air+c)*.5),j=band(avg);
            const double distance=avg*hours,net=-(power+kw)*.5*hours;
            bins[i][j].add(distance,net);
            if(cell(cells)>=0&&cell(packTemp)>=0&&fabs(cells-packTemp)<=3){
                Paired& slice=paired[i][j][cell((cells+packTemp)*.5)];
                slice.net.add(distance,net);
                if(extra>=0&&extra<=30&&aux>=0&&aux<=30){
                    slice.auxHours+=hours;slice.auxKwh+=(extra+aux)*.5*hours;
                }
            }
            dirty=true;
        }
        at=now;speed=mph;power=kw;air=c;packTemp=cells;aux=extra;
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
    double strength(int t,int s)const{
        if(t==Reference||!std::isfinite(ratio(t,s)))return 0;
        return limit(std::min(bins[t][s].miles,bins[Reference][s].miles)/100.,.2,1);
    }
    // An observed conditional mean replaces part of the ambient estimate.
    // Never multiply separate penalties for cold air and cold cells. Require
    // a second sampled temperature at the SAME road speed and outside air.
    double cellWeight(int i,int j,int k)const{
        if(i<0||i>=Temps||j<0||j>=Speeds||k<0||k>=Cells||!std::isfinite(ratio(i,j)))return 0;
        const Bin& value=paired[i][j][k].net;
        if(!std::isfinite(value.efficiency()))return 0;
        double comparison=0;
        for(int l=0;l<Cells;l++){
            const auto& other=paired[i][j][l].net;
            if(k!=l&&std::isfinite(other.efficiency()))comparison=std::max(comparison,other.miles);
        }
        double m=std::min(comparison,std::min(value.miles,bins[Reference][j].miles));
        return m>=20?std::min(1.,m/100.):0;
    }
    double adjust(double base,double c,int s,double cells=NAN)const{
        const int t=temp(c),k=cell(cells);
        double r=ratio(t,s);
        if(!std::isfinite(r))return base;
        double scale=1+(limit(r,.65,1.15)-1)*strength(t,s);
        double weight=cellWeight(t,s,k);
        if(weight>0){
            double conditional=paired[t][s][k].net.efficiency()/bins[Reference][s].efficiency();
            scale+=weight*(limit(conditional,.65,1.15)-scale);
        }
        return base*scale;
    }
    static bool validRow(const Paired* values,double limitMiles){
        double count=0;
        for(int k=0;k<Cells;k++){
            if(!values[k].valid())return false;
            count+=values[k].net.miles;
        }
        return count<=limitMiles+1e-5;
    }
    // V2 keeps V1 bins intact and appends the matching temperatures.
    // A single CRC and atomic rename protect both sets across a power loss.
    bool save(const char* dir){
        if(!dirty)return true;
        uint8_t bytes[12+sizeof bins+sizeof paired]={};
        memcpy(bytes,"WLCLIM02",8);
        memcpy(bytes+12,bins,sizeof bins);
        memcpy(bytes+12+sizeof bins,paired,sizeof paired);
        uint32_t c=crc(bytes+12,sizeof bytes-12);memcpy(bytes+8,&c,4);
        if(!storeFile(dir,"climate.bin",bytes,sizeof bytes))return false;
        dirty=false;return true;
    }
    bool load(const char* dir){
        uint8_t b[12+sizeof bins+sizeof paired];
        const size_t n=readFile(dir,"climate.bin",b,sizeof b);
        bool legacy=n==12+sizeof bins&&!memcmp(b,"WLCLIM01",8);
        if((!legacy&&(n!=sizeof b||memcmp(b,"WLCLIM02",8)))||crc(b+12,n-12)!=le32(b+8))return false;
        Bin test[Temps][Speeds];
        Thermal pairs{};
        memcpy(test,b+12,sizeof test);
        if(!legacy)memcpy(pairs,b+12+sizeof test,sizeof pairs);
        for(int i=0;i<Temps;++i)for(int j=0;j<Speeds;++j){
            const Bin& v=test[i][j];
            if(!std::isfinite(v.miles)||!std::isfinite(v.kwh)||v.miles<0||v.miles>1e7||
                fabs(v.kwh)>40*v.miles||!validRow(pairs[i][j],v.miles))return false;
        }
        memcpy(paired,pairs,sizeof paired);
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
// Sampled peaks, not an estimate of unsampled transients. A held peak
// expires ten seconds after its actual sample, even if the UI is paused.
struct PeakPair {
    struct Point {
        uint64_t at=0;
        double kw=0;
        void take(uint64_t stamp,double v){if(v>=.05&&(v>kw||(v==kw&&stamp>at))){kw=v;at=stamp;}}
        bool valid(uint64_t now)const{return at<=now&&kw>=0&&kw<=270&&bool(at)==bool(kw);}
        double held(uint64_t now)const{return at&&now>=at&&now-at<10000?kw:NAN;}
    } power,regen;
    void take(uint64_t stamp,double kw){
        if(kw<0)power.take(stamp,-kw);
        else regen.take(stamp,kw);
    }
};
struct PeakHistory {
    // Fastest live sampling is 2 Hz. Keep the timestamps in the service so
    // switching to projection and back does not reset the rolling window.
    struct Entry {uint64_t at=0;double kw=0;};
    Entry samples[32]{};
    uint64_t last=0;
    unsigned next=0;
    void clear(){last=0;next=0;for(auto& e:samples)e.at=0;}
    void step(uint64_t stamp,double kw,double kph,uint64_t now){
        if(!stamp||now<stamp||now-stamp>=6000){clear();return;}
        if(!std::isfinite(kw)||fabs(kw)>270||!std::isfinite(kph)||kph<0||kph>250){
            // Discard even a just-received sample if it had no speed.
            // A later change of speed may not turn that stamp into regen.
            clear();last=stamp;return;
        }
        if(stamp<=last)return;
        if(last&&stamp-last>=6000)clear();
        last=stamp;
        // Only a fresh moving sample can earn a driving peak. In particular
        // an AC/DC charge is never recovery, even before charge detection.
        if(kph<1)return;
        samples[next].at=stamp;samples[next].kw=kw;next=(next+1)%32;
    }
    PeakPair read(uint64_t now)const{
        PeakPair result;
        if(!last||now<last||now-last>=6000)return result;
        for(const auto& e:samples)if(e.at&&now>=e.at&&now-e.at<10000)result.take(e.at,e.kw);
        return result;
    }
};
struct Sessions {
    PeakHistory peaks;
    // Two minutes at the fastest foreground rate plus scheduling margin.
    Series<320> recent;
    double period(uint64_t now)const{
        if(recent.count<2)return NAN;
        int last=recent.count-1;
        if(now<recent[last].time||now-recent[last].time>=6000)return NAN;
        int first=last;
        while(first>0&&last-first<6&&recent[first].time-recent[first-1].time<6000)--first;
        return first==last?NAN:(recent[last].time-recent[first].time)*.001/(last-first);
    }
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
        kwh=0;startSoc=NAN;trace.clear();recent.clear();peaks.clear();
    }
    void step(const Sample& s,double kph,uint64_t now){
        const double kw=s.pack.kw();
        peaks.step(s.powerAt,kw,kph,now);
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
