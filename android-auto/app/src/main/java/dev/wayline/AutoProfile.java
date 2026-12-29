package dev.wayline;

import android.content.Context;
import java.util.*;
import org.json.*;

/** A small allowlist shared with phone preferences. No API key, remembered
 * state of charge, simulated route, adapter address or transport can enter. */
final class AutoProfile {
    private static double bounded(JSONObject j,String k,double def,double lo,double hi){
        double v=j.optDouble(k,def);return Double.isFinite(v)&&v>=lo&&v<=hi?v:def;
    }
    static JSONObject copy(JSONObject v)throws JSONException{
        JSONObject p=new JSONObject();
        p.put("capacity",bounded(v,"capacity",37.9,10,42.2));
        p.put("soh",bounded(v,"soh",90,1,100));
        p.put("efficiency",bounded(v,"efficiency",3.7,1,7));
        p.put("maxChargeKw",bounded(v,"maxChargeKw",50,1,50));
        p.put("preferredTarget",(int)bounded(v,"preferredTarget",80,50,95));
        p.put("targetMph",(int)bounded(v,"targetMph",70,50,70));
        p.put("destinationPct",bounded(v,"destinationPct",0,0,100));
        p.put("reserve",bounded(v,"reserve",12,1,100));
        p.put("reserveAmount",bounded(v,"reserveAmount",p.getDouble("reserve"),1,100));
        for(String field:new String[]{"unit","efficiencyUnit","reserveUnit","profile","networks"}){
            String s=AutoGuidance.shortText(v.optString(field),field.equals("networks")?256:42);
            if(!s.isEmpty())p.put(field,s);
        }
        if(!Arrays.asList("mi","km","pct").contains(p.optString("reserveUnit")))p.put("reserveUnit","pct");
        p.put("minimum",(int)bounded(v,"minimum",0,0,100));
        for(String field:new String[]{"forecasts","limits","spokenAlerts","keepLog","useSavedKey"})
            p.put(field,v.optBoolean(field,false));
        for(String field:new String[]{"fasterRoutes","spokenTraffic","spokenFaster","spokenRange"})
            p.put(field,v.optBoolean(field,true));
        JSONArray saved=new JSONArray();JSONObject stars=v.optJSONObject("starred");
        if(stars!=null){
            Iterator<String> keys=stars.keys();
            while(keys.hasNext()&&saved.length()<100){
                String k=keys.next();
                if(k.matches("-?[0-9]{1,3}[.][0-9]{6},-?[0-9]{1,2}[.][0-9]{6}"))saved.put(k);
            }
        }
        p.put("savedSites",saved);return p;
    }
    static void save(Context c,String raw){
        if(raw==null||raw.length()>200000)return;
        try{
            JSONObject clean=copy(new JSONObject(raw));
            AutoPlaces.prefs(c).edit().putString("profile",clean.toString()).apply();
        }catch(JSONException ignored){}
    }
    static JSONObject saved(Context c)throws JSONException{
        String raw=AutoPlaces.prefs(c).getString("profile",null);
        return raw==null?copy(new JSONObject()):new JSONObject(raw);
    }
    static Energy vehicle(JSONObject v)throws JSONException{
        Energy e=new Energy(v.getDouble("capacity"),v.getDouble("efficiency"),Double.NaN,v.getDouble("reserve"));
        e.health(v.optDouble("soh",90));
        e.preferredTarget=Math.max(50,Math.min(95,v.optInt("preferredTarget",80)));
        e.setChargeLimit(v.optDouble("maxChargeKw",Energy.I3_MAX_KW));
        e.destinationPct=v.optDouble("destinationPct",0);
        e.setReserve(v.optString("reserveUnit","pct"),v.optDouble("reserveAmount",e.reserve));
        return e;
    }
    static JSONObject options(Context c,AutoPlaces.Place p)throws Exception{
        if(!p.valid())throw new IllegalArgumentException();
        JSONObject opts=saved(c);
        if(opts.optBoolean("useSavedKey")&&TrafficKey.saved(c))opts.put("key",TrafficKey.read(c));
        return opts.put("name",p.name).put("lat",p.lat).put("lon",p.lon)
            .put("tripId",UUID.randomUUID().toString()).put("headUnit",true)
            .put("review",false).put("maps",false).put("cardWanted",false);
    }
}
