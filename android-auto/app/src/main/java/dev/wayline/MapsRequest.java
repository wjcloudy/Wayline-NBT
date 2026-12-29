package dev.wayline;

import java.util.List;
import java.util.StringJoiner;

// Android's turn-by-turn intent takes one target. Use a directions URL for waypoints.
final class MapsRequest {
    static String single(double lat,double lon){
        return "google.navigation:q="+lat+","+lon+"&mode=d";
    }
    static String via(Road.Point destination,List<Road.Stop> stops){
        return via(destination,stops,false);
    }
    static String remaining(Road.Point destination,List<Road.Stop> visits,boolean shuttle,boolean parked){
        // Keep the current stop in Wayline until the car leaves. Maps only needs the onward route.
        return via(destination,parked && !visits.isEmpty()?visits.subList(1,visits.size()):visits,shuttle);
    }
    static String via(Road.Point destination,List<Road.Stop> stops,boolean shuttle){
        if(stops.isEmpty() && !shuttle)return single(destination.lat,destination.lon);
        Road.Point checkIn=shuttle?Network.terminal(destination):null;
        int terminal=shuttle?Network.checkIn(stops,destination):-1;
        // Keep Wayline's next-leg policy for routes exceeding the mobile waypoint limit.
        if(stops.size()+(shuttle?1:0)>3){
            destination=stops.get(0);
            if(terminal!=0)return single(destination.lat,destination.lon);
            stops=java.util.Collections.emptyList();
        }
        StringJoiner points=new StringJoiner("%7C");
        for(int i=0;i<=stops.size();i++){
            if(i==terminal)points.add(checkIn.lat+"%2C"+checkIn.lon);
            if(i<stops.size())points.add(stops.get(i).lat+"%2C"+stops.get(i).lon);
        }
        return "https://www.google.com/maps/dir/?api=1&travelmode=driving&dir_action=navigate&waypoints="
                +points+"&destination="+destination.lat+"%2C"+destination.lon;
    }
}
