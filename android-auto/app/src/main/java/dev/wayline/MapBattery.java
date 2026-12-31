package dev.wayline;

import org.json.JSONArray;
import org.json.JSONObject;
import static dev.wayline.HuReading.fmt;

/** Read-only energy information on Wayline's projected map. The destination
 * and the first committed charging stop have different arrival thresholds. */
final class MapBattery {
    enum Mode {
        TRIP("Arrival and reserve"), POWER("Power and efficiency"), COMPACT("Compact"),
        DRIVE("Arrival and power");
        final String title;
        Mode(String title){this.title=title;}
    }
    final String level,range;
    final double pct;
    double minimum,arrival=Double.NaN;
    String first="",amount="",second="",detail="",third="",extra="",brief="";
    boolean warning,recovery;

    static MapBattery read(JSONObject s,Mode mode){
        if(!AutoJourney.powered(s)||s.optBoolean("external")||s.optBoolean("maps")||
                s.optBoolean("review")||s.optBoolean("mapsPending"))return null;
        AutoRange car=new AutoRange(s);
        if(!car.known)return null;
        return new MapBattery(s,car,mode);
    }

    private MapBattery(JSONObject s,AutoRange car,Mode mode){
        pct=car.pct;
        level=Math.round(pct)+"%";
        range=Double.isFinite(car.bmwMiles)&&car.bmwMiles>=0?car.miles(car.bmwMiles):"";
        minimum=car.reserve;
        warning=pct<=minimum;
        if(!AutoEnergy.charge(s).isEmpty()){
            JSONObject stats=s.optJSONObject("chargeStats");
            int target=stats.optInt("target"),minutes=stats.optInt("minutes",-1);
            first="Charging";amount=fmt(s.optDouble("kw"),"%.1f kW");brief=amount;
            if(target>0&&target<=100){
                minimum=target;
                second="To "+target+"%";
                if(pct>=target)detail="Reached";
                else if(minutes>=0&&minutes<1000)detail=minutes==0?"<1 min":"~"+AutoJourney.duration(minutes);
                else second="";
            }
            warning=false;recovery=true;return;
        }
        String depart=AutoStops.departure(s);
        if(!depart.isEmpty()){
            warning=true;first=brief=depart;return;
        }
        JSONObject plan=s.optJSONObject("plan");
        JSONArray stops=plan==null?null:plan.optJSONArray("rows");
        JSONObject next=AutoStops.next(s);
        if(plan!=null&&(!plan.optBoolean("possible")||!plan.optBoolean("active")&&stops!=null&&stops.length()>0)){
            JSONObject proposal=stops==null?null:stops.optJSONObject(0);
            boolean suggested=plan.optBoolean("possible")&&proposal!=null&&AutoJourney.suggested(s,proposal);
            first=brief=suggested?"Stop needed":"Check charge plan";
            if(suggested){second="Suggested";detail=AutoJourney.distance(s,proposal.optDouble("distance"));}
            warning=true;return;
        }
        double forecast=EnergyWidget.arrival(s);
        if(next!=null){
            if(next.optBoolean("full")||!next.optBoolean("safe",true)||!next.optBoolean("reachable",true)){
                first=brief="Check charge plan";warning=true;return;
            }
            forecast=next.optDouble("arrival");
        }else minimum=s.optDouble("destinationReserve",car.reserve);
        boolean predicted=forecast>=0&&forecast<=100;
        if(predicted&&forecast<minimum)warning=true;
        if(!predicted&&s.optDouble("arrival",0)<0){
            first=brief="Stop needed";warning=true;return;
        }
        if((mode==Mode.POWER||mode==Mode.DRIVE)&&!warning&&s.optBoolean("powerLive")&&Double.isFinite(s.optDouble("kw"))){
            double kw=s.optDouble("kw");
            recovery=kw>=.05;
            boolean moving=s.optBoolean("speedFresh")&&!s.optBoolean("motionBlocked")&&
                !s.optBoolean("aboard")&&s.optDouble("speed",0)>3.6&&s.optDouble("gpsAccuracy",100)<=40;
            first=kw<=-.05?"Power out":recovery?(moving?"Regen":"Power in"):"Pack power";
            amount=fmt(Math.abs(kw),"%.1f kW");
            brief=first+" "+amount;
            double recent=s.optDouble("rollingWhKm");
            if(moving&&recent>0&&Double.isFinite(recent)){
                second="Efficiency";
                detail=car.metric?fmt(recent/10,"%.1f kWh/100 km"):fmt(1000/(Guide.KM*recent),"%.1f mi/kWh");
            }else if(predicted){
                second=next==null?"Arrival":"At stop";detail=percentage(forecast);
            }
            if(mode==Mode.DRIVE&&predicted){
                arrival=forecast;
                if("Efficiency".equals(second)){third=second;extra=detail;}
                second=first;detail=amount;
                first=next==null?"Arrival":"At charger";amount=percentage(forecast);
                brief=amount+(next==null?" arrival":" at stop");
            }
            return;
        }
        if(predicted){
            arrival=forecast;
            first=next==null?"Arrival":"At charger";amount=percentage(arrival);
            brief=amount+(next==null?" arrival":" at stop");
            if(arrival<minimum){
                second=minimum==car.reserve?"Below reserve":"Below goal";
                detail=fmt(minimum,"%.0f%%");
                brief="Low  ·  "+amount+(next==null?" arrival":" at stop");
                return;
            }
        }
        if(next!=null&&next.optDouble("distance")>=0){
            second="To charger";detail=AutoJourney.distance(s,next.optDouble("distance"));
        }else if(Double.isFinite(car.safe())){
            second="To reserve";detail=car.miles(car.safe());
        }
        if(first.isEmpty()){first=second;amount=detail;second=detail="";}
    }
    private static String percentage(double pct){return fmt(Math.floor(pct),"~%.0f%%");}
}
