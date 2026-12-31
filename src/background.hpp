#pragma once
#include "handset.hpp"
#include "music.hpp"
#include "nbt/app/lifecycle.hpp"
#include "nbt/app/companion.hpp"

namespace wayline {
namespace bridge {
// Foreground and background share one signed car-data list. The UI
// polls the driver inputs. The service tracks speed, air and the cluster range.
// The module runner provides NBT_DATA_DIR across the two processes. Its mmap
// is anonymous only, and its sockets are reserved for Manager channels. Use
// bounded local records, replaced atomically, with a short-lived UI lease.
// They are private to the application and never imported over Files.
// Manager can suspend the viewer without delivering a close event. Renew
// while visible, with room for a skipped renewal before releasing demand.
constexpr unsigned ViewerRenewMs=1500,ViewerLeaseMs=3300;
enum Action {Connect,Present,Enable,Disable,Clear,Handset,Disconnect=8,AllowShare,StopShare,ReadCodes,LearnOnStart,StartLearning,PauseLearning};
struct Command {
    uint64_t instance,viewer,when;
    uint32_t action,sequence;
    int64_t wall;
    Request message;
    uint32_t codeTicket,unitIndex,graphRate,panels,music;
};
// Send only the fine cells changed since the last atomic checkpoint, even
// when the viewer misses a frame. The full profile stays out of the fast
// graph replies and travels via the app's private file on a revision change.
struct Learning {
    enum {MaxChanges=8};
    struct Change {
        uint32_t row,column;
        Bin bin;
        RoadModel::Fit fit;
        FineGrid::Paired paired[FineGrid::Cells];
    } changes[MaxChanges]{};
    uint32_t enabled=1,settingError=0,saveError=0,revision=0,count=0;
    uint64_t due=0;
    void init(const char* dir);
    void set(const char* dir,Climate& p,bool on);
    void record(const char* dir,Climate& p,uint64_t now,const Sample& s,uint64_t last,double kph,double air,double elevation=NAN,bool mapped=false);
    bool checkpoint(const char* dir,Climate& p);
    bool valid()const;
    void apply(Climate& p)const;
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
    NowPlaying track;
    FaultResult codes;
    double kwh;
    uint64_t lastPositive,start;
    ReadingPoint tail[8],powerTail[8];
    uint32_t nPower;
    uint32_t sharing;
    uint32_t companionReady;
    PeakPair peaks;
    Climate::Thermal paired;
    uint32_t automatic,consentError;
    Learning learning;
    PowerHealth powerHealth;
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
// Local BMW readings follow the Manager grants on first launch. The
// stored override never controls phone sharing or manual fault scans.
bool localReadDefault(const char* dir,bool& error);
bool saveLocalReads(const char* dir,bool enabled);
bool fresh(uint64_t now,uint64_t when,int64_t wall);
void clear(const char* dir,const char* name);
struct Client {
    bool attached=false,alive=false,fault=false,rejoin=false;
    uint64_t viewer=0,instance=0,lastReply=0,nextPing=0,nextRead=0;
    unsigned seq=0,awaiting=0,history=0,revision=0;
    unsigned rate=0,panels=0;
    bool music=true;
    void listenForMusic(bool on){
        if(music!=on){music=on;nextPing=0;}
        if(!music)state.track=NowPlaying();
    }
    void foregroundRate(unsigned selection,unsigned show=0){
        if(rate!=selection||panels!=show){rate=selection;panels=show;nextPing=0;}
    }
    void shown(){
        // Read any pending acknowledgement before sending another command.
        // A new Connect also retrieves history gathered while suspended.
        if(attached){nextRead=nextPing=0;rejoin=true;}
    }
    const char* dir=nullptr;
    Reply state{};
    void init(const char* path);
    bool send(Action action,const Request* msg=nullptr,unsigned ticket=0,unsigned unit=0);
    void close();
    void tick(uint64_t now,RouteBook& book,Sample& sample,Sessions& sessions,Climate& climate);
};
// No video, controller, route file scanning, vector rendering or artwork.
int serve(nbt::app::Lifecycle& life);
}
}
