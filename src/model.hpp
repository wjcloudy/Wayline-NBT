#pragma once
#include <cmath>
#include <algorithm>
#include <stdint.h>

namespace wayline {
// Same usable capacity, full range, arrival and safe miles as Wayline Energy.java.
struct Energy {
    double capacity, efficiency, soc, reserve;
    double full() const { return capacity*efficiency; }
    double range() const { return full()*soc/100; }
    double arrival(double miles) const { return soc-100*miles/full(); }
    double safeMiles() const { return std::max(0.,range()-reserve*full()/100); }
};

// Assembled SME responses, after transport reassembly.
struct Pack {
    double soc=NAN, volts=NAN, amps=NAN, low=NAN, high=NAN, temp=NAN;
    double minMv=NAN, maxMv=NAN;
    double delta() const{return maxMv-minMv;}
    double kw() const { return volts*amps/1000; }  // positive into pack
    static unsigned word(const uint8_t* p) {return p[0]*256u+p[1];}
    static double degrees(unsigned v) {return (v>32767?int(v)-65536:int(v))*.01;}
    bool read(const uint8_t* p, unsigned n) {
        if(!p || n<3 || p[0]!=0x62 || p[1]!=0xdd) return false;
        p+=3; n-=3;
        switch(p[-1]){
        case 0xbc:
            if(n!=6 || word(p)>1000 || word(p+2)>1000 || word(p+4)+500>word(p+2)) return false;
            soc=word(p)*.1; return true;
        case 0x68:
            if(n!=2 || word(p)<20000 || word(p)>45000) return false;
            volts=word(p)*.01; return true;
        case 0xbf:
            if(n!=4 || word(p)<1000 || word(p+2)>5000 || word(p)>word(p+2))return false;
            minMv=word(p); maxMv=word(p+2); return true;
        case 0x69: {
            if(n!=4) return false;
            double current=word(p)*65536.+word(p+2);
            if(current>=2147483648.) current-=4294967296.;
            if(std::abs(current)>60000) return false;
            amps=current*.01; return true;
        }
        case 0xc0: {
            if(n!=6 || (word(p)==65535 && word(p+2)==65535 && word(p+4)==65535)) return false;
            double a=degrees(word(p)), b=degrees(word(p+2)), c=degrees(word(p+4));
            if(a < -60 || b>120 || c<a || c>b) return false;
            low=a; high=b; temp=c; return true;
        }
        default: return false;
        }
    }
};

enum Scenario { Motorway, Winter, Charging, Dropped };
struct Trip {
    int page=0, scenario=Motorway, reserve=12;
    bool paused=false, quit=false;
    double seconds=0;
    static double length(){return 54.2379;}
    static double capacity(){return 37.9*.90;}
    double efficiency()const{return scenario==Winter?3.0:3.7;}
    double speed()const{return scenario==Charging || miles()>=length()?0:54;}
    double miles()const{return scenario==Charging?0:std::min(length(),seconds*54/3600);}
    double left()const{return length()-miles();}
    double startSoc()const{return scenario==Winter?61:scenario==Charging?24:74;}
    double target()const{return 80;}
    // Illustrative DC session only. A piecewise-linear trace and its exact
    // integral keep the plotted rate, time, energy and SOC in agreement.
    static double dc(double f,bool integrate){
        const double x[]={0,.035,.11,.24,.39,.48,.5,.53,.71,.85,.95,1};
        const double y[]={8,31,39,44,46,46,40,46.4,47,46.3,43,38};
        double total=0;
        for(int i=1;i<12;i++){
            double d=std::min(f,x[i])-x[i-1];
            double kw=y[i-1]+d*(y[i]-y[i-1])/(x[i]-x[i-1]);
            total+=(y[i-1]+kw)*d*.5;
            if(f<=x[i])return integrate?total:kw;
        }
        return integrate?total:0;
    }
    double duration()const{return scenario==Charging?(target()-startSoc())*.01*capacity()/dc(1,true)*3600:length()*3600/54;}
    double level()const{
        if(scenario==Charging)return std::min(target(),startSoc()+duration()*dc(seconds/duration(),true)/36/capacity());
        // Integral of the load variations used in power(), in kWh.
        double recovery=(9*(1-cos(seconds*.036))/.036+8*(1-cos(seconds*.012))/.012+
                        19*(1-cos(seconds*.306))/.306+8*(1-cos(seconds*.711))/.711)/3600;
        return startSoc()+100*(recovery-miles()/efficiency())/capacity();
    }
    double power(double t)const{
        if(t>=duration())return 0;
        if(scenario==Charging)return dc(t/duration(),false);
        // Simulate short coasting and recovery intervals around the mean
        // cruising load. The live display never uses this waveform.
        return -54/efficiency()+9*sin(t*.036)+8*sin(t*.012)+19*sin(t*.306)+8*sin(t*.711);
    }
    void step(double dt){if(!paused)seconds=std::min(duration(),seconds+dt);}
    void change(int direction){scenario=(scenario+direction+4)%4; seconds=0;}
    void adjust(int d){reserve=std::max(5,std::min(40,reserve+d));}
    Pack sample() const {
        Pack a;
        if(scenario==Dropped)return a;
        int soc=std::lround(level()*10), v=std::lround((321+level()*.72)*100);
        unsigned amps=static_cast<unsigned>(std::lround(power(seconds)*1e7/v));
        int temp=(scenario==Winter?-240:1870)+int(seconds*(scenario==Charging?.45:.12));
        uint8_t d[]={0x62,0xdd,0xbc,uint8_t(soc>>8),uint8_t(soc),3,200,0,30};
        uint8_t u[]={0x62,0xdd,0x68,uint8_t(v>>8),uint8_t(v)};
        uint8_t i[]={0x62,0xdd,0x69,uint8_t(amps>>24),uint8_t(amps>>16),uint8_t(amps>>8),uint8_t(amps)};
        uint8_t c[]={0x62,0xdd,0xc0,uint8_t((temp-110)>>8),uint8_t(temp-110),
                    uint8_t((temp+90)>>8),uint8_t(temp+90),uint8_t(temp>>8),uint8_t(temp)};
        if(!a.read(d,sizeof d)||!a.read(u,sizeof u)||!a.read(i,sizeof i)||!a.read(c,sizeof c))return Pack();
        a.minMv=std::round(a.volts*1000/96)-5;
        a.maxMv=a.minMv+std::round(10+4*sin(seconds*.007));
        return a;
    }
};
} // namespace wayline
