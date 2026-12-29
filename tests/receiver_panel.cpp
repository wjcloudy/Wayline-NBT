// The "live" mode reads only the local bench's EV1 and never a paired phone.
#define WAYLINE_PANEL_DEMO
#include "receiver_leg.cpp"
#include "panel.hpp"
#include <fstream>
#include <sstream>
#include <ctime>
using namespace wayline::split;
static uint8_t atlas[art::asset_size];
static unsigned pixels[Panel::Width*Panel::Height];
static Vehicle bench(uint64_t now){
    Vehicle v;
    std::ifstream input("build/dhu/live/page.txt");
    std::string row,word;
    while(std::getline(input,row)){
        if(row.size()>140||row.compare(0,17,"text\tWayline EV1 "))continue;
        std::istringstream f(row.substr(17));
        int64_t stamp,id;int level,age,km,air,volts,amps,powerAge,low,mean,high,tempAge,mv,cellAge;
        char source;
        if(!(f>>stamp>>source>>level>>age>>km>>air>>volts>>amps>>powerAge>>id
             >>low>>mean>>high>>tempAge>>mv>>cellAge)||(f>>word))break;
        int64_t wall=std::time(nullptr);
        if(stamp>wall+2||stamp<wall-6||source!='S')break;
        int lag=int(std::max<int64_t>(0,wall-stamp));
        if(age>=0&&age+int64_t(lag)<15&&level>=0&&level<=1000)v.soc=level*.1;
        if(km>=0&&km<=10000)v.rangeMi=km/16.09344;
        if(air>=-400&&air<=800)v.air=.1*air;
        if(powerAge>=0&&powerAge+int64_t(lag)<6&&volts>=20000&&volts<=45000&&amps>=-6000&&amps<=6000)
            v.kW=volts*amps/1000000.;
        if(tempAge>=0&&tempAge+int64_t(lag)<30&&low>=-600&&low<=mean&&mean<=high&&high<=1200)v.temp=mean*.1;
        if(cellAge>=0&&cellAge+int64_t(lag)<25&&mv>=0&&mv<=1500)v.spread=mv;
        v.at=now-1000*lag;v.valid=true;
        break;
    }
    return v;
}
static void render(const char* name,const Vehicle& car,const Leg& leg,bool charging=false){
    Panel view(pixels,atlas);
    const uint64_t now=20000;
    Estimate e=Estimate::next(now,leg,car,37.9,3.6,10);
    view.paint(car,e,now,charging);
    std::ofstream out(std::string("build/receiver/")+name+".rgb",std::ios::binary);
    for(unsigned p:pixels){out.put(char(p>>16));out.put(char(p>>8));out.put(char(p));}
    assert(out.good());
}
int main(){
    test();
    std::ifstream res("build/resources/wayline.bin",std::ios::binary);
    assert(res.read((char*)atlas,sizeof atlas));
    Vehicle car;car.at=19000;car.valid=true;car.soc=67.3;car.air=8;car.temp=20.2;car.rangeMi=87.6;car.spread=15;
    ReceiverLeg t;status(t,1,10201);state(t,3,10202);position(t,40234,19500,true);
    const Leg leg=t.get(20000);
    render("driving",car,leg);
    render("waiting",car,Leg());
    render("lost",Vehicle(),leg);
    car.soc=25;car.rangeMi=32;render("reserve",car,leg);
    car.kW=43.2;car.soc=62;car.rangeMi=82;car.temp=26.6;car.spread=12;render("charging",car,leg,true);
    Vehicle live=bench(20000);
    render("bench",live,leg);
    if(live.valid)printf("Live WSL -> receiver test panel %.1f%%, %.1f miles, %.1f C, %.0f mV, %.2f kW\n",
        live.soc,live.rangeMi,live.air,live.spread,live.kW);
    else puts("No live WSL signal. Rendered the disconnected state.");
}
