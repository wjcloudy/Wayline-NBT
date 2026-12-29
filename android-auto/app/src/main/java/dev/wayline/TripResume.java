package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

// One active trip. Rebuild directions from a new phone fix and request new car readings.
final class TripResume {
    static final long MAX_AGE=24*60*60*1000L;
    static SharedPreferences store(Context context){
        return context.getSharedPreferences("active-journey",Context.MODE_PRIVATE);
    }
    static void clear(Context context){
        store(context).edit().remove("trip").remove("history").apply();
        TrimHistory.end(context.getSharedPreferences(TrimHistory.FILE,Context.MODE_PRIVATE));
    }
    // Older trips only set floating when Maps was the initial navigator.
    static boolean wantsCard(JSONObject options,boolean permission){
        if(options.has("cardWanted"))return options.optBoolean("cardWanted");
        return options.optBoolean("floating") || options.optBoolean("card") ||
            (!options.optBoolean("maps") && !options.optBoolean("external") && permission);
    }
    static JSONObject options(JSONObject input)throws JSONException{
        JSONObject data=new JSONObject(input.toString());
        data.remove("key");
        data.remove("soc");data.remove("adapter");data.remove("transport");
        data.put("review",false);
        return data;
    }
    static JSONObject read(String value,long time)throws JSONException{
        if(value==null)return null;
        JSONObject data=new JSONObject(value);
        long age=time-data.getLong("savedAt");
        if(age<0 || age>=MAX_AGE || data.optBoolean("review") || data.optString("tripId").isEmpty())return null;
        return options(data);
    }
    static JSONArray stops(List<Stop> visits)throws JSONException{
        JSONArray rows=new JSONArray();
        for(Stop s:visits)rows.put(new JSONObject().put("lat",s.lat).put("lon",s.lon)
            .put("name",s.name).put("power",s.power).put("brand",s.brand).put("display",s.display)
            .put("count",s.count).put("logo",s.logo).put("teslaSite",s.teslaSite)
            .put("french",s.frenchSite).put("services",s.motorwayService).put("service",s.service)
            .put("offset",s.missingDetour?null:s.offset).put("extra",s.missingDetour?null:s.extra)
            .put("detourMinutes",s.missingDetour?null:s.delay())
            .put("access",s.access).put("ids",new JSONArray(Arrays.asList(s.ids))));
        return rows;
    }
    // The candidate road owns its checkpoints. Don't mutate the live plan until it passes validation.
    static List<Stop> forReplan(List<Stop> visits,Set<String> keep,boolean atCharger,Stop first)throws JSONException{
        List<Stop> fixed=new ArrayList<>(),copies=new ArrayList<>();
        if(first!=null)fixed.add(first);
        for(Stop s:visits)if((atCharger&&s==visits.get(0))||keep.contains(s.coords()))fixed.add(s);
        restore(new JSONObject().put("remaining",stops(fixed)),copies,new HashSet<>(),new HashSet<>());
        for(int i=0;i<fixed.size();i++)copies.get(i).status=fixed.get(i).status;
        return copies;
    }
    static void restore(JSONObject saved,List<Stop> visits,Set<String> pinned,Set<String> skipped)throws JSONException{
        JSONArray rows=saved.getJSONArray("remaining");
        for(int i=0;i<rows.length();i++){
            JSONObject p=rows.getJSONObject(i);
            Stop s=new Stop(new Point(p.getDouble("lon"),p.getDouble("lat")),p.getString("name"),p.getString("power"));
            s.brand=p.optString("brand");s.display=p.optString("display");s.logo=p.optString("logo");
            s.count=p.optInt("count");s.teslaSite=p.optString("teslaSite");s.frenchSite=p.optBoolean("french");
            s.motorwayService=p.optBoolean("services");s.service=p.optString("service");s.access=p.optString("access","unknown");
            s.missingDetour=!p.has("extra");
            s.offset=p.optDouble("offset",0);s.extra=p.optDouble("extra",0);
            s.detourMinutes=p.optDouble("detourMinutes");
            JSONArray ids=p.getJSONArray("ids");s.ids=new String[ids.length()];
            for(int j=0;j<ids.length();j++)s.ids[j]=ids.getString(j);
            visits.add(s);
        }
        JSONArray pins=saved.optJSONArray("pins"),skip=saved.optJSONArray("skipped");
        if(pins!=null)for(int i=0;i<pins.length();i++)pinned.add(pins.getString(i));
        if(skip!=null)for(int i=0;i<skip.length();i++)skipped.add(skip.getString(i));
    }
}
