#pragma once
#include <stdint.h>

namespace wayline {
struct State;

// Wayline has one diagnostic owner. Requests are the union of the current
// continuous work and a short lease from the visible page. Never count ticks,
// infer a foreground page from elapsed time or let a page enable diagnostics.
struct ReadingPlan {
    enum Slot {Level,Voltage,Current,Temperature,Spread,FrontL,FrontR,RearL,RearR,
               Auxiliary,Mileage,Access,Shaft,Motor,Inverter,Supply,Health,RoadVelocity,Count};
    enum Demand : uint32_t {
        Doors=1,Rotation=2,Windings=4,Electronics=8,Charger=16,Condition=32,
        ChargeLevel=64,Cells=128,Voltages=256,Wheels=512,Cluster=1024,Distance=2048,
        SpeedDial=4096,Mask=8191
    };
    // Manager grants a fixed property list. Select only the files consumed
    // this frame, separately from active requests to the ECUs.
    enum Feed : uint32_t {
        Interior=1,Heat=2,Location=4,Destination=8,Pedal=16,Brake=32,Acceleration=64,
        Dial=128,Altitude=256,MapHeight=512,AllInputs=Pedal|Brake|Acceleration,AllFeeds=1023
    };
    unsigned panels=0,feeds=0,rate=0;
    static ReadingPlan visible(const State&);
    static unsigned ongoing(bool learning,bool charging,bool sharing){
        // Power is always paired for trip totals, charge detection and recent
        // history. A confirmed charge also needs its level and temperatures.
        unsigned groups=0;
        if(learning)groups|=Cells|Cluster;
        if(charging)groups|=ChargeLevel|Cells;
        if(sharing)groups|=ChargeLevel|Cells|Voltages|Wheels|Cluster;
        return groups;
    }
    static bool wanted(int slot,unsigned groups){
        static const unsigned need[Count]={
            ChargeLevel,0,0,Cells,Voltages,Wheels,Wheels,Wheels,Wheels,Cluster,Distance,
            Doors,Rotation,Windings,Electronics,Charger,Condition,SpeedDial};
        return slot>=0&&slot<Count&&(!need[slot]||(groups&need[slot]));
    }
    enum {CabinPeriod=5000,OutdoorPeriod=5000,SpeedPeriod=90,DriverPeriod=130,
          PositionPeriod=225,PairGap=80,LiveSpacing=110,IdleSpacing=220};
    static int powerPeriod(unsigned rate,bool combined=false){return rate==2?(combined?250:333):rate==1?1000:2000;}
    // This optional cluster read may use an otherwise empty gap after
    // battery power. It never pre-empts a scheduled sensor, runs during
    // battery retry delays or queues behind a busy transport.
    static bool spareSpeedSlot(uint64_t now,uint64_t due,uint64_t lastPair,
                               unsigned latencyMs,uint64_t speedUntil){
        return speedUntil>now&&lastPair&&lastPair<=now&&now-lastPair<320&&
               due>now&&due-now<=260&&due-now+24>=LiveSpacing+latencyMs;
    }
    static int interval(int slot,unsigned rate=0){
        static const int ms[Count]={4000,1920,1920,8000,7500,30000,30000,30000,30000,
                                    7000,60000,2300,1000,8000,10000,8000,90000,250};
        // Due times start with a completed reply. Discount only the
        // guaranteed quiet gap between the two halves of a pair.
        if(slot==Voltage)return powerPeriod(rate)-PairGap;
        return ms[slot];
    }
};
}
