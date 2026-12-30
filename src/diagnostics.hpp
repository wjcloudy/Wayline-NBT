#pragma once
#include "model.hpp"
#include "wire.hpp"
#include "nbt/app/diag.hpp"
#include "faults.hpp"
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
    // KOMBI electric range, auxiliary load and mileage. None of these
    // values, or the body switch states, are included in the phone feed.
    uint64_t auxAt=0,odoAt=0,accessAt=0;
    double aux=NAN,rangeKm=NAN,odoKm=NAN;
    double doors[6]={NAN,NAN,NAN,NAN,NAN,NAN};
};
struct BusReadings {
    enum Slot {Level,Voltage,Current,Temperature,Spread,FrontL,FrontR,RearL,RearR,Auxiliary,Mileage,Access,Count};
    static unsigned did(int i){
        const unsigned codes[Count]={0xddbc,0xdd68,0xdd69,0xddc0,0xddbf,0xdc98,0xdc99,0xdc9a,0xdc9b,0xd111,0xd10d,0xdcdd};
        return i>=0&&i<Count?codes[i]:0;
    }
    static uint8_t ecu(int i){return i==Access?0x56:i>=Auxiliary?0x60:i>=FrontL?0x29:0x07;}
    uint64_t stamp[Count]={};
    Sample data;
    double volts=NAN;
    bool accept(int i,const uint8_t* b,size_t n,uint64_t at){
        if(i<0||i>=Count)return false;
        stamp[i]=0;
        if(!b || n<3 || b[0]!=0x62 || Pack::word(b+1)!=did(i))return false;
        if(i==Access){
            // I01 body controller. The four side doors are followed by
            // bonnet and tailgate in the reply. 2 is unavailable.
            if(n!=15)return false;
            const int offset[]={3,4,5,6,8,7};
            bool got=false;
            for(int j=0;j<6;j++){
                unsigned raw=b[offset[j]];
                data.doors[j]=raw<2?double(raw):NAN;
                if(raw<2)got=true;
            }
            if(!got)return false;
        }else if(i==Auxiliary){
            if(n!=15)return false;
            unsigned range=Pack::word(b+3),aux=Pack::word(b+13);
            data.rangeKm=range<=10000?double(range)/10:NAN;
            data.aux=aux<=3000?double(aux)/100:NAN;
            if(!std::isfinite(data.aux)&&!std::isfinite(data.rangeKm))return false;
        }else if(i==Mileage){
            if(n!=11||memcmp(b+3,b+7,4))return false;
            unsigned distance=(unsigned(Pack::word(b+3))<<16)|Pack::word(b+5);
            if(!distance||distance>2000000)return false;
            data.odoKm=distance;
        }else if(i>=FrontL){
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
        if(fresh(Auxiliary,now,24000)){
            s.auxAt=stamp[Auxiliary];s.aux=data.aux;s.rangeKm=data.rangeKm;
        }
        if(fresh(Mileage,now,130000)){s.odoAt=stamp[Mileage];s.odoKm=data.odoKm;}
        if(fresh(Access,now,5500)){
            s.accessAt=stamp[Access];
            for(int j=0;j<6;j++)s.doors[j]=data.doors[j];
        }
        for(int i=FrontL;i<=RearR;i++)if(fresh(i,now,90000)){
            s.tyres[i-FrontL]=data.tyres[i-FrontL];s.any=true;
        }
        s.any=s.any||s.powerAt||s.tempAt||s.levelAt||s.cellAt;
        return s;
    }
};
// Session-only evidence for a missed power sample. Keep the last reason
// after recovery without writing sensor values or a trip log to storage.
struct PowerHealth {
    enum {LostSpeed=9,NoSample=10,NotReady=11};
    uint64_t last=0,issueAt=0,gap=0;
    uint32_t issue=0,gaps=0,via=0;
    void report(uint64_t now,unsigned why,unsigned path){
        issueAt=now;issue=why;via=path;
    }
    void paired(uint64_t now){
        if(last&&now>last+5500){
            gap=now-last;++gaps;
            if(issueAt<last)report(now,NoSample,via);
        }
        last=now;
    }
    bool valid(uint64_t now)const{
        return last<=now&&issueAt<=now&&issue<=NotReady&&via<=2&&gap<=now;
    }
    const char* reason()const{
        using D=nbt::app::Diag;
        switch(issue){
        case D::kTimeout:return "Timeout";
        case D::kBusy:return "Gateway busy";
        case D::kNoRoute:return via==2?"No MOST route":"No gateway";
        case D::kRefused:return "Read refused";
        case D::kNoChannel:return "No channel";
        case D::kMalformed:return "Invalid reply";
        case LostSpeed:return "Speed lost";
        case NoSample:return "No sample";
        case NotReady:return "ECU waiting";
        default:return issue?"Read stopped":"None";
        }
    }
};
// Manager grant and local preference required. One worker and at most
// one pending request. No session changes, keepalive or discovery.
class Monitor {
public:
    Monitor(){pthread_mutex_init(&lock_,nullptr);}
    ~Monitor(){stop();pthread_mutex_destroy(&lock_);}
    bool init(){available_=bus_.init();return available_;}
    bool available()const{return available_;}
    bool active()const{return enabled_;}
    void foregroundRate(unsigned rate,uint64_t until,bool body=false){
        pthread_mutex_lock(&lock_);
        rate_=rate<=2?rate:0;
        rateUntil_=until;bodyView_=body;
        pthread_mutex_unlock(&lock_);
    }
    void pause(uint64_t lostSpeedAt=0);
    bool start();
    void stop();
    bool readFaults(unsigned ticket,int unit,uint64_t parkedUntil);
    void stationaryUntil(uint64_t until){
        pthread_mutex_lock(&lock_);parkedUntil_=until;pthread_mutex_unlock(&lock_);
    }
    FaultResult faultSnapshot(){
        pthread_mutex_lock(&lock_);FaultResult r=lastScan_;pthread_mutex_unlock(&lock_);return r;
    }
    Sample snapshot(uint64_t now,int* status,PowerHealth* health=nullptr){
        pthread_mutex_lock(&lock_);
        Sample s=enabled_?readings_.view(now):Sample();
        if(health)*health=health_;
        *status=!s.powerAt&&powerStatus_!=Bus::kOk?powerStatus_:status_;
        pthread_mutex_unlock(&lock_);return s;
    }
private:
    using Bus=nbt::app::Diag;
    Bus bus_;
    BusReadings readings_;
    PowerHealth health_;
    pthread_t thread_{};
    pthread_mutex_t lock_;
    bool available_=false,running_=false,stop_=false,enabled_=false,bodyView_=false;
    uint64_t rateUntil_=0;
    unsigned rate_=0;
    unsigned generation_=0;
    int status_=Bus::kNoChannel,powerStatus_=Bus::kOk;
    FaultResult lastScan_;
    unsigned codeTicket_=0;
    int codeUnit_=0;
    uint64_t parkedUntil_=0;
    bool readOne();
    bool stopped();
    bool waitMs(int delay);
    static void* entry(void* arg){static_cast<Monitor*>(arg)->loop();return nullptr;}
    void loop();
};
}
