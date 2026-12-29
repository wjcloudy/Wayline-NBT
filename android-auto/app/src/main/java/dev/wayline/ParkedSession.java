package dev.wayline;

import android.content.Context;
import android.location.Location;
import android.location.LocationManager;
import org.json.*;

/** Charge telemetry for a projected session, independent of a destination.
 * Main thread only. Retain motion evidence, never coordinates. */
final class ParkedSession {
    private final ChargeDetection detection=new ChargeDetection();
    private final ChargeTrace trace=new ChargeTrace();
    private long lastMotion=-1,motionAt=-1,lastPowerId=-1,lastPowerAt=-1;
    private double speed,accuracy;

    void clear(){
        motionAt=-1;lastPowerId=lastPowerAt=-1;
        detection.reset();trace.clear();
    }
    void motion(Location fix,long now){
        if(!LocationManager.GPS_PROVIDER.equals(fix.getProvider())||!Position.valid(fix,now))return;
        long stamp=fix.getElapsedRealtimeNanos()/1000000;
        if(stamp<=lastMotion)return;
        lastMotion=stamp;
        if(!Position.speedKnown(fix)||fix.getAccuracy()>40||now-stamp>=4000){clear();return;}
        if(fix.getSpeed()>=1||stamp-motionAt>=ChargeDetection.FIX_MS)clear();
        motionAt=stamp;speed=fix.getSpeed();accuracy=fix.getAccuracy();
        detection.motion(stamp,speed);
    }
    private boolean recent(long now){return motionAt>=0&&now>=motionAt&&now-motionAt<4000;}
    void sample(HuReading h,long now,long clock){
        if(h==null){clear();return;}
        if(!recent(now)||!h.power(now)||!detection.stopped(h.powerAt)){
            detection.interrupted();trace.interruptInput();return;
        }
        // Manager may republish the same acquisition in several pages.
        if(h.powerId==lastPowerId||h.powerAt<=lastPowerAt)return;
        if(h.powerAt-lastPowerAt>=ChargeDetection.PAUSE_MS)trace.clear();
        lastPowerAt=h.powerAt;lastPowerId=h.powerId;
        double kw=h.volts*h.amps/1000.;
        detection.sample(h.powerAt,kw);
        if(kw>=.3||detection.session(now)>0){
            trace.reading(h.powerAt,clock-(now-h.powerAt),kw);
            if(h.thermal(now))trace.temperature(clock-(now-h.tempAt),h.temp);
        }else trace.interruptInput();
    }
    JSONObject snapshot(Context c,HuReading h,long now){
        if(h==null||!h.live(now))return null;
        try{
            JSONObject prefs=AutoProfile.saved(c);
            Energy car=AutoProfile.vehicle(prefs);
            boolean fresh=recent(now),usable=HeadUnitFeed.usable(c,h,now);
            JSONObject s=new JSONObject().put("vehicleOnly",true).put("valid",false)
                .put("metric","km".equals(prefs.optString("unit")))
                .put("speedFresh",fresh).put("positionFresh",fresh).put("gpsAccuracy",accuracy)
                .put("speed",speed*3.6).put("live",usable).put("batteryKnown",usable)
                .put("capacity",car.capacity).put("soh",car.soh).put("efficiency",car.efficiency)
                .put("reserve",car.reserve).put("preferredTarget",car.preferredTarget);
            if(usable)s.put("soc",h.soc);
            if(Double.isFinite(h.rangeKm))s.put("bmwRangeKm",h.rangeKm);
            if(Double.isFinite(h.outside))s.put("outsideTemp",h.outside);
            if(h.thermal(now))s.put("packTemp",new PackTemperature(h.low,h.high,h.temp,h.tempAt).json());
            if(h.spread(now))s.put("deltaMv",h.delta);
            if(h.power(now)){
                double kw=h.volts*h.amps/1000.;
                s.put("powerLive",true).put("kw",kw);
                if(usable&&fresh&&kw>=.3&&h.powerId==lastPowerId&&detection.confirmed(now))
                    s.put("chargeStats",trace.stats(s,car.preferredTarget,car.maxChargeKw,now)
                        .put("receiving",true).put("session",detection.session(now)));
            }
            return s;
        }catch(JSONException invalid){return null;}
    }
}
