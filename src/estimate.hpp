#pragma once
#include "height.hpp"

namespace wayline {
// Current UK civil clock rules for route ETAs without a host TZ database.
inline int ukMinute(int64_t seconds){
    if(seconds<1700000000||seconds>=4102444800LL)return -1;
    int days=int(seconds/86400),start=0,year=1970;
    while(true){
        int n=365+(year%4==0);
        if(start+n>days)break;
        start+=n;year++;
    }
    int march=start+89+(year%4==0);
    int october=march+214;
    int64_t begin=int64_t(march-(march+4)%7)*86400+3600;
    int64_t end=int64_t(october-(october+4)%7)*86400+3600;
    return int((seconds/60+(seconds>=begin&&seconds<end?60:0))%1440);
}
struct Estimate {
    struct Node {double miles,in,out;};
    Node points[Feed::MaxStops+Feed::MaxSections+3]={};
    int n=0,arrivalTime=-1,stops=0;
    unsigned dwell=0;
    bool valid=false,traffic=false,adjusted=false,hasPower=false;
    bool profiled=false,weather=false,terrain=false,cachedStops=false,topUp=false;
    const char* arrivalLabel()const{
        return cachedStops?"No top-up":topUp?"After planned charge":"On arrival";
    }
    double draw=0;
    double delay=0,left=0,minutes=0,arrival=NAN,lowest=NAN,surplus=NAN;
    Energy energy={0,0,NAN,0};
    const Station* first=nullptr;
    const atlas::RoadHeights* grid=nullptr;
    double startMetres=0;
    void segment(double miles,int target,const Section* s=nullptr,double fraction=0,const atlas::RoadHeights::Leg* planned=nullptr){
        double before=points[n-1].out;
        double net=s?s->net*.00001*fraction:(miles-points[n-1].miles)/energy.efficiency;
        atlas::RoadHeights::Leg leg;
        if(planned){leg=*planned;net=leg.net;}
        else if(grid&&!s){
            leg.append(grid,startMetres+points[n-1].miles/kMiles,startMetres+miles/kMiles,
                       1./energy.efficiency,.15/energy.efficiency);
            net=leg.net;
        }
        double scale=100/energy.capacity;
        draw+=net;
        double in=before-net*scale;
        if((grid||planned)&&!s){
            in=std::min(in,100-(net-leg.lowest)*scale);
            lowest=std::min(lowest,std::min(before-leg.highest*scale,100-leg.swing*scale));
        }
        if(s&&fraction>0){
            // Match Android's Leg.arrival and its peak/trough limits. A descent
            // cannot regenerate beyond full charge. Partial sections are linear.
            double f=.00001*fraction*scale;
            in=std::min(in,100-(s->net-s->low)*f);
            lowest=std::min(lowest,std::min(before-s->high*f,100-s->span*f));
        }
        lowest=std::min(lowest,in);
        double out=target>0&&lowest>=0?std::max(in,double(target)):in;
        if(out>in)topUp=true;
        points[n++]={miles,in,out};
    }
    // Show each planned charge explicitly. The tightest leg determines the
    // reserve margin. Never count charge at a stop the car cannot reach.
    void calculate(const RouteBook& book,uint64_t now,const Climate& climate,
                   double outside,double kph,double soc,int reserve,double cells=NAN,const atlas::RoadHeights* local=nullptr){
        if(n)*this=Estimate();
        valid=book.ready(now);
        if(!valid)return;
        const Route& r=*book.active();
        const Feed* f=book.feed();
        profiled=f&&f->forecastCurrent(book.utc);
        weather=profiled&&(f->profile&1);
        // A phone WLE1 profile is final, including any elevation it used.
        grid=!profiled&&local&&local->matches(book)&&local->ready()?local:nullptr;
        startMetres=book.progress;
        terrain=grid||(profiled&&(f->profile&2));
        double base=r.efficiency;
        // Stopping at a light must not reprice the whole trip as urban
        // driving. Use the planned pace for the remaining route.
        const double seconds=r.duration(book.progress),miles=(r.length-book.progress)*kMiles;
        const double pace=seconds>0&&miles>.1?limit(miles*3600./seconds,10.,90.):kph/1.609344;
        double eff=profiled?base:climate.adjustAt(base,outside,pace,cells);
        adjusted=fabs(base-eff)>.0001;
        energy={r.capacity,eff,soc,double(reserve)};
        hasPower=std::isfinite(soc);
        left=(r.length-book.progress)*kMiles;
        lowest=soc;
        points[n++]={0,soc,soc};
        if(f){
            traffic=f->trafficFresh(book.utc);
            delay=f->delay(book.progress,book.utc);
            first=f->upcoming(book.progress);
            // Keep old stops on the map. Do not credit power or dwell from
            // a plan that has not been refreshed in the last 15 minutes.
            cachedStops=first&&!current(f->stamp,book.utc,900);
        }
        if(book.onboard){
            RoadCost prices(climate,outside,cells);
            auto leg=atlas::RoadHeights::onboard(grid,r,book.progress,prices,pace>=7.5?pace:35.);
            segment(left,0,nullptr,0,&leg);
            adjusted=true;
        }
        unsigned station=0;
        double prior=0,at=book.progress;
        for(unsigned i=0;!book.onboard&&i<(profiled?f->sections:1);i++){
            const Section* part=profiled?f->road+i:nullptr;
            double edge=part?part->end:r.length,span=edge-prior;
            prior=edge;
            if(edge<=at)continue;
            // WLE1 sections are final energy values. Android's curve can
            // incorporate learned ambient effects even with no online weather.
            // Only the fallback efficiency above uses native climate history.
            if(f)while(station<f->nStops&&f->stops[station].at<=edge){
                const Station& stop=f->stops[station++];
                if(!stop.planned()||stop.at+30<book.progress)continue;
                double m=std::max(at,double(stop.at));
                segment((m-book.progress)*kMiles,cachedStops?0:stop.target,part,(m-at)/span);
                // A stop remains on the map for 30 m after passing it. Once
                // the target is reached, don't add the planned wait again.
                // Keep the schedule when the level or target is unknown.
                const Node& visit=points[n-1];
                const bool needed=!stop.target||visit.out>visit.in;
                if(!cachedStops&&(!hasPower||(lowest>=0&&needed)))dwell+=stop.minutes;
                at=m;stops++;
            }
            if(edge>at)segment((edge-book.progress)*kMiles,0,part,(edge-at)/span);
            at=edge;
        }
        if(n==1)segment(left,0);
        if((profiled||grid||book.onboard)&&draw>0&&left>.1&&left/draw>=1&&left/draw<=8)energy.efficiency=left/draw;
        if(hasPower){
            if(lowest>=0)arrival=points[n-1].in;
            surplus=(lowest-reserve)*energy.full()*.01;
        }
        minutes=(r.duration(book.progress)+delay)/60+dwell;
        arrivalTime=ukMinute(book.utc+int64_t(ceil(minutes*60)));
    }
    void demo(const Trip& t,int reserve,int clock){
        if(n)*this=Estimate();
        energy={t.capacity(),t.efficiency(),t.sample().soc,double(reserve)};
        valid=hasPower=std::isfinite(energy.soc);
        if(!valid)return;
        left=t.left();minutes=left*60/54;arrivalTime=(clock+int(minutes))%1440;
        lowest=energy.soc;
        points[n++]={0,energy.soc,energy.soc};
        segment(left,0);
        if(lowest>=0)arrival=lowest;
        surplus=(lowest-reserve)*energy.full()*.01;
    }
};
}
