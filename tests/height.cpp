#include "estimate.hpp"
#include "router.hpp"
#include <cassert>
using namespace wayline;
using namespace wayline::atlas;
static RouteBook book;
static Climate climate;
static Heights grid;
static RoadHeights elevations;
static void file(const char* folder,bool corruptIndex=false,bool corruptData=false){
    // An artificial eastbound rise, spanning two adjoining 0.05-degree blocks.
    enum { Edge=40, N=Edge*60+4, Start=1048+32 };
    uint8_t bytes[Start+2*N]={};
    auto put=[&](int i,uint32_t x){for(int j=0;j<4;j++)bytes[i+j]=uint8_t(x>>(8*j));};
    memcpy(bytes,"WLUKH002",8);put(8,20261227);put(12,2);put(20,sizeof bytes);
    for(int block=0;block<2;block++){
        int i=1048+16*block,offset=Start+block*N;
        put(i,38*20*7200+179*20+block);put(i+4,offset);put(i+8,N);
        bytes[offset]=Edge;bytes[offset+1]=1;bytes[offset+2]=10+block*160;
        for(int x=0;x<Edge;x++)for(int y=0;y<60;y++)bytes[offset+4+y*Edge+x]=4*x+y;
        put(i+12,crc(bytes+offset,N));
    }
    put(16,crc(bytes+1048,32));
    if(corruptIndex)bytes[1051]^=1;
    if(corruptData)bytes[Start+10]^=1;
    assert(storeFile(folder,"uk.wlh",bytes,sizeof bytes));
}

static Estimate predict(){
    Estimate e;
    e.calculate(book,1000,climate,12.,65.,70.,12,21,&elevations);
    return e;
}

static void ready(){
    book.preview=book.matched=book.onboard=true;
    book.progress=0;book.fixAt=1000;book.utc=1800000000;
    do elevations.advance(grid,book);while(elevations.filled<=elevations.steps);
    assert(elevations.ready());
}

static void learnFromGrid(){
    // A real lookup and nine seconds of power samples for each direction.
    // The measured energy differs, but the fitted level cost must agree.
    const double speed=42.5,air=11,aux=.8,miles=9*speed/3600.;
    const double level=RoadModel::prior(speed,air)*speed;
    const int i=FineGrid::temp(air),j=FineGrid::band(speed);
    for(int direction:{-1,0,1}){
        Car car;Climate observed;
        double wheel=(level-aux)*RoadModel::drive()+RoadModel::hill(direction*8)*400.;
        double power=aux+wheel*(wheel<0?RoadModel::recovery():1./RoadModel::drive());
        for(unsigned n=0;n<=9;n++){
            uint64_t ms=1000*(n+1);
            car.fields[Car::Speed].at=ms;car.fields[Car::Speed].value=speed*1.609344;
            car.gps.at=ms;car.gps.lon=-.975+direction*.0025*n/9.;car.gps.lat=51.99;
            double z=grid.atCar(car,ms);assert(std::isfinite(z));
            observed.step(ms,speed*1.609344,-power,air,19,aux,z,true);
        }
        const auto& fit=observed.fit[i][j];
        assert(fabs(fit.miles-miles)<1e-7&&fabs(fit.ratio()-1)<1e-6);
        assert(fabs(observed.fine.bins[i][j].kwh-power/400.)<1e-7);
    }
    Climate mixed;
    for(unsigned n=0;n<=9;n++)
        mixed.step(1000*(n+1),speed*1.609344,-level,air,19,aux,n<5?120.:134.,n>=5);
    assert(fabs(mixed.fit[i][j].miles-miles*.58)<1e-7&&fabs(mixed.fit[i][j].ratio()-1)<1e-6);
    puts("PASS training from live grid lookups, raw energy, climbs, descents and changes of height source");
}
static void routeSpeeds(Route& r,double level,double uphill){
    // Identical distance and ETA but mixed faster and slower roads. Compare
    // the predicted cost with the sum of the two travelled sections.
    r.nTurns=2;r.turns[0].at=3000;r.turns[0].remain=100;
    r.turns[1].at=r.length;r.turns[1].remain=0;
    RoadCost table(climate,12.,21);
    Estimate both=predict();
    double one=3000*kMiles,first=one*table.draw(one*3600./260),last=one*table.draw(one*36);
    double climb=RoadModel::hill(280)/RoadModel::drive();
    assert(fabs(level-first-last)>.01&&fabs(first+last+climb-both.draw)<.001);
    book.progress=3000;
    assert(fabs(predict().draw-last-climb*.5)<.001);
    book.progress=0;r.nTurns=1;r.turns[0].at=r.length;r.turns[0].remain=0;
    Estimate traffic;traffic.calculate(book,1000,climate,12.,0.,70.,12,21,&elevations);
    assert(fabs(traffic.draw-uphill)<.001);
    Climate trained;
    for(unsigned n=0;n<=1600;n++)
        trained.step(1000*(n+1),60,-1.23*RoadModel::prior(60*kMiles*1000,13)*60*kMiles*1000,13,21,.8,0,true);
    Estimate personal;personal.calculate(book,1000,trained,12.,0.,70.,12,21,&elevations);
    assert(personal.draw>uphill+.03);
    Estimate cold;cold.calculate(book,1000,climate,-3.,0.,70.,12,21,&elevations);
    assert(cold.draw>uphill+.1);
    puts("PASS route costs use changing planned speeds, current progress, ambient air and nearby trained residuals");
}
static void synthetic(const char* path){
    assert(!grid.open());
    file(path);
    assert(grid.refresh(path,true,&home(),20261227)&&grid.open()&&!grid.rejected);
    assert(!grid.refresh(path,false));
    assert(std::isnan(grid.metres(Geo::degrees(2.,50.))));
    Geo p=Geo::degrees(-.975,51.99);
    assert(fabs(grid.metres(p)-102)<.001);
    // Across the boundary interpolation must use the next real sample.
    assert(fabs(grid.metres(Geo::degrees(-.950625,51.99))-180)<.001);
    Car car;
    car.fields[Car::Speed].at=500;car.fields[Car::Speed].value=60;
    car.gps.at=500;car.gps.lon=-.975;car.gps.lat=51.99;
    assert(fabs(grid.atCar(car,1000)-102)<.01&&std::isnan(grid.atCar(car,2500)));
    const double east=1.5707963267948966;
    const double grade=Incline::sample(grid,p,east);
    assert(grade>.046&&grade<.047&&fabs(grade+Incline::sample(grid,p,-east))<1.e-9);
    assert(Incline::sample(grid,p,0)<0&&Incline::sample(grid,p,2*east)>0);
    assert(std::isnan(Incline::sample(grid,p,NAN))&&std::isnan(Incline::sample(grid,Geo::degrees(-1,51.99),east)));
    Incline shown;
    shown.observe(grid,car.gps,east,500,60,750);
    assert(shown.degrees()>2.6&&shown.degrees()<2.7);
    car.gps.at=1500;shown.observe(grid,car.gps,east,1500,60,1600);
    assert(fabs(shown.slope-grade)<1.e-10);
    car.gps.at=2500;shown.observe(grid,car.gps,-east,2500,60,2600);
    assert(std::isnan(shown.slope));
    car.gps.at=3500;shown.observe(grid,car.gps,-east,3500,60,3600);
    assert(fabs(shown.slope+grade)<1.e-10);
    shown.observe(grid,car.gps,-east,3500,60,5700);assert(std::isnan(shown.slope));
    shown.observe(grid,car.gps,east,3500,0,3650);assert(std::isnan(shown.slope));
    puts("PASS signed slope and degrees, four headings, tile edge, heading changes, standstill and GPS loss");
    learnFromGrid();
    Route& r=book.routes[0];
    r.count=2;r.id=1;r.stamp=1800000000;r.length=6000;
    r.capacity=38;r.efficiency=4;r.seconds=360;r.nTurns=1;
    r.turns[0].at=r.length;
    r.line[0]={Geo::degrees(-.995,51.99),0};
    r.line[1]={Geo::degrees(-.9075,51.99),r.length};
    ready();
    Estimate uphill=predict();
    Estimate base;
    base.calculate(book,1000,climate,12.,65.,70.,12,21);
    double flat=base.draw;
    assert(uphill.terrain&&uphill.grid&&!uphill.profiled&&!base.terrain);
    assert(fabs(uphill.draw-flat-RoadModel::hill(280)/RoadModel::drive())<.001);
    routeSpeeds(r,flat,uphill.draw);
    std::swap(r.line[0].p,r.line[1].p);
    ++r.id;assert(!predict().terrain);
    ready();
    Estimate downhill=predict();
    assert(downhill.terrain&&downhill.draw<flat&&downhill.arrival>uphill.arrival);
    assert(downhill.draw>flat-RoadModel::hill(280)/RoadModel::drive());
    Feed& f=book.feeds[0];f.id=r.id;f.profile=2;f.sections=1;f.stamp=r.stamp;
    f.road[0]={r.length,80000,0,80000,80000,1};
    book.onboard=false;
    Estimate phone=predict();
    assert(phone.terrain&&phone.profiled&&!phone.grid&&fabs(phone.draw-.8)<.0001);
    printf("PASS synthetic 6 km, level %.3f, +280 m %.3f, -280 m %.3f kWh. Phone forecast unchanged.\n",
           flat,uphill.draw,downhill.draw);
    assert(grid.refresh(path,true,wayline::atlas::profile("FR"),20261227)&&!grid.open()&&grid.rejected);
    assert(grid.refresh(path,true,&home(),20261226)&&!grid.open()&&grid.rejected);
    file(path,true,false);
    assert(grid.refresh(path,true)&&!grid.open()&&grid.rejected);
    file(path,false,true);
    assert(grid.refresh(path,true)&&grid.open()&&std::isnan(grid.metres(p))&&grid.rejected);
    file(path);assert(grid.refresh(path,true)&&!grid.rejected);
    puts("PASS real fix freshness, bilinear seams, missing area, wrong region, date and CRCs");
}

static void road(const char* folder,Geo start,Geo end){
    assert(grid.refresh(folder,true)&&grid.open());
    int fd=openRead(folder,"uk.wlg");assert(fd>=0);
    offline::Query q;q.id=book.routes[0].id+1;q.stamp=1800000000;q.start=start;q.end=end;
    offline::Stats stats;
    Route& r=book.routes[0];
    assert(offline::calculate(fd,q,r,stats)==offline::Ready);
    close(fd);
    ready();
    Estimate e=predict(),flat;
    flat.calculate(book,1000,climate,12.,65.,70.,12,21);
    double gain=0,loss=0;
    for(unsigned i=1;i<=elevations.steps;i++){
        double delta=elevations.samples[i]-elevations.samples[i-1];
        if(!std::isfinite(delta))continue;
        gain+=std::max(0.,delta);loss+=std::max(0.,-delta);
    }
    printf("PASS UK route %.1f mi, %u/%u usable segments, +%.0f/-%.0f m. %.3f kWh flat, %.3f kWh with terrain.\n",
           e.left,elevations.usable,elevations.steps,gain,loss,flat.draw,e.draw);
    assert(e.grid&&!grid.rejected&&e.terrain&&fabs(e.draw-flat.draw)>.15);
    if(gain>loss+100)assert(e.draw>flat.draw);
    if(loss>gain+100)assert(e.draw<flat.draw);
}

int main(int argc,char** argv){
    assert(argc==2||argc==3);
    synthetic(argv[1]);
    if(argc==3){
        // Public roads at Macclesfield and the Cat and Fiddle on the A537.
        Geo a=Geo::degrees(-2.1214,53.2583),b=Geo::degrees(-1.9996,53.2447);
        road(argv[2],a,b);road(argv[2],b,a);
    }
}
