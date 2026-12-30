#include "router.hpp"
#include <chrono>
#include <cstdlib>
#include <cstdio>
using namespace wayline;
static Route r;
static void point(Geo p){printf("%.6f,%.6f",p.lat*1e-6,p.lon*1e-6);}
int main(int argc,char** argv){
    if(argc<6)return 2;
    offline::Query q;q.id=1;q.stamp=1800000000;
    q.start=Geo::degrees(atof(argv[3]),atof(argv[2]));
    q.end=Geo::degrees(atof(argv[5]),atof(argv[4]));
    auto then=std::chrono::steady_clock::now();
    int fd=open(argv[1],O_RDONLY);
    offline::Stats stats;
    offline::Result s=offline::calculate(fd,q,r,stats);
    if(fd>=0)close(fd);
    printf("%s %s, %u pages, %u settled, %u segments, %.2fms\n",argv[1],offline::reason(s),stats.pages,stats.visited,stats.segments,
    std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-then).count());
    if(s!=offline::Ready)return 1;
    point(r.line[0].p);printf(" -> ");point(r.line[r.count-1].p);
    printf(" (%.1f/%.1fm snap) %um in %us, %u points, %u turns\n",stats.from,stats.to,r.length,r.seconds,r.count,r.nTurns);
    for(unsigned i=0;i<r.nTurns;++i){
        auto& t=r.turns[i];
        printf("%6um %-24s %s\n",t.at,t.instruction,t.road);
    }
}
