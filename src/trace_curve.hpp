#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wayline {
// Give the live history (only) one pair of look-behind plus transport jitter.
// First-order correction of that offset keeps the scale travelling forward
// even if a car rejects the single read and the next pair takes longer.
struct TraceClock {
    uint64_t frame=0;
    double lag=0;
    static constexpr double ceiling(){return 450.;}
    void follow(uint64_t now,double seconds,bool live,bool reset){
        const double pair=seconds>0&&std::isfinite(seconds)?seconds*1000.:250.;
        const double target=live?std::min(ceiling(),std::max(245.,pair+112.)):0.;
        if(reset||!frame||now<frame||now-frame>1000)lag=target;
        else{
            const double step=double(now-frame)*.24;
            lag+=std::max(-step,std::min(step,target-lag));
        }
        frame=now;
    }
    double end()const{return std::max(0.,double(frame)-lag)*.001;}
    // At the display edge reveal only the measured interval that has reached
    // its timestamp. Do not extend a line past the final observation.
    static double fraction(double end,double first,double last){
        if(last<=first||end<=first)return 0.;
        if(end>=last)return 1.;
        return (end-first)/(last-first);
    }
};
// Time-weighted, shape-preserving cubic Hermite interpolation for display.
// Each span passes through its endpoints. Opposing slopes meet at zero so
// no corner creates extra energy, false regen or a new peak on the graph.
struct TraceCurve {
    static double tangent(double slope,double neighbour,double span,double adjacent){
        if(!std::isfinite(neighbour)||adjacent<=0)return slope;
        if(slope*neighbour<=0)return 0;
        const double a=span+2*adjacent,b=2*span+adjacent;
        return (a+b)/(a/slope+b/neighbour);
    }
    struct Span {
        double first,last,m0,m1;
        Span(double a,double b,double duration,double before,double after,double previous,double next):
            first(a),last(b),m0(0),m1(0){
            if(duration<=0||a==b)return;
            double slope=(b-a)/duration;
            m0=tangent(slope,previous>0?(a-before)/previous:NAN,duration,previous)*duration;
            m1=tangent(slope,next>0?(after-b)/next:NAN,duration,next)*duration;
        }
        double value(double u)const{
            if(u<=0)return first;
            if(u>=1)return last;
            if(!std::isfinite(first)||!std::isfinite(last))return NAN;
            double v=first+u*(m0+u*(3*(last-first)-2*m0-m1+u*(2*(first-last)+m0+m1)));
            return std::min(std::max(first,last),std::max(std::min(first,last),v));
        }
    };
    static bool contiguous(double delta,double prior,double next,bool charging){
        if(!(delta>0)||delta>=(charging?11.:6.))return false;
        // Detect a dropout during a fast burst without treating a real
        // switch of the sampling rate as missing measurements.
        if(!charging&&delta>1.15&&prior>0&&next>0&&delta>3.15*std::max(prior,next))return false;
        return true;
    }
};
}
