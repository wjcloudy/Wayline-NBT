package dev.wayline;

import org.json.*;

// A phone-only summary. Never imply that Maps supplied its route or a battery reading.
final class Companion {
    final String heading,estimate,detail;
    final boolean urgent,status,charging;
    final double chargePercent;
    final int chargeTarget;
    Companion(String h,String e,String d,boolean u){this(h,e,d,u,false);}
    Companion(String h,String e,String d,boolean u,boolean info){this(h,e,d,u,info,Double.NaN,-1);}
    private Companion(String h,String e,String d,boolean u,boolean info,double percent,int target){
        heading=h;estimate=e;detail=d;urgent=u;status=info;charging=target>=0;
        chargePercent=percent>=0 && percent<=100?percent:Double.NaN;
        chargeTarget=target>0 && target<=100?target:0;
    }
    static String distance(JSONObject s,double miles){
        boolean metric=s.optBoolean("metric");
        return (int)Math.floor(Math.max(0,miles)*(metric?Guide.KM:1))+(metric?" km":" mi");
    }
    static String backupLabel(JSONObject backups){
        if(backups==null)return "";
        int open=backups.optInt("open"),unknown=backups.optInt("unknown");
        int before=backups.optInt("before");
        if(before>0)return before+" before · "+(open+unknown)+" after";
        if(unknown>0)return (open+unknown)+" later · "+(open==0?"free unknown":open+" reporting free");
        return open+" fallback"+(open==1?"":"s");
    }
    static String ports(JSONObject site,int free,int count){
        if(site.optBoolean("partial")){
            int unknown=site.optInt("unknownPorts",0);
            if(free<0)return "Free unknown";
            return unknown>0?free+" free · "+unknown+" unknown":"At least "+free+" free";
        }
        return free+(count>0?"/"+count:"")+" free";
    }
    static String site(JSONObject stop,String backup){
        if(stop==null)return backup;
        String brand=stop.optString("brand","");
        if(brand.isEmpty())brand=stop.optString("name",backup);
        if(brand.length()>14)brand=brand.substring(0,13)+"…";
        int count=stop.optInt("count",0),free=stop.optInt("free",-1);
        if(count>0)brand+=" · "+(free>=0?ports(stop,free,count):count+" CCS");
        return brand;
    }
    // The trip notification keeps its original summary. Only the floating view is personalised.
    static Companion overlay(JSONObject s,CardStyle style,Companion base){
        if(base.urgent || base.status)return base;
        boolean planned=s.optJSONObject("plan").optBoolean("active");
        String main=style.primary;
        switch(main){
            case "destination":case "range":case "arrival":case "battery":case "stop":break;
            default:main=planned?"stop":"destination";
        }
        JSONObject backups=s.optJSONObject("fallbacks");
        JSONObject site=planned?s.optJSONObject("plan").optJSONArray("rows").optJSONObject(0):
            backups==null?null:backups.optJSONObject("primary");
        String title=style.battery && !"battery".equals(main)?base.heading:
            "Wayline · "+(s.optBoolean("obdPaused")?"iDrive unavailable":s.optBoolean("live")?"Live":"Estimated");
        String estimate=field(s,main,planned,site,backups);
        if(estimate.isEmpty())estimate=base.estimate;
        java.util.LinkedHashSet<String> lines=new java.util.LinkedHashSet<>();
        JSONObject crossing=s.optJSONObject("crossing");
        if(crossing!=null && crossing.has("eta"))
            lines.add(crossing.optString("terminal")+" "+crossing.optString("eta")+
                (crossing.has("arrivalPct")?" · "+crossing.optInt("arrivalPct")+"%":"")+" · "+crossing.optString("short"));
        for(String key:style.rows){
            if(key.equals(main) || ("destination".equals(main)&&("range".equals(key)||"arrival".equals(key))))continue;
            String value=field(s,key,planned,site,backups);
            if(!value.isEmpty()&&!value.equals(estimate))lines.add(value.replaceAll("[\\r\\n]+"," "));
        }
        return new Companion(title,estimate,String.join("\n",lines),false);
    }
    static String field(JSONObject s,String key,boolean planned,JSONObject site,JSONObject backups){
        JSONObject plan=s.optJSONObject("plan");
        boolean metric=s.optBoolean("metric");
        double pct=planned?plan.optDouble("finalPct"):s.optDouble("arrival");
        double capacity=s.optDouble("capacity")*s.optDouble("efficiency");
        double next=planned?s.optDouble("viaMiles"):site==null?Double.NaN:site.optDouble("distance");
        String dist=Double.isFinite(next)?distance(s,next):"";
        if(!dist.isEmpty() && next*(metric?Guide.KM:1)<1)dist=metric?"<1 km":"<1 mi";
        int free=site==null?-1:site.optInt("free",-1),count=site==null?0:site.optInt("count");
        String fallback=backupLabel(backups);
        double kw=s.optBoolean("live")?s.optDouble("kw"):Double.NaN;
        switch(key){
            case "battery":return level(s)+(s.optBoolean("live")?"% now":"% est.");
            case "destination":case "range":case "arrival":
                if(!Double.isFinite(pct)||pct<0||!Double.isFinite(capacity))return "";
                String range=distance(s,pct*capacity/100);
                if("range".equals(key))return range+" at dest.";
                String charge=(int)Math.floor(pct)+"%";
                return ("arrival".equals(key)?"":range+" · ")+charge+(planned?" planned":" arrival");
            case "stop":
                double p=site==null?Double.NaN:site.optDouble("arrival",site.optDouble("directPct"));
                return !Double.isFinite(p)?"":p<0?"Stop out of range":(int)Math.floor(p)+"% at "+(planned?"stop":"charger");
            case "charger":return site(site,s.optString("via",""));
            case "network":
                if(site==null)return "";
                String brand=site.optString("brand","");
                return brand.isEmpty()?site.optString("name",""):brand;
            case "ports":
                if(site==null)return "";
                if(free<0)return count>0?count+" CCS · free unknown":"Free count unknown";
                return ports(site,free,count);
            case "backups":return dist.isEmpty()?fallback:fallback.isEmpty()?dist+" to charger":dist+" · "+fallback;
            case "distance":return dist.isEmpty()?"":dist+" to charger";
            case "fallbacks":return fallback;
            case "target":
                if(!planned||site==null||!site.has("target"))return "";
                if(Itinerary.noTopUp(site))return "No charge needed";
                return site.optBoolean("tooFar")||site.optDouble("arrival")>=site.optInt("target")?
                    "Check next leg":"Charge to "+site.optInt("target")+"%";
            case "trip":
                if(!s.has("miles")||!s.has("minutes"))return "";
                long minutes=Math.round(s.optDouble("minutes")+(planned?plan.optDouble("minutes",0):0));
                return distance(s,s.optDouble("miles"))+" left · "+(minutes>=60?minutes/60+"h ":"")+minutes%60+" min";
            case "reserve":
                double reserve=planned?s.optDouble("reserve"):s.optDouble("destinationReserve",s.optDouble("reserve"));
                return Double.isFinite(reserve)?(planned?"Stop":"Dest.")+" reserve "+(int)Math.ceil(reserve)+"%":"";
            case "ceiling": // Old text caps have moved into the permanent ring.
            case "eta":
                if(!planned || site==null || !Double.isFinite(site.optDouble("etaMinutes")))return "";
                long arrivalTime=System.currentTimeMillis()+Math.round(site.optDouble("etaMinutes")*60000);
                return "Next stop ETA "+new java.text.SimpleDateFormat("HH:mm",java.util.Locale.UK).format(new java.util.Date(arrivalTime));
            case "power":
                return Double.isFinite(kw)?String.format(java.util.Locale.UK,"%.1f kW %s",Math.abs(kw),kw>.05?"in":kw<-.05?"out":"idle"):"";
            case "usage":
                double speed=s.optDouble("speed");
                if(!Double.isFinite(kw)||!s.optBoolean("speedFresh")||!(speed>=8))return "";
                String units=s.optString("efficiencyUnit","auto");
                double whKm=s.optDouble("rollingWhKm",-kw*1000/speed);
                if(units.equals("mi/kWh")){
                    if(kw>.05)return String.format(java.util.Locale.UK,"Regen %.1f kW",kw);
                    if(whKm<=1)return "";
                    return String.format(java.util.Locale.UK,"%.1f mi/kWh",1000/Guide.KM/whKm);
                }
                boolean km=units.equals("Wh/km") || (units.equals("auto") && metric);
                long rate=Math.round(Math.abs(whKm)*(km?1:Guide.KM));
                return (whKm<0?"Regen ":"")+rate+(km?" Wh/km":" Wh/mi");
            default:return "";
        }
    }

    static String level(JSONObject s){
        double soc=s.optDouble("soc");
        return String.format(java.util.Locale.UK,"%.1f",soc);
    }
    static Companion from(JSONObject s)throws JSONException{
        boolean known=s.optBoolean("batteryKnown");
        String charge=known?level(s)+"%"+(s.optBoolean("live")?" live":" est."):"No reading";
        String top=s.optBoolean("obdPaused")&&s.optBoolean("hasAdapter")?
            "iDrive unavailable"+(known?" · "+charge:""):"Wayline · "+charge;
        JSONObject stats=s.optJSONObject("chargeStats");
        // Advice belongs in Wayline. Only a compromised leg can displace
        // the current forecast in Maps or the ongoing notification.
        JSONObject warning=s.optJSONObject("decision");
        if(warning!=null && !warning.optBoolean("urgent"))warning=null;
        if(stats!=null && warning==null){
            int target=stats.optInt("target"),minutes=stats.optInt("minutes",-1);
            double kw=s.optDouble("kw"),held=stats.optDouble("lastKw",0);
            String power=s.optBoolean("obdPaused")?"Power paused":
                held>0?String.format(java.util.Locale.UK,"%.1f kW · last reading",held):Double.isFinite(kw)?String.format(java.util.Locale.UK,"%.1f kW %s",Math.abs(kw),kw<-.05?"out":kw>=.05?"in":"idle"):"Waiting for power";
            String time=target<=0?"Check charge plan":minutes==0?target+"% reached":
                (minutes<0?"Target ":"~"+minutes+" min to ")+target+"%";
            if((held>0 || !s.has("kw")) && minutes>0)time+=" · estimated";
            JSONObject temp=s.optJSONObject("packTemp");
            if(temp!=null && Double.isFinite(temp.optDouble("avg")))
                time+=String.format(java.util.Locale.UK,"\nBattery %.1f °C",temp.optDouble("avg"));
            return new Companion(top,power,time,target<=0,true,known?s.optDouble("soc"):Double.NaN,Math.max(0,target));
        }
        if(!s.optBoolean("valid"))return new Companion(top,"Range paused",s.optString("status"),false,true);
        if(!known)return new Companion(top,"Battery pending",s.optString("ble"),false,true);
        JSONObject plan=s.getJSONObject("plan"),backups=s.optJSONObject("fallbacks");
        if(warning!=null){
            String name=site(new JSONObject().put("brand",warning.optString("name")).put("free",warning.optInt("free",-1))
                .put("count",warning.optInt("count")).put("partial",warning.optBoolean("partial")).put("unknownPorts",warning.optInt("unknownPorts")),"CCS");
            double d=warning.optDouble("miles");
            String range=d*(s.optBoolean("metric")?Guide.KM:1)<1?(s.optBoolean("metric")?"<1 km":"<1 mi"):distance(s,d);
            String estimate=warning.getString("title");
            if("reserve".equals(warning.optString("cause"))){
                String choice=warning.has("replace")?warning.optString("alternative")+" · "+distance(s,warning.optDouble("distance")):"Check other chargers";
                return new Companion(top,estimate,warning.optString("name")+" · "+range+"\n"+choice+"\nTap for options",true,true);
            }
            double exit=warning.optDouble("turnOff")*(s.optBoolean("metric")?Guide.KM:1);
            String predicted=warning.has("turnOff")?" · exit "+(exit<1?"<1":"~"+Math.round(exit))+(s.optBoolean("metric")?" km":" mi"):
                warning.optInt("open")==0?" · none reporting free later":" · "+warning.optInt("open")+" later reporting free";
            return new Companion(top,estimate,name+"\n"+range+predicted,warning.optBoolean("urgent"),true);
        }
        JSONObject faster=s.optJSONObject("faster");
        if(faster!=null && !s.optBoolean("chargingNow") && plan.optBoolean("possible")){
            String source=faster.optBoolean("live")?"Traffic + charging":"No live traffic";
            return new Companion(top,"Save ~"+faster.optInt("gain")+" min",source+"\nTap to review",false,true);
        }
        boolean planned=plan.optBoolean("active");
        String extra=backupLabel(backups);
        if(planned){
            JSONObject next=plan.getJSONArray("rows").getJSONObject(0);
            if(s.optBoolean("chargingNow"))return new Companion(top,s.optString("turn"),s.optString("via"),!plan.optBoolean("possible"),true);
            String via=site(next,s.optString("via"))+"\n"+distance(s,s.optDouble("viaMiles"));
            if(!plan.optBoolean("possible"))return new Companion(top,"Check charge plan",via,true);
            return new Companion(top,(int)next.optDouble("arrival")+"% at stop",via+(extra.isEmpty()?"":" · "+extra),false);
        }
        double pct=s.getDouble("arrival");
        double mi=pct*s.getDouble("capacity")*s.getDouble("efficiency")/100;
        String line=pct<0?"Charge needed":distance(s,mi)+" · "+(int)pct+"% arrival";
        boolean shortOnLeg=s.optDouble("soc")+1e-5<s.optDouble("requiredPct");
        boolean urgent=shortOnLeg || pct<s.optDouble("destinationReserve",s.optDouble("reserve"));
        if(shortOnLeg && pct>=s.optDouble("destinationReserve",s.optDouble("reserve")))line="Charge needed";
        JSONObject primary=backups==null?null:backups.optJSONObject("primary");
        if(urgent)extra="Below reserve"+(extra.isEmpty()?"":" · "+extra);
        else if(primary!=null)extra=distance(s,primary.optDouble("distance"))+" · "+extra;
        if(primary!=null)extra=site(primary,"CCS")+"\n"+extra;
        if(extra.isEmpty())extra=distance(s,s.optDouble("miles"))+" to go";
        return new Companion(top,line,extra,urgent);
    }
}
