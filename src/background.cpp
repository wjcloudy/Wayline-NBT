#include "background.hpp"
#include "nbt/app/car_data.hpp"
#include "nbt/app/clock.hpp"
#include <poll.h>
#include <cstdlib>

namespace wayline {
namespace bridge {
using namespace nbt::app;
namespace {
constexpr const char *request="view.wlb",*snapshot="readings.wlb",*trace="session.wlb";
// This override uses the existing private record so any explicit Off in
// 0.5.5 survives an update. Companion and Files cannot write it.
constexpr const char *permission="learn-local.wlb";
constexpr uint32_t allowed=0x314c5752u;
// Only an identifier for a single local service or viewer lifetime, no key.
uint64_t identity(){return ((monotonic_ms()+1)*0x9e3779b1ULL)^uint64_t(utcNow());}
bool pointsOK(const ReadingPoint* p,unsigned count,uint64_t now,bool drive=false){
    for(unsigned i=0;i<count;i++)
        if(!p[i].time||p[i].time>now||(i&&p[i-1].time>=p[i].time)||
           !std::isfinite(p[i].kw)||(drive?fabs(p[i].kw)>270:(p[i].kw<0||p[i].kw>66))||
           (!std::isnan(p[i].deg)&&(!std::isfinite(p[i].deg)||p[i].deg< -60||p[i].deg>120)))return false;
    return true;
}
// A single catch-up snapshot on viewer connection. Later packets only carry
// eight recent points. The screen times out instead of replaying an old file.
struct Catchup {
    uint64_t instance,viewer;
    uint32_t generation,count,recent,reserved;
    // A charge trace followed by up to two minutes of signed battery power.
    // Only sent once on return. Background data stays in service RAM.
    ReadingPoint points[16000+320];
};
constexpr size_t header=offsetof(Catchup,points);
bool writeTrace(const char* dir,const Reply& r,const Sessions& log){
    if(!log.trace.count&&!log.recent.count)return true;
    size_t bytes=header+size_t(log.trace.count+log.recent.count)*sizeof(ReadingPoint);
    uint8_t* buffer=static_cast<uint8_t*>(calloc(1,bytes+8));
    if(!buffer)return false;
    auto* p=reinterpret_cast<Catchup*>(buffer+8);
    p->instance=r.instance;p->viewer=r.viewer;p->generation=r.history;p->count=log.trace.count;
    for(unsigned i=0;i<p->count;++i)p->points[i]=log.trace[i];
    p->recent=log.recent.count;
    for(unsigned i=0;i<p->recent;++i)p->points[p->count+i]=log.recent[i];
    memcpy(buffer,"WLC3",4);
    uint32_t sum=crc(buffer+8,bytes);
    memcpy(buffer+4,&sum,4);
    bool ok=storeFile(dir,trace,buffer,bytes+8);
    free(buffer);return ok;
}
void readTrace(const char* dir,const Reply& r,Sessions& log){
    uint8_t* buffer=static_cast<uint8_t*>(malloc(sizeof(Catchup)+8));
    if(!buffer)return;
    size_t n=readFile(dir,trace,buffer,sizeof(Catchup)+8);
    auto* p=reinterpret_cast<Catchup*>(buffer+8);
    if(n>header+8&&!memcmp(buffer,"WLC3",4)&&le32(buffer+4)==crc(buffer+8,n-8)&&
       p->instance==r.instance&&p->viewer==r.viewer&&p->generation==r.history&&p->count<=16000&&
       p->recent<=320&&n==8+header+(p->count+p->recent)*sizeof(ReadingPoint)&&
       pointsOK(p->points,p->count,r.when)&&pointsOK(p->points+p->count,p->recent,r.when,true)){
        log.recent.clear();
        for(unsigned i=0;i<p->recent;i++){
            const auto& v=p->points[p->count+i];
            if(r.when-v.time<=126000)log.recent.add(v.time,v.kw,v.deg);
        }
        log.trace.clear();
        for(unsigned i=0;i<p->count;i++){
            const auto& v=p->points[i];log.trace.add(v.time,v.kw,v.deg);
        }
    }
    free(buffer);
}
bool valid(const Reply& r){
    if(r.automatic>1||r.consentError>1||(r.phoneMode==2&&r.automatic))return false;
    if(!r.peaks.power.valid(r.when)||!r.peaks.regen.valid(r.when))return false;
    if(!r.track.valid()||!r.codes.valid()||r.codes.at>r.when)return false;
    if((r.sharing&&(!(r.shareUntil>r.when)||r.shareUntil-r.when>7200000))||r.sharing>1||r.phoneMode>2||(r.phoneMode==2&&(r.enabled||r.sharing))||!r.moving.valid()||!r.instance||r.nTail>8||r.status>8||!std::isfinite(r.kwh)||r.kwh<0||r.kwh>5000||
       r.lastPositive>r.when||r.start>r.when||r.event[24]||!pointsOK(r.tail,r.nTail,r.when))return false;
    for(const auto& row:r.climate)for(auto& b:row){
        if(!std::isfinite(b.kwh)||!std::isfinite(b.miles)||b.miles<0||b.miles>1e7||
           fabs(b.kwh)>40*b.miles)return false;
    }
    for(int i=0;i<Climate::Temps;i++)for(int j=0;j<Climate::Speeds;j++)
        if(!Climate::validRow(r.paired[i][j],r.climate[i][j].miles))return false;
    const Sample& s=r.sample;
    auto check=[](double v,double lo,double hi){return std::isnan(v)||(std::isfinite(v)&&v>=lo&&v<=hi);};
    for(auto& t:s.tyres)if(!check(t.bar,0,6.3)||!check(t.degrees,-50,120))return false;
    for(double d:s.doors)if(!std::isnan(d)&&d!=0&&d!=1)return false;
    if(s.accessAt>r.when||s.auxAt>r.when||s.odoAt>r.when||!check(s.aux,0,30)||
        !check(s.rangeKm,0,1000)||!check(s.odoKm,1,2000000))return false;
    return s.tempAt<=r.when&&s.cellAt<=r.when&&s.powerAt<=r.when&&s.levelAt<=r.when&&
        check(s.pack.soc,0,100)&&check(s.pack.volts,200,450)&&check(s.pack.amps,-600,600)&&
        check(s.pack.temp,-60,120)&&check(s.pack.low,-60,120)&&check(s.pack.high,-60,120)&&
        check(s.pack.minMv,1000,5000)&&check(s.pack.maxMv,1000,5000);
}
Sample visible(const Sample& s,uint64_t now){
    Sample out=s;
    if(!s.accessAt||now-s.accessAt>=5500){
        out.accessAt=0;for(double& d:out.doors)d=NAN;
    }
    if(!s.auxAt||now-s.auxAt>=24000){out.auxAt=0;out.aux=out.rangeKm=NAN;}
    if(!s.odoAt||now-s.odoAt>=130000){out.odoAt=0;out.odoKm=NAN;}
    if(!s.powerAt||now-s.powerAt>=6000){out.powerAt=0;out.pack.volts=out.pack.amps=NAN;}
    if(!s.levelAt||now-s.levelAt>=15000){out.levelAt=0;out.pack.soc=NAN;}
    if(!s.tempAt||now-s.tempAt>=30000){out.tempAt=0;out.pack.low=out.pack.high=out.pack.temp=NAN;}
    if(!s.cellAt||now-s.cellAt>=25000){out.cellAt=0;out.pack.minMv=out.pack.maxMv=NAN;}
    return out;
}
}
bool localReadDefault(const char* dir,bool& error){
    // Only a missing record represents a new installation. An unreadable
    // or corrupt override must never be interpreted as permission to poll.
    error=false;
    errno=0;
    int fd=openRead(dir,permission);
    if(fd<0){
        if(errno==ENOENT)return true;
        error=true;
        return false;
    }
    ::close(fd);
    uint32_t value=0;
    if(!read(dir,permission,value)||(value!=allowed&&value!=0)){
        error=true;
        return false;
    }
    return value==allowed;
}
bool saveLocalReads(const char* dir,bool enabled){
    const uint32_t value=enabled?allowed:0;
    uint32_t checked=0;
    // Do not unlink a failed write. A missing record means first launch.
    return write(dir,permission,value)&&read(dir,permission,checked)&&checked==value;
}
bool fresh(uint64_t now,uint64_t when,int64_t wall){
    return when&&now>=when&&now-when<5500&&wall>=utcNow()-6&&wall<=utcNow()+1;
}
void clear(const char* dir,const char* name){
    char path[512];
    if(fileName(path,sizeof path,dir,name))remove(path);
}
void Client::init(const char* path){
    dir=path;attached=true;viewer=identity();send(Connect);
}
bool Client::send(Action action,const Request* msg,unsigned ticket,unsigned unit){
    uint64_t now=monotonic_ms();
    if(!attached||awaiting||(!instance&&action!=Connect))return false;
    Command c={instance,viewer,now,uint32_t(action),++seq,utcNow(),msg?*msg:Request(),ticket,unit,rate,unsigned(body)};
    if(!write(dir,request,c)){fault=true;return false;}
    nextPing=now+(action==Connect?1800:(rate||body)?1500:15000);
    if(action!=Connect&&action!=Present&&action!=Disconnect)awaiting=c.sequence;
    nextRead=0;return true;
}
void Client::close(){
    if(!attached)return;
    // A Stop action can be immediately followed by leaving the app. Never
    // replace a pending request with Disconnect. The UI lease also expires.
    if(awaiting){
        for(int i=0;i<10;i++){
            Reply r{};
            if(read(dir,snapshot,r)&&r.viewer==viewer&&r.instance==instance&&r.actionSeq>=awaiting){
                awaiting=0;break;
            }
            poll(nullptr,0,50);
        }
    }
    if(!awaiting)send(Disconnect);
}
void Client::tick(uint64_t now,RouteBook& book,Sample& s,Sessions& log,Climate& profile){
    if(now>=nextRead){
        nextRead=now+(rate?105:240);
        Reply r{};
        if(read(dir,snapshot,r)&&r.viewer==viewer&&r.when!=lastReply&&fresh(now,r.when,r.wall)&&valid(r)){
            bool newService=instance!=r.instance;
            if(newService){log.clear();history=0;awaiting=0;}
            alive=true;fault=false;lastReply=r.when;instance=r.instance;
            if(r.actionSeq>=awaiting)awaiting=0;
            if(log.start!=r.start&&r.start)log.trace.clear();
            if(history!=r.history){
                readTrace(dir,r,log);
                history=r.history;
            }
            for(unsigned i=0;i<r.nTail;i++){
                const auto& v=r.tail[i];log.trace.add(v.time,v.kw,v.deg);
            }
            if(r.sample.powerAt&&std::isfinite(r.sample.pack.kw()))
                log.recent.add(r.sample.powerAt,r.sample.pack.kw(),r.sample.pack.temp);
            log.kwh=r.kwh;log.start=r.start;log.lastPositive=r.lastPositive;log.confirmed=r.confirmed;
            memcpy(profile.bins,r.climate,sizeof profile.bins);
            memcpy(profile.paired,r.paired,sizeof profile.paired);
            state=r;
        }
    }
    if(alive&&(!lastReply||now<lastReply||now-lastReply>=5500)){
        alive=false;instance=0;awaiting=0;nextPing=0;
        log.pause();
    }
    if(!awaiting&&now>=nextPing){nextPing=now+1500;send(alive?Present:Connect);}
    if(alive&&state.event[0])book.event(state.event,book.utc,now);
    s=alive&&(state.enabled||state.phoneMode==2)?visible(state.sample,now):Sample();
    if(state.phoneMode==2&&!s.powerAt)s=Sample();
}
int serve(Lifecycle& life){
    const char* dir=life.data_dir();
    if(!dir||!*dir)return 1;
    clear(dir,snapshot);clear(dir,trace);
    Monitor monitor;
    CarData cds;
    Car car;
    car.inputs.enabled=true;
    Climate profile;
    // One diagnostic reader at a time, even across viewer changes.
    static Sessions log;
    Reply reply{};
    reply.instance=identity();
    reply.available=monitor.init();
    car.connected=cds.init();
    bool preferenceError=false;
    reply.automatic=reply.available&&car.connected&&localReadDefault(dir,preferenceError);
    reply.consentError=preferenceError;
    // Wait for a new stationary heartbeat even if Manager started this
    // service before the UI. A stale snapshot from the last trip cannot start it.
    uint64_t lastRoadSignal=0,retryStart=0;
    profile.load(dir);
    Companion phone;
    Board board;
    BatteryRelay relay;
    if(phone.init())board.show(phone,Request());
    if(!life.send_ready())return 1;
    uint64_t seen=0,nextPublish=0,nextCDS=0,nextSave=0;
    uint64_t shownPower=0,shownLevel=0,shownTemp=0,shownCell=0;
    uint64_t shownAux=0,shownOdo=0,shownAccess=0;
    unsigned reading=0;
    bool pending=false;
    uint64_t fastUntil=0;
    Command previous{};
    while(!life.stopping()){
        uint64_t now=monotonic_ms();
        life.tick(now,nullptr,nullptr);
        Command c{};
        if(read(dir,request,c)&&c.viewer&&c.sequence&&c.action<=LearnOnStart&&
           (c.viewer!=previous.viewer||c.sequence>previous.sequence)&&fresh(now,c.when,c.wall)){
            bool connect=c.action==Connect;
            bool authorised=c.viewer==reply.viewer&&c.instance==reply.instance&&
                c.sequence>reply.actionSeq&&seen&&now>=seen&&now-seen<23000;
            if(connect||authorised){
                previous=c;
                reply.viewer=c.viewer;reply.actionSeq=c.sequence;
                seen=now;pending=true;
                // A lost viewer reverts to the normal polling interval
                // automatically. Higher rates can never start diagnostics.
                unsigned requested=c.action!=Disconnect&&c.graphRate<=2?c.graphRate:0;
                fastUntil=requested?c.when+3300:0;
                bool showBody=c.action!=Disconnect&&c.bodyView==1;
                monitor.foregroundRate(requested,showBody?c.when+3300:fastUntil,showBody);
                // Revalidate the slow or consented actions at the point of use.
                // A speed change can arrive between a foreground press and this poll.
                auto atRest=[&](){
                    if(car.connected)car.poll(cds,now,true,board.share.active(now));
                    return car.speed(now)==0;
                };
                if(connect){
                    reading=0;reply.codes=FaultResult();
                    if(board.pending.id)board.show(phone,Request());
                    ++reply.history;
                    if(!writeTrace(dir,reply,log))reply.profileError=1;
                }else if(c.action==AllowShare&&phone.available()&&!relay.active(now)&&atRest()){
                    board.share.allow(now);nextCDS=0;
                }else if(c.action==StopShare){
                    board.revoke(phone);
                }else if(c.action==AllowRelay&&phone.available()&&!reply.automatic&&!monitor.active()&&!board.share.active(now)&&atRest()){
                    relay.allow(now,utcNow());nextCDS=0;
                }else if(c.action==StopRelay&&relay.active(now)){
                    relay.stop();log.peaks.clear();
                }else if((c.action==Enable||c.action==LearnOnStart)&&reply.available&&!relay.active(now)){
                    // Both the original switch and the old startup action now
                    // select the single saved preference. Never use a cached fix.
                    bool ready=atRest()&&car.heartbeat&&now>=car.heartbeat&&now-car.heartbeat<4000;
                    if(ready){
                        reply.consentError=!saveLocalReads(dir,true);
                        reply.automatic=!reply.consentError;
                    }
                    reply.failed=!ready||!reply.automatic||!monitor.start();
                    if(!reply.failed)lastRoadSignal=now;
                    retryStart=reply.failed?now+5000:0;
                    nextCDS=0;
                }else if(c.action==Disable){
                    reply.failed=false;reply.automatic=false;retryStart=0;
                    monitor.pause();log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
                    reply.consentError=!saveLocalReads(dir,false);
                    reply.profileError=!profile.save(dir);
                }else if(c.action==Clear&&atRest()){
                    profile=Climate();profile.dirty=true;
                    reply.profileError=!profile.save(dir);
                }else if(c.action==Handset&&c.message.ok(utcNow())&&
                         (!strchr("FGR",c.message.type)||atRest())){
                    board.show(phone,c.message);
                }else if(c.action==ReadCodes&&c.codeTicket&&c.unitIndex<unitCount&&now>=c.when&&now-c.when<2000){
                    unsigned index=c.unitIndex;
                    const bool parked=atRest();
                    if(parked&&monitor.active()&&!relay.active(now)&&monitor.readFaults(
                       c.codeTicket,int(index),car.fields[Car::Speed].at+4000)){
                        reading=c.codeTicket;
                    }else{
                        reply.codes=FaultResult();reply.codes.at=now;
                        reply.codes.ticket=c.codeTicket;reply.codes.unit=uint8_t(index);
                        reply.codes.status=parked?Diag::kBusy:Diag::kNotParked;
                    }
                }else if(c.action==Disconnect){
                    reading=0;
                    seen=0;
                    if(board.pending.id)board.show(phone,Request());
                }
            }
        }
        const auto musicClock=utcNow();
        if(reply.track.stamp&&!current(reply.track.stamp,musicClock,12)){
            reply.track=NowPlaying();pending=true;
        }
        if(phone.available()){
            Companion::Event event;
            for(int i=0;i<8&&phone.next(&event);i++){
                if(seen&&reply.track.receive(event.id,event.value,musicClock)){pending=true;continue;}
                if(!strcmp(event.id,"desk")&&board.receipt.parse(event.value,utcNow())){
                    reply.receipt=board.receipt;pending=true;continue;
                }
                if(!strcmp(event.id,"battery")){
                    if(relay.accept(event.value,now,utcNow()))pending=true;
                    continue;
                }
                size_t n=strlen(event.value);
                if(strcmp(event.id,"progress")||(n!=22&&n!=24))continue;
                // Only the foreground route reader may interpret a progress event.
                if(strspn(event.value,"0123456789abcdef")==n){
                    memcpy(reply.event,event.value,n+1);pending=true;
                }
            }
        }
        board.tick(phone,utcNow());
        if(reply.phoneMode==2&&!relay.active(now)){
            relay.stop();log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
            reply.profileError=!profile.save(dir);pending=true;
        }
        bool fromPhone=relay.active(now);
        reply.phoneMode=fromPhone?2:phone.available()?1:0;
        bool exporting=board.share.active(now);
        if((reply.automatic||monitor.active()||fromPhone||exporting)&&car.connected&&now>=nextCDS){
            const bool wasAtRest=car.speed(now)==0;
            car.poll(cds,now,true,exporting);nextCDS=now+500;
            if(std::isfinite(car.speed(now)))lastRoadSignal=now;
            if(reply.automatic&&now>=retryStart&&!monitor.active()&&!fromPhone&&wasAtRest&&
               car.speed(now)==0&&car.heartbeat==now){
                reply.failed=!monitor.start();retryStart=reply.failed?now+5000:0;pending=true;
            }
            if(reply.automatic&&monitor.active()&&lastRoadSignal&&now-lastRoadSignal>15000){
                // Back off if the car-data feed sleeps or disappears. The
                // next start has the same fresh stationary handshake.
                monitor.pause();log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
                reply.profileError=!profile.save(dir);pending=true;
            }
        }
        if(reading){
            monitor.stationaryUntil(car.speed(now)==0&&seen?car.fields[Car::Speed].at+4000:0);
            auto current=monitor.faultSnapshot();
            if(current.ticket==reading){
                reply.codes=current;reading=0;pending=true;
            }
        }
        int status=0;
        Sample sample=fromPhone?relay.sample(now):monitor.snapshot(now,&status);
        now=monotonic_ms();
        if(fromPhone&&board.share.until)board.revoke(phone);
        if(!fromPhone)board.refresh(phone,now,utcNow(),car,sample);
        if(reply.sharing!=unsigned(board.share.active(now)))pending=true;
        reply.sharing=board.share.active(now);
        reply.shareUntil=reply.sharing?board.share.until:0;
        if(monitor.active()||fromPhone){
            if(sample.powerAt&&sample.powerAt!=log.last)
                profile.step(sample.powerAt,car.speed(now),sample.pack.kw(),car.outside(now),
                             sample.tempAt?sample.pack.temp:NAN,sample.auxAt?sample.aux:NAN);
            if(!sample.powerAt)profile.resetStep();
            reply.moving.step(sample.powerAt,car.speed(now),sample.pack.kw());
            log.step(sample,car.speed(now),now);
            if(!nextSave)nextSave=now+180000;
            if(now>=nextSave){reply.profileError=!profile.save(dir);nextSave=now+180000;}
        }
        if(seen&&now>=seen&&now-seen<23000){
            bool changed=shownPower!=sample.powerAt||shownLevel!=sample.levelAt||
                shownTemp!=sample.tempAt||shownCell!=sample.cellAt||
                shownAux!=sample.auxAt||shownOdo!=sample.odoAt||shownAccess!=sample.accessAt;
            if(pending||now>=nextPublish||(changed&&now>=reply.when+(now<fastUntil?150:500))){
                reply.when=now;reply.wall=utcNow();
                reply.peaks=sample.powerAt?log.peaks.read(now):PeakPair();
                reply.sample=sample;reply.enabled=monitor.active();reply.status=status;
                reply.start=log.start;reply.lastPositive=log.lastPositive;
                reply.confirmed=log.confirmed;reply.kwh=log.kwh;
                reply.nTail=std::min(8,log.trace.count);
                for(unsigned i=0;i<reply.nTail;i++)reply.tail[i]=log.trace[log.trace.count-reply.nTail+i];
                memcpy(reply.climate,profile.bins,sizeof profile.bins);
                memcpy(reply.paired,profile.paired,sizeof profile.paired);
                if(write(dir,snapshot,reply)){
                    pending=false;nextPublish=now+3300;
                    shownPower=sample.powerAt;shownLevel=sample.levelAt;
                    shownAux=sample.auxAt;shownOdo=sample.odoAt;shownAccess=sample.accessAt;
                    shownTemp=sample.tempAt;shownCell=sample.cellAt;
                }
            }
        }else if(reply.viewer){
            clear(dir,snapshot);clear(dir,trace);
            seen=0;reply.viewer=0;reply.track=NowPlaying();
        }
        poll(nullptr,0,now<fastUntil?85:seen?180:450);
    }
    if(board.share.until)board.revoke(phone);
    monitor.stop();profile.save(dir);
    clear(dir,snapshot);clear(dir,request);clear(dir,trace);
    life.close_fds();
    return 0;
}
}
}
