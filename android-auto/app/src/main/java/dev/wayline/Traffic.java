package dev.wayline;

import java.net.URLEncoder;
import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

final class Traffic {
    static final String ENDPOINT="https://api.tomtom.com/traffic/services/5/incidentDetails?";
    static final class Refused extends java.io.IOException{
        final int code;
        Refused(int code){this.code=code;}
    }
    static String problem(Exception error){
        if(error instanceof TrafficMeter.Exhausted)return TrafficMeter.PAUSED;
        if(error instanceof Refused){
            int status=((Refused)error).code;
            if(status==401 || status==403)return "TomTom denied access ("+status+"). Check the key, restrictions and Traffic Incidents API access.";
            if(status==429)return "TomTom usage limit reached (429). Check your allowance or retry later.";
            if(status>=500)return "TomTom is temporarily unavailable ("+status+"). Try again later.";
            return "TomTom rejected the traffic request ("+status+").";
        }
        if(error instanceof java.net.SocketTimeoutException)return "TomTom timed out. Check your connection and retry.";
        if(error instanceof JSONException)return "Unexpected TomTom response. Traffic access could not be verified.";
        return "Cannot reach TomTom. Check your internet connection and retry.";
    }
    static final double HORIZON=45;
    // A short grace period allows a five-minute refresh to finish.
    static final long EXPIRE=330000;
    final List<Report> reports=new ArrayList<>();
    static class Report {
        double start,end;
        String text;
        int delay;
        boolean matched,indefinite;
    }
    static Traffic fetch(Road r,double progress,Point here,String key,TrafficMeter meter)throws Exception{
        return parse(area(Collections.singletonList(r),new double[]{progress},here,key,meter),r,progress);
    }
    // Compare roads against the same server snapshot. A failed or incomplete
    // request is never interpreted as zero delay for one of the alternatives.
    static JSONObject area(List<Road> roads,double[] at,Point here,String key,TrafficMeter meter)throws Exception{
        double w=here.lon,e=w,n=here.lat,s=n;
        for(int j=0;j<roads.size();j++){
            Road r=roads.get(j);
            for(int i=0;i<r.line.length;i++){
                if(r.at[i]<at[j])continue;
                Point p=r.line[i];w=Math.min(w,p.lon);e=Math.max(e,p.lon);s=Math.min(s,p.lat);n=Math.max(n,p.lat);
                if(r.at[i]>=at[j]+HORIZON)break;
            }
        }
        if((e-w+.02)*(n-s+.02)*111.32*111.32*Math.cos(Math.toRadians(s))>9900)throw new java.io.IOException();
        String box=String.format(Locale.US,"%.5f,%.5f,%.5f,%.5f",w-.01,s-.01,e+.01,n+.01);
        return incidents(box,key,meter);
    }
    // The same endpoint, fields and response checks are used before and during a trip.
    static JSONObject incidents(String box,String key,TrafficMeter meter)throws Exception{
        String fields="{incidents{geometry{type,coordinates},properties{id,events{description},delay,roadNumbers,iconCategory,magnitudeOfDelay}}}";
        meter.reserve();
        JSONObject reports=Network.request(ENDPOINT+"language=en-GB&timeValidityFilter=present&bbox="+box+
            "&fields="+URLEncoder.encode(fields,"UTF-8")+"&key="+URLEncoder.encode(key,"UTF-8"),null);
        reports.getJSONArray("incidents");
        return reports;
    }
    boolean uncertain(double pos){
        for(Report r:reports)if(r.end>=pos && r.indefinite)return true;
        return false;
    }
    static Traffic parse(JSONObject data,Road r,double progress)throws Exception{
        Traffic traffic=new Traffic();
        Set<String> seen=new HashSet<>();
        JSONArray items=data.getJSONArray("incidents");
        for(int i=0;i<items.length();i++){
            JSONObject item=items.getJSONObject(i),props=item.optJSONObject("properties"),geometry=item.optJSONObject("geometry");
            if(geometry==null || props==null)continue;
            JSONArray coords=geometry.optJSONArray("coordinates"),events=props.optJSONArray("events");
            if(coords==null || coords.length()==0 || events==null || events.length()==0)continue;
            boolean point="Point".equals(geometry.optString("type"));
            if(!point && !"LineString".equals(geometry.optString("type")))continue;
            JSONArray a=point?coords:coords.getJSONArray(0),b=point?a:coords.getJSONArray(coords.length()-1);
            Match first=r.nearest(new Point(a.getDouble(0),a.getDouble(1)));
            if(first.away>.045 || first.along>progress+HORIZON)continue;
            Match last=point?first:r.nearest(new Point(b.getDouble(0),b.getDouble(1)));
            if(last.away>.045 || last.along<first.along || last.along<progress)continue;
            if(!seen.add(props.optString("id","item"+i)))continue;
            Report x=new Report();x.start=first.along;x.end=last.along;
            x.text=events.getJSONObject(0).optString("description","Traffic incident");
            JSONArray roads=props.optJSONArray("roadNumbers");
            if(roads!=null && roads.length()>0)x.text=roads.optString(0)+" · "+x.text;
            x.delay=Math.max(0,props.optInt("delay",0));
            x.indefinite=props.optInt("iconCategory")==8 || props.optInt("magnitudeOfDelay")==4;

            x.matched=!point && last.along-first.along>.03;
            // An incident can span the fork with both endpoints on a shared road.
            for(int k=1;x.matched && k<coords.length()-1;k+=Math.max(1,coords.length()/8)){
                JSONArray middle=coords.getJSONArray(k);
                if(r.nearest(new Point(middle.getDouble(0),middle.getDouble(1))).away>.06)x.matched=false;
            }
            traffic.reports.add(x);
        }
        traffic.reports.sort(Comparator.comparingDouble(x->x.start));
        return traffic;
    }
    double delayMinutes(double pos,double until){
        double seconds=0,lastEnd=pos,limit=Math.min(until,pos+HORIZON);
        for(Report r:reports){
            if(!r.matched || r.end<=lastEnd || r.start>=limit)continue;
            double end=Math.min(r.end,limit);
            if(end<=lastEnd || end<=r.start)continue;
            seconds+=r.delay*(end-Math.max(lastEnd,r.start))/(r.end-r.start);
            lastEnd=end;
        }
        return seconds/60;
    }
    JSONObject snapshot(double pos,long age)throws Exception{
        JSONArray list=new JSONArray();
        boolean severe=false;
        for(Report r:reports){
            if(r.end<pos || r.start>pos+HORIZON)continue;
            if(r.matched && r.indefinite)severe=true;
            list.put(new JSONObject().put("start",r.start).put("end",r.end).put("text",r.text)
                .put("distance",Math.max(0,r.start-pos)).put("delay",r.delay).put("matched",r.matched).put("severe",r.indefinite));
        }
        return new JSONObject().put("items",list).put("age",age/1000).put("severe",severe).put("delay",Math.round(delayMinutes(pos,pos+HORIZON)));
    }
}
