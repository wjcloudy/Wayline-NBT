#include <cassert>
#include <cstdio>
#include "estimate.hpp"

using namespace wayline;
static RouteBook book;
// DriveFeedTest.trainedTransfer writes these using the app's packet encoders.
int main(){
    Climate none,trained;
    for(int i=0;i<4;i++){
        trained.bins[4][i].add(100,25);
        trained.bins[2][i].add(100,31.25);
        trained.bins[5][i].add(100,22.5);
    }
    const char* root="android-auto/app/build/test-exports";
    char path[260];
    snprintf(path,sizeof path,"%s/energy.txt",root);
    FILE* results=fopen(path,"r");
    double use=0,arrival=0;
    assert(results&&fscanf(results,"%lf %lf",&use,&arrival)==2);
    fclose(results);
    auto run=[&](const char* dir,const Climate& c,double outside){
        snprintf(path,sizeof path,"%s/%s",root,dir);
        book.scan(path,1798477750);
        assert(book.active()&&!book.problem&&!book.feedProblem);
        book.fixAt=50000;book.matched=true;
        Estimate e;
        e.calculate(book,50000,c,outside,85,67.3,book.active()->reserve);
        assert(e.hasPower&&e.valid);
        return e;
    };
    for(const Climate* history:{&none,&trained}){
        Estimate e=run("cold",*history,8);
        assert(e.profiled&&!e.weather&&!e.adjusted);
        assert(fabs(e.draw-use)<.002&&fabs(e.arrival-arrival)<.01);
    }
    for(const char* test:{"warm","forecast"}){
        bool forecast=test[0]=='f';
        snprintf(path,sizeof path,"%s/%s/energy.txt",root,test);
        double warm=0,percent=0;
        FILE* f=fopen(path,"r");
        assert(f&&fscanf(f,"%lf %lf",&warm,&percent)==2);
        fclose(f);
        for(const Climate* history:{&none,&trained}){
            Estimate e=run(test,*history,23);
            assert(e.profiled&&e.weather==forecast&&!e.adjusted);
            assert(fabs(e.draw-warm)<.002&&fabs(e.arrival-percent)<.01);
        }
        int ttl=forecast?7200:43200;
        book.utc=book.feed()->stamp+ttl-1;
        Estimate valid;valid.calculate(book,50000,trained,23,85,67.3,12);
        assert(valid.profiled&&!valid.adjusted);
        ++book.utc;
        Estimate expired;expired.calculate(book,50000,trained,23,85,67.3,12);
        assert(!expired.profiled&&expired.adjusted);
        printf("PASS Android/NBT %s %.3f kWh, arrival %.2f%%, expired after %d s\n",test,warm,percent,ttl);
    }
    Estimate dial=run("dial",none,8);
    assert(fabs(book.active()->capacity-30.32)<.001&&fabs(book.active()->efficiency-3.1)<.001);
    assert(book.active()->target==85&&book.active()->reserve==15);
    Estimate trip=run("custom",none,8);
    assert(fabs(dial.arrival-trip.arrival)<.001);
    printf("PASS Android/NBT trained cold %.3f kWh, arrival %.2f%%, dial and phone %.2f%%\n",use,arrival,dial.arrival);
}
