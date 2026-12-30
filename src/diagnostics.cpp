#include "diagnostics.hpp"
#include <poll.h>
#include "nbt/app/clock.hpp"
namespace wayline {
using nbt::app::monotonic_ms;
bool Monitor::start(){
    if(!available_||stop_)return false;
    if(enabled_)return true;
    if(!running_){
        if(pthread_create(&thread_,nullptr,entry,this)!=0)return false;
        running_=true;
    }
    pthread_mutex_lock(&lock_);
    readings_=BusReadings();status_=Bus::kOk;enabled_=true;++generation_;
    pthread_mutex_unlock(&lock_);
    return true;
}
void Monitor::pause(){
    // Diag::cancel is terminal. Pause discards an in-flight response and
    // lets the worker sleep, preserving the SDK's monotonically increasing IDs.
    pthread_mutex_lock(&lock_);
    enabled_=false;++generation_;readings_=BusReadings();
    codeTicket_=0;parkedUntil_=rateUntil_=0;rate_=0;lastScan_=FaultResult();
    pthread_mutex_unlock(&lock_);
}
void Monitor::stop(){
    if(!running_)return;
    pthread_mutex_lock(&lock_);stop_=true;enabled_=false;pthread_mutex_unlock(&lock_);
    bus_.cancel();
    pthread_join(thread_,nullptr);
    running_=false;readings_=BusReadings();
}
bool Monitor::stopped(){
    pthread_mutex_lock(&lock_);bool s=stop_;pthread_mutex_unlock(&lock_);return s;
}
bool Monitor::waitMs(int delay){
    for(int n=0;n<delay;n+=50){
        if(stopped())return false;
        poll(nullptr,0,std::min(50,delay-n));
    }
    return !stopped();
}
bool Monitor::readFaults(unsigned ticket,int unit,uint64_t until){
    if(!ticket||unit<0||unit>=unitCount||until<=monotonic_ms())return false;
    pthread_mutex_lock(&lock_);
    bool ok=running_&&enabled_&&!stop_&&!codeTicket_;
    if(ok){codeTicket_=ticket;codeUnit_=unit;parkedUntil_=until;}
    pthread_mutex_unlock(&lock_);
    return ok;
}
bool Monitor::readOne(){
    pthread_mutex_lock(&lock_);
    if(!enabled_||stop_||!codeTicket_){pthread_mutex_unlock(&lock_);return false;}
    unsigned ticket=codeTicket_,generation=generation_;
    int unit=codeUnit_;
    bool parked=monotonic_ms()<parkedUntil_;
    pthread_mutex_unlock(&lock_);
    FaultResult output;
    if(parked){
        // UDS ReadDTCInformation, by status mask. One explicit request per
        // unit. No clearing, programming, session changes or vehicle writes.
        const uint8_t query[]={0x19,0x02,0x0d};
        uint8_t bytes[4090];size_t length=0;
        auto rc=bus_.request(units[unit].address,query,sizeof query,bytes,sizeof bytes,&length,1800);
        if(rc==Bus::kOk&&!output.decode(bytes,length)){
            output=FaultResult();rc=Bus::kMalformed;
        }
        output.status=uint8_t(rc);output.via=uint8_t(bus_.last_via());
    }else output.status=Bus::kNotParked;
    output.ticket=ticket;output.unit=uint8_t(unit);output.at=monotonic_ms();
    pthread_mutex_lock(&lock_);
    if(generation==generation_&&ticket==codeTicket_){
        codeTicket_=0;lastScan_=output;
    }
    pthread_mutex_unlock(&lock_);
    return true;
}
void Monitor::loop(){
    using R=BusReadings;
    const int interval[R::Count]={3500,1800,1800,10000,7500,30000,30000,30000,30000,10000,60000,2300};
    uint64_t due[R::Count]={};
    int failures=0;
    unsigned generation=0;
    while(!stopped()){
        pthread_mutex_lock(&lock_);
        bool enabled=enabled_;
        unsigned next=generation_;
        const bool view=monotonic_ms()<rateUntil_;
        unsigned rate=view?rate_:0;
        const bool body=view&&bodyView_;
        pthread_mutex_unlock(&lock_);
        if(!enabled){waitMs(100);continue;}
        // The same worker serialises manual reads with paired telemetry.
        // Only check between complete readings, never between volts/amps.
        if(readOne()){if(!waitMs(180))return;continue;}
        if(next!=generation){
            generation=next;failures=0;memset(due,0,sizeof due);
        }
        uint64_t now=monotonic_ms();
        int i=-1;
        for(int k=0;k<R::Count;++k){
            if(k==R::Current||due[k]>now||(k==R::Access&&!body))continue;
            if(i<0||due[k]<due[i])i=k;
        }
        if(i<0){waitMs(rate?25:100);continue;}
        // Voltage and current are one sample. No unrelated requests in between.
        for(int j=i;j<=i+(i==R::Voltage?1:0);++j){
            pthread_mutex_lock(&lock_);
            bool send=enabled_&&!stop_&&generation==generation_&&
                      (j!=R::Access||(bodyView_&&monotonic_ms()<rateUntil_));
            pthread_mutex_unlock(&lock_);
            if(!send)break;
            unsigned did=R::did(j);
            const uint8_t request[]={0x22,uint8_t(did>>8),uint8_t(did)};
            uint8_t reply[96]={};size_t n=0;
            Bus::Status rc=bus_.request(R::ecu(j),request,sizeof request,reply,sizeof reply,&n,800);
            if(stopped()||rc==Bus::kCancelled)return;
            now=monotonic_ms();
            pthread_mutex_lock(&lock_);
            if(!enabled_||generation!=generation_){pthread_mutex_unlock(&lock_);break;}
            bool ok=readings_.accept(j,rc==Bus::kOk?reply:nullptr,n,now);
            if(!ok && j==R::Voltage)readings_.stamp[R::Current]=0;
            status_=ok?int(Bus::kOk):rc==Bus::kOk?int(Bus::kMalformed):int(rc);
            bool offline=rc==Bus::kNoChannel||rc==Bus::kNoRoute||rc==Bus::kBusy;
            if(rc==Bus::kTimeout)++failures;
            else if(rc==Bus::kOk)failures=0;
            if(offline||failures>=3)readings_=BusReadings();
            pthread_mutex_unlock(&lock_);
            // A single pair stays serial. Leave the existing 80 ms gap
            // between requests and the 220 ms quiet period after each pair.
            // Never accelerate tyre or cell diagnostics, timeouts or retries.
            int delay=i==R::Voltage&&rate?(rate==1?875:410):interval[i];
            due[i]=now+(ok?delay:60000);
            if(rc==Bus::kNoChannel)return;
            if(!ok){
                // Unsupported identifiers and unavailable gateways get a quiet
                // interval. Never try a different ECU or another service.
                if(offline||failures>=3){if(!waitMs(30000))return;failures=0;}
                break;
            }
            if(j==R::Voltage && !waitMs(80))return;
        }
        if(!waitMs(220))return;
    }
}
}
