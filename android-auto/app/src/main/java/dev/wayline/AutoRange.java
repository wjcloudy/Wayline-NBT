package dev.wayline;

import org.json.*;
import static dev.wayline.HuReading.fmt;

/** Unit conversion and freshness rules shared by the map and the rotary views.
 * A BMW estimate, a model estimate and the route prediction are different values. */
final class AutoRange {
    final boolean metric,known;
    final double pct,bmwMiles,capacity,efficiency,reserve;
    AutoRange(JSONObject s){
        metric=s!=null&&s.optBoolean("metric");
        double level=s==null?Double.NaN:s.optDouble("soc");
        known=s!=null&&s.optBoolean("batteryKnown")&&s.optBoolean("live")&&level>=0&&level<=100;
        pct=known?level:Double.NaN;
        bmwMiles=known?s.optDouble("bmwRangeKm")/Guide.KM:Double.NaN;
        capacity=known?s.optDouble("capacity"):Double.NaN;
        efficiency=known?s.optDouble("efficiency"):Double.NaN;
        reserve=known?s.optDouble("reserve"):Double.NaN;
    }
    double stored(){return capacity>0?capacity*pct/100:Double.NaN;}
    double estimate(){return efficiency>0?stored()*efficiency:Double.NaN;}
    double safe(){
        if(!(reserve>=0&&reserve<=100&&capacity>0&&efficiency>0))return Double.NaN;
        return Math.max(0,pct-reserve)*capacity*efficiency/100;
    }
    String miles(double v){
        return v>=0&&Double.isFinite(v)?fmt(metric?v*Guide.KM:v,metric?"%.0f km":"%.0f mi"):"—";
    }
    String rate(){
        if(!(efficiency>0))return "—";
        return metric?fmt(100/(efficiency*Guide.KM),"%.1f kWh/100 km"):fmt(efficiency,"%.1f mi/kWh");
    }
    // Match the road's local units even if the route distances use another
    // unit. Never compare a GPS number in km/h with an mph sign.
    private static boolean speedFix(JSONObject s,long now){
        return currentSpeed(s,now)&&!s.optBoolean("external")&&!s.optBoolean("maps");
    }
    private static boolean currentSpeed(JSONObject s,long now){
        if(!AutoJourney.fresh(s)||!s.optBoolean("speedFresh")||s.optBoolean("motionBlocked")||
           s.optBoolean("aboard")||s.optBoolean("chargingNow")||s.optBoolean("review")||
           !AutoEnergy.charge(s).isEmpty())return false;
        long stamp=s.optLong("gpsTime",-1);
        double accuracy=s.optDouble("gpsAccuracy"),kph=s.optDouble("speed");
        return stamp>=0&&stamp<=now&&now-stamp<4000&&accuracy>0&&accuracy<=40&&kph>=0&&kph<=350;
    }
    static int limit(JSONObject s,long now){
        if(!speedFix(s,now)||s.optDouble("gpsAccuracy")>20||!s.optBoolean("limitsEnabled",true))return -1;
        Object raw=s.opt("speedLimit");
        if(!(raw instanceof Number))return -1;
        double n=((Number)raw).doubleValue();
        String unit=s.optString("limitUnit");
        int max="mph".equals(unit)?70:"km/h".equals(unit)?130:0;
        return n>=5&&n<=max&&n==Math.rint(n)?(int)n:-1;
    }
    static boolean localMetric(JSONObject s,long now){
        return limit(s,now)>0?"km/h".equals(s.optString("limitUnit")):s.optBoolean("metric");
    }
    static int speed(JSONObject s,long now){
        if(!speedFix(s,now))return -1;
        return (int)Math.round(s.optDouble("speed")/(localMetric(s,now)?1:Guide.KM));
    }
    static int reserveCap(JSONObject s,long now,long wall){
        if(limit(s,now)<0||!new AutoRange(s).known)return -1;
        SpeedLimits.Sign cap=SpeedLimits.reserveSign(s,wall);
        return cap==null?-1:cap.value;
    }
    // A projection widget may describe our own active guidance or the
    // exact matched waypoint handed to another navigator. Never infer a
    // destination, a new route or a limit from that navigator's screen.
    static SpeedLimits.Sign sharedMax(JSONObject s,long now,long wall){
        if(!currentSpeed(s,now)||s.optDouble("gpsAccuracy")>20||s.optBoolean("simulation")||
           !new AutoRange(s).known)return null;
        if((s.optBoolean("external")||s.optBoolean("maps"))&&
           (!s.optBoolean("external")||!s.optBoolean("legShared")))return null;
        return SpeedLimits.reserveSign(s,wall);
    }
    // Compact dashboard tiles can omit the host's custom trip text.
    static String outlook(JSONObject s){
        if(!AutoJourney.powered(s))return "";
        String first=AutoStops.departure(s);
        if(!first.isEmpty())return first;
        JSONObject plan=s.optJSONObject("plan");
        if(plan!=null&&!plan.optBoolean("possible"))return "Check plan";
        JSONArray rows=plan==null?null:plan.optJSONArray("rows");
        if(rows!=null&&rows.length()>0&&!plan.optBoolean("active"))return "Stop needed";
        double arrival=EnergyWidget.arrival(s);
        if(Double.isFinite(arrival))return (int)Math.floor(arrival)+"% arrival";
        return s.optDouble("arrival",0)<0?"Stop needed":"";
    }
    String leg(JSONObject s,boolean small){
        if(!known||!AutoJourney.powered(s))return "";
        if(AutoJourney.stationary(s)&&!AutoEnergy.charge(s).isEmpty())
            return fmt(s.optDouble("kw"),"%.1f kW");
        String first=AutoStops.departure(s);
        if(!first.isEmpty())return first;
        if(small)return outlook(s);
        JSONObject next=AutoStops.next(s);
        if(next!=null&&next.optDouble("distance")>=0){
            String distance=AutoJourney.distance(s,next.optDouble("distance"));
            double arrival=next.optDouble("arrival");
            return "Charge in "+distance+(arrival>=0&&arrival<=100?"  ·  "+(int)Math.floor(arrival)+"%":"");
        }
        if(Double.isFinite(safe()))return miles(safe())+" to reserve";
        return "";
    }
}
