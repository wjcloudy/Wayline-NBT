#pragma once
#include "model.hpp"
#include "reading_plan.hpp"
#include "wire.hpp"
#include "nbt/app/diag.hpp"
#include "nbt/app/clock.hpp"
#include "faults.hpp"
#include <pthread.h>

namespace wayline {
struct Tyre {
    static constexpr unsigned Lifetime=90000;
    double bar=NAN, degrees=NAN, setBar=NAN, months=NAN;
    uint64_t readAt=0; // When DSC replied, not when the TPMS radio last transmitted.
    bool fresh(uint64_t now)const{return readAt&&now>=readAt&&now-readAt<Lifetime;}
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
        // DSC's saved reference and sensor estimate are informational.
        // They are not recommended pressures or a low-pressure test.
        unsigned saved=le16(d+8),battery=le16(d+15);
        if(saved>=500&&saved<6300)setBar=.001*saved;
        if(battery<=180)months=battery;
        return std::isfinite(bar)||std::isfinite(degrees);
    }
};

struct Sample {
    Pack pack;
    Tyre tyres[4];
    // Foreground-only fields. Never exported in EV1 or learned as traction power.
    struct DriveSensors {
        uint64_t shaftAt=0,motorAt=0,inverterAt=0,chargerAt=0,healthAt=0;
        double rpm=NAN,torque=NAN,request=NAN;
        uint64_t speedAt=0;
        double speedKph=NAN;
        // Speed used for access checks, trip totals and training always
        // remains the independent CDS speed. D107 can only refine the dial.
        bool speedAgrees(uint64_t now,double cds,uint64_t cdsAt)const{
            return speedAt&&speedAt<=now&&now-speedAt<720&&speedKph>0&&
                cdsAt&&cdsAt<=now&&now-cdsAt<1500&&cds>0&&
                (cdsAt<=speedAt||cdsAt-speedAt<150)&&fabs(speedKph-cds)<8;
        }
        double motor[2]={NAN,NAN},phases[3]={NAN,NAN,NAN},converter=NAN;
        double supply=NAN,ac[3]={NAN,NAN,NAN},soh=NAN;
        static double hottest(const double* a,int n){
            double h=NAN;
            for(int i=0;i<n;i++)if(std::isfinite(a[i])&&(!std::isfinite(h)||a[i]>h))h=a[i];
            return h;
        }
        double hotMotor()const{return hottest(motor,2);}
        double hotInverter()const{return hottest(phases,3);}
        bool valid(uint64_t now)const{
            auto validAt=[now](uint64_t at,double v,double low,double high){
                return at<=now&&(std::isnan(v)||(at&&std::isfinite(v)&&v>=low&&v<=high));
            };
            for(double v:motor)if(!validAt(motorAt,v,-60,225))return false;
            for(double v:phases)if(!validAt(inverterAt,v,-60,225))return false;
            for(double v:ac)if(!validAt(chargerAt,v,0,300))return false;
            return validAt(speedAt,speedKph,0,250)&&
                   validAt(shaftAt,rpm,-5000,16000)&&validAt(shaftAt,torque,-450,450)&&
                   validAt(shaftAt,request,-450,450)&&validAt(inverterAt,converter,-60,225)&&
                   validAt(chargerAt,supply,5,20)&&validAt(healthAt,soh,1,100);
        }
        void expire(uint64_t now){
            auto stale=[now](uint64_t& at,unsigned limit){
                if(at&&at<=now&&now-at<limit)return false;
                at=0;return true;
            };
            if(stale(speedAt,720))speedKph=NAN;
            if(stale(shaftAt,3500))rpm=torque=request=NAN;
            if(stale(motorAt,25000))motor[0]=motor[1]=NAN;
            if(stale(inverterAt,30000))phases[0]=phases[1]=phases[2]=converter=NAN;
            if(stale(chargerAt,20000))supply=ac[0]=ac[1]=ac[2]=NAN;
            if(stale(healthAt,180000))soh=NAN;
        }
    } drive;
    uint64_t powerAt=0,tempAt=0,levelAt=0,cellAt=0;
    bool any=false;
    // KOMBI electric range is eligible for the existing opt-in EV1 range field.
    // Auxiliary load, mileage and body switches stay on the head unit.
    uint64_t auxAt=0,odoAt=0,accessAt=0;
    double aux=NAN,rangeKm=NAN,odoKm=NAN;
    double doors[6]={NAN,NAN,NAN,NAN,NAN,NAN};
};
struct BusReadings:ReadingPlan {
    static unsigned did(int i){
        const unsigned codes[Count]={0xddbc,0xdd68,0xdd69,0xddc0,0xddbf,0xdc98,0xdc99,0xdc9a,0xdc9b,0xd111,0xd10d,0xdcdd,
                                     0xdea7,0xdea6,0xde8c,0xde86,0x6335,0xd107};
        return i>=0&&i<Count?codes[i]:0;
    }
    static uint8_t ecu(int i){
        if(i==RoadVelocity)return 0x60;
        if(i==Health)return 0x07;
        if(i==Supply)return 0x15;
        if(i>=Shaft)return 0x1a;
        return i==Access?0x56:i>=Auxiliary?0x60:i>=FrontL?0x29:0x07;
    }
    static double bounded(double v,double lo,double hi){
        return v>=lo&&v<=hi?v:NAN;
    }
    static int signedPair(const uint8_t* b){
        int x=Pack::word(b);return x>32767?x-65536:x;
    }
    static double winding(const uint8_t* b){
        return bounded(signedPair(b)*39./2500,-60,225);
    }
    uint64_t stamp[Count]={};
    Sample data;
    double volts=NAN;
    static bool waiting(const uint8_t* b,size_t n){
        return b&&n==3&&b[0]==0x7f&&b[1]==0x22&&(b[2]==0x21||b[2]==0x22||b[2]==0x78);
    }
    bool acceptPair(const uint8_t* b,size_t n,uint64_t at){
        // One UDS ReadDataByIdentifier response, both identifiers in the
        // requested order. Commit only after both values pass the same
        // length, sign and range checks as separate replies.
        stamp[Voltage]=0;
        if(!b||n!=11||b[0]!=0x62||Pack::word(b+1)!=did(Voltage)||Pack::word(b+5)!=did(Current))return false;
        const uint8_t current[]={0x62,b[5],b[6],b[7],b[8],b[9],b[10]};
        Pack p;
        if(!p.read(b,5)||!p.read(current,sizeof current))return false;
        data.pack.volts=p.volts;data.pack.amps=p.amps;stamp[Current]=at;
        return true;
    }
    bool accept(int i,const uint8_t* b,size_t n,uint64_t at){
        if(i<0||i>=Count)return false;
        // Pending, busy and conditions-not-met carry no new measurement.
        // Never refresh its age, nor reuse a half-completed power pair.
        if(waiting(b,n)){
            if(i==Voltage||i==Current)stamp[Voltage]=0;
            return false;
        }
        stamp[i]=0;
        if(!b || n<3 || b[0]!=0x62 || Pack::word(b+1)!=did(i))return false;
        const uint8_t* d=b+3;
        auto& motor=data.drive;
        if(i==RoadVelocity){
            if(n!=5||Pack::word(d)>2500)return false;
            motor.speedKph=Pack::word(d)/10.;
        }else if(i==Shaft){
            if(n!=10||Pack::word(d)==65535)return false;
            motor.rpm=bounded(.5*Pack::word(d)-5000,-5000,16000);
            if(!std::isfinite(motor.rpm))return false;
            motor.torque=bounded(.5*signedPair(d+2),-450,450);
            motor.request=bounded(.5*signedPair(d+4),-450,450);
        }else if(i==Motor){
            if(n!=7||(Pack::word(d)==65535&&Pack::word(d+2)==65535))return false;
            for(int j=0;j<2;j++)motor.motor[j]=winding(d+2*j);
            if(!std::isfinite(motor.hotMotor()))return false;
        }else if(i==Inverter){
            if(n!=33||(Pack::word(d)==65535&&Pack::word(d+2)==65535&&Pack::word(d+4)==65535))return false;
            for(int j=0;j<3;j++)motor.phases[j]=winding(d+2*j);
            motor.converter=winding(d+8);
            if(!std::isfinite(motor.hotInverter())&&!std::isfinite(motor.converter))return false;
        }else if(i==Supply){
            if(n!=15)return false;
            motor.supply=bounded(d[6]/10.,5,20);
            motor.ac[0]=bounded(Pack::word(d),0,300);
            motor.ac[1]=bounded(Pack::word(d+8),0,300);
            motor.ac[2]=bounded(Pack::word(d+10),0,300);
            if(!std::isfinite(motor.supply)&&!std::isfinite(motor.ac[0]))return false;
        }else if(i==Health){
            if(n!=7||d[3]<1||d[3]>100)return false;
            motor.soh=d[3];
        }else if(i==Access){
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
        s.drive=data.drive;
        s.drive.speedAt=stamp[RoadVelocity];
        s.drive.shaftAt=stamp[Shaft];s.drive.motorAt=stamp[Motor];s.drive.inverterAt=stamp[Inverter];
        s.drive.chargerAt=stamp[Supply];s.drive.healthAt=stamp[Health];
        s.drive.expire(now);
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
        for(int i=FrontL;i<=RearR;i++)if(fresh(i,now,Tyre::Lifetime)){
            Tyre& wheel=s.tyres[i-FrontL];
            wheel=data.tyres[i-FrontL];wheel.readAt=stamp[i];s.any=true;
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
    uint32_t issue=0,gaps=0,via=0,combined=0;
    void report(uint64_t now,unsigned why,unsigned path){
        issueAt=now;issue=why;via=path;
    }
    void paired(uint64_t now,bool together=false){
        combined=together;
        if(last&&now>last+5500){
            gap=now-last;++gaps;
            if(issueAt<last)report(now,NoSample,via);
        }
        last=now;
    }
    bool valid(uint64_t now)const{
        return last<=now&&issueAt<=now&&issue<=NotReady&&via<=2&&combined<=1&&gap<=now;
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
    void backgroundReads(bool learning,bool charging,bool sharing,uint64_t speedWindow=0){
        pthread_mutex_lock(&lock_);
        background_=ReadingPlan::ongoing(learning,charging,sharing);
        speedUntil_=speedWindow;
        pthread_mutex_unlock(&lock_);
    }
    void foregroundRate(unsigned rate,uint64_t until,unsigned panels=0){
        pthread_mutex_lock(&lock_);
        rate_=rate<=2?rate:0;
        rateUntil_=until;panels_=panels&BusReadings::Mask;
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
    Sample snapshot(uint64_t& now,int* status,PowerHealth* health=nullptr){
        pthread_mutex_lock(&lock_);
        // A reply can land during an earlier CDS read. Take the frame
        // timestamp under the same lock as the snapshot, including its age.
        if(enabled_)now=nbt::app::monotonic_ms();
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
    bool available_=false,running_=false,stop_=false,enabled_=false;
    unsigned panels_=0,background_=0;
    uint64_t rateUntil_=0,speedUntil_=0;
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
