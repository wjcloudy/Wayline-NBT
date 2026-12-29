package dev.wayline;

import org.json.*;

// A display estimate only. BMW reports net pack power, positive into the
// battery and negative under load. Never charge a gap to the next sample.
final class BatteryProjection {
    static final long LEVEL_MS=60000;
    private long levelAt=-1,powerAt=-1;
    private double measured,addedKwh,lastKw;
    void reset(){levelAt=powerAt=-1;addedKwh=lastKw=0;}
    void level(long now,double soc){
        if(!(soc>=0 && soc<=100)){reset();return;}
        if(now-powerAt>=ChargeDetection.POWER_MS)powerAt=-1;
        measured=soc;levelAt=now;addedKwh=0;
    }
    private double energy(long now){
        return addedKwh+lastKw*(now-Math.max(powerAt,levelAt))/3600000d;
    }
    void power(long now,double kw){
        if(!Double.isFinite(kw) || now<powerAt){reset();return;}
        if(powerAt>=0 && levelAt>=0){
            if(now-powerAt<ChargeDetection.POWER_MS)addedKwh=energy(now);
            else levelAt=-1;
        }
        powerAt=now;lastKw=kw;
    }
    long remaining(long now){
        if(levelAt<0 || powerAt<0 || now<levelAt || now<powerAt)return 0;
        return Math.max(0,Math.min(levelAt+LEVEL_MS,powerAt+ChargeDetection.POWER_MS)-now);
    }
    double displaySoc(long now,double fallback,double capacity,int target){
        if(remaining(now)==0 || !(capacity>0))return fallback;
        double ceiling=target>measured && target<=100?target:100;
        // Do not round a projected tenth up to a target before the car confirms it.
        double limit=Math.max(measured,ceiling-.1);
        return Math.max(0,Math.min(limit,measured+100*energy(now)/capacity));
    }
    // Display only. Mirror chargingLevel in charge.js. Measure the grace period
    // from an actual rise, never from redraws or repeated readings.
    static final class ChargingLevel {
        private long session,at,rise;
        private double raw,value;
        double update(long now,long key,double soc,double estimate,int target){
            if(key==0 || !Double.isFinite(soc)){session=0;return estimate;}
            long dt=now-at;
            boolean continuous=key==session && dt>=0 && dt<ChargeDetection.UPDATE_MS && Math.abs(soc-raw)<.6;
            if(!continuous || soc>raw)rise=now;
            double limit=target>soc && target<=100?Math.max(soc,target-.1):100;
            boolean plateau=now-rise>=ChargeDetection.UPDATE_MS;
            double next=plateau?soc:Math.max(soc,estimate);
            if(continuous && !(soc>=target && target>value)){
                if(!plateau && value-soc<=.21)next=Math.max(value,next);
                double step=dt*.00015;
                next=Math.max(value-step,Math.min(value+step,next));
                if(soc-value<=.101)next=Math.max(soc,next);
            }
            session=key;raw=soc;at=now;
            return value=Math.min(limit,Math.min(soc+.2,next));
        }
    }
    JSONObject snapshot(long now)throws JSONException{
        long left=remaining(now);
        if(left==0)return null;
        return new JSONObject().put("soc",measured).put("kwh",energy(now)).put("kw",lastKw)
            .put("at",System.currentTimeMillis()).put("remaining",left);
    }
}
