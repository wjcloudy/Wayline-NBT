#include "spoken.hpp"
#include <cassert>
#include <cstdio>

using namespace wayline;
using namespace wayline::spoken;

static RouteBook b;
static Audio sound;

int main(int argc,char** argv){
    Route& r=b.routes[0];r.id=7;r.stamp=520;r.nTurns=3;
    r.turns[0].action=Turn::Roundabout;r.turns[0].at=1000;r.turns[0].exit=5;
    r.turns[1].action=Turn::Left;r.turns[1].at=1400;
    r.turns[2].action=Turn::Arrive;r.turns[2].at=1650;
    Schedule s;
    uint64_t now=13000;
    b.matched=true;b.fixAt=now;b.progress=195;b.selected=1;
    assert(!s.next(b,now,100).count); // A file in the library is not guidance.
    b.preview=true;b.phone=true;assert(!s.next(b,now,100).count);
    b.phone=false;b.waiting=true;assert(!s.next(b,now,100).count);
    b.waiting=false;b.off=true;assert(!s.next(b,now,100).count);
    b.off=false;assert(!s.next(b,now+8001,100).count);
    Cue far=s.next(b,now,100);
    assert(far.count==3&&far.clips[0]==Cue::HalfMile&&far.clips[1]==Cue::Roundabout&&
           far.clips[2]==Cue::First+4&&s.same(b));
    b.fixAt=now+=6000;assert(!s.next(b,now,100).count);
    b.progress=817;
    Cue near=s.next(b,now,100);
    assert(near.count==3&&near.clips[0]==Cue::Yards200);
    b.progress=990;b.fixAt=now+=8000;assert(!s.next(b,now,100).count);
    b.progress=1217;assert(!s.same(b));
    Cue left=s.next(b,now,25);
    assert(left.count==2&&left.clips[0]==Cue::Yards200&&left.clips[1]==Cue::Left);
    b.progress=1354;assert(!s.next(b,now+3200,25).count);
    b.fixAt=now+=5000;assert(s.next(b,now,25).clips[0]==Cue::Yards50);
    b.progress=955;b.fixAt=now+=6000;assert(!s.next(b,now,25).count); // GPS jitter.
    b.progress=1540;assert(!s.next(b,now,25).count);
    b.progress=1580;assert(s.next(b,now,25).clips[0]==Cue::Destination);
    b.progress=1600;b.fixAt=now+=5000;assert(!s.next(b,now,25).count);
    r.stamp++;assert(!s.same(b));
    b.progress=908;r.turns[0].exit=9;assert(s.next(b,now,25).clips[0]==Cue::UnknownCircle);
    Turn f{};f.action=Turn::Forward;
    assert(!Cue::turn(f).count);
    strcpy(f.instruction,"Take the slip road");
    Cue slip=Cue::turn(f,Cue::QuarterMile);
    assert(slip.count==2&&slip.clips[1]==Cue::Slip);

    Bank bank;assert(bank.open("assets"));
    size_t size=Bank::Body+le32(bank.bytes+20+4*Cue::Count);
    assert(!Bank::valid(bank.bytes,size-1));
    bank.bytes[Bank::Body+20]^=32;assert(!Bank::valid(bank.bytes,size));
    bank.bytes[Bank::Body+20]^=32;assert(Bank::valid(bank.bytes,size));
    assert(!sound.build(bank,Cue()));
    for(int i=0;i<Cue::Count;i++){
        Cue c;c.add(i);assert(sound.build(bank,c));
        assert(sound.count>Audio::Lead+Audio::Tail+Bank::Rate/4);
        int peak=0;
        for(unsigned j=0;j<sound.count;j++)peak=std::max(peak,abs(int(sound.pcm[j])));
        assert(peak>800&&peak<32500);
    }
    FILE* output=argc==2?fopen(argv[1],"wb"):nullptr;
    assert(argc!=2||output);
    for(auto c:{Cue::test(),far,left,slip}){
        assert(sound.build(bank,c));
        if(output)assert(fwrite(sound.pcm,sizeof(int16_t),sound.count,output)==sound.count);
        for(int rate:{44100,48000}){
            int16_t lr[2*512];sound.start(rate);
            unsigned frames=0;bool signal=false;
            while(!sound.done()){
                Audio::render(&sound,lr,512);
                for(unsigned i=0;i<512;i++){
                    assert(lr[2*i]==lr[2*i+1]);
                    if(!frames)assert(!lr[2*i]);
                    signal|=lr[2*i]!=0;
                }
                frames+=512;assert(frames<10u*rate);
            }
            assert(signal&&abs(int(frames)-int(double(sound.count)*rate/Bank::Rate))<=512);
            sound.reset();
            Audio::render(&sound,lr,512);for(auto x:lr)assert(!x);
        }
    }
    if(output)assert(fclose(output)==0);
    puts("Spoken guidance OK: fresh accepted routes only, timed approaches, fifth exit, jitter, all clips, 44.1/48 kHz stereo.");
}
