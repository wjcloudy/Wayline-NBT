#pragma once
#include "diagnostics.hpp"

namespace wayline {
// A phone may volunteer existing OBD readings. The car accepts them only
// for a locally enabled session and never merges two power meters.
struct BatteryRelay {
    Sample latest;
    uint64_t began=0;
    int64_t start=0;
    uint32_t stamp=0;
    bool active(uint64_t now)const{return began&&now>=began;}
    void stop(){began=0;latest=Sample();stamp=0;}
    void allow(uint64_t now,int64_t utc){
        stop();start=utc;began=now;
    }
    Sample sample(uint64_t now)const{
        if(!active(now)||!latest.powerAt||now<latest.powerAt||now-latest.powerAt>=6000)return Sample();
        return latest;
    }
    static bool unpack(const char* text,uint8_t* dest){
        if(!text||strlen(text)!=24)return false;
        const char* alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        for(unsigned i=0;i<6;++i){
            unsigned word=0;
            for(unsigned j=0;j<4;++j){
                const char* c=strchr(alphabet,text[4*i+j]);
                if(!c)return false;
                word=word*64+unsigned(c-alphabet);
            }
            dest[3*i]=uint8_t(word>>16);dest[3*i+1]=uint8_t(word>>8);dest[3*i+2]=uint8_t(word);
        }
        return true;
    }
    bool accept(const char* raw,uint64_t now,int64_t utc){
        uint8_t v[18];
        if(!active(now)||!unpack(raw,v))return false;
        uint32_t time=(Pack::word(v)<<16)|Pack::word(v+2);
        if(time<1700000000u||time<start||time<=stamp||time>utc||utc-time>=4)return false;
        uint64_t age=uint64_t(utc-time)*1000;
        if(now<=age||now-age<=latest.powerAt)return false;
        Sample s;
        const uint64_t when=now-age;
        unsigned volts=Pack::word(v+4),soc=Pack::word(v+8);
        int amps=int(Pack::word(v+6));
        if(amps>=32768)amps-=65536;
        if(volts<20000||volts>45000||amps< -6000||amps>6000||(soc>1000&&soc!=4095))return false;
        Pack& p=s.pack;
        p.volts=volts/100.;p.amps=amps/10.;s.powerAt=when;
        if(soc!=4095){p.soc=soc/10.;s.levelAt=when;}
        uint64_t tail=0;
        for(unsigned i=10;i<18;i++)tail=(tail<<8)|v[i];
        if((tail>>60)!=1)return false;
        unsigned low=(tail>>48)&4095,high=(tail>>36)&4095,mean=(tail>>24)&4095;
        unsigned minV=(tail>>12)&4095,maxV=tail&4095;
        if(low!=4095||high!=4095||mean!=4095){
            if(low>mean||mean>high||high>1800)return false;
            p.low=low*.1-60;p.temp=mean*.1-60;p.high=high*.1-60;
            s.tempAt=when;
        }
        if(minV!=4095||maxV!=4095){
            if(minV>maxV||maxV>4000)return false;
            p.minMv=minV+1000;p.maxMv=maxV+1000;s.cellAt=when;
        }
        s.any=true;latest=s;stamp=time;return true;
    }
};
}
