#pragma once
#include <cstring>

namespace wayline {
namespace atlas {
// Use the same calendar checks as Android's MapRegion.validDate, including
// for packages copied directly into Manager Files.
inline bool validDate(unsigned date){
    if(date<20200101||date>21001231)return false;
    const unsigned year=date/10000,month=date/100%100,day=date%100;
    if(!month||month>12||!day)return false;
    static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap=!(year%4)&&((year%100)||!(year%400));
    return day<=days[month-1]+unsigned(month==2&&leap);
}
// Stable on-disk spatial frames in whole degrees, not political boundaries.
// Do not change an origin once files exist. A wide extract can be split into
// smaller packs sharing the same frame. Keep MapRegion.java in sync.
struct Region {
    const char* code;
    const char* name;
    int west,north,east,south;
    bool left;
    bool uk()const{return !strcmp(code,"UK");}
    bool same(const Region& other)const{return !strcmp(code,other.code);}
    int gridWest()const{return uk()?-15000000:west*1000000;}
    int gridSouth()const{return uk()?48000000:south*1000000;}
    bool contains(int x,int y)const{
        return x>=west*1000000&&x<=east*1000000&&y>=south*1000000&&y<=north*1000000;
    }
    bool roadBounds(int x,int y)const{
        // Legacy UK graph includes outlying road segments beyond the drawing tiles.
        return uk()?(x>=-15000000&&x<=5000000&&y>=48000000&&y<=63000000):contains(x,y);
    }
    const char* legacy(char part)const{
        return part=='H'?"WLUKH002":part=='V'?"WLUKV001":part=='C'?"WLPOI001":"WLRNET01";
    }
    void tag(char part,char (&out)[9])const{
        if(uk())memcpy(out,legacy(part),9);
        else{memcpy(out,"WLxxV002",9);out[2]=code[0];out[3]=code[1];out[4]=part;}
    }
};
constexpr Region profiles[]={
    {"UK","United Kingdom",-10,62,3,49,true},
    {"IE","Ireland",-12,57,-4,50,true},
    {"LU","Luxembourg",5,51,7,49,false},
    {"BE","Belgium",2,52,7,49,false},
    {"NL","Netherlands",3,54,8,50,false},
    {"FR","France",-6,52,11,40,false},
    {"DE","Germany",5,56,16,47,false},
    {"AT","Austria",9,50,18,46,false},
    {"CH","Switzerland",5,48,11,45,false},
    {"IT","Italy",6,48,19,35,false},
    {"ES","Spain",-10,45,5,35,false},
    {"PT","Portugal",-10,43,-5,36,false},
    {"DK","Denmark",7,59,16,54,false},
    {"CZ","Czechia",11,52,20,48,false},
    {"PL","Poland",13,56,25,48,false},
    {"MT","Malta",13,37,16,35,true},
    {"CY","Cyprus",31,36,35,34,true},
    {"FN","Nord-Pas-de-Calais",1,52,5,49,false},
    {"US","United States",-180,73,-65,18,false},
};
inline const Region& home(){return profiles[0];}
inline const Region* profile(const char* code){
    for(const Region& r:profiles)if(!strcmp(code,r.code))return &r;
    return nullptr;
}
inline const Region* identify(const void* data,char part){
    if(!memcmp(data,home().legacy(part),8))return &home();
    const char* h=static_cast<const char*>(data);
    if(memcmp(h,"WL",2)||h[4]!=part||memcmp(h+5,"002",3))return nullptr;
    const char code[]={h[2],h[3],0};
    const Region* r=profile(code);
    return r&&!r->uk()?r:nullptr;
}
}
}
