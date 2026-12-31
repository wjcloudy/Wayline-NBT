#pragma once
#include "routes.hpp"

// An optional, read-only graph. The drawing tiles are never used for
// routing. All offsets and page checksums are checked on demand.
namespace wayline {
namespace offline {
enum Result {Idle,Searching,Ready,Missing,Bad,OriginFar,DestinationFar,NoPath,TooLarge,Cancelled,TooClose};
struct Stats {
    unsigned date=0,pages=0,visited=0,segments=0;
    double from=0,to=0;
    const atlas::Region* region=nullptr;
};
struct Query {
    Geo start,end;
    double heading=NAN; // clockwise from true north, radians
    uint32_t id=0,stamp=0;
    double capacity=37.9,efficiency=3.7;
    unsigned reserve=10,target=80;
    char name[53]={};
};
const char* reason(Result r);
typedef bool (*Stop)(void*);
Result inspect(int fd,Stats& out);
Result calculate(int fd,const Query& query,Route& out,Stats& stats,Stop stop=nullptr,void* user=nullptr);
}
}
