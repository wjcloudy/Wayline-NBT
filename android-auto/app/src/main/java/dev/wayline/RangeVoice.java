package dev.wayline;

import org.json.JSONObject;

/** Range prompts for a confirmed charging leg, independent of turn instructions. */
final class RangeVoice {
    private String lastStop="";
    private long lastAt,clearAt,fastSince;
    private int lastCap;
    private boolean warnedReserve;

    // Check that reducing speed is useful on this road, with this battery.
    // The cap is an energy estimate in display units, never a posted limit.
    static int slowerCruise(Guide g,double from,double end,double factor,Energy battery,JSONObject view){
        int cap=view.optInt("ceiling");
        boolean metric=view.optBoolean("metric");
        double kph=view.optDouble("speed",0);
        if(cap<=0||end-from<1||!view.optBoolean("speedFresh")||view.optDouble("gpsAccuracy",100)>20||
           view.optBoolean("motionBlocked")||view.optDouble("metres",0)<Math.max(600,kph*10))return 0;
        boolean fast=false;
        for(Guide.Turn t:g.steps)if(t.at<=from && from<t.at+t.length){
            fast=t.motorway && !t.carried && t.length>=1;break;
        }
        if(!fast)return 0;
        double unit=metric?1:Guide.KM;
        double limit=view.optInt("speedLimit")*("mph".equals(view.optString("limitUnit"))?Guide.KM:1);
        if(limit>0)cap=Math.min(cap,(int)Math.floor(limit/unit));
        double target=cap*unit;
        if(target<79||kph<target+4)return 0;
        // A discrete 5 mph search alone does not prove that the current pace is too high.
        if(g.leg(from,end,kph,factor).need(battery.reserve,battery.reserve,battery.capacity)<=battery.soc)return 0;
        return g.leg(from,end,target,factor).need(battery.reserve,battery.reserve,battery.capacity)<=battery.soc?cap:0;
    }

    String message(long now,String stop,String name,JSONObject risk,int speed,boolean metric){
        if(!stop.equals(lastStop)){
            lastStop=stop;lastAt=clearAt=fastSince=0;warnedReserve=false;lastCap=0;
        }
        if(speed==0)fastSince=0;
        if(risk==null&&speed==0){
            if(clearAt==0)clearAt=now;
            if(now-clearAt>=120000){lastAt=0;warnedReserve=false;lastCap=0;}
            return "";
        }
        clearAt=0;
        if(risk==null){
            if(fastSince==0)fastSince=now;
            if(now-fastSince<6000)return "";
        }
        boolean lower=speed>0&&(lastCap==0||speed<=lastCap-5);
        boolean worse=risk!=null&&warnedReserve&&lastCap>0&&speed==0&&risk.optBoolean("noCruise");
        boolean newlyAtRisk=risk!=null&&!warnedReserve;
        if(lastAt!=0 && (now-lastAt<30000||(!newlyAtRisk&&!lower&&!worse)))return "";
        lastAt=now;lastCap=speed;warnedReserve=risk!=null;
        String text="Low predicted reserve at "+name+". ";
        if(speed>0)text+="If safe, slow to "+speed+(metric?" kilometres":" miles")+" per hour or less to help keep your reserve. ";
        else if(risk!=null&&risk.optBoolean("noCruise"))text="Slowing down may not be enough to reach "+name+" with reserve. ";
        if(risk!=null){
            if(risk.has("replace")){
                int distance=(int)Math.ceil(risk.optDouble("distance")*(metric?Guide.KM:1));
                text+="Alternative, "+risk.optString("alternative")+", "+distance+(metric?" kilometres":" miles")+" ahead.";
            }else text+="Check other chargers in Wayline.";
        }
        return text.trim();
    }
}
