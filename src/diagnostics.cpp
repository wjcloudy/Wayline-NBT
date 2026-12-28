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
void Monitor::loop(){
    using R=BusReadings;
    const int interval[R::Count]={3500,1800,1800,10000,7500,30000,30000,30000,30000};
    uint64_t due[R::Count]={};
    int failures=0;
    unsigned generation=0;
    while(!stopped()){
        pthread_mutex_lock(&lock_);
        bool enabled=enabled_;
        unsigned next=generation_;
        pthread_mutex_unlock(&lock_);
        if(!enabled){waitMs(100);continue;}
        if(next!=generation){
            generation=next;failures=0;memset(due,0,sizeof due);
        }
        uint64_t now=monotonic_ms();
        int i=-1;
        for(int k=0;k<R::Count;++k){
            if(k==R::Current || due[k]>now)continue;
            if(i<0||due[k]<due[i])i=k;
        }
        if(i<0){waitMs(100);continue;}
        // Voltage and current are one sample. No unrelated requests in between.
        for(int j=i;j<=i+(i==R::Voltage?1:0);++j){
            pthread_mutex_lock(&lock_);
            bool send=enabled_&&!stop_&&generation==generation_;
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
            due[i]=now+(ok?interval[i]:60000);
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
