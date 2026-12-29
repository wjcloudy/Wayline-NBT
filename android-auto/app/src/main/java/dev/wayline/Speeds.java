package dev.wayline;

import java.util.*;
import org.json.*;
import static dev.wayline.Road.Stop;

final class Speeds {
    static int mph(int speed){return speed>=50&&speed<=70?speed:70;}
    static JSONObject option(int mph,Guide guide,double pos,double delay,JSONObject plan)throws JSONException{
        double travel=guide.eta(pos,mph*Guide.KM)+delay+plan.optDouble("detours",0);
        return new JSONObject().put("mph",mph).put("travel",travel)
            .put("charge",plan.getDouble("minutes")).put("total",travel+plan.getDouble("minutes"))
            .put("possible",plan.getBoolean("possible")).put("stops",plan.getJSONArray("rows").length())
            .put("gbp",plan.getDouble("gbp")).put("eur",plan.getDouble("eur"));
    }
    static JSONArray compare(Itinerary current,JSONObject plan,Energy energy,List<Stop> stations,Set<String> skip,
                             double delay,int target)throws Exception{
        JSONArray options=new JSONArray();
        if(current.guide.motorwayMiles(current.progress)<1)return options;
        for(int speed:new TreeSet<>(Arrays.asList(60,65,70,target))){
            JSONObject report=plan;
            if(speed!=target){
                Itinerary trial=new Itinerary(current.guide,current.progress,speed*Guide.KM,current.factor,energy,current.stamp);
                trial.minimum=current.minimum;trial.preferred=current.preferred;trial.stars=current.stars;
                trial.firstId=current.firstId;trial.tariffs=current.tariffs;
                trial.startSite=current.startSite;trial.netRate=current.netRate;
                trial.suggest(stations,skip);
                report=trial.report(Collections.emptyList());
            }
            options.put(option(speed,current.guide,current.progress,delay,report));
        }
        return options;
    }
}
