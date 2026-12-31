#pragma once
#include "diagnostics.hpp"
#include "drive_model.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <new>

namespace wayline {
inline double limit(double n,double a,double b){return std::max(a,std::min(n,b));}
constexpr double kMiles=1./1609.344;
// Moving intervals in this monitoring session only. A stop, stale read or
// interruption ends the trapezoid. Neither a charge nor a gap earns miles.
struct Moving {
    double hours=0,miles=0,used=0,recovered=0;
    double speed=0,power=0;
    uint64_t at=0;
    // The same pack reply can be displayed through many speed updates.
    // Keep its timestamp consumed even when the interval is interrupted.
    void pause(){speed=power=0;}
    void step(uint64_t stamp,double kph,double kw){
        if(!stamp||!std::isfinite(kph)||kph<1||kph>250||!std::isfinite(kw)||fabs(kw)>180){
            at=std::max(at,stamp);pause();return;
        }
        if(stamp<=at)return;
        if(at&&speed>=1&&stamp-at<=5500){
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
    // During the opening metres or a long downhill there is no meaningful
    // miles-per-kWh denominator. Show measured net energy in its place.
    bool showEfficiency()const{return efficiency()<100.;}
    const char* metric()const{return showEfficiency()?"Trip efficiency":"Net energy";}
    const char* unit()const{return showEfficiency()?" mi/kWh":" kWh";}
    double reading()const{return showEfficiency()?efficiency():hours?used-recovered:NAN;}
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
// Distance and net pack energy are the primary observations. Never store
// a journey, GPS fix or sensor identifier in the learning profile.
template<int T,int S,int R> struct EnergyGrid {
    enum {Temps=T,Speeds=S,Reference=R,Cells=5};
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
    Bin bins[Temps][Speeds];
    Thermal paired{};
    void add(int i,int j,double distance,double net,double hours,int k,double extra){
        bins[i][j].add(distance,net);
        if(k<0)return;
        Paired& slice=paired[i][j][k];
        slice.net.add(distance,net);
        if(std::isfinite(extra)){slice.auxHours+=hours;slice.auxKwh+=extra*hours;}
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
    double corrected(double base,int t,int s,int k)const{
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
    static bool validSample(const Bin& v,const Paired* pairs){
        return std::isfinite(v.miles)&&std::isfinite(v.kwh)&&v.miles>=0&&v.miles<=1e7&&
            fabs(v.kwh)<=40*v.miles&&validRow(pairs,v.miles);
    }
    bool valid()const{
        for(int i=0;i<Temps;++i)for(int j=0;j<Speeds;++j)
            if(!validSample(bins[i][j],paired[i][j]))return false;
        return true;
    }
    void clear(){
        for(int i=0;i<Temps;i++)for(int j=0;j<Speeds;j++){
            bins[i][j]=Bin();
            for(auto& p:paired[i][j])p=Paired();
        }
    }
};

// 19 columns from 5 to 100 mph. The two end rows pool exceptional cold
// and heat. Interior rows are 2 degrees wide, with 16-17 C as reference.
struct FineGrid:EnergyGrid<22,19,12> {
    static int temp(double c){
        return !std::isfinite(c)||c< -60||c>80?-1:int(limit(4+floor(c/2.),0.,Temps-1));
    }
    static int band(double mph){
        if(!std::isfinite(mph)||mph<5||mph>100)return -1;
        return std::min(int(Speeds)-1,int(mph/5.)-1);
    }
    static int mph(int j){return (j+1)*5;}
    static int degrees(int i){return (i-4)*2;}
};

static_assert(sizeof(FineGrid)==FineGrid::Temps*FineGrid::Speeds*176,"WLCLIM03 grid layout");

// Older aggregate buckets remain useful for conservative prediction. Only
// new measurements have enough precision to populate the detailed charts.
struct Climate:EnergyGrid<8,4,4> {
    FineGrid fine;
    using Fits=RoadModel::Fit[FineGrid::Temps][FineGrid::Speeds];
    Fits fit{};
    RoadModel::Window window;
    double height=NAN;
    bool mapHeight=false;
    bool updated[FineGrid::Temps][FineGrid::Speeds]={};
    // Evidence is local. Nearby cells lend only their departure from
    // the physical model, and never acquire any of this cell's mileage.
    RoadModel::Cell estimate(int i,int j)const{
        const double nominal=RoadModel::prior(FineGrid::mph(j)+2.5,FineGrid::degrees(i)+1.);
        const auto& self=fit[i][j];
        // Gaussian in outside air with sigma 3 C, truncated at +/- 6 C.
        static const double kernel[]={1.,.8007374,.4111123,.1353353};
        double sum=0,mass=0;
        for(int t=std::max(0,i-3);t<=std::min(FineGrid::Temps-1,i+3);++t)
            for(int s=std::max(0,j-1);s<=std::min(FineGrid::Speeds-1,j+1);++s){
                if(i==t&&j==s)continue;
                const auto& other=fit[t][s];
                if(!other.miles)continue;
                double influence=kernel[std::abs(i-t)]*(s==j?1.:.26)*std::min(12.,other.miles);
                mass+=influence;sum+=influence*(other.ratio()-1.);
            }
        // Close temperatures are correlated, so cap their combined weight.
        // Strong direct evidence wins out as the owner accumulates miles.
        const double nearby=std::min(8.,mass),total=8.+self.miles+nearby;
        const double learned=self.miles/total,borrowed=nearby/total;
        double factor=1+learned*(self.ratio()-1.)+(mass?borrowed*sum/mass:0.);
        return {nominal*factor,learned,borrowed};
    }
    void importFine(){
        // Earlier versions have distance and net energy but no speed or
        // slope correction. Give sustained observations limited influence.
        for(int i=0;i<FineGrid::Temps;i++)for(int j=0;j<FineGrid::Speeds;j++){
            const auto& b=fine.bins[i][j];
            if(!std::isfinite(b.efficiency()))continue;
            double baseline=RoadModel::prior(FineGrid::mph(j)+2.5,FineGrid::degrees(i)+1.);
            fit[i][j].observe(std::min(15.,b.miles*.2),b.kwh/(baseline*b.miles));
        }
    }
    bool validFits()const{
        for(int i=0;i<FineGrid::Temps;i++)for(int j=0;j<FineGrid::Speeds;j++)
            if(!fit[i][j].valid(fine.bins[i][j].miles))return false;
        return true;
    }
    void finishWindow(double mph,double elevation){
        double weight=0,r=window.residual(mph,elevation,weight);
        if(weight>0)for(unsigned p=0;p<window.count;p++){
            const auto& part=window.parts[p];
            int i=part.index/FineGrid::Speeds,j=part.index%FineGrid::Speeds;
            fit[i][j].observe(part.miles*weight,r);
            updated[i][j]=true;
        }
        window=RoadModel::Window();
    }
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
    void resetStep(){at=0;speed=power=air=packTemp=aux=height=NAN;window=RoadModel::Window();}
    int step(uint64_t now,double kph,double kw,double c,double cells=NAN,double extra=NAN,double elevation=NAN,bool mapped=false){
        if(at&&now<=at)return -1;
        const double mph=kph/1.609344;
        if(!now||band(mph)<0||temp(c)<0||!std::isfinite(kw)||fabs(kw)>180){
            resetStep();return -1;
        }
        int changed=-1;
        if(at&&now>at&&now-at<=5500&&fabs(c-air)<=3){
            const double hours=double(now-at)/3600000.;
            const double avg=(speed+mph)*.5,outside=(air+c)*.5;
            // Regeneration reduces net use. Never count the auxiliary load twice.
            const double distance=avg*hours,net=-(power+kw)*.5*hours;
            const int k=cell(cells)>=0&&cell(packTemp)>=0&&fabs(cells-packTemp)<=3?
                cell((cells+packTemp)*.5):-1;
            const double load=extra>=0&&extra<=30&&aux>=0&&aux<=30?(extra+aux)*.5:NAN;
            add(temp(outside),band(avg),distance,net,hours,k,load);
            const int i=FineGrid::temp(outside),j=FineGrid::band(avg);
            fine.add(i,j,distance,net,hours,k,load);
            changed=i*FineGrid::Speeds+j;
            updated[i][j]=true;
            window.add(changed,hours*3600.,speed,mph,outside,power,kw,load,height);
            // The BMW altitude and map surface may use different vertical
            // references. Never treat a source change as a physical climb.
            if(mapHeight!=mapped)window.startHeight=NAN;
            if(window.ready())finishWindow(mph,elevation);
            dirty=true;
        }else window=RoadModel::Window();
        mapHeight=mapped;height=elevation;at=now;speed=mph;power=kw;air=c;packTemp=cells;aux=extra;
        return changed;
    }
    double adjust(double base,double c,int s,double cells=NAN)const{
        return corrected(base,temp(c),s,cell(cells));
    }
    double thermalScale(int i,int j,double cells)const{
        const int k=cell(cells);
        const double weight=fine.cellWeight(i,j,k);
        if(!(weight>0))return 1.;
        const double relative=fine.paired[i][j][k].net.efficiency()/fine.bins[i][j].efficiency();
        return 1.+weight*(limit(relative,.80,1.12)-1.);
    }
    double adjustAt(double base,double c,double mph,double cells=NAN)const{
        const int i=FineGrid::temp(c),j=FineGrid::band(mph);
        if(i<0||j<0)return base;
        const auto model=estimate(i,j);
        const double nominal=RoadModel::prior(FineGrid::mph(j)+2.5,FineGrid::degrees(i)+1.);
        // Keep the supplied route's efficiency as the baseline. Apply air
        // and local residuals once. A current phone profile bypasses this.
        double scale=RoadModel::prior(mph,17.)/RoadModel::prior(mph,c)*nominal/model.kwhPerMile;
        if(!model.direct&&!model.nearby&&std::isfinite(ratio(temp(c),band(mph))))
            return adjust(base,c,band(mph),cells);
        scale*=thermalScale(i,j,cells);
        return base*limit(scale,.60,1.15);
    }
    void clear(){
        EnergyGrid::clear();fine.clear();resetStep();dirty=true;
        for(auto& row:fit)for(auto& f:row)f=RoadModel::Fit();
        memset(updated,0,sizeof updated);
    }
    // The V1/V2 prefix is unchanged. Do not split historical miles across
    // unknown bins. One checksum and one rename cover both resolutions.
    enum { V1=12+sizeof bins,V2=V1+sizeof paired,V3=V2+sizeof(FineGrid),V4=V3+sizeof(Fits) };
    bool save(const char* dir){
        if(!dirty)return true;
        std::unique_ptr<uint8_t[]> data(new(std::nothrow) uint8_t[V4]);
        if(!data)return false;
        uint8_t* bytes=data.get();
        memcpy(bytes,"WLCLIM04",8);
        memcpy(bytes+12,bins,sizeof bins);
        memcpy(bytes+V1,paired,sizeof paired);
        memcpy(bytes+V2,&fine,sizeof fine);
        memcpy(bytes+V3,fit,sizeof fit);
        uint32_t c=crc(bytes+12,V4-12);memcpy(bytes+8,&c,4);
        if(!storeFile(dir,"climate.bin",bytes,V4))return false;
        dirty=false;return true;
    }
    bool load(const char* dir){
        // Keep both the file and the candidate grid off the ARM stack.
        std::unique_ptr<uint8_t[]> bytes(new(std::nothrow) uint8_t[V4]);
        if(!bytes)return false;
        uint8_t* b=bytes.get();
        const size_t n=readFile(dir,"climate.bin",b,V4);
        if(!((n==V1&&!memcmp(b,"WLCLIM01",8))||(n==V2&&!memcmp(b,"WLCLIM02",8))||
            (n==V3&&!memcmp(b,"WLCLIM03",8))||(n==V4&&!memcmp(b,"WLCLIM04",8)))||crc(b+12,n-12)!=le32(b+8))return false;
        std::unique_ptr<Climate> p(new(std::nothrow) Climate());
        if(!p)return false;
        memcpy(p->bins,b+12,sizeof bins);
        if(n>=V2)memcpy(p->paired,b+V1,sizeof paired);
        if(n>=V3)memcpy(&p->fine,b+V2,sizeof fine);
        if(!p->valid()||!p->fine.valid()||p->fine.total()>p->total()+1e-5)return false;
        if(n==V4)memcpy(p->fit,b+V3,sizeof fit);
        else if(n==V3)p->importFine();
        if(!p->validFits())return false;
        *this=*p;
        return true;
    }
};
// A compact lookup per prediction. Integrate the actual planned pace between
// successive manoeuvres and interpolate neighbouring speed and air bands.
// Never recalculate a whole motorway leg at the current traffic-light speed.
struct RoadCost {
    double cost[FineGrid::Speeds],aux;
    RoadCost(const Climate& c,double outside,double cells){
        bool known=FineGrid::temp(outside)>=0;
        double air=known?outside:17.;
        aux=RoadModel::auxiliary(air);
        double t=limit((air-1.)*.5+4.,0.,FineGrid::Temps-1.);
        int i=int(t),k=std::min(i+1,int(FineGrid::Temps)-1);
        for(int j=0;j<FineGrid::Speeds;++j){
            const double mph=FineGrid::mph(j)+2.5;
            auto residual=[&](int row){
                if(!known)return 1.;
                auto value=c.estimate(row,j);
                return value.kwhPerMile/(RoadModel::prior(mph,FineGrid::degrees(row)+1.)*c.thermalScale(row,j,cells));
            };
            double a=residual(i),b=residual(k);
            cost[j]=RoadModel::prior(mph,air)*(a+(b-a)*(t-i));
        }
    }
    double draw(double mph)const{
        double s=limit((mph-7.5)/5.,0.,FineGrid::Speeds-1.);
        int j=int(s);
        return cost[j]+(cost[std::min(j+1,int(FineGrid::Speeds)-1)]-cost[j])*(s-j);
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
// expires sixty seconds after its actual sample, even if the UI is paused.
struct PeakPair {
    enum {HoldMs=60000};
    struct Point {
        uint64_t at=0;
        double kw=0;
        void take(uint64_t stamp,double v){if(v>=.05&&(v>kw||(v==kw&&stamp>at))){kw=v;at=stamp;}}
        bool valid(uint64_t now)const{return at<=now&&kw>=0&&kw<=270&&bool(at)==bool(kw);}
        double held(uint64_t now)const{return at&&now>=at&&now-at<HoldMs?kw:NAN;}
    } power,regen;
    void take(uint64_t stamp,double kw){
        if(kw<0)power.take(stamp,-kw);
        else regen.take(stamp,kw);
    }
};
struct PeakHistory {
    // Fastest live sampling targets 4 Hz. Keep the timestamps in the service so
    // switching to projection and back does not reset the rolling window.
    struct Entry {uint64_t at=0;double kw=0;};
    // 60 seconds at 4 Hz, with headroom for scheduling jitter.
    enum {Capacity=PeakPair::HoldMs/250+40};
    Entry samples[Capacity]{};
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
        samples[next].at=stamp;samples[next].kw=kw;next=(next+1)%Capacity;
    }
    PeakPair read(uint64_t now)const{
        PeakPair result;
        if(!last||now<last||now-last>=6000)return result;
        for(const auto& e:samples)if(e.at&&now>=e.at&&now-e.at<PeakPair::HoldMs)result.take(e.at,e.kw);
        return result;
    }
};
struct Sessions {
    PeakHistory peaks;
    // Two minutes at the fastest foreground rate plus scheduling margin.
    enum {RecentCapacity=540}; // 120 s at 4 Hz plus scheduling headroom.
    Series<RecentCapacity> recent;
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
    double kwh=0,lastKw=NAN,startSoc=NAN,firstSoc=NAN;
    bool confirmed=false;
    bool charging(uint64_t now)const{
        return confirmed && now>=lastPositive && now-lastPositive<6000;
    }
    void pause(){
        firstPositive=0;positiveSamples=0;confirmed=false;lastKw=firstSoc=NAN;
    }
    void clear(){
        start=last=lastPositive=0;pause();
        kwh=0;startSoc=NAN;trace.clear();recent.clear();peaks.clear();
    }
    void addCharge(uint64_t stamp,double kw,double deg){
        if(stamp<=lastPositive)return;
        if(std::isfinite(lastKw)&&stamp-lastPositive<6000)
            kwh+=(lastKw+kw)*.5*(stamp-lastPositive)/3600000.;
        lastPositive=stamp;lastKw=kw;
        if(!trace.count || stamp-trace[trace.count-1].time>=5000)trace.add(stamp,kw,deg);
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
        if(!firstPositive){firstPositive=last;firstSoc=s.pack.soc;}
        ++positiveSamples;
        if(positiveSamples<3||last-firstPositive<10000)return;
        if(!confirmed){
            confirmed=true;
            if(!start||firstPositive-lastPositive>120000){
                trace.clear();start=firstPositive;kwh=0;startSoc=firstSoc;lastKw=NAN;
            }
            // Confirmation guards against regen at a stop. Once confirmed,
            // recover the measured ramp from this uninterrupted run only.
            for(int i=0;i<recent.count-1;++i){
                const auto& p=recent[i];
                if(p.time>=firstPositive)addCharge(p.time,p.kw,p.deg);
            }
        }
        addCharge(last,kw,s.pack.temp);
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
