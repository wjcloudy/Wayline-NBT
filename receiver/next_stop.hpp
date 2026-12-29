#pragma once
// Receiver-side bench. Compile against the receiver's own navigation decoder.
// This file is independent of the Android app and never accesses phone apps.
#include "cluster/nav_msg.hpp"
#include "model.hpp"

namespace wayline {
namespace split {

// Runs on the receiver's navigation event thread. Forward *only* the summary to
// the card. No destination names, addresses, road names or route history leave
// this adapter. All times except the timestamp in the EV page are monotonic ms.
struct Leg {
    int meters=-1;
    uint64_t at=0;
    bool fresh(uint64_t now) const {
        return meters>=0 && meters<=3000000 && now>=at && now-at<12000;
    }
};
class ReceiverLeg {
    nbt::kombinav::NavMessages nav;
    Leg leg;
    uint64_t last=0;
public:
    void reset(){ nav.clear(); leg=Leg(); last=0; }
    Leg get(uint64_t now) const {return leg.fresh(now) ? leg : Leg();}
    // Called for navigation messages already received by the host. Never use
    // distance-to-turn as distance-to-stop. A route change invalidates the
    // previous position until a new position arrives, even with the same road.
    void receive(uint16_t id,const uint8_t *body,size_t length,uint64_t now){
        if(id<0x8003||id>0x8007)return;
        if(!body||!length||length>65536||last>now){reset();return;}
        last=now;
        if(id==0x8004||id==0x8005){leg=Leg();nav.clear();return;}
        if(id!=0x8003&&!nav.guidanceActive())return;
        uint32_t seq=nav.step_seq;
        nav.store(id,body,length);
        if(!nav.guidanceActive()){reset();return;}
        if(seq!=nav.step_seq)leg=Leg();
        if(id!=0x8007)return;
        leg=Leg();
        nbt::kombinav::NavView v;
        if(!nav.has_state||!nbt::kombinav::viewFromMessages(nav,v)||
           v.pos_seq==v.step_pos_seq||!v.has_dest_m||v.dest_m<0||v.dest_m>3000000)return;
        leg.meters=int(v.dest_m);
        leg.at=now;
    }
};

// Receive a fresh snapshot from an authorised Wayline data source. Invalid
// values stay unknown. An adapter must clear the snapshot on consent removal.
struct Vehicle {
    double soc=NAN,rangeMi=NAN,kW=NAN,temp=NAN,spread=NAN,air=NAN;
    uint64_t at=0;
    bool valid=false;
    bool fresh(uint64_t now)const{return valid&&now>=at&&now-at<7000;}
};
struct Estimate {
    double miles=NAN,pct=NAN;
    bool belowReserve=false;
    static Estimate next(uint64_t now,const Leg& leg,const Vehicle& car,
                        double usableKWh,double miPerKWh,double reserve){
        Estimate r;
        if(!leg.fresh(now)||!car.fresh(now))return r;
        r.miles=leg.meters/1609.344;
        if(!(car.soc>=0&&car.soc<=100&&usableKWh>=5&&usableKWh<=150&&
             miPerKWh>=.5&&miPerKWh<=10&&reserve>=0&&reserve<=100))return r;
        Energy energy={usableKWh,miPerKWh,car.soc,reserve};
        r.pct=energy.arrival(r.miles);
        r.belowReserve=r.pct<reserve;
        return r;
    }
};
}
}
