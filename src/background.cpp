#include "background.hpp"
#include "height.hpp"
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
    ReadingPoint points[16000+Sessions::RecentCapacity];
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
       p->recent<=Sessions::RecentCapacity&&n==8+header+(p->count+p->recent)*sizeof(ReadingPoint)&&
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
    if(!r.powerHealth.valid(r.when)||r.nPower>8||!pointsOK(r.powerTail,r.nPower,r.when,true))return false;
    if(!r.learning.valid()||r.automatic>1||r.consentError>1)return false;
    if(!r.peaks.power.valid(r.when)||!r.peaks.regen.valid(r.when))return false;
    if(!r.track.valid()||!r.codes.valid()||r.codes.at>r.when)return false;
    if(r.sharing>1||r.companionReady>1||!r.moving.valid()||!r.instance||r.nTail>8||r.status>8||!std::isfinite(r.kwh)||r.kwh<0||r.kwh>5000||
       r.lastPositive>r.when||r.start>r.when||r.event[24]||!pointsOK(r.tail,r.nTail,r.when))return false;
    for(const auto& row:r.climate)for(auto& b:row){
        if(!std::isfinite(b.kwh)||!std::isfinite(b.miles)||b.miles<0||b.miles>1e7||
           fabs(b.kwh)>40*b.miles)return false;
    }
    for(int i=0;i<Climate::Temps;i++)for(int j=0;j<Climate::Speeds;j++)
        if(!Climate::validRow(r.paired[i][j],r.climate[i][j].miles))return false;
    const Sample& s=r.sample;
    auto check=[](double v,double lo,double hi){return std::isnan(v)||(std::isfinite(v)&&v>=lo&&v<=hi);};
    for(auto& t:s.tyres){
        if(!check(t.setBar,.5,6.2991)||!check(t.months,0,180))return false;
        if(!check(t.bar,0,6.3)||t.bar>=6.3||!check(t.degrees,-50,120)||t.readAt>r.when)return false;
        if(!t.readAt&&(std::isfinite(t.bar)||std::isfinite(t.degrees)||std::isfinite(t.months)||std::isfinite(t.setBar)))return false;
    }
    for(double d:s.doors)if(!std::isnan(d)&&d!=0&&d!=1)return false;
    if(!s.drive.valid(r.when)||s.accessAt>r.when||s.auxAt>r.when||s.odoAt>r.when||!check(s.aux,0,30)||
        !check(s.rangeKm,0,1000)||!check(s.odoKm,1,2000000))return false;
    return s.tempAt<=r.when&&s.cellAt<=r.when&&s.powerAt<=r.when&&s.levelAt<=r.when&&
        check(s.pack.soc,0,100)&&check(s.pack.volts,200,450)&&check(s.pack.amps,-600,600)&&
        check(s.pack.temp,-60,120)&&check(s.pack.low,-60,120)&&check(s.pack.high,-60,120)&&
        check(s.pack.minMv,1000,5000)&&check(s.pack.maxMv,1000,5000);
}
Sample visible(const Sample& s,uint64_t now){
    Sample out=s;
    out.drive.expire(now);
    for(auto& t:out.tyres)if(!t.fresh(now))t=Tyre();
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
static bool preference(const char* dir,const char* permission,bool& error){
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
static bool storePreference(const char* dir,const char* permission,bool enabled){
    const uint32_t value=enabled?allowed:0;
    uint32_t checked=0;
    // Do not unlink a failed write. A missing record means first launch.
    return write(dir,permission,value)&&read(dir,permission,checked)&&checked==value;
}
bool localReadDefault(const char* dir,bool& error){return preference(dir,permission,error);}
bool saveLocalReads(const char* dir,bool enabled){return storePreference(dir,permission,enabled);}

void Learning::init(const char* dir){
    bool error=false;
    enabled=preference(dir,"training.wlb",error);settingError=error;
}
void Learning::set(const char* dir,Climate& p,bool on){
    p.resetStep();
    settingError=!storePreference(dir,"training.wlb",on);
    enabled=on&&!settingError;
    checkpoint(dir,p);
    due=0;
}
bool Learning::checkpoint(const char* dir,Climate& p){
    if(!p.dirty)return true;
    saveError=!p.save(dir);
    if(saveError)return false;
    count=0;++revision;
    return true;
}
void Learning::record(const char* dir,Climate& p,uint64_t now,const Sample& s,uint64_t last,double kph,double air,double elevation,bool mapped){
    // Breaking either end of the sample pair must not earn distance on
    // resumption, including when the power timestamp hasn't advanced yet.
    if(!enabled||!s.powerAt||FineGrid::band(kph/1.609344)<0||FineGrid::temp(air)<0||
       !std::isfinite(s.pack.kw())||now<s.powerAt||now-s.powerAt>=5500)p.resetStep();
    else if(s.powerAt!=last){
        int cell=p.step(s.powerAt,kph,s.pack.kw(),air,s.tempAt?s.pack.temp:NAN,s.auxAt?s.aux:NAN,elevation,mapped);
        if(cell>=0)for(unsigned i=0;i<FineGrid::Temps;i++)for(unsigned j=0;j<FineGrid::Speeds;j++){
            if(!p.updated[i][j])continue;
            p.updated[i][j]=false;
            unsigned k=0;
            while(k<count&&(changes[k].row!=i||changes[k].column!=j))++k;
            if(k<MaxChanges){
                if(k==count)++count;
                Change& c=changes[k];
                c.row=i;c.column=j;c.bin=p.fine.bins[i][j];c.fit=p.fit[i][j];
                memcpy(c.paired,p.fine.paired[i][j],sizeof c.paired);
            }
        }
    }
    // Save the first complete moving interval immediately. Afterwards
    // bound the write rate and retry failed storage without a tight loop.
    if(p.dirty&&(now>=due||(count==MaxChanges&&!saveError))){
        checkpoint(dir,p);due=now+60000;
    }
}
bool Learning::valid()const{
    if(enabled>1||settingError>1||saveError>1||count>MaxChanges)return false;
    for(unsigned k=0;k<count;k++){
        const Change& c=changes[k];
        if(c.row>=FineGrid::Temps||c.column>=FineGrid::Speeds||
           !FineGrid::validSample(c.bin,c.paired)||!c.fit.valid(c.bin.miles))return false;
    }
    return true;
}
void Learning::apply(Climate& p)const{
    for(unsigned k=0;k<count;k++){
        const Change& c=changes[k];
        p.fine.bins[c.row][c.column]=c.bin;
        p.fit[c.row][c.column]=c.fit;
        memcpy(p.fine.paired[c.row][c.column],c.paired,sizeof c.paired);
    }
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
    Command c={instance,viewer,now,uint32_t(action),++seq,utcNow(),msg?*msg:Request(),ticket,unit,rate,panels,unsigned(music)};
    if(!write(dir,request,c)){fault=true;return false;}
    nextPing=now+ViewerRenewMs;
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
        nextRead=now+(rate==2?65:rate?100:240);
        Reply r{};
        if(read(dir,snapshot,r)&&r.viewer==viewer&&r.when!=lastReply&&fresh(now,r.when,r.wall)&&valid(r)){
            bool newService=instance!=r.instance;
            if(newService){log.clear();history=0;awaiting=0;revision=0;}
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
            // Catch every measured pair even if the renderer skipped a
            // snapshot during a transition. Series::add deduplicates by time.
            for(unsigned i=0;i<r.nPower;i++){
                const auto& v=r.powerTail[i];log.recent.add(v.time,v.kw,v.deg);
            }
            log.kwh=r.kwh;log.start=r.start;log.lastPositive=r.lastPositive;log.confirmed=r.confirmed;
            if(revision!=r.learning.revision){
                if(profile.load(dir))revision=r.learning.revision;
                else fault=true;
            }
            r.learning.apply(profile);
            memcpy(profile.bins,r.climate,sizeof profile.bins);
            memcpy(profile.paired,r.paired,sizeof profile.paired);
            state=r;
        }
    }
    if(alive&&(!lastReply||now<lastReply||now-lastReply>=5500)){
        alive=false;instance=0;awaiting=0;nextPing=0;
        log.pause();
    }
    if(!awaiting&&now>=nextPing){
        nextPing=now+ViewerRenewMs;
        if(send(alive&&!rejoin?Present:Connect))rejoin=false;
    }
    if(alive&&state.event[0])book.event(state.event,book.utc,now);
    s=alive&&state.enabled?visible(state.sample,now):Sample();
}
int serve(Lifecycle& life){
    const char* dir=life.data_dir();
    if(!dir||!*dir)return 1;
    clear(dir,snapshot);clear(dir,trace);
    Monitor monitor;
    CarData cds;
    Car car;
    car.inputs.enabled=true;
    static Climate profile;
    static atlas::Heights heights;
    atlas::Signature vector;
    uint64_t nextHeight=0;
    // One diagnostic reader at a time, even across viewer changes.
    static Sessions log;
    Reply reply{};
    reply.instance=identity();
    reply.available=monitor.init();
    car.connected=cds.init();
    bool preferenceError=false;
    reply.automatic=reply.available&&car.connected&&localReadDefault(dir,preferenceError);
    reply.consentError=preferenceError;
    // A cached snapshot cannot start the monitor. A new heartbeat can
    // arrive either before departure or after the display wakes in motion.
    uint64_t lastRoadSignal=0,retryStart=0;
    reply.learning.init(dir);
    if(profile.load(dir))reply.learning.revision=1;
    Companion phone;
    Board board;
    if(phone.init())board.show(phone,Request());
    if(!life.send_ready())return 1;
    uint64_t seen=0,nextPublish=0,nextCDS=0;
    uint64_t shownPower=0,shownLevel=0,shownTemp=0,shownCell=0;
    uint64_t shownAux=0,shownOdo=0,shownAccess=0;
    unsigned reading=0;
    bool pending=false,music=false;
    uint64_t fastUntil=0;
    Command previous{};
    bool collecting=true;
    while(!life.stopping()){
        uint64_t now=monotonic_ms();
        life.tick(now,nullptr,nullptr);
        Command c{};
        if(read(dir,request,c)&&c.viewer&&c.sequence&&c.action<=PauseLearning&&
           (c.viewer!=previous.viewer||c.sequence>previous.sequence)&&fresh(now,c.when,c.wall)){
            bool connect=c.action==Connect;
            bool authorised=c.viewer==reply.viewer&&c.instance==reply.instance&&
                c.sequence>reply.actionSeq&&seen&&now>=seen&&now-seen<ViewerLeaseMs;
            if(connect||authorised){
                previous=c;
                reply.viewer=c.viewer;reply.actionSeq=c.sequence;
                seen=now;
                // Heartbeats need no separate snapshot write. New readings,
                // user actions and periodic refreshes already publish one.
                if(c.action!=Present)pending=true;
                music=c.action!=Disconnect&&c.music==1;
                if(!music)reply.track=NowPlaying();
                // A lost viewer reverts to the normal polling interval
                // automatically. Higher rates can never start diagnostics.
                unsigned requested=c.action!=Disconnect&&c.graphRate<=2?c.graphRate:0;
                fastUntil=requested?c.when+ViewerLeaseMs:0;
                unsigned panels=c.action!=Disconnect&&c.panels<=BusReadings::Mask?c.panels:0;
                monitor.foregroundRate(requested,panels?c.when+ViewerLeaseMs:fastUntil,panels);
                // Revalidate the slow or consented actions at the point of use.
                // A speed change can arrive between a foreground press and this poll.
                auto atRest=[&](){
                    if(car.connected)car.poll(cds,now,true,board.share.active(now),0);
                    return car.speed(now)==0;
                };
                if(connect){
                    reading=0;reply.codes=FaultResult();
                    if(board.pending.id)board.show(phone,Request());
                    ++reply.history;
                    if(!writeTrace(dir,reply,log))reply.profileError=1;
                }else if(c.action==AllowShare&&phone.available()){
                    board.share.allow(now);nextCDS=0;
                }else if(c.action==StopShare){
                    board.revoke(phone);
                }else if((c.action==Enable||c.action==LearnOnStart)&&reply.available&&car.connected){
                    // Saving the preference is independent of starting a read.
                    // Only the fresh speed poll below may start the monitor.
                    reply.consentError=!saveLocalReads(dir,true);
                    reply.automatic=!reply.consentError;
                    reply.failed=false;retryStart=0;nextCDS=0;
                }else if(c.action==StartLearning||c.action==PauseLearning){
                    reply.learning.set(dir,profile,c.action==StartLearning);
                }else if(c.action==Disable){
                    reply.failed=false;reply.automatic=false;retryStart=0;
                    monitor.pause();log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
                    reply.consentError=!saveLocalReads(dir,false);
                    reply.learning.checkpoint(dir,profile);
                }else if(c.action==Clear&&atRest()){
                    profile.clear();
                    reply.learning.checkpoint(dir,profile);
                }else if(c.action==Handset&&c.message.ok(utcNow())&&
                        (music||!strchr("BTN",c.message.type))){
                    board.show(phone,c.message);
                }else if(c.action==ReadCodes&&c.codeTicket&&c.unitIndex<unitCount&&now>=c.when&&now-c.when<2000){
                    unsigned index=c.unitIndex;
                    const bool parked=atRest();
                    if(parked&&monitor.active()&&monitor.readFaults(
                       c.codeTicket,int(index),car.fields[Car::Speed].at+4000)){
                        reading=c.codeTicket;
                    }else{
                        reply.codes=FaultResult();reply.codes.at=now;
                        reply.codes.ticket=c.codeTicket;reply.codes.unit=uint8_t(index);
                        reply.codes.status=parked?Diag::kBusy:Diag::kNotParked;
                    }
                }else if(c.action==Disconnect){
                    reading=0;
                    reply.learning.checkpoint(dir,profile);
                    seen=0;
                    if(board.pending.id)board.show(phone,Request());
                }
            }
        }
        const bool showing=seen&&now>=seen&&now-seen<ViewerLeaseMs;
        if(!showing&&reply.viewer){
            // A suspended or crashed viewer has no opportunity to disconnect.
            // Keep independent learning and opt-in EV sharing, drop UI work.
            fastUntil=0;reading=0;music=false;
            monitor.foregroundRate(0,0,0);
            monitor.stationaryUntil(0);
            if(board.pending.id)board.show(phone,Request());
        }
        const auto musicClock=utcNow();
        if(reply.track.stamp&&!current(reply.track.stamp,musicClock,12)){
            reply.track=NowPlaying();pending=true;
        }
        if(phone.available()){
            Companion::Event event;
            for(int i=0;i<8&&phone.next(&event);i++){
                if(seen&&music&&reply.track.receive(event.id,event.value,musicClock)){pending=true;continue;}
                if(!strcmp(event.id,"desk")&&board.receipt.parse(event.value,utcNow())){
                    reply.receipt=board.receipt;pending=true;continue;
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
        const bool collect=showing||strcmp(life.settings().get("background","on"),"off")!=0;
        // A Manager background switch limits scope. It must never override
        // a saved local Off or start sharing when a viewer next connects.
        if(collecting&&!collect){
            if(monitor.active())monitor.pause();
            if(board.share.began)board.revoke(phone);
            log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
            reply.learning.checkpoint(dir,profile);
            reading=0;lastRoadSignal=retryStart=nextCDS=0;
            car.polled=car.heartbeat=0;
        }
        collecting=collect;
        reply.companionReady=phone.available();
        bool exporting=board.share.active(now);
        if(collect&&(reply.automatic||monitor.active()||exporting)&&car.connected&&now>=nextCDS){
            unsigned feeds=0;
            if(reply.learning.enabled&&monitor.active()){
                feeds=ReadingPlan::Altitude;
                if(now>=nextHeight){
                    const char* files=life.files_dir();
                    bool changed=vector.changed(files,"uk.wlv");
                    const auto* r=atlas::identify(vector.header,'V');
                    if(heights.refresh(files,changed,r,r?le32(vector.header+8):0))
                        profile.resetStep();
                    nextHeight=now+15000;
                }
                if(heights.open())feeds|=ReadingPlan::MapHeight;
            }
            car.poll(cds,now,true,exporting,feeds);nextCDS=now+(now<fastUntil?100:450);
            if(std::isfinite(car.speed(now)))lastRoadSignal=now;
            if(reply.automatic&&now>=retryStart&&!monitor.active()&&car.heartbeat==now){
                reply.failed=!monitor.start();retryStart=reply.failed?now+5000:0;pending=true;
            }
            if(reply.automatic&&monitor.active()&&lastRoadSignal&&now-lastRoadSignal>15000){
                // Back off if the car-data feed sleeps or disappears. The
                // next start also needs a fresh speed update.
                monitor.pause(now);log.pause();log.peaks.clear();reply.moving.pause();profile.resetStep();
                reply.learning.checkpoint(dir,profile);pending=true;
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
        monitor.backgroundReads(reply.learning.enabled,log.firstPositive||log.charging(now),exporting,car.speedWindow(now));
        Sample sample=monitor.snapshot(now,&status,&reply.powerHealth);
        board.refresh(phone,now,utcNow(),car,sample);
        if(reply.sharing!=unsigned(board.share.active(now)))pending=true;
        reply.sharing=board.share.active(now);
        if(monitor.active()){
            double h=reply.learning.enabled?heights.atCar(car,now):NAN;
            reply.learning.record(dir,profile,now,sample,log.last,car.speed(now),car.outside(now),
                                  std::isfinite(h)?h:car.altitude.fresh(now),std::isfinite(h));
            reply.moving.step(sample.powerAt,car.speed(now),sample.pack.kw());
            log.step(sample,car.speed(now),now);

        }
        if(showing){
            bool changed=shownPower!=sample.powerAt||shownLevel!=sample.levelAt||
                shownTemp!=sample.tempAt||shownCell!=sample.cellAt||
                shownAux!=sample.auxAt||shownOdo!=sample.odoAt||shownAccess!=sample.accessAt||
                reply.sample.drive.speedAt!=sample.drive.speedAt||
                reply.sample.drive.shaftAt!=sample.drive.shaftAt||reply.sample.drive.motorAt!=sample.drive.motorAt||
                reply.sample.drive.inverterAt!=sample.drive.inverterAt||reply.sample.drive.chargerAt!=sample.drive.chargerAt||
                reply.sample.drive.healthAt!=sample.drive.healthAt;
            for(int i=0;i<4;i++)changed=changed||reply.sample.tyres[i].readAt!=sample.tyres[i].readAt;
            if(pending||now>=nextPublish||(changed&&now>=reply.when+(now<fastUntil?95:500))){
                reply.when=now;reply.wall=utcNow();
                reply.peaks=sample.powerAt?log.peaks.read(now):PeakPair();
                reply.nPower=unsigned(std::min(8,log.recent.count));
                for(unsigned i=0;i<reply.nPower;i++)reply.powerTail[i]=log.recent[log.recent.count-reply.nPower+i];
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
        poll(nullptr,0,now<fastUntil?55:seen?160:450);
    }
    if(board.share.began)board.revoke(phone);
    monitor.stop();reply.learning.checkpoint(dir,profile);
    clear(dir,snapshot);clear(dir,request);clear(dir,trace);
    life.close_fds();
    return 0;
}
}
}
