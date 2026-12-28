#pragma once
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdint.h>

namespace wayline {
// Only accept one numeric field, in the flat objects published by iDrive.
// An unavailable or unrecognised field never inherits a simulated value.
struct Reading {
    double value=NAN;
    uint64_t seq=0, at=0;
    static const char* trim(const char* s){
        while(*s==' ' || *s=='\n' || *s=='\t' || *s=='\r') ++s;
        return s;
    }
    static double parse(const char* s,const char* key,double low,double high){
        const char* p=trim(s);
        if(*p!='{')return NAN;
        p=trim(p+1);
        const size_t n=strlen(key);
        if(*p!='"'||strncmp(p+1,key,n)||p[n+1]!='"')return NAN;
        p=trim(p+n+2);
        if(*p!=':')return NAN;
        p=trim(p+1);
        const char* number=p;
        if(*p=='-')++p;
        if(*p<'0'||*p>'9')return NAN;
        if(*p=='0')++p;else while(*p>='0'&&*p<='9')++p;
        if(*p=='.'){
            ++p;
            if(*p<'0'||*p>'9')return NAN;
            while(*p>='0'&&*p<='9')++p;
        }
        char* end=nullptr;
        double v=strtod(number,&end);
        if(end!=p)return NAN;
        p=trim(p);
        if(*p!='}'||*trim(p+1)||!std::isfinite(v)||v<low||v>high)return NAN;
        return v;
    }
    void receive(const char* json,const char* name,double min,double max,uint64_t sequence,uint64_t now){
        if(!json){value=NAN;return;}
        if(sequence!=seq || !at){
            seq=sequence;at=now;
            value=parse(json,strchr(name,'.')+1,min,max);
        }
    }
    double fresh(uint64_t now)const{return now>=at && now-at<60000?value:NAN;}
};
struct Car {
    Reading fields[5];
    bool connected=false;
    template<class Source> void poll(Source& src,uint64_t now){
        const char* names[]={"driving.displayRangeElectricVehicle","sensors.SOCBatteryHybrid",
                             "sensors.temperatureExterior","sensors.temperatureInterior","driving.odometer"};
        const double lo[]={0,0,-60,-60,1},hi[]={1000,100,80,90,2000000};
        for(int i=0;i<5;++i){
            char buf[208]={};uint64_t seq=0;
            bool ok=src.read(names[i],buf,sizeof buf,&seq);
            fields[i].receive(ok?buf:nullptr,names[i],lo[i],hi[i],seq,now);
        }
    }
};
} // namespace wayline
