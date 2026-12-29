package dev.wayline;

import org.json.*;
import java.util.*;
import static dev.wayline.Road.*;

// Evaluate the next leg against the accepted plan. Never mutate it on a suggestion.
final class Decision {
    final Set<String> announced=new HashSet<>();
    String dismissed="";
    long until;
    static boolean fresh(Stop s,long stamp){return s.status!=null&&s.status.valid(stamp);}
    static boolean open(Stop s,long stamp){return fresh(s,stamp)&&s.status.free>0;}
    static String label(Stop s){String n=s.network();return n.isEmpty()?s.name:n;}
    JSONObject evaluate(Itinerary trip,List<Stop> visits,List<Stop> sites,Set<String> skipped,
                         JSONObject plan,JSONObject backups,long now)throws JSONException{
        if(trip.atCharger)return null;
        boolean active=!visits.isEmpty();
        List<Stop> path=active?visits:trip.selected;
        if(path.isEmpty()){
            // Even without a complete chain the final reachable CCS site matters.
            if(plan.optBoolean("possible")||backups==null||backups.optInt("open")>0)return null;
            JSONObject site=backups.optJSONObject("primary");
            if(site==null||site.optDouble("distance")>12)return null;
            String key="limited:"+site.optDouble("lat")+","+site.optDouble("lon");
            if(key.equals(dismissed)&&now<until)return null;
            return new JSONObject().put("key",key).put("title","No complete plan").put("urgent",true)
                .put("name",site.optString("brand").isEmpty()?site.optString("name"):site.optString("brand"))
                .put("miles",site.optDouble("distance")).put("count",site.optInt("count"))
                .put("free",site.optInt("free",-1)).put("partial",site.optBoolean("partial")).put("unknownPorts",site.optInt("unknownPorts"))
                .put("open",0).put("unknown",backups.optInt("unknown"));
        }
        Stop first=path.get(0);
        double at=active?first.plannedAt:first.along;
        double distance=at-trip.progress;
        if(distance<.1)return null;
        int live=backups==null?0:backups.optInt("open");
        int unknown=backups==null?0:backups.optInt("unknown");
        JSONObject leg=plan.getJSONArray("rows").getJSONObject(0);
        boolean failed=!leg.optBoolean("safe");
        Stop best=null;
        double bestScore=Double.POSITIVE_INFINITY;
        double next=path.size()>1?(active?path.get(1).plannedAt:path.get(1).along):trip.guide.road.miles;
        double goal=path.size()>1?trip.reserve:trip.destination;
        for(Stop s:ahead(sites,trip.progress)){
            if(s.along>=next-.05 || s.distance(first)<.12 || skipped.contains(s.coords()) || trip.unavailable(s))continue;
            if(trip.soc<trip.needed(trip.leg(trip.progress,s.along,0,s.extraIn()),trip.reserve))continue;
            if(trip.needed(trip.leg(s.along,next,s.extraOut(),path.size()>1&&!active?path.get(1).extraIn():0),goal)>100)continue;
            double score=trip.penalty(s)+s.extra*3+(trip.maxChargeKw-trip.power(s))/3+Math.abs(at-s.along)*.08;
            if((failed || open(s,trip.stamp)) && score<bestScore){best=s;bestScore=score;}
        }
        boolean better=active&&best!=null&&(failed||bestScore+2<trip.penalty(first)+(trip.maxChargeKw-trip.power(first))/3);
        double turnOff=Double.NaN;
        if(active)for(Guide.Turn step:trip.guide.steps){
            if(step.at>trip.progress && step.at<at && at-step.at<4 && step.type.equals("off ramp")){
                turnOff=step.at-trip.progress;break;
            }
        }
        boolean last=live==0&&(distance<=12 || turnOff<=10);
        // Only live availability beyond this stop can suppress this advisory.
        if(!failed&&!better&&!last)return null;
        boolean shortfall=failed&&!leg.optBoolean("full")&&!leg.optBoolean("tooFar");
        double arrivalPct=leg.optDouble("directPct",leg.optDouble("arrival"));
        int reserve=(int)Math.ceil(trip.reserve),minimum=(int)Math.ceil(leg.optDouble("requiredPct"));
        String reason=failed?(leg.optBoolean("full")?"Stop reporting full":
            leg.optBoolean("tooFar")?"Next leg too far":arrivalPct<0?"Charger out of range":
            arrivalPct<trip.reserve?(int)Math.floor(arrivalPct)+"% arrival · "+reserve+"% reserve":"Below "+reserve+"% before arrival"):
            last?"No later site reporting free":"Better stop available";
        Stop focus=better&&!last&&!failed?best:first;
        String key=first.coords()+"|"+(shortfall?"reserve":reason)+"|"+focus.coords();
        boolean urgent=failed;
        if(key.equals(dismissed)&&now<until)return null;
        double miles=focus==first?distance:focus.distance-trip.progress;
        JSONObject result=Availability.describe(focus,trip.stamp).put("key",key).put("title",reason).put("urgent",urgent)
            .put("name",label(focus)).put("miles",Math.max(0,miles)).put("open",live).put("unknown",unknown);
        if(shortfall){
            result.put("cause","reserve");
            String why=arrivalPct<0?"The battery is predicted to run out before this charger.":
                arrivalPct<trip.reserve?"Predicted arrival is "+(int)Math.floor(arrivalPct)+"%, below your "+reserve+"% charger reserve.":
                "The battery is predicted to dip below your "+reserve+"% reserve on the way, even though it recovers to "+(int)Math.floor(arrivalPct)+"% at arrival.";
            result.put("why",why+" "+(minimum>100?"Even a full battery cannot keep this reserve. Choose a closer charger.":
                "You have "+(int)Math.floor(trip.soc)+"%. You need at least "+minimum+"% here to keep your reserve. Charge more or choose a closer stop."));
        }else if(failed){
            result.put("why",leg.optBoolean("full")?"This site reported no free connectors. Check another charger.":
                "Even leaving this charger full, the next leg would miss your reserve. Add an intermediate stop or change the plan.");
        }
        if(focus==first&&Double.isFinite(turnOff))result.put("turnOff",turnOff);
        if(better){
            double arrival=trip.direct(best.along,best.extraIn());
            result.put("replace",best.coords()).put("alternative",label(best)).put("distance",best.distance-trip.progress)
               .put("arrival",arrival).put("extra",best.extra).put("ports",fresh(best,trip.stamp)?best.status.total:best.count)
               .put("available",fresh(best,trip.stamp)?best.status.free:-1).put("partialAlt",fresh(best,trip.stamp)&&best.status.partial)
               .put("unknownAlt",fresh(best,trip.stamp)?best.status.unknown:0);
        }
        return result;
    }
}
