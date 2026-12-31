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
    readings_=BusReadings();status_=powerStatus_=Bus::kOk;enabled_=true;++generation_;
    pthread_mutex_unlock(&lock_);
    return true;
}
void Monitor::pause(uint64_t lostSpeedAt){
    // Diag::cancel is terminal. Pause discards an in-flight response and
    // lets the worker sleep, preserving the SDK's monotonically increasing IDs.
    pthread_mutex_lock(&lock_);
    if(lostSpeedAt)health_.report(lostSpeedAt,PowerHealth::LostSpeed,0);
    else health_={};
    enabled_=false;++generation_;readings_=BusReadings();
    codeTicket_=0;speedUntil_=parkedUntil_=rateUntil_=0;rate_=0;lastScan_=FaultResult();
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
    uint64_t due[R::Count]={},quietUntil=0,normalUntil=0;
    unsigned consecutive=0,misses[R::Count]={};
    unsigned generation=0;
    uint64_t lastPair=0;
    // Some SME versions accept two identifiers in a single read. Only
    // try this on Live. A rejected pair falls back for this worker lifetime.
    bool tryCombined=true,trySpeed=true;
    unsigned powerLatency=0;
    while(!stopped()){
        pthread_mutex_lock(&lock_);
        bool enabled=enabled_;
        unsigned next=generation_;
        const bool view=monotonic_ms()<rateUntil_;
        unsigned rate=view?rate_:0;
        const unsigned panels=background_|(view?panels_:0);
        const uint64_t speedWindow=speedUntil_;
        pthread_mutex_unlock(&lock_);
        if(!enabled){waitMs(100);continue;}
        // The same worker serialises manual reads with paired telemetry.
        // Only check between complete readings, never between volts/amps.
        if(readOne()){if(!waitMs(180))return;continue;}
        if(next!=generation){
            generation=next;consecutive=0;lastPair=quietUntil=normalUntil=0;
            memset(due,0,sizeof due);memset(misses,0,sizeof misses);
        }
        uint64_t now=monotonic_ms();
        if(now<quietUntil){waitMs(int(std::min<uint64_t>(100,quietUntil-now)));continue;}
        if(now<normalUntil)rate=0;
        // Respond promptly to an instrument change, but never shorten a
        // failed request's backoff or the quiet time for another tester.
        const bool together=rate==2&&tryCombined;
        if(lastPair&&!misses[R::Voltage])due[R::Voltage]=lastPair+(together?
            R::powerPeriod(rate,true):R::interval(R::Voltage,rate));
        int i=-1;
        for(int k=0;k<R::Count;++k){
            if(k==R::Current||k==R::RoadVelocity||due[k]>now||!R::wanted(k,panels))continue;
            // A group of slow tyre responses must not starve power.
            if(k==R::Voltage){i=k;break;}
            if(i<0||due[k]<due[i])i=k;
        }
        // A slow sensor may use a gap between pairs. Don't start one
        // immediately before power is due. Very late readings still get
        // a slot even when this car replies slowly.
        if(rate==2&&i>=0&&i!=R::Voltage&&now+R::LiveSpacing>due[R::Voltage]&&
           due[i]&&now<due[i]+1700)i=-1;
        if(i<0&&rate==2&&trySpeed&&!misses[R::Voltage]&&
           R::wanted(R::RoadVelocity,panels)&&due[R::RoadVelocity]<=now&&
           R::spareSpeedSlot(now,due[R::Voltage],lastPair,powerLatency,speedWindow))
            i=R::RoadVelocity;
        if(i<0){
            uint64_t delay=due[R::Voltage]>now?due[R::Voltage]-now:1;
            waitMs(int(std::min<uint64_t>(rate?16:90,delay)));continue;
        }
        // Voltage and current are one sample. No unrelated requests in between.
        const bool joint=together&&i==R::Voltage;
        for(int j=i;j<=i+(i==R::Voltage&&!joint?1:0);++j){
            pthread_mutex_lock(&lock_);
            bool send=enabled_&&!stop_&&generation==generation_&&
                      (j!=R::RoadVelocity||(rate_==2&&speedUntil_>monotonic_ms()))&&
                      R::wanted(j,background_|(monotonic_ms()<rateUntil_?panels_:0));
            pthread_mutex_unlock(&lock_);
            if(!send)break;
            unsigned did=R::did(j);
            const uint8_t request[]={0x22,uint8_t(did>>8),uint8_t(did),0xdd,0x69};
            uint8_t reply[96]={};size_t n=0;
            const uint64_t sent=monotonic_ms();
            Bus::Status rc=bus_.request(R::ecu(j),request,joint?sizeof request:3,reply,sizeof reply,&n,800);
            if(stopped()||rc==Bus::kCancelled)return;
            now=monotonic_ms();
            pthread_mutex_lock(&lock_);
            if(!enabled_||generation!=generation_){pthread_mutex_unlock(&lock_);break;}
            // Transport failures are not measurements. Retain the previous
            // independent stamps only until their own freshness limits. Never
            // combine a current reading with a voltage from a failed pair.
            const bool ok=rc==Bus::kOk&&(joint?readings_.acceptPair(reply,n,now):readings_.accept(j,reply,n,now));
            const bool waiting=rc==Bus::kOk&&BusReadings::waiting(reply,n);
            const bool noUnit=rc==Bus::kNoRoute&&bus_.last_via()==Bus::kViaMost;
            const bool busy=rc==Bus::kBusy||(rc==Bus::kNoRoute&&!noUnit);
            if(!ok&&i==R::Voltage)readings_.stamp[R::Voltage]=0;
            status_=ok?int(Bus::kOk):waiting?int(Bus::kBusy):
                    rc==Bus::kOk?int(Bus::kMalformed):int(rc);
            if(ok&&(joint||j==R::Current))health_.paired(now,joint);
            if(!ok&&(i==R::Voltage||busy||rc==Bus::kNoChannel))
                health_.report(now,waiting?unsigned(PowerHealth::NotReady):unsigned(status_),bus_.last_via());
            if(i==R::Voltage&&(!ok||joint||j==R::Current))powerStatus_=status_;
            if(rc==Bus::kNoChannel)readings_=BusReadings();
            pthread_mutex_unlock(&lock_);
            // A missed read used to cost a minute, with a global sleep on
            // any busy response. Yield to competing testers and progressively
            // slow repeated failures. Unsupported signals still get a minute.
            const bool transient=busy||rc==Bus::kTimeout||waiting;
            if(j==R::RoadVelocity&&!ok&&!transient&&rc!=Bus::kNoChannel)
                trySpeed=false; // An unsupported optional read need not be probed every minute.
            if(rc==Bus::kNoChannel){
                // The channel is provided by Manager. No alternate transport.
                quietUntil=now+30000;due[i]=quietUntil;break;
            }
            if(joint&&!ok){
                tryCombined=false;
                // Malformed/partial response or an unsupported identifier
                // combination. Honour busy and timeout backoffs as usual.
                if(!transient&&(rc==Bus::kOk||rc==Bus::kMalformed)){
                    due[i]=now+R::LiveSpacing;lastPair=0;break;
                }
            }
            if(!ok){
                unsigned missesHere=std::min(5u,misses[i]+1);misses[i]=missesHere;
                // A one-off timeout should not cost another complete tyre
                // or temperature cycle. Repeated failures still back off.
                int retry=transient?std::max(std::min(R::interval(i),4000),int(1800u<<(missesHere-1))):60000;
                due[i]=now+retry;
                if(transient){
                    consecutive=std::min(5u,consecutive+1);
                    normalUntil=now+12000;
                    if(busy||consecutive>=3)
                        quietUntil=now+std::min(30000u,2000u<<(consecutive-1));
                }else consecutive=0;
                break;
            }
            consecutive=0;
            if(joint||j!=R::Voltage)misses[i]=0;
            if(joint||j==R::Current){
                lastPair=now;
                powerLatency=unsigned(std::min<uint64_t>(800,now-sent));
            }
            // All waits start after the reply, even on a slow gateway.
            due[i]=now+R::interval(i,rate);
            // A quick SME reply cannot guarantee a quick KOMBI reply.
            // Let power recover if the optional check takes too long.
            if(j==R::RoadVelocity&&now-sent>58)due[i]=now+10000;
            if(j==R::Voltage&&!joint&&!waitMs(R::PairGap))return;
        }
        if(!waitMs(rate==2?R::LiveSpacing:R::IdleSpacing))return;
    }
}
}
