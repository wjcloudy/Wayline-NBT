package dev.wayline;

import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

// A proposal owns its own road and checkpoints. No plannedAt value on the
// current trip changes until the driver accepts and validation succeeds.
final class Diversion {
    static final int MIN_GAIN=5;
    static final long LIFETIME=120000,REGULAR=600000;
    final Road road;
    final List<Stop> stops;
    final double fork;
    final String via;
    Traffic existing,alternate;
    long stamp;
    String id;

    Diversion(Road r,List<Stop> stops,double fork,String via){
        this.road=r;this.stops=new ArrayList<>(stops);this.fork=fork;this.via=via;
    }
    static List<Road> branches(Road base,double progress,Point start,double end)throws Exception{
        // Search only up to the next confirmed stop or crossing. Recheck the
        // whole journey via the different road, including every agreed stop.
        Point target=Guide.point(base,end);
        JSONObject data=Network.request(Network.OSRM+"route/v1/driving/"+start.coords()+";"+target.coords()
            +"?overview=full&geometries=geojson&steps=true&alternatives=2",null);
        List<Road> result=new ArrayList<>();
        for(int i=0;i<data.getJSONArray("routes").length() && result.size()<2;i++){
            Road branch=Network.parseRoad(data,i,Collections.emptyList(),-1,null);
            if(branch.guide.crosses)continue;
            Point split=RouteChoices.separation(branch,base);
            if(split==null || base.nearest(split).along<progress+.5)continue;
            if(!result.isEmpty() && RouteChoices.separation(branch,result.get(0))==null)continue;
            branch.shaping=split;branch.shapeAt=branch.nearest(split).along;
            result.add(branch);
        }
        return result;
    }
    static double searchEnd(Road r,double pos){
        double end=Math.min(r.miles,pos+Traffic.HORIZON);
        for(double at:r.checkpoints)if(at>pos+.05)end=Math.min(end,at);
        for(Guide.Turn t:r.guide.steps)if(t.carried && t.at+t.length>pos)end=Math.min(end,t.at-.5);
        return end;
    }
    static double fork(Road base,Road other){
        double previous=0;
        for(int i=1;i<other.line.length;i++){
            double at=other.at[i];
            if(at-previous<.12)continue;
            if(at>Traffic.HORIZON+1)break;
            if(base.nearest(other.line[i]).away>.075)return previous;
            previous=at;
        }
        return -1;
    }
    static boolean sameCrossing(Guide base,double pos,Guide candidate){
        List<String> before=new ArrayList<>(),after=new ArrayList<>();
        for(Guide.Turn t:base.steps)if(t.carried&&t.at>=pos)before.add(t.direction);
        for(Guide.Turn t:candidate.steps)if(t.carried)after.add(t.direction);
        return before.equals(after);
    }
    static Energy copy(Energy e){
        Energy result=new Energy(e.capacity,e.efficiency,e.soc,e.reserve);
        result.checkInTarget=e.checkInTarget;result.destinationPct=e.destinationPct;result.preferredTarget=e.preferredTarget;result.maxChargeKw=e.maxChargeKw;
        return result;
    }
    static Stop checkpoint(Stop s,double at){
        Stop copy=new Stop(s,s.name,s.power);
        copy.offset=s.offset;copy.extra=s.extra;copy.detourMinutes=s.detourMinutes;copy.missingDetour=s.missingDetour;
        copy.plannedAt=at;copy.brand=s.brand;copy.display=s.display;copy.count=s.count;
        copy.status=s.status;copy.frenchSite=s.frenchSite;copy.teslaSite=s.teslaSite;
        return copy;
    }
    // If the diversion needs another stop, keep the confirmed ones mandatory.
    static List<Stop> withExtra(Itinerary plan,List<Stop> visits,List<Stop> sites,Set<String> skipped){
        Map<String,Stop> required=new HashMap<>();
        List<Stop> via=new ArrayList<>();
        for(int i=0;i<visits.size();i++){
            Stop s=visits.get(i);
            required.put(s.coords(),s);
            via.add(checkpoint(s,plan.guide.road.checkpoints.get(i)));
        }
        plan.suggest(sites,skipped,via,required.keySet());
        if(!plan.possible)return null;
        List<Stop> result=new ArrayList<>();
        for(Stop s:plan.selected)result.add(required.getOrDefault(s.coords(),s));
        return result;
    }
    static double minutes(Guide guide,double pos,double speed,JSONObject plan,double delay)throws Exception{
        return guide.eta(pos,speed)+delay+plan.getDouble("minutes")+plan.optDouble("detours",0);
    }
    boolean timely(long now,double at,double mps){
        return now>=stamp && now-stamp<LIFETIME && fork-at>Math.max(1,mps*75/METRES);
    }
    JSONObject assess(Itinerary current,JSONObject plan,Energy energy,Point here,long now,double speed,
                      boolean live,Set<String> skipped)throws Exception{
        if(!plan.optBoolean("possible") || !timely(now,0,speed))return null;
        Match match=road.nearest(here);
        if(match.away>.045 || !timely(now,match.along,speed))return null;
        if(stops.size()!=road.checkpoints.size())return null;
        for(int i=0;i<stops.size();i++)if(skipped.contains(stops.get(i).coords()) || road.checkpoints.get(i)<=match.along)return null;
        int oldDelay=0,newDelay=0;
        if(live){
            if(existing==null || alternate==null || existing.uncertain(current.progress) || alternate.uncertain(match.along))return null;
            oldDelay=existing.snapshot(current.progress,now-stamp).getInt("delay");
            newDelay=alternate.snapshot(match.along,now-stamp).getInt("delay");
        }
        road.guide.curve=current.guide.curve;
        Itinerary next=new Itinerary(road.guide,match.along,current.pace,current.factor,energy,current.stamp);
        next.tariffs=current.tariffs;
        JSONObject report=next.report(stops,road.checkpoints);
        if(!next.possible)return null;
        double oldTotal=minutes(current.guide,current.progress,current.pace,plan,oldDelay);
        double newTotal=minutes(road.guide,match.along,current.pace,report,newDelay);
        int gain=(int)Math.floor(oldTotal-newTotal+1e-7);
        if(gain<MIN_GAIN)return null;
        return new JSONObject().put("id",id).put("via",via).put("gain",gain).put("live",live)
            .put("before",oldTotal).put("after",newTotal).put("fork",fork-match.along)
            .put("oldDelay",oldDelay).put("newDelay",newDelay).put("oldCharge",plan.getDouble("minutes"))
            .put("newCharge",next.minutes).put("arrival",next.finalPct).put("rows",report.getJSONArray("rows"))
            .put("extra",stops.size()-plan.getJSONArray("rows").length()).put("age",(now-stamp)/1000);
    }
}
