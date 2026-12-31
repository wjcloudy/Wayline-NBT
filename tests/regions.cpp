// Opt-in test using the Luxembourg pack. It also exports a route for the UI replay.
#include "router.hpp"
#include <cassert>
#include <cstdio>
using namespace wayline;
static Route route;
static RouteBook book,restored;
int main(int argc,char** argv){
    if(argc!=3)return 2;
    int fd=open(argv[1],O_RDONLY);assert(fd>=0);
    offline::Query q;q.id=314159;q.stamp=1800000000;
    q.start=Geo::degrees(6.130020,49.599660);
    q.end=Geo::degrees(6.219801,49.615774);
    snprintf(q.name,sizeof q.name,"Luxembourg");
    offline::Stats stats;
    assert(offline::calculate(fd,q,route,stats)==offline::Ready);
    close(fd);
    assert(stats.region&&stats.region->same(*atlas::profile("LU"))&&!stats.region->left&&route.nTurns>0);
    unsigned cycles=0;
    for(unsigned i=0;i<route.nTurns;i++){
        const auto& t=route.turns[i];
        assert(t.rightTraffic);
        if(t.action==Turn::Roundabout){
            printf("Roundabout at %um, exit %u\n",t.at,unsigned(t.exit));
            assert(t.exit>0);
            ++cycles;
        }
    }
    assert(cycles>=1);
    book.accept(route,0,true);
    uint32_t hash=0;assert(book.cacheLocal(argv[2],hash));
    assert(restored.restoreOffer(argv[2],q.id,q.stamp,hash,true));
    const auto* resume=restored.active();
    assert(resume&&resume->nTurns==route.nTurns);
    for(unsigned i=0;i<route.nTurns;i++){
        const auto& a=route.turns[i];const auto& b=resume->turns[i];
        assert(a.rightTraffic==b.rightTraffic&&a.at==b.at&&a.action==b.action&&a.exit==b.exit);
    }
    printf("PASS %u m across Luxembourg, %u turns, %u right-traffic roundabouts before and after resume\n",
           route.length,route.nTurns,cycles);
}
