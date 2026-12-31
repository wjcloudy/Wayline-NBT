#include "atlas.hpp"
#include <cstdio>
#include <cassert>
#include <utime.h>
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
    assert(validDate(20200229)&&validDate(20960229)&&validDate(21001231));
    for(unsigned bad:{20191231,20260229,20260431,20260001,20261200,20261301,21000229,21010101})
        assert(!validDate(bad));
    if(argc==3&&!strcmp(argv[1],"--directories")){
        FastChargers sets;
        sets.assets=argv[2];
        assert(sets.refresh(nullptr,true)&&!sets.rejected()&&sets.count()>11500);
        // Public city centres, never a recorded journey.
        const Geo cities[]={Geo::degrees(-.13,51.51),Geo::degrees(-74,40.72),Geo::degrees(2.35,48.86)};
        for(unsigned i=0;i<3;i++){
            Nearby nearest[12]={};
            assert(sets.append(cities[i],nearest,12,0)==12&&nearest[0].dist<15000);
            for(int k=0;k<12;k++){
                assert(nearest[k].source==sets.country[i].region&&nearest[k].directory);
                assert(nearest[k].place.flags==1&&nearest[k].edition==sets.country[i].date);
                if(k)assert(nearest[k-1].dist<=nearest[k].dist);
            }
        }
        Nearby far[2]={};
        assert(!sets.append(Geo::degrees(0,0),far,2,0));
        // A torn upload, old copy or renamed foreign database must not
        // displace an installed working country or hide neighbouring sites.
        char folder[]="/tmp/wayline-ccs-XXXXXX",path[512];
        assert(mkdtemp(folder));
        const char* slot="ccs-uk.wlc";
        const unsigned bundled=sets.country[0].date,total=sets.count();
        static uint8_t file[20+56*maxPlugs];
        size_t len=readFile(argv[2],slot,file,sizeof file);
        assert(len>20&&len<sizeof file);
        time_t modified=1800000000;
        auto install=[&](unsigned day,bool accepted){
            memcpy(file+8,&day,4);
            assert(storeFile(folder,slot,file,len));
            assert(fileName(path,sizeof path,folder,slot));
            utimbuf times={modified,modified};++modified;
            assert(!utime(path,&times));
            assert(sets.refresh(folder,false)&&sets.rejected()!=accepted);
            assert(sets.count()==total&&sets.country[0].count);
        };
        install(20990101,true);
        assert(sets.country[0].date==20990101&&!sets.refresh(folder,false));
        install(20200101,false);
        install(20990230,false);
        file[len-1]^=1;
        install(20990102,false);
        // Sending the same edition again repairs a damaged body even
        // when the length, timestamp, header and checksum are unchanged.
        file[len-1]^=1;
        --modified;
        install(20990102,true);
        assert(!sets.refresh(folder,false));
        len=readFile(argv[2],"ccs-fr.wlc",file,sizeof file);
        assert(len>20&&len<sizeof file);
        install(20990103,false);
        assert(sets.country[0].date==20990102);
        assert(fileName(path,sizeof path,folder,slot)&&!unlink(path)&&!rmdir(folder));
        assert(sets.refresh(folder,false)&&!sets.rejected()&&sets.country[0].date==bundled);
        puts("PASS offline CCS in London, New York and Paris, replacement and rollback");
        return 0;
    }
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
