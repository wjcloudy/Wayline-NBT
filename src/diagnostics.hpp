#pragma once
#include "model.hpp"
#include "wire.hpp"
#include "nbt/app/diag.hpp"
#include <pthread.h>

namespace wayline {
struct Tyre {
    double bar=NAN, degrees=NAN;
    bool decode(const uint8_t* p,size_t n,unsigned wheel){
        *this=Tyre();
        if(!p || wheel>3 || n!=32 || p[0]!=0x62||p[1]!=0xdc||p[2]!=0x98+wheel)return false;
        const uint8_t* d=p+3;
        // DSC DC98..DC9B on the I01. Confirm the wheel returned, discard the
        // sensor ID. The 6.30 bar / 127 C no-reading pair is not a measurement.
        if(d[4]!=wheel)return false;
        int mb=le16(d+5), t=d[7]<128?d[7]:int(d[7])-256;
        if(mb>=0 && mb<6300 && (mb||t!=0))bar=mb*.001;
        if(t>=-50&&t<=120 && (mb||t!=0))degrees=t;
        return std::isfinite(bar)||std::isfinite(degrees);
    }
};

struct Sample {
    Pack pack;
    Tyre tyres[4];
    uint64_t powerAt=0,tempAt=0,levelAt=0,cellAt=0;
    bool any=false;
};
struct BusReadings {
    enum Slot {Level,Voltage,Current,Temperature,Spread,FrontL,FrontR,RearL,RearR,Count};
    static unsigned did(int i){
        const unsigned codes[Count]={0xddbc,0xdd68,0xdd69,0xddc0,0xddbf,0xdc98,0xdc99,0xdc9a,0xdc9b};
        return i>=0&&i<Count?codes[i]:0;
    }
    static uint8_t ecu(int i){return i>=FrontL?0x29:0x07;}
    uint64_t stamp[Count]={};
    Sample data;
    double volts=NAN;
    bool accept(int i,const uint8_t* b,size_t n,uint64_t at){
        if(i<0||i>=Count)return false;
        stamp[i]=0;
        if(!b || n<3 || b[0]!=0x62 || Pack::word(b+1)!=did(i))return false;
        if(i>=FrontL){
            if(!data.tyres[i-FrontL].decode(b,n,i-FrontL))return false;
        }else{
            Pack tmp;
            if(!tmp.read(b,n))return false;
            switch(i){
            case Level:data.pack.soc=tmp.soc;break;
            case Voltage:volts=tmp.volts;break;
            case Current:
                if(!stamp[Voltage]||at<stamp[Voltage]||at-stamp[Voltage]>2000)return false;
                data.pack.volts=volts;data.pack.amps=tmp.amps;
                stamp[Voltage]=0; // Never reuse a voltage in another pair.
                break;
            case Temperature:
                data.pack.low=tmp.low;data.pack.high=tmp.high;data.pack.temp=tmp.temp;break;
            case Spread:data.pack.minMv=tmp.minMv;data.pack.maxMv=tmp.maxMv;break;
            }
        }
        stamp[i]=at;return true;
    }
    bool fresh(int i,uint64_t now,uint64_t limit)const{
        return stamp[i]&&now>=stamp[i] && now-stamp[i]<limit;
    }
    Sample view(uint64_t now)const{
        Sample s;
        if(fresh(Current,now,6000)){
            s.powerAt=stamp[Current];s.pack.amps=data.pack.amps;s.pack.volts=data.pack.volts;
        }
        if(fresh(Level,now,15000)){
            s.levelAt=stamp[Level];s.pack.soc=data.pack.soc;
        }
        if(fresh(Spread,now,25000)){
            s.cellAt=stamp[Spread];s.pack.minMv=data.pack.minMv;s.pack.maxMv=data.pack.maxMv;
        }
        if(fresh(Temperature,now,30000)){
            s.tempAt=stamp[Temperature];s.pack.low=data.pack.low;
            s.pack.high=data.pack.high;s.pack.temp=data.pack.temp;
        }
        for(int i=FrontL;i<Count;i++)if(fresh(i,now,90000)){
            s.tyres[i-FrontL]=data.tyres[i-FrontL];s.any=true;
        }
        s.any=s.any||s.powerAt||s.tempAt||s.levelAt||s.cellAt;
        return s;
    }
};
// Start only on explicit consent for the current launch. One worker, one
// pending request at a time. No session changes, keepalive or discovery.
class Monitor {
public:
    Monitor(){pthread_mutex_init(&lock_,nullptr);}
    ~Monitor(){stop();pthread_mutex_destroy(&lock_);}
    bool init(){available_=bus_.init();return available_;}
    bool available()const{return available_;}
    bool active()const{return enabled_;}
    void pause();
    bool start();
    void stop();
    Sample snapshot(uint64_t now,int* status){
        pthread_mutex_lock(&lock_);
        Sample s=enabled_?readings_.view(now):Sample();
        *status=status_;
        pthread_mutex_unlock(&lock_);return s;
    }
private:
    using Bus=nbt::app::Diag;
    Bus bus_;
    BusReadings readings_;
    pthread_t thread_{};
    pthread_mutex_t lock_;
    bool available_=false,running_=false,stop_=false,enabled_=false;
    unsigned generation_=0;
    int status_=Bus::kNoChannel;
    bool stopped();
    bool waitMs(int delay);
    static void* entry(void* arg){static_cast<Monitor*>(arg)->loop();return nullptr;}
    void loop();
};
}
