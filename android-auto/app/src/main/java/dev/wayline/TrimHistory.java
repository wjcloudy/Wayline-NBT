package dev.wayline;

import android.content.SharedPreferences;
import org.json.*;

// The original per-car keys are still authoritative. One extra record belongs
// only to the active journey. No GPS, battery readings or incomplete windows.
final class TrimHistory {
    static final String FILE="vehicle-trim";
    private static final String ACTIVE="active-trim";

    static Trim load(SharedPreferences prefs,String key,double starting,String resumeId){
        Trim t=new Trim(starting,prefs.getFloat("factor:"+key,0),prefs.getFloat("miles:"+key,0));
        t.restore(prefs.getString("curve:"+key,null));
        t.learnedAt=prefs.getLong("learnedAt:"+key,0);
        t.partialCoverage=t.learnedMiles>0;
        String coverage=prefs.getString("coverage:"+key,null);
        if(coverage!=null)try{
            JSONObject c=new JSONObject(coverage);
            double[] weights=values(c.getJSONArray("miles"),false);
            System.arraycopy(weights,0,t.sampled,0,Trim.COUNT);
            t.partialCoverage=c.optBoolean("partial",true);
            t.carFit=SpeedFit.load(c.optJSONArray("localFit"),t.car);
        }catch(JSONException ignored){} // Older or damaged metadata cannot erase the curve.
        if(resumeId==null || resumeId.isEmpty() || t.learnedMiles<=0)return t;
        String saved=prefs.getString(ACTIVE,null);
        if(saved!=null)try{
            JSONObject r=new JSONObject(saved);
            if(!resumeId.equals(r.getString("trip")) || !key.equals(r.getString("car"))
                    || t.learnedAt!=r.getLong("learnedAt"))return t;
            double recent=r.getDouble("recent"),miles=r.getDouble("miles");
            if(!(recent>0 && recent<10 && miles>0 && miles<=t.learnedMiles+.01))return t;
            t.resume(recent,miles,values(r.getJSONArray("knots"),true),values(r.getJSONArray("weights"),false));
            t.tripFit=SpeedFit.load(r.optJSONArray("localFit"),t.trip);
        }catch(JSONException ignored){} // A partial record leaves the saved car model intact.
        return t;
    }
    private static double[] values(JSONArray list,boolean factors)throws JSONException{
        if(list.length()!=Trim.COUNT)throw new JSONException("Unknown curve size");
        double[] result=new double[Trim.COUNT];
        for(int i=0;i<result.length;i++){
            double v=list.getDouble(i);
            if(!Double.isFinite(v) || v<0 || (factors && (v==0 || v>=10)))throw new JSONException("Invalid sample");
            result[i]=v;
        }
        return result;
    }
    static void save(SharedPreferences prefs,String key,String tripId,Trim t,long now){
        // Publish long-term and recent values in the same preferences edit,
        // independently of the less frequent route checkpoint.
        SharedPreferences.Editor edit=prefs.edit().putFloat("factor:"+key,(float)t.baseline)
            .putFloat("miles:"+key,(float)t.learnedMiles).putString("curve:"+key,t.save())
            .putLong("learnedAt:"+key,now).remove(ACTIVE);
        try{
            JSONObject coverage=new JSONObject().put("miles",new JSONArray(t.sampled)).put("partial",t.partialCoverage)
                .put("localFit",t.carFit.save());
            edit.putString("coverage:"+key,coverage.toString());
            if(!tripId.isEmpty() && t.shortMiles>0){
                JSONObject trip=new JSONObject().put("trip",tripId).put("car",key).put("learnedAt",now)
                    .put("recent",t.recent).put("miles",t.shortMiles)
                    .put("knots",new JSONArray(t.trip)).put("weights",new JSONArray(t.exposure))
                    .put("localFit",t.tripFit.save());
                edit.putString(ACTIVE,trip.toString());
            }
        }catch(JSONException ignored){}
        edit.apply();
        t.learnedAt=now;
    }
    static void end(SharedPreferences prefs){prefs.edit().remove(ACTIVE).apply();}
    static void reset(SharedPreferences prefs,String key){
        prefs.edit().remove("factor:"+key).remove("miles:"+key).remove("curve:"+key)
            .remove("learnedAt:"+key).remove("coverage:"+key).remove("air-v1:"+key).remove(ACTIVE).apply();
    }
}
