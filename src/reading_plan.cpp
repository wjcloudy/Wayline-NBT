#include "state.hpp"

namespace wayline {
ReadingPlan ReadingPlan::visible(const State& t){
    ReadingPlan r;
    if(t.demo)return r;
    // The header always shows outside temperature and charge. Speed is
    // also the independent heartbeat. Leave active guidance matched when
    // a different page covers the map.
    r.panels=ChargeLevel;
    if(t.book.active()||t.routing())r.feeds|=Location;
    if(t.directory||t.controlsVisible)return r;
    r.rate=t.graphRate();
    // Compact layouts can display extra live information below the scene.
    if(t.compact()){
        switch(t.page){
        case Vehicle:r.panels|=Voltages;break;
        case Battery:r.panels|=Cluster;r.feeds|=Interior;break;
        case Charge:r.feeds|=Interior;break;
        case Drive:
            if(t.driveMap()||t.panorama())r.panels|=Cells;
            if(t.driveView()==Cockpit::Economy&&!t.driveMap())r.panels|=Voltages;
            break;
        case Overview:case Journey:case Plan:case Options:case Cabin:case Efficiency:break;
        default:r.panels|=Cluster|Cells;break;
        }
    }
    if(t.carView.open){
        r.feeds|=Brake;
        switch(t.carView.view){
            case vehicle3d::Inspector::Wheels:r.panels|=Wheels;break;
            case vehicle3d::Inspector::Pack:r.panels|=Cells|Voltages;break;
            default:r.panels|=Doors|Cluster|Cells;r.feeds|=Interior;break;
        }
        return r;
    }
    switch(t.page){
    case Vehicle:r.panels|=Doors|Cluster|Distance|Cells;r.feeds|=Interior|Brake;break;
    case Tyres:r.panels|=Wheels;break;
    case Battery:r.panels|=Voltages|Cells;break;
    case Charge:
        if(t.chargeSummary&&t.hasSession())r.panels|=Cells|Condition;
        else r.panels|=Voltages|Cells|Charger;
        break;
    case Cabin:r.panels|=Doors|Cluster|Cells;r.feeds|=Interior|Heat;break;
    case Efficiency:r.panels|=Cells|Cluster;break;
    case Journey:case Overview:case Plan:case Chargers:
        r.feeds|=Location;
        if(t.page==Journey&&!t.book.active())r.panels|=Cluster;
        else r.panels|=Cells;
        break;
    case Places:r.feeds|=Location|Destination;break;
    case Options:
        if(t.menu==VerifyCDS)r.panels|=Cells|Voltages|Wheels;
        if(t.menu==PowerRate&&r.rate==2)r.panels|=SpeedDial;
        break;
    case Drive:{
        if(t.tripView)break;
        if(!t.fullDrive()){r.panels|=Cluster|Cells|Wheels|Voltages;break;}
        if(r.rate==2)r.panels|=SpeedDial;
        const int v=t.driveView();
        if(t.driveMap()){
            r.feeds|=Location;
            if(v==Cockpit::Orbital||v==Cockpit::Wheels||v==Cockpit::Road)r.panels|=Wheels;
            else if(v==Cockpit::Vector||v==Cockpit::Forces||v==Cockpit::Balance)r.feeds|=Acceleration;
            else if(v==Cockpit::Pulse)r.panels|=Rotation|Windings;
            else if(v==Cockpit::Matrix)r.panels|=Cells|Windings|Electronics;
            else if(v==Cockpit::Pack)r.panels|=Cells|Voltages;
            else r.panels|=Cluster;
            break;
        }
        switch(v){
        case Cockpit::Road:case Cockpit::Forces:case Cockpit::Scope:
            r.panels|=Cluster;
            r.feeds|=Pedal|Brake;
            if(t.kph()==0)r.panels|=Doors|Cells;
            if(v==Cockpit::Forces)r.feeds|=Acceleration;
            if(v==Cockpit::Road)r.panels|=Wheels;
            break;
        case Cockpit::Pack:r.panels|=Cluster|Cells|Voltages|Condition;break;
        case Cockpit::Wheels:r.panels|=Cluster|Wheels|Cells;break;
        case Cockpit::Twin:r.panels|=Cluster|Cells|Voltages;break;
        case Cockpit::Balance:case Cockpit::Horizon:
            r.panels|=Cluster|Wheels;r.feeds|=Acceleration;break;
        case Cockpit::Orbital:r.panels|=Cluster|Rotation|Windings|Wheels;r.feeds|=Acceleration;break;
        case Cockpit::Vector:r.panels|=Cluster|Wheels|Rotation;r.feeds|=AllInputs;break;
        case Cockpit::Pulse:r.panels|=Rotation|Windings|Electronics|Cells;r.feeds|=Pedal|Brake;break;
        case Cockpit::Matrix:r.panels|=Windings|Electronics|Wheels|Cells|Condition;break;
        case Cockpit::Flow:r.panels|=Cluster|Cells;r.feeds|=Brake;break;
        case Cockpit::Quiet:r.panels|=Cluster;break;
        default:r.panels|=Cluster|Cells;break;
        }
        break;
    }
    default:break;
    }
    return r;
}
}
