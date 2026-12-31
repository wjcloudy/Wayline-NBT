#include "atlas.hpp"
#include <cstdio>
#include <cassert>
using namespace wayline;
struct Summary {
    unsigned roads=0,towns=0,water=0,labels=0;
    void feature(unsigned type,const char* s,int,int,int,const uint8_t*,unsigned){
        using namespace atlas;
        roads+=type>=Service&&type<=atlas::Motorway;
        towns+=type>=Village;
        water+=type==Water;
        labels+=*s!=0;
    }
};
int main(int argc,char** argv){
    using namespace atlas;
    if(argc!=2 && argc!=3)return 2;
    Tiles m;
    Chargers c;
    assert(m.open(argv[1])&&!m.rejected);
    assert(c.open(argv[1],m.region)&&!c.rejected&&c.count&&m.date==c.date);
    Summary summary;
    unsigned maxBytes=0;
    for(unsigned i=0;i<m.count();i++){
        TileView e=m.entry(i);
        assert(m.find(e.k).offset==e.offset);
        if(!m.draw(e,summary)){
            fprintf(stderr,"Invalid tile %u at offset %u\n",e.k,e.offset);return 1;
        }
        maxBytes=std::max(maxBytes,e.bytes);
    }
    assert(summary.roads>0&&summary.towns>0);
    printf("PASS %u %u tiles (%u bytes max), %u road records across levels, %u charge POIs\n",
           m.date,m.count(),maxBytes,summary.roads,c.count);
    if(argc==3)assert(strcmp(argv[2],"uk")==0?m.region->uk():!strcmp(m.region->code,argv[2]));
    if(argc==3&&m.region->uk()){
        const Geo cities[]={Geo::degrees(-.13,51.51),Geo::degrees(-1.257,51.75),Geo::degrees(-3.18,51.48),
            Geo::degrees(-3.19,55.95),Geo::degrees(-5.93,54.60),Geo::degrees(-1.144,60.15),
            Geo::degrees(-5.54,50.12)};
        const char* names[]={"London","Oxford","Cardiff","Edinburgh","Belfast","Lerwick","Penzance"};
        for(int i=0;i<7;i++){
            Geo q=cities[i];
            auto b=Box::around(q,10000,10000,0);
            unsigned weight=m.weight(b,0);
            Nearby out[4];
            int n=c.nearby(q,out,4,false);
            assert(weight&&n>0);
            printf("PASS %s roads present, nearest listed station %.2f mi (straight line)\n",names[i],out[0].dist*kMiles);
            if(i<5)assert(out[0].dist<15000);
        }
    }
}
