package dev.wayline;
import android.content.SharedPreferences;
import org.json.*;
import java.util.*;

// Raw GPS fixes, destination names and car messages never enter the log.
final class Logbook {
    final SharedPreferences store;
    long start=System.currentTimeMillis();
    private JSONArray charges=new JSONArray();
    volatile String chartHistory="[]";
    boolean resumed;
    JSONArray plot=new JSONArray();
    double origin=-1,initial,pace,factor,travelled,lastAt,charged,peak,plug=-1;
    double anchor,anchorSoc,anchorFactor;
    Guide frozen;
    long stops;
    int adjustments,plotVersion;
    String startReason="Departure";
    boolean enabled;
    Logbook(SharedPreferences prefs,boolean keep){store=prefs;enabled=keep;}
    void newLeg(String reason){
        origin=-1;frozen=null;
        if(plot.length()>0 && plug<0)startReason=resumed?"Journey resumed":reason;
    }
    // Each row is [trip miles, original prediction, measured charge, segment start,
    // optional trim details, prediction from the last accepted adjustment].
    // Retain the full distance axis. Thin ordinary points before trim events.
    void append(JSONArray row)throws JSONException{
        plot.put(row);
        plotVersion++;
        if(plot.length()<=512)return;
        int drop=-1;
        double best=Double.POSITIVE_INFINITY;
        for(int i=1;i<plot.length()-1;i++){
            JSONArray mid=plot.getJSONArray(i),next=plot.getJSONArray(i+1);
            double gap=next.getDouble(0)-plot.getJSONArray(i-1).getDouble(0);
            double rank=gap+(mid.isNull(4)?0:10000)+(mid.optBoolean(3)||next.optBoolean(3)?100000:0);
            if(rank<best){best=rank;drop=i;}
        }
        if(drop>=0){
            if(plot.getJSONArray(drop).optBoolean(3))plot.getJSONArray(drop+1).put(3,true);
            plot.remove(drop);
        }
    }
    void record(Guide guide,double at,double soc,double capacity,double speed,double multiplier,
                boolean charging,JSONArray adjustment){
        try{
            if(charging){
                if(plug<0){
                    if(origin>=0 && at>lastAt)sample(at,soc,capacity,multiplier,null);
                    plug=soc;stops++;
                }
                if(soc>plug){charged+=capacity*(soc-plug)/100;plug=soc;}
                origin=-1;frozen=null;startReason="After charging";return;
            }
            plug=-1;
            if(origin>=0 && at<lastAt-.05)newLeg("Position reset");
            if(origin<0){
                resumed=false;origin=anchor=lastAt=at;initial=anchorSoc=soc;pace=speed;factor=anchorFactor=multiplier;
                frozen=new Guide(guide);anchorCurve=guide.curve;
                append(new JSONArray().put(travelled).put(soc).put(soc).put(true).put(JSONObject.NULL).put(soc).put(startReason));
                return;
            }
            if(at<=lastAt || at-lastAt<.5 && adjustment==null)return;
            sample(at,soc,capacity,multiplier,adjustment);
            if(adjustment!=null)anchorCurve=guide.curve;
        }catch(JSONException ignored){}
    }
    private Trim.Curve anchorCurve;
    private void sample(double at,double soc,double capacity,double multiplier,JSONArray adjustment)throws JSONException{
        travelled+=at-lastAt;
        lastAt=at;
        double projected=frozen.leg(origin,at,pace,factor).arrival(initial,capacity);
        // Score the preceding correction before incorporating this reading.
        double revised=frozen.leg(anchor,at,pace,anchorFactor,null,anchorCurve,false).arrival(anchorSoc,capacity);
        append(new JSONArray().put(travelled).put(projected).put(soc).put(false)
            .put(adjustment==null?JSONObject.NULL:adjustment).put(revised));
        if(adjustment!=null){
            adjustments++;
            anchor=at;anchorSoc=soc;anchorFactor=multiplier;
        }
    }
    // Keep completed charging graphs separate from the current trace. Only
    // measured charging sessions belong here, never short bursts of regeneration.
    void archive(ChargeTrace trace){
        if(trace.points.size()<2)return;
        long first=trace.points.get(0)[0];
        if(charges.length()>0 && charges.optJSONObject(charges.length()-1).optLong("time")==first)return;
        long max=0;
        for(long[] p:trace.points)max=Math.max(max,p[1]);
        if(max<300)return;
        try{
            charges.put(new JSONObject().put("time",first).put("points",trace.data()).put("thermal",trace.thermal()));
            while(charges.length()>12)charges.remove(0);
            chartHistory=charges.toString();
        }catch(JSONException ignored){}
    }
    JSONObject snapshot()throws JSONException{
        return new JSONObject().put("time",start).put("miles",travelled).put("minutes",(System.currentTimeMillis()-start)/60000)
            .put("stops",stops).put("kwh",charged).put("peak",peak).put("plot",plot)
            .put("adjustments",adjustments).put("plug",plug).put("charges",charges);
    }
    String checkpoint(String trip)throws JSONException{
        return snapshot().put("trip",trip).toString();
    }
    void restore(String trip,String saved){
        if(saved==null || trip.isEmpty())return;
        try{
            JSONObject data=new JSONObject(saved);
            if(!trip.equals(data.optString("trip")))return;
            JSONArray rows=data.getJSONArray("plot"),sessions=data.getJSONArray("charges");
            if(rows.length()>512 || sessions.length()>12)return;
            for(int i=0;i<rows.length();i++)if(rows.getJSONArray(i).length()<4)return;
            for(int i=0;i<sessions.length();i++)sessions.getJSONObject(i).getJSONArray("points");
            start=data.optLong("time",start);
            travelled=data.optDouble("miles",0);charged=data.optDouble("kwh",0);
            peak=data.optDouble("peak",0);stops=data.optLong("stops",0);
            adjustments=data.optInt("adjustments",0);plug=data.optDouble("plug",-1);
            charges=sessions;chartHistory=sessions.toString();plot=rows;plotVersion++;
            // The rebuilt road starts at a new GPS fix. Never join the gap or
            // compare its distances to the previous road's forecast.
            resumed=true;startReason=plug>=0?"After charging":"Journey resumed";
        }catch(JSONException ignored){ /* A damaged graph must not prevent route recovery. */ }
    }
    void finish(){
        if(!enabled || (travelled<.5 && charged<.1))return;
        try{
            JSONArray trips=new JSONArray(store.getString("trips","[]"));
            for(int i=trips.length()-1;i>=0;i--)if(trips.getJSONObject(i).optLong("time")==start)trips.remove(i);
            JSONObject trip=snapshot();trip.remove("plug");trips.put(trip);
            while(trips.length()>12)trips.remove(0);
            store.edit().putString("trips",trips.toString()).apply();
        }catch(JSONException ignored){}
    }
    // Sample complete reports only, at most once per 15 min. A missing feed is not a broken charger.
    void observe(Road.Stop site,long now){
        Availability.Reading r=site.status;
        if(!enabled||r==null||r.partial||!r.valid(now))return;
        String key="site:"+site.coords();
        try{
            JSONArray a=new JSONArray(store.getString(key,"[]"));
            if(a.length()>0 && r.time-a.getJSONArray(a.length()-1).getLong(0)<900000)return;
            a.put(new JSONArray().put(r.time).put(r.free).put(r.total));
            while(a.length()>96)a.remove(0);
            store.edit().putString(key,a.toString()).apply();
        }catch(JSONException ignored){}
    }
    void outcome(String site,boolean worked){
        if(!enabled || site.isEmpty())return;
        String k="visits:"+site;
        try{
            JSONArray records=new JSONArray(store.getString(k,"[]"));
            if(records.length()>0 && records.getJSONArray(records.length()-1).getLong(0)==start)records.remove(records.length()-1);
            records.put(new JSONArray().put(start).put(worked));
            while(records.length()>20)records.remove(0);
            store.edit().putString(k,records.toString()).apply();
        }catch(JSONException ignored){}
    }
    JSONObject stats(String key,long eta)throws JSONException{
        JSONObject info=summarize(new JSONArray(store.getString("site:"+key,"[]")),eta);
        JSONArray records=new JSONArray(store.getString("visits:"+key,"[]"));
        int ok=0;
        for(int i=0;i<records.length();i++)if(records.getJSONArray(i).getBoolean(1))ok++;
        return info.put("worked",ok).put("visits",records.length());
    }
    static JSONObject summarize(JSONArray a,long eta)throws JSONException{
        int observations=0,free=0,recent=0,open=0;
        Set<Integer> days=new HashSet<>();
        Calendar time=Calendar.getInstance();time.setTimeInMillis(eta);
        int hour=time.get(Calendar.HOUR_OF_DAY);
        for(int i=0;i<a.length();i++){
            JSONArray row=a.getJSONArray(i);
            long stamp=row.getLong(0);
            if(eta-stamp>90L*86400000)continue;
            recent++;if(row.getInt(1)>0)open++;
            time.setTimeInMillis(stamp);
            int delta=Math.abs(time.get(Calendar.HOUR_OF_DAY)-hour);
            if(Math.min(delta,24-delta)>1)continue;
            days.add(time.get(Calendar.YEAR)*400+time.get(Calendar.DAY_OF_YEAR));
            observations++;if(row.getInt(1)>0)free++;
        }
        return new JSONObject().put("samples",recent).put("open",open).put("similar",observations)
            .put("percent",observations>=8 && days.size()>=3?Math.round(100f*free/observations):-1);
    }
}
