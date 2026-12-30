#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "nbt/app/diag.hpp"

namespace wayline {
// I01 address list, matched to OVMS vehicle_bmwi3. Each individual
// controller also needs a 'codes' grant in the signed full package.
struct Unit {
    uint8_t address;
    const char *tag,*name;
};
static const Unit units[]={
    {0x07,"SME","High-voltage battery"},{0x14,"LIM","Charging interface"},
    {0x15,"KLE","On-board charger"},{0x1a,"EME","Electric drive"},
    {0x12,"EDM","Motor electronics"},{0x29,"DSC","Stability and tyres"},
    {0x30,"EPS","Power steering"},{0x40,"BDC","Body electronics"},
    {0x78,"IHX","Heating and A/C"}
};
constexpr int unitCount=sizeof(units)/sizeof(*units);
struct Fault {
    uint32_t raw=0;
    unsigned id()const{return raw>>8;}
    unsigned bits()const{return raw&255;}
    unsigned priority()const{return bits()&1?0:bits()&8?1:2;}
    const char* state()const{return bits()&1?"Active":bits()&8?"Stored":"Pending";}
};
struct FaultResult {
    using D=nbt::app::Diag;
    static constexpr unsigned Max=32;
    uint64_t at=0;
    uint32_t ticket=0;
    uint16_t total=0;
    uint8_t unit=0,status=0,via=0,nrc=0,count=0,active=0;
    Fault list[Max];
    bool valid()const{
        if(status>D::kCancelled||unit>=unitCount||via>D::kViaMost||count>Max||
            count>total||(count!=total&&count!=Max)||active>total||total>1021||
            ((status||nrc)&&total))return false;
        for(int k=0;k<count;k++)if(!list[k].id()||!(list[k].bits()&13))return false;
        return true;
    }
    bool answered()const{return at&&!status&&!nrc;}
    bool decode(const uint8_t* p,size_t n){
        // Reject wrong UDS service, sub-function and truncated records.
        if(!p||n<3||n>4090)return false;
        if(n==3&&p[0]==0x7f&&p[1]==0x19&&p[2]){nrc=p[2];return true;}
        if(p[0]!=0x59||p[1]!=2||!(p[2]&13)||((n-3)%4))return false;
        for(size_t off=3;off<n;off+=4){
            Fault code;
            for(int j=0;j<4;++j)code.raw=code.raw*256u+p[off+j];
            if(!(code.bits()&13))continue;
            if(!code.id())return false;
            ++total;
            if((code.bits()&1)&&active<255)++active;
            unsigned at=count;
            while(at&&code.priority()<list[at-1].priority()){
                if(at<Max)list[at]=list[at-1];
                --at;
            }
            if(at<Max)list[at]=code;
            if(count<Max)++count;
        }
        return true;
    }
    const char* answer()const{
        if(!at)return "Unread";
        if(nrc)return "Unit declined";
        switch(status){
            case D::kOk:return active?"Active":total?"Codes found":"No codes";
            case D::kTimeout:return "No reply";
            case D::kNoRoute:return "No route";
            case D::kNotParked:return "Park first";
            case D::kBusy:return "Tester busy";
            case D::kNoChannel:return "No channel";
            case D::kRefused:return "No permission";
            case D::kCancelled:return "Stopped";
            default:return "Invalid reply";
        }
    }
};
struct FaultScan {
    enum Note {Idle,Working,Complete,Interrupted,Busy,NeedPark,Lost};
    Note note=Idle;
    FaultResult result[unitCount];
    int cursor=0,unit=-1,detail=0,job=-1,last=-1;
    unsigned serial=0,pending=0;
    uint64_t deadline=0,after=0;
    bool busy()const{return job>=0;}
    int focus()const{return unit<0?cursor:detail;}
    int rows()const{return unit<0?unitCount+1:result[unit].count+1;}
    int top()const{return std::max(0,std::min(rows()-5,focus()-2));}
    void rotate(int d){
        int n=rows();
        int& row=unit<0?cursor:detail;
        row=(row+n+d%n)%n;
    }
    void stop(Note reason){
        if(busy())note=reason;
        job=last=-1;deadline=after=0;pending=0;
    }
    void open(){unit=cursor-1;detail=0;}
    void start(){
        job=unit<0?0:unit;last=unit<0?unitCount-1:unit;
        for(int i=job;i<=last;++i)result[i]=FaultResult();
        detail=0;pending=0;note=Working;after=0;
    }
    unsigned ticket(uint64_t now){
        if(!serial)serial=unsigned(now);
        if(++serial==0)++serial;
        deadline=now+8000;pending=serial;return pending;
    }
    bool accept(const FaultResult& reply,uint64_t now){
        if(!busy()||!pending||!reply.at||reply.at>now||reply.ticket!=pending||reply.unit!=job||!reply.valid())return false;
        result[job]=reply;pending=0;
        if(reply.status==FaultResult::D::kNotParked)stop(NeedPark);
        else if(reply.status==FaultResult::D::kBusy)stop(Busy);
        else if(reply.status==FaultResult::D::kNoChannel)stop(Lost);
        else if(job==last)stop(Complete);
        else {++job;after=now+480;}
        return true;
    }
};
}
