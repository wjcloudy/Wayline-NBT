// White-box check of the exact endpoint matcher in the signed build.
// Include the implementation once in this standalone diagnostic executable.
// The car itself never evaluates an alternate origin to force a route.
#include "router.cpp"
#include <cassert>
#include <cstdio>
#include <memory>
using namespace wayline;
using namespace wayline::offline;

static Route result;
int main(int argc,char** argv){
    if(argc!=2)return 2;
    int fd=open(argv[1],O_RDONLY);
    std::unique_ptr<Engine> engine(new Engine);
    Stats stats;
    engine->fd=fd;engine->stats=&stats;
    engine->stopped=nullptr;engine->user=nullptr;engine->heading=NAN;
    if(engine->h.load(fd)!=Ready)return 3;
    Query q;q.stamp=1800000000;
    char cmd;
    int x,y;
    while(scanf(" %c %d %d",&cmd,&x,&y)==3){
        Geo p={x,y};
        if(cmd=='D'){
            stats=Stats();engine->candidates=0;engine->error=Bad;
            for(auto& entry:engine->cache)entry.index=none;
            Snap goal;
            bool ok=engine->locate(p,goal,false);
            if(!ok&&engine->error!=DestinationFar)return 4;
            printf("pin %.6f\n",ok?goal.distance:-1.);
        }else if(cmd=='R'){
            if(scanf("%d %d",&x,&y)!=2)return 5;
            q.start=p;q.end={x,y};++q.id;
            Result outcome=calculate(fd,q,result,stats);
            switch(outcome){
            case Ready:
                assert(stats.from<=65&&stats.to<=120);
                assert(result.nTurns&&result.length&&result.seconds&&result.count>1);
                assert(result.turns[result.nTurns-1].at==result.length);
                assert(q.start.metres(result.line[0].p)<=65.3);
                assert(q.end.metres(result.line[result.count-1].p)<=120.3);
                for(unsigned i=1;i<result.nTurns;i++)
                    assert(result.turns[i].at>=result.turns[i-1].at);
                puts("route");
                break;
            case NoPath:puts("no-path");break;
            case OriginFar:puts("start-distance");break;
            case DestinationFar:puts("end-distance");break;
            default:fprintf(stderr,"Unexpected status %s\n",reason(outcome));return 6;
            }
        }else return 7;
    }
    close(fd);
    return 0;
}
