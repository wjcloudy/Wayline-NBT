#pragma once
#include "regions.hpp"
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

namespace wayline {
// Bytewise little-endian reads for the ARMv7 target. Never map an untrusted
// record directly onto an in-memory C++ structure.
inline uint32_t le32(const uint8_t* b) {
    return b[0]|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;
}
inline unsigned le16(const uint8_t* b) {return b[0]|unsigned(b[1])<<8;}
inline uint32_t crc(const uint8_t* ptr,size_t n){
    // IEEE CRC-32 for accidental corruption. Authentication belongs to Manager.
    static const uint32_t table[16]={
        0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
    uint32_t c=~0u;
    while(n--){
        c^=*ptr++;
        c=(c>>4)^table[c&15];
        c=(c>>4)^table[c&15];
    }
    return ~c;
}
struct Buffer {
    const uint8_t* p;
    size_t left;
    bool ok;
    Buffer(const uint8_t* ptr,size_t n):p(ptr),left(n),ok(true){}
    const uint8_t* take(size_t n){
        if(n>left||!ok){ok=false;return nullptr;}
        const uint8_t* a=p;p+=n;left-=n;return a;
    }
    unsigned u8(){auto a=take(1);return a?*a:0;}
    unsigned u16(){auto a=take(2);return a?le16(a):0;}
    uint32_t u32(){auto a=take(4);return a?le32(a):0;}
    int32_t i32(){uint32_t x=u32();return x>0x7fffffff?-int32_t(~x)-1:int32_t(x);}
    bool string(char* dest,size_t cap,size_t n){
        if(n>=cap){ok=false;return false;}
        const uint8_t* s=take(n);
        if(!s)return false;
        for(size_t i=0;i<n;i++)if(s[i]<32||s[i]>126){ok=false;return false;}
        memcpy(dest,s,n);dest[n]=0;return true;
    }
    bool finished()const{return ok&&!left;}
};
inline bool fileName(char* path,size_t cap,const char* dir,const char* name){
    if(!dir||!*dir)return false;
    int n=snprintf(path,cap,"%s/%s",dir,name);
    return n>0&&size_t(n)<cap;
}
inline FILE* fileAt(const char* dir,const char* name,const char* mode="rb"){
    char path[512];
    return fileName(path,sizeof path,dir,name)?fopen(path,mode):nullptr;
}
// Avoid thousands of 512-byte stdio calls across the Foundry runner for
// the native atlas, tile directory and feature payloads.
inline int openRead(const char* dir,const char* name){
    char file[512];
    return fileName(file,sizeof file,dir,name)?::open(file,O_RDONLY):-1;
}
inline bool readExact(int fd,uint8_t* data,size_t n){
    while(n){
        ssize_t got=::read(fd,data,std::min(n,size_t(65536)));
        if(got<0&&errno==EINTR)continue;
        if(got<=0)return false;
        n-=size_t(got);data+=got;
    }
    return true;
}
inline size_t readFile(const char* dir,const char* name,uint8_t* bytes,size_t limit){
    int f=openRead(dir,name);
    if(f<0)return 0;
    off_t n=lseek(f,0,SEEK_END);
    bool ok=n>0&&size_t(n)<=limit&&lseek(f,0,SEEK_SET)==0&&readExact(f,bytes,size_t(n));
    ::close(f);
    return ok?size_t(n):0;
}
inline bool storeFile(const char* dir,const char* name,const void* bytes,size_t n){
    char path[512],temp[520];
    if(!fileName(path,sizeof path,dir,name))return false;
    snprintf(temp,sizeof temp,"%s.tmp",path);
    FILE* f=fopen(temp,"wb");
    if(!f)return false;
    bool complete=fwrite(bytes,1,n,f)==n && fflush(f)==0;
    if(fclose(f)!=0)complete=false;
    if(complete && rename(temp,path)==0)return true;
    remove(temp);
    return false;
}
namespace atlas {
enum Kind { Unknown,Green,Water,Built,Coast,River,Rail,Service,Local,Tertiary,
            Secondary,Primary,Trunk,Motorway,Village,Town,City,Count };
constexpr int tileMax=32768;
constexpr unsigned maxTileBytes=1024*1024,maxTiles=100000;
constexpr uint32_t maxPackBytes=512u*1024*1024;
constexpr int maxPlugs=60000;
inline int shift(int layer){return 15+2*layer;}
inline uint32_t key(int z,int x,int y){return (z<<24)|(x<<12)|y;}
inline bool validKey(uint32_t k,const Region& r=home()){
    if((k>>24)>=4)return false;
    unsigned x=(k>>12)&4095,y=k&4095;
    if(r.uk())return x<410&&y<410;
    return x<=unsigned((r.east-r.west)*1000000>>shift(k>>24))&&
           y<=unsigned((r.north-r.south)*1000000>>shift(k>>24));
}
}
}
