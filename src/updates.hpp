#pragma once
#include <cstdio>
#include <cstring>
#include <stdint.h>
#include <time.h>

// Both formats are fixed to the London-Oxford corridor. No variable-sized
// allocation, paths, strings, or drawing coordinates come from a pack.
namespace wayline {
struct Updates {
    enum { mapBytes = 920*540*2, oldBytes = 672*363*4 };
    alignas(4) unsigned char map[mapBytes];
    bool external=false, legacy=false;
    int from=0,to=0,delay=0;
    int64_t stamp=0;

    static FILE* open(const char* dir,const char* name){
        if(!dir||!*dir)return nullptr;
        char path[512];
        int len=snprintf(path,sizeof path,"%s/%s",dir,name);
        return len>0 && len<int(sizeof path)?fopen(path,"rb"):nullptr;
    }
    void loadMap(const char* dir){
        external=false;
        FILE* file=open(dir,"m40.wlmap");
        if(!file)return;
        unsigned char head[8];
        if(fread(head,1,8,file)==8){
            legacy=memcmp(head,"WLM40V01",8)==0;
            const size_t n=legacy?oldBytes:mapBytes;
            external=(legacy || !memcmp(head,"WLM40V02",8)) &&
                fread(map,1,n,file)==n && fgetc(file)==EOF && !ferror(file);
        }
        fclose(file);
    }
    static uint32_t word(const unsigned char* b){
        return b[0]|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;
    }
    bool parse(const unsigned char* b,int64_t now){
        delay=0;
        if(memcmp(b,"WLT40V01",8))return false;
        stamp=word(b+8);
        unsigned a=word(b+12),z=word(b+16),d=word(b+20);
        if(stamp<1700000000 || now<stamp || now-stamp>=900 ||
            a>=z || z>5424 || !d || d>180)return false;
        from=int(a);to=int(z);delay=int(d);
        return true;
    }
    void traffic(const char* dir){
        delay=0;
        FILE* file=open(dir,"m40.wltraf");
        if(!file)return;
        unsigned char b[24];
        struct timespec ts={};
        if(fread(b,1,24,file)==24 && fgetc(file)==EOF && !ferror(file) &&
           clock_gettime(CLOCK_REALTIME,&ts)==0)parse(b,ts.tv_sec);
        fclose(file);
    }
};
}
