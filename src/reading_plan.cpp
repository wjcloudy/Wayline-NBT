#include "state.hpp"

namespace wayline {
ReadingPlan ReadingPlan::visible(const State& t){
    ReadingPlan r;
    if(t.demo)return r;
    // The header always shows outside temperature and charge. Speed is
    // also the independent heartbeat. Leave active guidance matched when
    // a different page covers the map.
    r.panels=ChargeLevel;
    if(!t.service.attached&&t.nativeActive()&&t.learning().enabled){
        r.feeds|=Altitude;
        if(t.heights.open())r.feeds|=MapHeight;
    }
    if(t.book.active()||t.routing())r.feeds|=Location;
    if(t.directory||t.controlsVisible)return r;
    r.rate=t.graphRate();
    // Compact layouts can display extra live information below the scene.
    if(t.compact()){
        switch(t.page){
        case Vehicle:r.panels|=Voltages;break;
        case Battery:r.panels|=Cluster;r.feeds|=Interior;break;
        case Charge:r.feeds|=Interior;break;
        case Drive:break;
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
    case Efficiency:
        r.panels|=Cells|Cluster;
        if(t.plot==State::Coverage&&t.heights.open())r.feeds|=MapHeight;
        break;
    case Journey:case Overview:case Plan:case Chargers:
        r.feeds|=Location;
        if(t.page==Journey&&!t.book.active()){
            r.panels|=Cluster;
            if(t.compact()&&!t.prefs.roadSpeed)r.feeds|=Dial;
        }
        else r.panels|=Cells;
        break;
    case Places:r.feeds|=Location|Destination;break;
    case Options:
        if(t.menu==DialSpeed)r.feeds|=Dial;
        if(t.menu==VerifyCDS)r.panels|=Cells|Voltages|Wheels;
        if(t.menu==PowerRate&&r.rate==2)r.panels|=SpeedDial;
        break;
    case Drive:{
        if(t.tripView)break;
        if(!t.fullDrive()){r.panels|=Cluster|Cells|Wheels|Voltages;break;}
        if(!t.prefs.roadSpeed)r.feeds|=Dial;
        if(r.rate==2)r.panels|=SpeedDial;
        // Road and Panorama share the same instrument data. The map adds
        // position and only shows the range in its split-screen footer.
        r.panels|=Rotation|Windings|Electronics|Wheels|Cells;
        if(t.driveMap())r.feeds|=Location;
        if(!t.driveMap()||t.compact())r.panels|=Cluster;
        break;
    }
    default:break;
    }
    return r;
}
}
