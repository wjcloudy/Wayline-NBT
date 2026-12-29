#include "next_stop.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace wayline::split;
using nbt::proto::ProtoWriter;
static void send(ReceiverLeg& t,uint16_t id,const ProtoWriter& p,uint64_t now){
    t.receive(id,p.bytes().data(),p.bytes().size(),now);
}
static void status(ReceiverLeg& t,int value,uint64_t now){
    ProtoWriter s;s.integer(1,value);send(t,0x8003,s,now);
}
static void state(ReceiverLeg& t,int turn,uint64_t now){
    ProtoWriter a,b,c;a.integer(1,turn);b.message(1,a);c.message(1,b);
    send(t,0x8006,c,now);
}
static void position(ReceiverLeg& t,int m,uint64_t now,bool more=false){
    ProtoWriter d,step,cp;d.integer(1,210);step.message(1,d);cp.message(1,step);
    if(m>=0){
        ProtoWriter x,stop;x.integer(1,m);stop.message(1,x);cp.message(2,stop);
        if(more){ProtoWriter y,last;y.integer(1,301000);last.message(1,y);cp.message(2,last);}
    }
    send(t,0x8007,cp,now);
}
static void test(){
    ReceiverLeg t;
    state(t,3,1);position(t,55,2);assert(!t.get(2).fresh(2));
    status(t,1,3);position(t,55,4);assert(!t.get(4).fresh(4));
    state(t,3,5);position(t,40552,6,true);assert(t.get(7).meters==40552);
    state(t,3,8);assert(t.get(9).meters==40552);
    status(t,1,10);assert(t.get(12006).meters<0);
    state(t,4,12007);position(t,32000,12008);state(t,5,12009);
    assert(t.get(12009).meters<0);position(t,20000,12010);assert(t.get(12010).meters==20000);
    position(t,-1,12011);assert(t.get(12011).meters<0);
    position(t,3500000,12012);assert(t.get(12012).meters<0);
    position(t,0,12013);assert(t.get(12013).meters==0);
    status(t,3,12014);assert(t.get(12014).meters<0);status(t,1,12015);
    position(t,2241,12016);assert(t.get(12016).meters<0);
    state(t,4,12017);position(t,2241,12018);status(t,2,12019);assert(t.get(12019).meters<0);
    status(t,1,12020);state(t,4,12021);position(t,10000,12022);
    uint8_t bad=0xff;t.receive(0x8007,&bad,1,12023);assert(t.get(12023).meters<0);
    position(t,9010,12024);t.receive(0x8005,&bad,1,12025);assert(t.get(12025).meters<0);
    status(t,1,12030);state(t,4,12031);position(t,10000,12032);position(t,8080,12001);
    assert(t.get(12033).meters<0);
    status(t,1,13000);state(t,4,13001);position(t,40234,13002);
    Vehicle ev;ev.at=13002;ev.soc=67.3;ev.valid=true;
    Estimate e=Estimate::next(13003,t.get(13003),ev,37.9,3.6,10);
    assert(std::abs(e.miles-25)<.001&&std::abs(e.pct-48.976)<.01&&!e.belowReserve);
    ev.soc=20;assert(Estimate::next(13004,t.get(13004),ev,37.9,3.6,10).belowReserve);
    assert(std::isnan(Estimate::next(13005,t.get(13005),ev,37.9,NAN,10).pct));
    assert(std::isnan(Estimate::next(20002,t.get(20002),ev,37.9,3.6,10).pct));
    t.reset();assert(t.get(20003).meters<0);
    puts("PASS receiver decoder with synthetic status, step, multi-stop, reroute, expiry, end, missing, legacy and corrupt positions");
    puts("PASS 25 mi to first stop, 67.3% -> 49.0% with a 37.9 kWh / 3.6 mi per kWh example, reserve and stale vehicle");
}
#ifndef WAYLINE_PANEL_DEMO
int main(){test();}
#endif
