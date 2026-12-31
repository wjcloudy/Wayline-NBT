#pragma once
#include <algorithm>
#include <cmath>
#include <stdint.h>

namespace wayline {
// Energy at the battery terminals. The speed is actual road speed in mph.
// Only model parameters and aggregate residuals are kept, never a location.
struct RoadModel {
    static constexpr double mass(){return 1500.;} // kg, including occupants
    static constexpr double drive(){return .87;}
    static constexpr double recovery(){return .65;}
    static double auxiliary(double air){
        const double cold=std::max(0.,17.-air),hot=std::max(0.,air-23.);
        return .75+std::min(2.6,cold*.112)+std::min(1.7,hot*.113);
    }
    static double prior(double mph,double air){
        // kWh per mile on level ground. Use a mild-weather base load plus
        // bounded heating and cooling. See docs/Efficiency.md for assumptions.
        const double v=mph*.44704,cold=std::max(0.,17.-air);
        const double rho=1.225*288.15/(273.15+air);
        const double roll=mass()*9.81*.0115*(1+std::min(.24,.007*cold));
        const double drag=.5*rho*(.29*2.38)*v*v;
        const double aux=auxiliary(air);
        const double local=.019+.045*std::exp(-mph/29.);
        return (roll+drag)*1609.344/(3600000.*drive())+aux/mph+local;
    }
    static double hill(double rise){return mass()*9.81*rise/3600000.;}
    static double kinetic(double a,double b){
        // Small allowance for rotating mass. Inputs in mph.
        return .5*mass()*1.04*.44704*.44704*(b*b-a*a)/3600000.;
    }
    // Convert measured pack power to an equivalent traction-side draw.
    // Positive sensor power is recovery. A sign crossing is split below.
    static double equivalent(double kw,double aux){
        return aux+(-kw-aux)*(kw> -aux?1./(drive()*recovery()):1.);
    }
    static double meanDraw(double a,double b,double aux){
        const double x=equivalent(a,aux),y=equivalent(b,aux);
        if((a+aux)*(b+aux)>=0)return (x+y)*.5;
        const double fraction=(-aux-a)/(b-a);
        return (fraction*x+aux+(1.-fraction)*y)*.5;
    }
    // Each window comparison is a ratio of energies, not the mean of
    // instantaneous mi/kWh. Absolute energy and odometer totals stay raw.
    struct Fit {
        double miles=0,weighted=0;
        double ratio()const{return miles>0?weighted/miles:1.;}
        void observe(double amount,double r){
            if(!(amount>0)||!(r>=.4&&r<=2.3))return;
            // Limit leverage of a single trip. Keep adapting to new tyres
            // and seasons after a cell has accumulated substantial mileage.
            double d=std::max(-.48,std::min(.48,r-ratio()));
            const double clipped=std::max(.55,std::min(1.85,ratio()+d));
            if(miles+amount>180){
                double keep=std::max(0.,180.-amount);
                weighted=ratio()*keep;miles=keep;
            }
            weighted+=amount*clipped;miles+=amount;
        }
        bool valid(double sampled)const{
            return std::isfinite(weighted)&&miles>=0&&miles<=180.00001&&miles<=sampled+.00001&&
                   weighted>=miles*.54999&&weighted<=miles*1.85001;
        }
    };
    struct Cell {
        double kwhPerMile,direct,nearby;
        double efficiency()const{return 1./kwhPerMile;}
    };
    struct Window {
        // Non-overlapping windows avoid counting the same acceleration in
        // multiple cells. Each cell gets its own share of the actual miles.
        struct Segment {int index;double miles;};
        Segment parts[20]{};
        unsigned count=0;
        double seconds=0,miles=0,expected=0,draw=0,startMph=0,startHeight=NAN;
        double braking=0,changes=0;
        void add(int index,double dt,double a,double b,double air,double kw1,double kw2,
                 double aux,double height){
            if(!count){startMph=a;startHeight=height;}
            const double speed=.5*(a+b),hours=dt/3600.,distance=speed*hours;
            unsigned i=0;while(i<count&&parts[i].index!=index)++i;
            if(i==count){parts[i]={index,0};++count;}
            parts[i].miles+=distance;
            seconds+=dt;miles+=distance;expected+=distance*prior(speed,air);
            draw+=meanDraw(kw1,kw2,std::isfinite(aux)?aux:.65)*hours;
            // Mechanical braking isn't measured. A strong deceleration
            // without corresponding pack recovery is weak evidence.
            const double dv=(b-a)*.44704;
            changes+=fabs(dv);
            if(dv< -1.7*dt&&dv< -1.6)braking+=-dv;
        }
        bool ready()const{return count>=20||seconds>=18.||(seconds>=9.&&miles>=.055);}
        double residual(double mph,double height,double& weight)const{
            const double rise=height-startHeight,metres=miles*1609.344;
            const bool heightOK=metres>=85&&std::isfinite(rise)&&fabs(rise)<=metres*.16;
            // Metre-quantised altitude differences need a noise floor.
            const double vertical=heightOK&&fabs(rise)>=3.?hill(rise):0.;
            const double flat=draw-(kinetic(startMph,mph)+vertical)/drive();
            const double r=expected>0?flat/expected:NAN;
            weight=heightOK?1.:.58;
            weight/=1.+changes/18.+braking*.36;
            if(!(r>=.4&&r<=2.3)||metres<45||seconds<5)weight=0;
            else weight*=std::min(1.,.32/std::max(.01,fabs(r-1.)));
            return r;
        }
    };
};
}
