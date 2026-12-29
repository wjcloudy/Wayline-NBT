package dev.wayline;

import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

final class RouteChoices {
    final Road road;
    final JSONArray line=new JSONArray();
    List<Stop> sites;
    boolean failed;
    Traffic traffic;
    long checkedAt;
    // OSRM's speed estimates are for energy modelling. Use signed route
    // numbers instead to estimate road type, even when traffic is slow.
    static int roadClass(String ref,boolean french){
        String number=ref.trim().toUpperCase(Locale.ROOT).replace(" ","");
        if(number.matches("M[0-9]+[A-Z]?|A[0-9]+\\(M\\)"))return 2;
        if(number.matches("A[0-9]+[A-Z]?"))return french?2:1;
        if(french && number.matches("N[0-9]+[A-Z]?"))return 1;
        return 0;
    }
    final double motorway,main,other;
    void roadMix(JSONObject row)throws JSONException{
        double miles=motorway+main+other;
        if(miles>0)row.put("motorwayMiles",motorway).put("mainMiles",main).put("otherMiles",other);
    }
    static boolean eligible(JSONObject r){
        return r!=null && r.optBoolean("possible") && !r.optBoolean("uncertain")
            && !r.optBoolean("failed") && !r.optBoolean("pending")
            && Double.isFinite(r.optDouble("total")) && r.optDouble("total")>0
            && r.has("otherMiles") && r.has("mainMiles");
    }
    // Minimise time plus a preference cost. Never change the reported ETA.
    static int preferredIndex(JSONArray rows){
        double fastest=Double.POSITIVE_INFINITY;
        for(int i=0;i<rows.length();i++){
            JSONObject r=rows.optJSONObject(i);
            if(eligible(r))fastest=Math.min(fastest,r.optDouble("total"));
        }
        double cutoff=fastest+Math.min(15,fastest*.10),best=Double.POSITIVE_INFINITY;
        int result=-1;
        for(int i=0;i<rows.length();i++){
            JSONObject r=rows.optJSONObject(i);
            if(!eligible(r) || r.optDouble("total")>cutoff)continue;
            double score=r.optDouble("total")+r.optDouble("otherMiles")+.25*r.optDouble("mainMiles");
            if(score<best){result=i;best=score;}
        }
        return result;
    }
    RouteChoices(Road road,List<Stop> sites)throws JSONException{
        this.road=road;this.sites=sites;
        double[] lengths=new double[3];
        for(Guide.Turn step:road.guide.steps){
            if(step.carried || step.length<=0)continue;
            boolean french=Guide.france(Guide.point(road,step.at+step.length/2));
            lengths[roadClass(step.ref,french)]+=step.length;
        }
        other=lengths[0];main=lengths[1];motorway=lengths[2];
        int stride=Math.max(1,(road.line.length+399)/400);
        for(int i=0;i<road.line.length;i++)if(i%stride==0 || i==road.line.length-1){
            Point p=road.line[i];line.put(new JSONArray().put(p.lon).put(p.lat));
        }
    }
    // Separate alternatives by the roads they follow, ignoring lane shifts and
    // minor differences at the ends. Pick a point inside the distinct section.
    static Point separation(Road candidate,Road original){
        double max=Math.min(.8,Math.max(.10,original.miles*.007));
        Point chosen=null;
        for(int i=1;i<candidate.line.length-1;i+=Math.max(1,candidate.line.length/180)){
            if(candidate.at[i]<.2 || candidate.miles-candidate.at[i]<.2 || candidate.guide.onTransport(candidate.at[i]))continue;
            Point p=candidate.line[i];
            double distance=original.nearest(p).away;
            if(distance>max){chosen=p;max=distance;}
        }
        return chosen;
    }
    // OSRM only searches alternatives for a pair of endpoints. With a booked
    // crossing, vary the longer driving section and keep passenger check-in.
    static Point[] endpoints(Road base,Point start,Point end){
        for(Guide.Turn t:base.guide.steps)if(t.carried){
            if(t.at>=base.miles-t.at-t.length)
                return new Point[]{start,Guide.point(base,Math.max(0,t.at-.5))};
            return new Point[]{Guide.point(base,Math.min(base.miles,t.at+t.length+.5)),end};
        }
        return new Point[]{start,end};
    }
    static List<Road> find(Road base,Point start,Point end,boolean shuttle)throws Exception{
        Point[] pair=endpoints(base,start,end);
        JSONObject data=Network.request(Network.OSRM+"route/v1/driving/"+pair[0].coords()+";"+pair[1].coords()
            +"?overview=full&geometries=geojson&steps=true&alternatives=2",null);
        return candidates(data,base,start,end,shuttle);
    }
    static List<Road> candidates(JSONObject data,Road base,Point start,Point end,boolean shuttle)throws Exception{
        List<Road> options=new ArrayList<>();
        int n=data.getJSONArray("routes").length();
        if(n==0)throw new java.io.IOException();
        for(int i=0;i<n && options.size()<2;i++){
            Road candidate=Network.parseRoad(data,i,Collections.emptyList(),-1,null);
            if(candidate.guide.crosses)continue;
            Point split=separation(candidate,base);
            if(split==null)continue;
            candidate.shaping=split;candidate.shapeAt=candidate.nearest(split).along;candidate.alternative=true;
            if(base.guide.crosses){
                candidate=Network.routeVia(start,end,Collections.emptyList(),shuttle,candidate);
                if(!candidate.guide.crosses || candidate.guide.shuttle()!=base.guide.shuttle() || separation(candidate,base)==null)continue;
            }
            boolean duplicate=false;
            for(Road prior:options)if(separation(candidate,prior)==null)duplicate=true;
            if(!duplicate)options.add(candidate);
        }
        return options;
    }
    JSONObject preview(double pos,double pace,boolean selected)throws JSONException{
        JSONObject row=new JSONObject().put("selected",selected).put("line",line)
            .put("miles",road.miles-pos).put("via",road.summary)
            .put("travel",road.guide.eta(pos,pace)).put("terrain",road.guide.heights!=null);
        roadMix(row);
        return row;
    }
    JSONObject summary(Itinerary current,Energy energy,Set<String> skipped,boolean selected,double pos)throws Exception{
        JSONObject row=preview(pos,current.pace,selected);
        if(sites==null)return row.put("pending",!failed).put("failed",failed);
        road.guide.curve=current.guide.curve;
        Itinerary plan=new Itinerary(road.guide,pos,current.pace,current.factor,energy,current.stamp);
        plan.stars=current.stars;plan.minimum=current.minimum;plan.preferred=current.preferred;plan.tariffs=current.tariffs;
        if(plan.soc<plan.needed(plan.leg(pos,road.miles,0,0),plan.destination))plan.suggest(sites,skipped);
        JSONObject report=plan.report(Collections.emptyList());
        JSONArray stops=report.getJSONArray("rows"),points=new JSONArray();
        for(int i=0;i<stops.length();i++){
            JSONObject s=stops.getJSONObject(i);
            points.put(new JSONArray().put(s.getDouble("lon")).put(s.getDouble("lat")));
        }
        return row.put("possible",plan.possible).put("stops",points).put("arrival",plan.finalPct)
            .put("charge",plan.minutes).put("total",row.getDouble("travel")+plan.minutes+report.optDouble("detours"))
            .put("gbp",report.optDouble("gbp")).put("eur",report.optDouble("eur"));
    }
}
