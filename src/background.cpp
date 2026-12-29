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
// Only an identifier for a single local service or viewer lifetime, no key.
uint64_t identity(){return ((monotonic_ms()+1)*0x9e3779b1ULL)^uint64_t(utcNow());}
bool pointsOK(const ReadingPoint* p,unsigned count,uint64_t now){
    for(unsigned i=0;i<count;i++)
        if(!p[i].time||p[i].time>now||(i&&p[i-1].time>=p[i].time)||
           !std::isfinite(p[i].kw)||p[i].kw<0||p[i].kw>66||
           (!std::isnan(p[i].deg)&&(!std::isfinite(p[i].deg)||p[i].deg< -60||p[i].deg>120)))return false;
    return true;
}
// A single catch-up snapshot on viewer connection. Later packets only carry
// eight recent points. The screen times out instead of replaying an old file.
struct Catchup {
    uint64_t instance,viewer;
    uint32_t generation,count;
    ReadingPoint points[16000];
};
constexpr size_t header=offsetof(Catchup,points);
bool writeTrace(const char* dir,const Reply& r,const Sessions& log){
    if(!log.trace.count)return true;
    size_t bytes=header+size_t(log.trace.count)*sizeof(ReadingPoint);
    uint8_t* buffer=static_cast<uint8_t*>(calloc(1,bytes+8));
    if(!buffer)return false;
    auto* p=reinterpret_cast<Catchup*>(buffer+8);
    p->instance=r.instance;p->viewer=r.viewer;p->generation=r.history;p->count=log.trace.count;
    for(unsigned i=0;i<p->count;++i)p->points[i]=log.trace[i];
    memcpy(buffer,"WLC2",4);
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
    if(n>header+8&&!memcmp(buffer,"WLC2",4)&&le32(buffer+4)==crc(buffer+8,n-8)&&
       p->instance==r.instance&&p->viewer==r.viewer&&p->generation==r.history&&p->count<=16000&&
       n==8+header+p->count*sizeof(ReadingPoint)&&pointsOK(p->points,p->count,r.when)){
        log.trace.clear();
        for(unsigned i=0;i<p->count;i++){
            const auto& v=p->points[i];log.trace.add(v.time,v.kw,v.deg);
        }
    }
    free(buffer);
}
bool valid(const Reply& r){
    if((r.sharing&&(!(r.shareUntil>r.when)||r.shareUntil-r.when>7200000))||r.sharing>1||r.phoneMode>2||(r.phoneMode==2&&(r.enabled||r.sharing))||!r.moving.valid()||!r.instance||r.nTail>8||r.status>8||!std::isfinite(r.kwh)||r.kwh<0||r.kwh>5000||
       r.lastPositive>r.when||r.start>r.when||r.event[24]||!pointsOK(r.tail,r.nTail,r.when))return false;
    for(const auto& row:r.climate)for(auto& b:row){
        if(!std::isfinite(b.kwh)||!std::isfinite(b.miles)||b.miles<0||b.miles>1e7||
           fabs(b.kwh)>40*b.miles)return false;
    }
    const Sample& s=r.sample;
    auto check=[](double v,double lo,double hi){return std::isnan(v)||(std::isfinite(v)&&v>=lo&&v<=hi);};
    for(auto& t:s.tyres)if(!check(t.bar,0,6.3)||!check(t.degrees,-50,120))return false;
    return s.tempAt<=r.when&&s.cellAt<=r.when&&s.powerAt<=r.when&&s.levelAt<=r.when&&
        check(s.pack.soc,0,100)&&check(s.pack.volts,200,450)&&check(s.pack.amps,-600,600)&&
        check(s.pack.temp,-60,120)&&check(s.pack.low,-60,120)&&check(s.pack.high,-60,120)&&
        check(s.pack.minMv,1000,5000)&&check(s.pack.maxMv,1000,5000);
}
Sample visible(const Sample& s,uint64_t now){
    Sample out=s;
    if(!s.powerAt||now-s.powerAt>=6000){out.powerAt=0;out.pack.volts=out.pack.amps=NAN;}
    if(!s.levelAt||now-s.levelAt>=15000){out.levelAt=0;out.pack.soc=NAN;}
    if(!s.tempAt||now-s.tempAt>=30000){out.tempAt=0;out.pack.low=out.pack.high=out.pack.temp=NAN;}
    if(!s.cellAt||now-s.cellAt>=25000){out.cellAt=0;out.pack.minMv=out.pack.maxMv=NAN;}
    return out;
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
bool Client::send(Action action,const Request* msg){
    uint64_t now=monotonic_ms();
    if(!attached||awaiting||(!instance&&action!=Connect))return false;
    Command c={instance,viewer,now,uint32_t(action),++seq,utcNow(),msg?*msg:Request()};
    if(!write(dir,request,c)){fault=true;return false;}
    nextPing=now+(action==Connect?1800:15000);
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
        nextRead=now+240;
        Reply r{};
        if(read(dir,snapshot,r)&&r.viewer==viewer&&r.when!=lastReply&&fresh(now,r.when,r.wall)&&valid(r)){
            bool newService=instance!=r.instance;
            if(newService){log.clear();history=0;awaiting=0;}
            alive=true;fault=false;lastReply=r.when;instance=r.instance;
            if(r.actionSeq>=awaiting)awaiting=0;
            if(log.start!=r.start&&r.start)log.trace.clear();
            if(history!=r.history){
                if(r.nTail)readTrace(dir,r,log);
                history=r.history;
            }
            for(unsigned i=0;i<r.nTail;i++){
                const auto& v=r.tail[i];log.trace.add(v.time,v.kw,v.deg);
            }
            if(r.sample.powerAt&&std::isfinite(r.sample.pack.kw()))
                log.recent.add(r.sample.powerAt,r.sample.pack.kw(),r.sample.pack.temp);
            log.kwh=r.kwh;log.start=r.start;log.lastPositive=r.lastPositive;log.confirmed=r.confirmed;
            memcpy(profile.bins,r.climate,sizeof profile.bins);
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
    Climate profile;
    // At most one diagnostics owner, for this service lifetime only.
    static Sessions log;
    Reply reply{};
    reply.instance=identity();
    reply.available=monitor.init();
    car.connected=cds.init();
    profile.load(dir);
    Companion phone;
    Board board;
    BatteryRelay relay;
    if(phone.init())board.show(phone,Request());
    if(!life.send_ready())return 1;
    uint64_t seen=0,nextPublish=0,nextCDS=0,nextSave=0;
    uint64_t shownPower=0,shownLevel=0,shownTemp=0,shownCell=0;
    bool pending=false;
    Command previous{};
    while(!life.stopping()){
        uint64_t now=monotonic_ms();
        life.tick(now,nullptr,nullptr);
        Command c{};
        if(read(dir,request,c)&&c.viewer&&c.sequence&&c.action<=StopShare&&
           (c.viewer!=previous.viewer||c.sequence>previous.sequence)&&fresh(now,c.when,c.wall)){
            bool connect=c.action==Connect;
            bool authorised=c.viewer==reply.viewer&&c.instance==reply.instance&&
                c.sequence>reply.actionSeq&&seen&&now>=seen&&now-seen<23000;
            if(connect||authorised){
                previous=c;
                reply.viewer=c.viewer;reply.actionSeq=c.sequence;
                seen=now;pending=true;
                if(connect){
                    if(board.pending.id)board.show(phone,Request());
                    ++reply.history;
                    if(!writeTrace(dir,reply,log))reply.profileError=1;
                }else if(c.action==AllowShare&&phone.available()&&!relay.active(now)){
                    board.share.allow(now);nextCDS=0;
                }else if(c.action==StopShare){
                    board.revoke(phone);
                }else if(c.action==AllowRelay&&phone.available()&&!monitor.active()&&!board.share.active(now)){
                    relay.allow(now,utcNow());nextCDS=0;
                }else if(c.action==StopRelay&&relay.active(now)){
                    relay.stop();
                }else if(c.action==Enable&&reply.available&&!relay.active(now)){
                    reply.failed=!monitor.start();nextCDS=0;
                }else if(c.action==Disable){
                    monitor.pause();log.pause();reply.moving.pause();profile.resetStep();
                    reply.profileError=!profile.save(dir);
                }else if(c.action==Clear){
                    profile=Climate();profile.dirty=true;
                    reply.profileError=!profile.save(dir);
                }else if(c.action==Handset&&c.message.ok(utcNow())){
                    board.show(phone,c.message);
                }else if(c.action==Disconnect){
                    seen=0;
                    if(board.pending.id)board.show(phone,Request());
                }
            }
        }
        if(phone.available()){
            Companion::Event event;
            for(int i=0;i<8&&phone.next(&event);i++){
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
            relay.stop();log.pause();reply.moving.pause();profile.resetStep();
            reply.profileError=!profile.save(dir);pending=true;
        }
        bool fromPhone=relay.active(now);
        reply.phoneMode=fromPhone?2:phone.available()?1:0;
        bool exporting=board.share.active(now);
        if((monitor.active()||fromPhone||exporting)&&car.connected&&now>=nextCDS){
            car.poll(cds,now,true,exporting);nextCDS=now+500;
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
                profile.step(sample.powerAt,car.speed(now),sample.pack.kw(),car.outside(now));
            if(!sample.powerAt)profile.resetStep();
            reply.moving.step(sample.powerAt,car.speed(now),sample.pack.kw());
            log.step(sample,car.speed(now),now);
            if(!nextSave)nextSave=now+180000;
            if(now>=nextSave){reply.profileError=!profile.save(dir);nextSave=now+180000;}
        }
        if(seen&&now>=seen&&now-seen<23000){
            bool changed=shownPower!=sample.powerAt||shownLevel!=sample.levelAt||
                shownTemp!=sample.tempAt||shownCell!=sample.cellAt;
            if(pending||now>=nextPublish||(changed&&now>=reply.when+500)){
                reply.when=now;reply.wall=utcNow();
                reply.sample=sample;reply.enabled=monitor.active();reply.status=status;
                reply.start=log.start;reply.lastPositive=log.lastPositive;
                reply.confirmed=log.confirmed;reply.kwh=log.kwh;
                reply.nTail=std::min(8,log.trace.count);
                for(unsigned i=0;i<reply.nTail;i++)reply.tail[i]=log.trace[log.trace.count-reply.nTail+i];
                memcpy(reply.climate,profile.bins,sizeof profile.bins);
                if(write(dir,snapshot,reply)){
                    pending=false;nextPublish=now+3300;
                    shownPower=sample.powerAt;shownLevel=sample.levelAt;
                    shownTemp=sample.tempAt;shownCell=sample.cellAt;
                }
            }
        }else if(reply.viewer){
            clear(dir,snapshot);clear(dir,trace);
            seen=0;reply.viewer=0;
        }
        poll(nullptr,0,seen?180:450);
    }
    if(board.share.until)board.revoke(phone);
    monitor.stop();profile.save(dir);
    clear(dir,snapshot);clear(dir,request);clear(dir,trace);
    life.close_fds();
    return 0;
}
}
}
