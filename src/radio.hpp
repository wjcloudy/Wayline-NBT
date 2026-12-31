#pragma once
#include "nbt/most_wire.h"
#include <poll.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cmath>

namespace wayline {
// FBlock Vehicle, CarSpeed Status. Passive viewer only. The observed
// stream has no sender timestamp. Retain the most recent sample for a
// fraction of a second and require agreement with the independent CDS
// value. This must never supply a parked decision or start diagnostics.
struct SpeedBroadcast {
    double kph=NAN;
    uint64_t at=0,interval=0;
    void drop(){kph=NAN;at=interval=0;}
    void receive(const uint8_t* p,size_t n,uint64_t now){
        if(!p||n!=2){drop();return;}
        const unsigned raw=unsigned(p[0])*256+p[1];
        if(raw>250*64){drop();return;} // includes 0xffff
        if(!at||now<at||now-at>=500)interval=0;
        else if(now>at)interval=now-at;
        kph=double(raw)/64;at=now;
    }
    bool usable(uint64_t now,double cds)const{
        return std::isfinite(cds)&&cds>0&&interval&&at<=now&&now-at<450&&
            std::isfinite(kph)&&fabs(cds-kph)<8&&kph>0;
    }
};
// Receive-only, viewer-only. No commands, device registration or explicit
// subscriptions. Radio text is not proof of the currently audible source.
struct Radio {
    SpeedBroadcast road;
    int fd=-1;
    bool up=false,dab=false;
    uint64_t serviceAt=0,textAt=0;
    unsigned reports=0;
    // Passive counts for the two undocumented controller touch functions.
    // No decoding, retention of payloads or effect on the control stream.
    unsigned pad41=0,pad4c=0;
    char service[49]={},info[97]={};
    void clear(){textAt=serviceAt=0;info[0]=service[0]=0;}
    void attach(bool allowed){
        if(!allowed)return;
        const char* value=getenv("NBT_MOST_FD");
        if(!value||!*value||strspn(value,"0123456789")!=strlen(value))return;
        long n=strtol(value,nullptr,10);
        if(n>=3&&n<=65535)fd=int(n);
    }
    void expire(uint64_t now){
        if(now<serviceAt||now-serviceAt>=60000){serviceAt=0;service[0]=0;}
        if(now<textAt||now-textAt>=30000){textAt=0;info[0]=0;}
    }
    // Foundry names these functions but does not specify their text
    // encoding on this firmware. Only use an unambiguous printable run.
    static bool extract(const uint8_t* b,size_t len,char* out,size_t capacity){
        if(!b||!len||len>512||capacity<2)return false;
        size_t best=0;
        char result[97]={};
        for(unsigned step=1;step<=2;step++){
            for(unsigned off=0;off<step;off++){
                char text[97]={};
                unsigned letters=0;
                size_t n=0;
                for(size_t i=off;i<len+step;i+=step){
                    unsigned c=i<len?b[i]:0;
                    if(step==2&&!((i&&i<=len&&b[i-1]==0)||(i+1<len&&b[i+1]==0)))c=0;
                    if(c>=32&&c<127){
                        if(c==' '&&(!n||text[n-1]==' '))continue;
                        if(n<96){
                            if((c>='A'&&c<='Z')||(c>='a'&&c<='z'))letters++;
                            text[n++]=char(c);
                        }
                    }else{
                        while(n&&text[n-1]==' ')--n;
                        if(letters>=2&&n>=3&&n>best){best=n;memcpy(result,text,n);result[n]=0;}
                        n=letters=0;
                    }
                }
            }
        }
        if(!best)return false;
        if(best>=capacity)best=capacity-1;
        memcpy(out,result,best);out[best]=0;
        return true;
    }
    void packet(const uint8_t* data,size_t bytes,uint64_t now,bool music=true){
        int kind=nbt_most_wire_type(data,bytes);
        if(kind==NBT_MOST_WIRE_STATE){
            nbt_most_wire_state state{};
            if(!nbt_most_wire_decode_state(data,bytes,&state)){
                up=state.link==NBT_MOST_LINK_UP;
                if(!up){clear();road.drop();}
            }
            return;
        }
        if(kind!=NBT_MOST_WIRE_MESSAGE)return;
        nbt_most_wire_message m{};
        if(nbt_most_wire_decode_message(data,bytes,&m)||m.op!=0xc)return;
        if(m.fblock==0x05&&m.fkt==0x221){
            road.receive(m.data,m.length,now);return;
        }
        if(m.fblock==0xe5){
            if(m.fkt==0xc41&&pad41<99999)pad41++;
            if(m.fkt==0xc4c&&pad4c<99999)pad4c++;
            return;
        }
        if(!music)return;
        bool digital=m.fblock==0x43;
        if(!digital&&m.fblock!=0x40)return;
        bool name=m.fkt==(digital?0xc13:0xc0f);
        if(!name&&m.fkt!=0xc2b&&m.fkt!=(digital?0x420:0xc2d))return;
        up=true;
        if(reports<999999)reports++;
        char label[97]={};
        bool ok=extract(m.data,m.length,label,name?sizeof service:sizeof info);
        // RadioText+ may be only content descriptors. Neither a binary
        // record nor an empty tag should erase a usable station name.
        if(!ok)return;
        if(dab!=digital||(name&&strcmp(service,label)))clear();
        dab=digital;
        if(name){
            memcpy(service,label,sizeof service);serviceAt=ok?now:0;
        }else{
            memcpy(info,label,sizeof info);textAt=ok?now:0;
        }
    }
    void readUpdates(uint64_t now,bool music=true){
        expire(now);
        if(fd<0)return;
        for(int k=0;k<16;k++){
            pollfd ready={fd,POLLIN,0};
            if(poll(&ready,1,0)<=0)return;
            if(!(ready.revents&POLLIN)){fd=-1;up=false;clear();road.drop();return;}
            uint8_t data[NBT_MOST_WIRE_RECORD_MAX];
            auto n=read(fd,data,sizeof data);
            if(n<=0){fd=-1;up=false;clear();road.drop();return;}
            packet(data,size_t(n),now,music);
        }
    }
};
}
