package dev.wayline;

import java.util.*;
import org.json.*;

// Assess losing the primary stop before taking any energy there. Never use
// conditional arrivals from the charge plan to claim a backup is in reach.
final class Fallbacks {
    static double at(JSONObject s){return s.optDouble("along",s.optDouble("distance"));}
    static boolean near(JSONObject a,JSONObject b){
        return new Road.Point(a.optDouble("lon"),a.optDouble("lat")).distance(
            new Road.Point(b.optDouble("lon"),b.optDouble("lat")))<.12;
    }
    static JSONObject assess(JSONArray sites,JSONObject plan,double reserve,boolean parked)throws Exception{
        JSONArray rows=plan.getJSONArray("rows");
        int index=parked?1:0;
        JSONObject primary=rows.optJSONObject(index);
        List<JSONObject> pool=new ArrayList<>();
        for(int i=0;i<sites.length();i++){
            JSONObject s=sites.getJSONObject(i);
            if(s.optBoolean("reachable",true) && s.optDouble("directPct")>=reserve && s.getInt("free")!=0)pool.add(s);
        }
        if(plan.optBoolean("active"))for(int i=index+1;i<rows.length();i++){
            JSONObject s=rows.getJSONObject(i);
            if(s.optBoolean("reachable",true) && s.optDouble("directPct")>=reserve && s.getInt("free")!=0)pool.add(s);
        }
        pool.sort(Comparator.comparingDouble(s->s.optDouble("distance")));
        if(primary==null && !pool.isEmpty() && !parked)primary=pool.get(0);
        if(primary==null)return null;
        ArrayList<JSONObject> unique=new ArrayList<>();
        for(JSONObject s:pool){
            if(at(s)<=.05 || near(s,primary) || s.optBoolean("atStart"))continue;
            if(parked && near(s,rows.getJSONObject(0)))continue;
            int k=0;
            while(k<unique.size() && !near(s,unique.get(k)))k++;
            if(k==unique.size())unique.add(s);
            else if(unique.get(k).getInt("free")<0 && s.getInt("free")>0)unique.set(k,s);
        }
        // Keep open and unknown specific to sites beyond the stop. Once the
        // driver has arrived, an earlier alternative is no longer a backup.
        int open=0,unknown=0,before=0,beforeOpen=0;
        JSONArray alternatives=new JSONArray();
        for(JSONObject s:unique){
            boolean free=s.getInt("free")>0;
            if(at(s)<=at(primary)+.05){
                before++;
                if(free)beforeOpen++;
            }else if(free)open++;
            else unknown++;
            alternatives.put(s);
        }
        return new JSONObject().put("primary",primary).put("open",open)
            .put("before",before).put("beforeOpen",beforeOpen)
            .put("unknown",unknown).put("alternatives",alternatives);
    }
    static String summary(JSONObject b){
        int total=b.optInt("before")+b.optInt("open")+b.optInt("unknown");
        return total+" fallback"+(total==1?"":"s")+" · "+(b.optInt("open")+b.optInt("beforeOpen"))+" reporting free";
    }
}
