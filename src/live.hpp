#pragma once
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
#include "reading_plan.hpp"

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
        // Restoring access to a Manager file does not create a new sample.
        // In particular, a missing zero-speed report cannot extend a stop.
        if(sequence!=seq||!at){seq=sequence;at=now;}
        else if(std::isfinite(value))return;
        value=parse(json,strchr(name,'.')+1,min,max);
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
        if(seq!=sequence||!at){seq=sequence;at=now;}
        else if(std::isfinite(lon))return;
        lon=lat=NAN;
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
// A display-only measurement, with independent source and age per axis.
// Positive/negative are the native CDS axes. No inference from the pedals,
// wheel angle or the planned route. An absent axis is never drawn at zero.
struct Force {
    double lateral=NAN,along=NAN;
    bool inferred=false;
    bool both()const{return std::isfinite(lateral)&&std::isfinite(along);}
};
struct Dynamics {
    static double gravity(double ms2){
        // 65535 is commonly sent for an unsupported axis. Reject all
        // sentinel and implausible values independently, including -65.
        return std::isfinite(ms2)&&fabs(ms2)<=19.6133?ms2/9.80665:NAN;
    }
    static Force decode(const char* p){
        Force f;
        if(!p||!Fix::token(p,"{")||!Fix::token(p,"\"acceleration\"")||
            !Fix::token(p,":")||!Fix::token(p,"{"))return Force();
        unsigned seen=0;
        for(int i=0;i<2;++i){
            const bool side=Fix::token(p,"\"lateral\"");
            unsigned mask=side?1:2;
            if((!side&&!Fix::token(p,"\"longitudinal\""))||(seen&mask)||!Fix::token(p,":"))return Force();
            double a;
            if(!Fix::number(p,a,65535))return Force();
            if(side)f.lateral=gravity(a);else f.along=gravity(a);
            seen|=mask;
            if(!i&&!Fix::token(p,","))return Force();
        }
        return Fix::token(p,"}")&&Fix::token(p,"}")&&!*Reading::trim(p)?f:Force();
    }
    Force measured;
    double lastSpeed=NAN,rate=NAN;
    uint64_t seq=0,at=0,previous=0;
    void receive(const char* json,uint64_t sequence,uint64_t now){
        if(!json){measured=Force();return;}
        if(at&&seq==sequence)return; // reading a cached file is not a new event
        measured=decode(json);seq=sequence;at=now;
    }
    void observe(const Reading& speed){
        if(!speed.at||!std::isfinite(speed.value)){
            rate=lastSpeed=NAN;previous=0;return;
        }
        if(previous==speed.at)return;
        rate=NAN;
        // Only difference adjacent, timestamped speed events. Discard
        // short bursts, chronology changes and gaps across standby.
        if(previous&&speed.at>previous){
            const uint64_t ms=speed.at-previous;
            if(ms>=450&&ms<=2200)rate=gravity((speed.value-lastSpeed)*1000./(3.6*ms));
        }
        previous=speed.at;lastSpeed=speed.value;
    }
    Force view(uint64_t now)const{
        Force f;
        if(previous&&now>=previous&&now-previous<2200){
            if(at&&now>=at&&now-at<1350)f=measured;
            if(!std::isfinite(f.along)&&std::isfinite(rate)){
                f.along=rate;f.inferred=true;
            }
        }
        return f;
    }
};
// Optional additional read-only CDS fields. Keep these out of all safety
// interlocks, range prediction, phone export, the power history and logs.
struct DriveInputs {
    enum Door {Driver,Passenger,DriverRear,PassengerRear,Boot,Bonnet,DoorCount};
    bool enabled=false;
    Dynamics forces;
    double pedal=NAN,brake=NAN,doors[DoorCount]={NAN,NAN,NAN,NAN,NAN,NAN};
    uint64_t polled=0;
    // NBT sends small flat JSON records. Accept arbitrary key order but
    // never salvage part of a malformed, repeated or unexpected object.
    static bool object(const char* p,const char* name,const char* const keys[],
                       int n,double* out,bool extendedGPS=false){
        if(!p||n<1||n>4||!Fix::token(p,"{")||!Fix::token(p,name)||
           !Fix::token(p,":")||!Fix::token(p,"{"))return false;
        unsigned seen=0;
        for(int i=0;i<n;i++){
            int j=0;
            while(j<n&&!Fix::token(p,keys[j]))++j;
            if(j==n||(seen&(1u<<j))||!Fix::token(p,":")||!Fix::number(p,out[j],65535)||
                    (out[j]<0&&!(extendedGPS&&j==0))||
                    (floor(out[j])!=out[j]&&!(extendedGPS&&j==1)))return false;
            seen|=1u<<j;
            if(i+1<n&&!Fix::token(p,","))return false;
        }
        return Fix::token(p,"}")&&Fix::token(p,"}")&&!*Reading::trim(p);
    }
    template<class Source> void read(Source& src,uint64_t now,unsigned feeds=ReadingPlan::AllInputs){
        if(!enabled)return;
        char b[232]={};
        uint64_t sequence=0;
        static const char* const pedalKeys[]={"\"position\"","\"ecoPosition\""};
        double a[4]={};
        pedal=brake=NAN;
        if((feeds&ReadingPlan::Pedal)&&src.read("driving.acceleratorPedal",b,sizeof b,&sequence)&&
           object(b,"\"acceleratorPedal\"",pedalKeys,2,a)&&a[0]<=100)pedal=a[0];
        if((feeds&ReadingPlan::Brake)&&src.read("driving.brakeContact",b,sizeof b,&sequence)){
            double v=Reading::parse(b,"brakeContact",0,100);
            if(std::isfinite(v)&&floor(v)==v)brake=v;
        }
        const bool available=(feeds&ReadingPlan::Acceleration)&&src.read("driving.acceleration",b,sizeof b,&sequence);
        forces.receive(available?b:nullptr,sequence,now);
        // Door and bonnet readings arrive via a separate, foreground-only
        // body-module read, leaving room for the BMW navigation destination.
        polled=(feeds&ReadingPlan::AllInputs)?now:0;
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
// Short display-only counter. Count each selected timestamp once, even
// when a fallback temporarily selects an older value. Repainting an
// unchanged sample or reading it from the service twice is not a new event.
struct DialRate {
    uint64_t seen[40]={},recentCluster=0;
    int count=0;
    void clear(){count=0;recentCluster=0;}
    void observe(uint64_t now,uint64_t at,bool cluster){
        if(!at||at>now||now-at>=4000){clear();return;}
        if(count&&(now<seen[count-1]||now-seen[count-1]>=4000))clear();
        if(count&&at<=seen[count-1])return;
        if(cluster)recentCluster=at;
        if(count==40){memmove(seen,seen+1,39*sizeof *seen);--count;}
        seen[count++]=at;
    }
    bool assisted(uint64_t now)const{
        return recentCluster&&now>=recentCluster&&now-recentCluster<1850;
    }
    double hz(uint64_t now)const{
        if(count<2||now<seen[count-1]||now-seen[count-1]>=2100)return NAN;
        int first=0;
        while(first<count-1&&now-seen[first]>5000)++first;
        const auto span=seen[count-1]-seen[first];
        return span>=480?(count-first-1)*1000./span:NAN;
    }
};
// The displayed-speed property has no unit tag. Confirm the scale against
// independent road samples before using it. This is for the dial only.
struct Indicated {
    Reading raw;
    int scale=0,candidate=0;
    uint64_t vote=0,checked=0;
    double reference=NAN;
    static bool agrees(double v,double road){
        return std::isfinite(road)&&road>0&&v>0&&v<255&&v>=road-2&&v<=road*1.12+4;
    }
    void observe(const Reading& road,uint64_t now){
        const double v=road.fresh(now,1600);
        if(!std::isfinite(v)||!raw.at||raw.at>now||!std::isfinite(raw.value))return;
        if(now-raw.at>=1800){
            // A change-driven property can remain constant for a long time.
            // Require uninterrupted reads and a matching road heartbeat.
            if(!checked||now<checked||now-checked>=1600||std::abs(reference-v)>1.5)return;
        }else{
            reference=v;
            if(v>=24&&vote!=road.at){
                const bool km=agrees(raw.value,v),mi=agrees(raw.value*1.609344,v);
                if(km!=mi){
                    const int next=km?1:2;
                    if(candidate==next)scale=next;
                    candidate=next;vote=road.at;
                }
            }
        }
        checked=now;
    }
    double mph(double road,uint64_t now)const{
        if(!checked||now<checked||now-checked>=1600||!scale)return NAN;
        double kph=scale==1?raw.value:raw.value*1.609344;
        return agrees(kph,road)?kph/1.609344:NAN;
    }
};
struct Elevation {
    double metres=NAN;
    uint64_t at=0,seq=0,due=0;
    static double parse(const char* s){
        const char* keys[]={"\"altitude\"","\"heading\"","\"quality\"","\"speed\""};
        double v[4];
        if(!DriveInputs::object(s,"\"GPSExtendedInfo\"",keys,4,v,true)||
           v[0]<-450||v[0]>5500||v[1]>360||v[2]<1||v[2]>=32768||v[3]>=32768)return NAN;
        return v[0];
    }
    double fresh(uint64_t now)const{return at&&now>=at&&now-at<2400?metres:NAN;}
    template<class Source> void poll(Source& src,uint64_t now){
        if(now<due)return;
        due=now+500;
        char buf[222]={};uint64_t sequence=0;
        if(!src.read("navigation.GPSExtendedInfo",buf,sizeof buf,&sequence))return;
        if(seq!=sequence||!at){seq=sequence;at=now;}
        else if(std::isfinite(metres))return;
        metres=parse(buf);
    }
};
struct Car {
    DriveInputs inputs;
    enum Field {Range,Reported,Outside,Cabin,Odometer,Speed,HeatDriver,SetDriver,FieldCount};
    Reading fields[FieldCount];
    Indicated dial;
    Elevation altitude;
    double displayMph(uint64_t now)const{return dial.mph(speed(now),now);}
    uint64_t missing[FieldCount]={};
    Fix gps,destination;
    uint64_t polled=0,heartbeat=0,stationaryFix=0;
    unsigned rapidSpeed=0;
    // This is a freshness limit for an optional display-only request.
    // A rapid stream of independent CDS updates already supplies speed.
    uint64_t speedWindow(uint64_t now)const{
        const auto& r=fields[Speed];
        if(!(speed(now)>0)||!r.at||r.at>now||now-r.at>=1500)return 0;
        if(rapidSpeed>=2&&now-r.at<330)return 0;
        return r.at+1500;
    }
    uint64_t revisit[FieldCount]={},positionDue=0,destinationDue=0;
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
    template<class Source> void poll(Source& src,uint64_t now,bool minimal=false,bool exportEv=false,
                                     unsigned feeds=ReadingPlan::AllFeeds){
        const char* names[]={"driving.displayRangeElectricVehicle","sensors.SOCBatteryHybrid",
                             "sensors.temperatureExterior","sensors.temperatureInterior","driving.odometer","driving.speedActual",
                             "climate.seatHeatDriver","climate.driverSettings"};
        const double lo[]={0,0,-40,-60,1,0,0,14},hi[]={1000,100,80,90,2000000,250,3,32};
        uint64_t previous=fields[Speed].seq;
        // A missing heartbeat invalidates the held position. It must not
        // turn every speed check into another temperature or GPS read.
        if(!std::isfinite(speed(now)))stationaryFix=0;
        if(!polled||now<polled||now-polled>=1800){
            stationaryFix=positionDue=destinationDue=0;
            memset(revisit,0,sizeof revisit);
        }
        for(int i=0;i<FieldCount;++i){
            if(inputs.enabled&&(i==Reported||i==Odometer||i==Range))continue;
            if((i==Cabin&&!(feeds&ReadingPlan::Interior))||
               ((i==HeatDriver||i==SetDriver)&&!(feeds&ReadingPlan::Heat))){
                fields[i].value=NAN;revisit[i]=0;continue;
            }
            if(minimal&&i!=Speed&&i!=Outside&&!(exportEv&&(i==Reported||i==Range)))continue;
            if(inputs.enabled&&now<revisit[i])continue;
            if(i==Outside||i==Cabin)
                revisit[i]=now+(i==Outside?ReadingPlan::OutdoorPeriod:ReadingPlan::CabinPeriod);
            if(i==SetDriver||i==HeatDriver)revisit[i]=now+680;
            char buf[208]={};uint64_t seq=0;
            bool ok=src.read(names[i],buf,sizeof buf,&seq);
            // One missed cache read must not blank a slow gauge for a
            // full poll period. Retry once soon, retaining the old age.
            // Never hold a missing zero as evidence that we are parked.
            if(ok)missing[i]=0;
            else if(inputs.enabled&&std::isfinite(fields[i].value)&&
                    (i!=Speed||fields[i].value>0)){
                if(!missing[i])missing[i]=now;
                if(now>=missing[i]&&now-missing[i]<550){
                    if(i!=Speed)revisit[i]=now+275;
                    continue;
                }
            }
            if(i==SetDriver){
                auto& f=fields[i];
                if(!ok)f.value=NAN;
                else if(seq!=f.seq||!f.at||!std::isfinite(f.value)){
                    if(seq!=f.seq||!f.at){f.at=now;f.seq=seq;}
                    f.value=desired(buf);
                }
            }else{
                fields[i].receive(ok?buf:nullptr,names[i],lo[i],hi[i],seq,now);
                if(i==HeatDriver&&fields[i].value!=floor(fields[i].value))fields[i].value=NAN;
            }
        }
        if(polled&&previous!=fields[Speed].seq&&std::isfinite(speed(now))){
            rapidSpeed=heartbeat&&now>heartbeat&&now-heartbeat<=220?
                std::min(rapidSpeed+1,3u):0;
            heartbeat=now;
        }else if(!std::isfinite(speed(now)))rapidSpeed=0;
        polled=now;
        if((feeds&ReadingPlan::Altitude)&&speed(now)>=8)altitude.poll(src,now);
        else {altitude.metres=NAN;altitude.due=0;}
        if(!minimal&&inputs.enabled)inputs.forces.observe(fields[Speed]);
        char pos[208]={};uint64_t seq=0;
        if(!minimal&&(feeds&ReadingPlan::Dial)){
            const char* key="driving.speedDisplayed";
            if(src.read(key,pos,sizeof pos,&seq)){
                dial.raw.receive(pos,key,0,250,seq,now);
                dial.observe(fields[Speed],now);
            }
            seq=0;pos[0]=0;
        }else dial.checked=0;
        const bool terrain=(feeds&ReadingPlan::MapHeight)&&speed(now)>=8;
        const bool locate=terrain||(!minimal&&(feeds&ReadingPlan::Location));
        // Clear hidden coordinates, but retain the original sequence and
        // timestamp. A return to Map must not redate an old moving fix.
        if(!locate){gps.receive(nullptr,0,now);positionDue=0;}
        else if(now>=positionDue){
            bool ok=src.read("navigation.GPSPosition",pos,sizeof pos,&seq);
            // A missing file cannot move or refresh the fix. A provider
            // explicitly reporting no fix still clears it immediately.
            if(ok)gps.receive(pos,seq,now);
            else if(!gps.valid(now))gps.receive(nullptr,0,now);
            positionDue=now+(minimal?500:int(ReadingPlan::PositionPeriod));
        }
        if(speed(now)!=0||(locate&&!std::isfinite(gps.lat)))stationaryFix=0;
        else if(gps.valid(now))stationaryFix=gps.at;
        if(minimal)return;
        if(!(feeds&ReadingPlan::Destination)){destination.receive(nullptr,0,now);destinationDue=0;}
        else if(now>=destinationDue){
            seq=0;pos[0]=0;
            bool ok=src.read("navigation.finalDestination",pos,sizeof pos,&seq);
            destination.receive(ok?pos:nullptr,seq,now,"\"finalDestination\"");
            destinationDue=now+950;
        }
    }
};
} // namespace wayline
