#pragma once

#include "routes.hpp"
#include "nbt/app/audio_pcm.hpp"
#include <cstdlib>
#include <cstring>

namespace wayline {
namespace spoken {
// The vocabulary is closed. No road, place or user-supplied strings ever
// become audio. Ordinal clips 13..20 correspond to the first eight exits.
struct Cue {
    enum {Left=0,Right,KeepLeft,KeepRight,HardLeft,HardRight,TurnBack,Continue,
          Slip,Destination,Stop,Test,Roundabout,First,UnknownCircle=21,FollowSigns,
          HalfMile,QuarterMile,Yards400,Yards300,Yards200,Yards100,Yards50,
          Exit,Ferry,Changed,Check,Count};
    int clips[3]={-1,-1,-1};
    int count=0;
    void add(int clip){if(count<3&&clip>=0&&clip<Count)clips[count++]=clip;}
    static Cue test(){Cue c;c.add(Test);return c;}
    static Cue turn(const Turn& t,int prefix=-1){
        Cue c;
        if(t.action==Turn::Plug||t.action==Turn::Arrive){
            c.add(t.action==Turn::Plug?Stop:Destination);return c;
        }
        if(t.action==Turn::Roundabout){
            if(t.exit<1||t.exit>8){c.add(UnknownCircle);return c;}
            c.add(prefix);c.add(Roundabout);c.add(First+t.exit-1);return c;
        }
        if(t.action==Turn::Transport){
            c.add(strstr(t.instruction,"ferry")||strstr(t.instruction,"Ferry")?Ferry:FollowSigns);return c;
        }
        int clip=-1;
        switch(t.action){
        case Turn::Forward:
            if(strstr(t.instruction,"slip road"))clip=Slip;
            else if(!strcmp(t.instruction,"Take the exit")||!strcmp(t.instruction,"Take exit"))clip=Exit;
            else if(!strcmp(t.instruction,"Continue ahead"))clip=Continue;
            else return Cue(); // Unknown instruction or a simple road-name change.
            break;
        case Turn::SlightLeft:clip=KeepLeft;break;
        case Turn::Left:clip=Left;break;
        case Turn::SharpLeft:clip=HardLeft;break;
        case Turn::SlightRight:clip=KeepRight;break;
        case Turn::Right:clip=Right;break;
        case Turn::SharpRight:clip=HardRight;break;
        case Turn::UTurn:clip=TurnBack;break;
        default:return Cue();
        }
        c.add(prefix);c.add(clip);return c;
    }
};
struct Schedule {
    uint32_t id=0,stamp=0;
    int index=-1;
    uint64_t last=0;
    bool before=false,near=false;
    static bool active(const RouteBook& b,uint64_t now){
        // Native accepted guidance. Never talk over a mirrored phone route,
        // a pending offer, a lost fix or the browsing-only map.
        return b.preview&&b.ready(now)&&b.active()->nTurns&&!b.phone&&
            std::isfinite(b.progress)&&b.progress>=0;
    }
    bool same(const RouteBook& b)const{
        const Route* r=b.active();
        return r&&r->id==id&&r->stamp==stamp&&r->nTurns&&r->next(b.progress)==index;
    }
    Cue next(const RouteBook& b,uint64_t now,double kph){
        if(!active(b,now))return Cue();
        const Route& r=*b.active();
        const int i=r.next(b.progress);
        if(id!=r.id||stamp!=r.stamp){id=r.id;stamp=r.stamp;index=-1;}
        if(i<index)return Cue(); // A jittering GPS fix must not repeat a turn.
        if(i!=index){index=i;before=near=false;}
        const Turn& step=r.turns[i];
        const double metres=step.at-b.progress;
        if(near||metres<7||(last&&now>=last&&now-last<4700))return Cue();
        const double v=std::isfinite(kph)?kph/3.6:11.;
        const bool single=step.action==Turn::Plug||step.action==Turn::Arrive||
            step.action==Turn::Transport||(step.action==Turn::Roundabout&&(!step.exit||step.exit>8));
        // Speak once on approach, once near the turn. Use a distance only
        // when it matches the *current* fix, never an overdue announcement.
        const double ahead=v>=23?805.:v>=15?402.:v>=10?274.:183.;
        const double close=v>=19?183.:v>=10?91.44:45.72;
        if(metres>ahead*1.06)return Cue();
        int prefix=-1;
        if(single){
            if(metres>std::max(95.,v*10))return Cue();
            near=true;
        }else{
            if(metres<=close*1.08)near=true;
            else if(before||metres<close*1.65)return Cue();
            else before=true;
            const double distance[]={804.672,402.336,365.76,274.32,182.88,91.44,45.72};
            double best=.14;
            for(int j=0;j<7;j++){
                double diff=fabs(metres-distance[j])/distance[j];
                if(diff<best){prefix=Cue::HalfMile+j;best=diff;}
            }
            if(prefix<0&&!near){before=false;return Cue();}
        }
        Cue c=Cue::turn(step,prefix);
        if(c.count)last=now;
        else near=true;
        return c;
    }
};

struct Bank {
    enum {Rate=16000,MaxBytes=1024*1024,Table=(Cue::Count+1)*4,Body=20+Table};
    uint8_t* bytes=nullptr;
    Bank()=default;
    Bank(const Bank&)=delete;
    Bank& operator=(const Bank&)=delete;
    ~Bank(){free(bytes);}
    static bool valid(const uint8_t* p,size_t n){
        if(!p||n<=Body||n>MaxBytes||memcmp(p,"WLPROM01",8)||le32(p+8)!=Rate||
           le32(p+12)!=Cue::Count||crc(p+20,n-20)!=le32(p+16)||le32(p+20))return false;
        unsigned prior=0;
        for(int i=1;i<=Cue::Count;i++){
            unsigned off=le32(p+20+4*i);
            if(off<=prior||off>n-Body||off-prior>Rate*3)return false;
            prior=off;
        }
        return prior==n-Body;
    }
    bool open(const char* dir){
        if(bytes)return true;
        auto* p=static_cast<uint8_t*>(malloc(MaxBytes));
        if(!p||!valid(p,readFile(dir,"english.wlvoice",p,MaxBytes))){free(p);return false;}
        bytes=p;return true;
    }
    static int16_t decode(uint8_t val){
        unsigned b=255-val;
        int m=(((b&15)<<3)+132)<<((b>>4)&7);
        return int16_t((b&128)?132-m:m-132);
    }
};

// Playback thread only reads immutable clips and changes its own cursor.
// AudioPcm::close joins it before the UI can prepare a different cue.
struct Audio {
    enum {Lead=Bank::Rate*17/100,Tail=Bank::Rate/8,Gap=Bank::Rate/32,Max=Bank::Rate*10};
    int16_t pcm[Max];
    unsigned count=0,position=0,screenRate=0,phase=0;
    uint32_t state=0;
    bool done()const{return __atomic_load_n(&state,__ATOMIC_ACQUIRE)==2;}
    void reset(){__atomic_store_n(&state,0u,__ATOMIC_RELEASE);}
    void start(int rate){
        screenRate=unsigned(rate);position=phase=0;
        __atomic_store_n(&state,1u,__ATOMIC_RELEASE);
    }
    bool build(const Bank& bank,const Cue& cue){
        if(!bank.bytes||cue.count<1||cue.count>3)return false;
        count=Lead;
        memset(pcm,0,Lead*sizeof(int16_t));
        for(int i=0;i<cue.count;i++){
            if(cue.clips[i]<0||cue.clips[i]>=Cue::Count)return false;
            const auto* p=bank.bytes+20+cue.clips[i]*4;
            unsigned first=le32(p),end=le32(p+4);
            if(count+end-first+Gap+Tail>=Max)return false;
            for(unsigned j=first;j<end;j++)pcm[count++]=Bank::decode(bank.bytes[Bank::Body+j]);
            for(int j=0;j<Gap;j++)pcm[count++]=0;
        }
        for(int i=0;i<Tail;i++)pcm[count++]=0;
        return true;
    }
    static void render(void* ctx,int16_t* lr,int frames){
        auto& s=*static_cast<Audio*>(ctx);
        if(frames<=0||!lr)return;
        memset(lr,0,size_t(frames)*2*sizeof(*lr));
        if(__atomic_load_n(&s.state,__ATOMIC_ACQUIRE)!=1)return;
        const int rate=int(s.screenRate);
        for(int i=0;i<frames;i++){
            if(s.position+1>=s.count){
                __atomic_store_n(&s.state,2u,__ATOMIC_RELEASE);return;
            }
            const int a=s.pcm[s.position],b=s.pcm[s.position+1];
            const int v=(a*(rate-int(s.phase))+b*int(s.phase))/rate;
            lr[2*i]=lr[2*i+1]=int16_t(v);
            s.phase+=Bank::Rate;
            while(s.phase>=s.screenRate){s.phase-=s.screenRate;++s.position;}
        }
    }
};

struct Player {
    Bank bank;
    Audio sound;
    Schedule schedule;
    nbt::app::AudioPcm device;
    bool playing=false,testing=false;
    uint64_t until=0;
    void stop(){
        if(!playing)return;
        sound.reset();
        device.set_route_wanted(false);
        device.close();
        playing=testing=false;until=0;
    }
    bool begin(const Cue& c,const char* dir,uint64_t now){
        if(playing||!bank.open(dir)||!sound.build(bank,c))return false;
        if(!device.open(48000,&Audio::render,&sound,true))return false;
        const int rate=device.sample_rate();
        if(rate<8000||rate>48000){device.close();return false;}
        playing=true;
        until=now+1800+uint64_t(sound.count)*1000/Bank::Rate;
        sound.start(rate);return true;
    }
    // Called only by the visible app, never the collection service. Avoid
    // reserving a media route during silent stretches or when minimised.
    template<class T> void tick(T& t,const char* dir){
        if(t.demo||!t.prefs.speech){stop();t.voiceSample=false;return;}
        const bool example=t.voiceSample&&t.parkedEntry();
        t.voiceSample=false;
        if(playing){
            const bool valid=testing?t.parkedEntry():Schedule::active(t.book,t.now)&&schedule.same(t.book);
            if(t.now>=until&&!sound.done())t.voiceFailed=true;
            if(!valid||t.now>=until||sound.done())stop();
            else return;
        }
        Cue c=example?Cue::test():schedule.next(t.book,t.now,t.kph());
        if(c.count){
            t.voiceFailed=!begin(c,dir,t.now);
            testing=playing&&example;
        }
    }
};
} // namespace spoken
} // namespace wayline
