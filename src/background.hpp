#pragma once
#include "handset.hpp"
#include "battery_relay.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/companion.hpp"

namespace wayline {
namespace bridge {
// The module runner provides NBT_DATA_DIR across the two processes. Its mmap
// is anonymous only, and its sockets are reserved for Manager channels. Use
// bounded local records, replaced atomically, with a short-lived UI lease.
// They are private to the application and never imported over Files.
enum Action {Connect,Present,Enable,Disable,Clear,Handset,AllowRelay,StopRelay,Disconnect,AllowShare,StopShare};
struct Command {
    uint64_t instance,viewer,when;
    uint32_t action,sequence;
    int64_t wall;
    Request message;
};
struct Reply {
    uint64_t instance,viewer,when;
    int64_t wall;
    uint32_t actionSeq,enabled,available,status,failed;
    uint32_t profileError,confirmed,nTail,history;
    Sample sample;
    Moving moving;
    Bin climate[Climate::Temps][Climate::Speeds];
    char event[25];
    Receipt receipt;
    double kwh;
    uint64_t lastPositive,start;
    ReadingPoint tail[8];
    uint32_t sharing;
    uint64_t shareUntil;
    uint32_t phoneMode; // 0 unavailable, 1 off, 2 phone meter for this session
};
template<class T> bool write(const char* dir,const char* file,const T& p){
    uint8_t buf[sizeof(T)+8];
    memcpy(buf,"WLB2",4);memcpy(buf+8,&p,sizeof p);
    uint32_t sum=crc(buf+8,sizeof p);
    memcpy(buf+4,&sum,4);
    return storeFile(dir,file,buf,sizeof buf);
}
template<class T> bool read(const char* dir,const char* file,T& p){
    uint8_t buf[sizeof(T)+8];
    if(readFile(dir,file,buf,sizeof buf)!=sizeof buf||memcmp(buf,"WLB2",4)||
       le32(buf+4)!=crc(buf+8,sizeof p))return false;
    memcpy(&p,buf+8,sizeof p);return true;
}
bool fresh(uint64_t now,uint64_t when,int64_t wall);
void clear(const char* dir,const char* name);
struct Client {
    bool attached=false,alive=false,fault=false;
    uint64_t viewer=0,instance=0,lastReply=0,nextPing=0,nextRead=0;
    unsigned seq=0,awaiting=0,history=0;
    const char* dir=nullptr;
    Reply state{};
    void init(const char* path);
    bool send(Action action,const Request* msg=nullptr);
    void close();
    void tick(uint64_t now,RouteBook& book,Sample& sample,Sessions& sessions,Climate& climate);
};
// No video, controller, route file scanning, vector rendering or artwork.
int serve(nbt::app::Lifecycle& life);
}
}
