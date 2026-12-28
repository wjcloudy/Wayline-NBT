#pragma once
#include "routes.hpp"
#include <cstdlib>

namespace wayline {
// GB postcode locations are representative points, not street addresses. Only
// the page directory is resident. Each search reads at most two 2 KiB pages.
struct PostalMatch {char code[8];Geo p;};
struct Suggestions {
    PostalMatch first[5]{};
    unsigned count=0;
    bool more=false;
    uint64_t next=0;
    static uint64_t bit(char ch){
        if(ch>='A'&&ch<='Z')return uint64_t(1)<<(ch-'A');
        if(ch>='0'&&ch<='9')return uint64_t(1)<<(26+ch-'0');
        return 0;
    }
    bool possible(char ch)const{return !next||(next&bit(ch));}
};
class Postcodes {
    enum {Rows=128,Width=16,Entry=12};
    int fd=-1;
    uint8_t* index=nullptr;
    unsigned pages=0;
    Postcodes(const Postcodes&)=delete;
    Postcodes& operator=(const Postcodes&)=delete;
    static bool valid(const uint8_t* code){
        unsigned len=0;
        while(len<8&&Suggestions::bit(code[len]))len++;
        if(len<5||len>7||code[0]<'A'||code[len-3]>'9'||code[len-2]<'A'||code[len-1]<'A')return false;
        for(unsigned i=len;i<8;i++)if(code[i])return false;
        return true;
    }
    unsigned upper(const char* key)const{
        unsigned lo=0,hi=pages;
        while(lo<hi){
            unsigned mid=(lo+hi)/2;
            if(memcmp(index+Entry*mid,key,8)<=0)lo=mid+1;else hi=mid;
        }
        return lo?lo-1:0;
    }
    bool load(unsigned page,uint8_t* block,unsigned n){
        const uint8_t* info=index+page*Entry;
        long off=20+pages*Entry+page*Rows*Width;
        if(lseek(fd,off,SEEK_SET)!=off||!readExact(fd,block,n*Width)||
           crc(block,n*Width)!=le32(info+8)||memcmp(block,info,8))return false;
        for(unsigned j=0;j<n;j++){
            const uint8_t* row=block+j*Width;
            if(!valid(row)||(j&&memcmp(row-Width,row,8)>=0))return false;
            Buffer b(row+8,8);Geo p=Geo::read(b);
            if(p.lon< -10000000||p.lon>3000000||p.lat<49000000||p.lat>62000000)return false;
        }
        return page+1==pages||memcmp(block+(n-1)*Width,info+Entry,8)<0;
    }
public:
    unsigned count=0,date=0;
    bool rejected=false;
    Postcodes()=default;
    ~Postcodes(){close();}
    void close(){
        if(fd>=0)::close(fd);
        free(index);index=nullptr;fd=-1;pages=count=date=0;
    }
    bool open(const char* dir){
        int file=openRead(dir,"gb.wlx");
        if(file<0){close();rejected=false;return false;}
        uint8_t head[20];
        bool ok=readExact(file,head,sizeof head)&&!memcmp(head,"WLPOST01",8);
        unsigned n=ok?le32(head+12):0;
        ok=ok&&n&&n<=2500000&&le32(head+8)>=20200101&&le32(head+8)<=21001231;
        unsigned total=ok?(n+Rows-1)/Rows:0,bytes=total*Entry;
        uint8_t* dirBytes=ok?static_cast<uint8_t*>(malloc(bytes)):nullptr;
        ok=dirBytes&&readExact(file,dirBytes,bytes)&&crc(dirBytes,bytes)==le32(head+16)&&
            lseek(file,0,SEEK_END)==long(20+bytes+n*Width);
        for(unsigned i=0;ok&&i<total;i++){
            const uint8_t* key=dirBytes+i*Entry;
            ok=valid(key)&&(!i||memcmp(key-Entry,key,8)<0);
        }
        if(!ok){
            ::close(file);free(dirBytes);rejected=true;return false;
        }
        close();
        index=dirBytes;fd=file;count=n;pages=total;date=le32(head+8);rejected=false;
        return true;
    }
    Suggestions find(const char* input){
        Suggestions out;
        size_t n=input?strnlen(input,8):0;
        if(!count||n<2||n>7)return out;
        char key[8]={};
        for(size_t i=0;i<n;i++){
            if(!Suggestions::bit(input[i]))return out;
            key[i]=input[i];
        }
        unsigned start=upper(key);
        key[n]=127;
        unsigned last=upper(key);
        for(unsigned page=start;page<=last&&page<start+2;page++){
            uint8_t block[Rows*Width];
            unsigned size=std::min(unsigned(Rows),count-page*Rows);
            if(!load(page,block,size)){rejected=true;return Suggestions();}
            for(unsigned j=0;j<size;j++){
                const uint8_t* row=block+j*Width;
                int order=memcmp(row,key,n);
                if(order<0)continue;
                if(order>0)return out;
                out.next|=Suggestions::bit(row[n]);
                if(out.count==5){out.more=true;continue;}
                PostalMatch& m=out.first[out.count++];
                memcpy(m.code,row,8);Buffer b(row+8,8);m.p=Geo::read(b);
            }
        }
        // Omit character predictions unless all matching rows have been read.
        if(last>=start+2){out.next=0;out.more=true;}
        return out;
    }
};
}
