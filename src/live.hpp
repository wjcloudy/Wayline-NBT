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
        if(sequence!=seq || !at||!std::isfinite(value)){
            seq=sequence;at=now;
            value=parse(json,strchr(name,'.')+1,min,max);
        }
    }
    double fresh(uint64_t now,uint64_t ttl=60000)const{return now>=at && now-at<ttl?value:NAN;}
};
struct Fix {
    double lon=NAN,lat=NAN;
    uint64_t at=0,seq=0;
    static bool token(const char*& p,const char* key){
        p=Reading::trim(p);const size_t n=strlen(key);
        if(strncmp(p,key,n))return false;
        p+=n;return true;
    }
    static bool number(const char*& p,double& v,double max){
        p=Reading::trim(p);const char* s=p;
        if(*p=='-')++p;
        if(*p<'0'||*p>'9')return false;
        if(*p=='0')++p;else while(*p>='0'&&*p<='9')++p;
        if(*p=='.'){
            ++p;
            if(*p<'0'||*p>'9')return false;
            while(*p>='0'&&*p<='9')++p;
        }
        char* end;
        v=strtod(s,&end);
        return p==end && std::isfinite(v) && std::abs(v)<=max;
    }
    void receive(const char* p,uint64_t sequence,uint64_t now,const char* key="\"GPSPosition\""){
        if(!p){lon=lat=NAN;return;}
        if(seq==sequence&&at&&std::isfinite(lon))return;
        seq=sequence;at=now;lon=lat=NAN;
        if(!token(p,"{")||!token(p,key)||!token(p,":")||!token(p,"{"))return;
        bool latFirst=token(p,"\"latitude\"");
        if(!latFirst&&!token(p,"\"longitude\""))return;
        double a,b;
        if(!token(p,":") || !number(p,a,latFirst?90:180) || !token(p,",") ||
           !token(p,latFirst?"\"longitude\"":"\"latitude\"") || !token(p,":") ||
           !number(p,b,latFirst?180:90)|| !token(p,"}") || !token(p,"}") || *Reading::trim(p))return;
        if(a==0&&b==0)return;
        lat=latFirst?a:b;lon=latFirst?b:a;
    }
    bool valid(uint64_t now)const{return at&&now>=at&&now-at<8000&&std::isfinite(lon)&&std::isfinite(lat);}
};
// Optional additional read-only CDS fields. Keep these out of all safety
// interlocks, range prediction, phone export, the power history and logs.
struct DriveInputs {
    enum Door {Driver,Passenger,DriverRear,PassengerRear,Boot,Bonnet,DoorCount};
    bool enabled=false;
    double pedal=NAN,brake=NAN,doors[DoorCount]={NAN,NAN,NAN,NAN,NAN,NAN};
    uint64_t polled=0;
    // NBT sends small flat JSON records. Accept arbitrary key order but
    // never salvage part of a malformed, repeated or unexpected object.
    static bool object(const char* p,const char* name,const char* const keys[],
                       int n,double* out){
        if(!p||n<1||n>4||!Fix::token(p,"{")||!Fix::token(p,name)||
           !Fix::token(p,":")||!Fix::token(p,"{"))return false;
        unsigned seen=0;
        for(int i=0;i<n;i++){
            int j=0;
            while(j<n&&!Fix::token(p,keys[j]))++j;
            if(j==n||(seen&(1u<<j))||!Fix::token(p,":")||!Fix::number(p,out[j],65535)||
                    out[j]<0||floor(out[j])!=out[j])return false;
            seen|=1u<<j;
            if(i+1<n&&!Fix::token(p,","))return false;
        }
        return Fix::token(p,"}")&&Fix::token(p,"}")&&!*Reading::trim(p);
    }
    template<class Source> void read(Source& src,uint64_t now){
        if(!enabled)return;
        char b[232]={};
        uint64_t sequence=0;
        static const char* const pedalKeys[]={"\"position\"","\"ecoPosition\""};
        double a[4]={};
        pedal=brake=NAN;
        if(src.read("driving.acceleratorPedal",b,sizeof b,&sequence)&&
           object(b,"\"acceleratorPedal\"",pedalKeys,2,a)&&a[0]<=100)pedal=a[0];
        if(src.read("driving.brakeContact",b,sizeof b,&sequence)){
            double v=Reading::parse(b,"brakeContact",0,100);
            if(std::isfinite(v)&&floor(v)==v)brake=v;
        }
        // Door and bonnet readings arrive via a separate, foreground-only
        // body-module read, leaving room for the BMW navigation destination.
        polled=now;
    }
    bool fresh(uint64_t now)const{return enabled&&polled&&now>=polled&&now-polled<1300;}
    int openCount()const{
        int n=0;for(double d:doors)n+=d==1.;return n;
    }
    int knownCount()const{
        int n=0;for(double d:doors)n+=std::isfinite(d);return n;
    }
    const char* summary()const{
        if(openCount()>1)return "Multiple open";
        const char* name[]={"Driver open","Passenger open","Rear driver open","Rear pass. open","Boot open","Bonnet open"};
        for(int i=0;i<DoorCount;i++)if(doors[i]==1)return name[i];
        return knownCount()==DoorCount?"All closed":knownCount()?"Partial data":"No reading";
    }
};
struct Car {
    DriveInputs inputs;
    enum Field {Range,Reported,Outside,Cabin,Odometer,Speed,HeatDriver,SetDriver,FieldCount};
    Reading fields[FieldCount];
    Fix gps,destination;
    uint64_t polled=0,heartbeat=0,stationaryFix=0;
    // GPSPosition is change-driven. Keep an unchanged park position while
    // fresh, independent speed samples have continuously reported zero.
    bool atRest(uint64_t now)const{
        return speed(now)==0&&std::isfinite(gps.lon)&&std::isfinite(gps.lat)&&
            (gps.valid(now)||(stationaryFix&&stationaryFix==gps.at&&heartbeat&&
             now>=heartbeat&&now-heartbeat<3000&&now>=polled&&now-polled<1600));
    }
    Fix position(uint64_t now)const{
        Fix f=gps;
        if(atRest(now))f.at=now;
        return f;
    }
    // Manager issues an initial value and then change notifications for
    // temperature, range and odometer. Speed has an additional 1 Hz poll.
    // Keep an unchanged reading only while the subscription file is still
    // present and the independent speed sequence keeps advancing.
    double value(Field field,uint64_t now)const{
        const Reading& r=fields[field];
        if(field==Speed)return speed(now);
        if(field!=Reported&&polled&&now>=polled&&now-polled<1800&&
           heartbeat&&now>=heartbeat&&now-heartbeat<4000&&std::isfinite(speed(now)))
            return r.value;
        return r.fresh(now);
    }
    double outside(uint64_t now)const{return value(Outside,now);}
    double speed(uint64_t now)const{return fields[Speed].fresh(now,4000);}
    bool hasDestination(uint64_t now)const{
        return std::isfinite(destination.lon)&&std::isfinite(destination.lat)&&
            ((polled&&now>=polled&&now-polled<1800&&heartbeat&&now>=heartbeat&&now-heartbeat<4000)
             ||(destination.at&&now>=destination.at&&now-destination.at<60000));
    }
    // Match the documented CDS schema. Do not interpret program and fan
    // enumerations, which vary by vehicle and software.
    static double desired(const char* p){
        double temp,program,fan;
        if(!p||!Fix::token(p,"{")||!Fix::token(p,"\"driverSettings\"")||
           !Fix::token(p,":")||!Fix::token(p,"{")||!Fix::token(p,"\"desiredTemperature\"")||
           !Fix::token(p,":")||!Fix::number(p,temp,32)||temp<14||
           !Fix::token(p,",")||!Fix::token(p,"\"program\"")||!Fix::token(p,":")||
           !Fix::number(p,program,65535)||!Fix::token(p,",")||!Fix::token(p,"\"automaticBlower\"")||
           !Fix::token(p,":")||!Fix::number(p,fan,255)||
           !Fix::token(p,"}")||!Fix::token(p,"}")||*Reading::trim(p))return NAN;
        return temp;
    }
    bool connected=false;
    template<class Source> void poll(Source& src,uint64_t now,bool minimal=false,bool exportEv=false){
        const char* names[]={"driving.displayRangeElectricVehicle","sensors.SOCBatteryHybrid",
                             "sensors.temperatureExterior","sensors.temperatureInterior","driving.odometer","driving.speedActual",
                             "climate.seatHeatDriver","climate.driverSettings"};
        const double lo[]={0,0,-40,-60,1,0,0,14},hi[]={1000,100,80,90,2000000,250,3,32};
        uint64_t previous=fields[Speed].seq;
        if(!std::isfinite(speed(now))||!polled||now-polled>=1800)stationaryFix=0;
        for(int i=0;i<FieldCount;++i){
            if(inputs.enabled&&(i==Reported||i==Odometer))continue;
            if(minimal&&i!=Speed&&i!=Outside&&!(exportEv&&(i==Reported||i==Range)))continue;
            char buf[208]={};uint64_t seq=0;
            bool ok=src.read(names[i],buf,sizeof buf,&seq);
            if(i==SetDriver){
                auto& f=fields[i];
                if(!ok)f.value=NAN;
                else if(seq!=f.seq||!f.at||!std::isfinite(f.value)){
                    f.at=now;f.seq=seq;f.value=desired(buf);
                }
            }else{
                fields[i].receive(ok?buf:nullptr,names[i],lo[i],hi[i],seq,now);
                if(i==HeatDriver&&fields[i].value!=floor(fields[i].value))fields[i].value=NAN;
            }
        }
        if(polled&&previous!=fields[Speed].seq&&std::isfinite(speed(now)))heartbeat=now;
        polled=now;
        if(minimal)return;
        char pos[208]={};uint64_t seq=0;
        bool ok=src.read("navigation.GPSPosition",pos,sizeof pos,&seq);
        gps.receive(ok?pos:nullptr,seq,now);
        if(speed(now)!=0||!std::isfinite(gps.lat))stationaryFix=0;
        else if(gps.valid(now))stationaryFix=gps.at;
        seq=0;pos[0]=0;
        ok=src.read("navigation.finalDestination",pos,sizeof pos,&seq);
        destination.receive(ok?pos:nullptr,seq,now,"\"finalDestination\"");
    }
};
} // namespace wayline
