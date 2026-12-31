package dev.wayline;

import android.content.Context;
import android.graphics.*;
import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.constraints.ConstraintManager;
import androidx.car.app.model.*;
import androidx.core.graphics.drawable.IconCompat;
import org.json.JSONObject;

/** A driver-selected, read-only screen in the Wayline navigation app.
 * Never claims a trip, audio focus, route or map surface. */
final class AutoCockpit extends Screen {
    private final AutoHome home;
    private String rendered="";
    AutoCockpit(AutoHome home){super(home.getCarContext());this.home=home;}

    static final class Snapshot {
        final String level,range,air,pack,power,detail,source,summary,conditions,leg,readings,flow;
        final boolean charging;
        final double kw;
        final HuReading sample;
        final JSONObject stats;
        final long at;
        Snapshot(Context c,HuReading reading,JSONObject s,long now){
            boolean sim=s!=null&&s.optBoolean("simulation");
            HuReading h=!sim&&reading!=null&&reading.live(now)?reading:null;
            boolean known=h!=null&&HeadUnitFeed.usable(c,h,now);
            double pct=known?h.soc:Double.NaN;
            source=sim?"Simulation · no car data":HeadUnitFeed.status(c);
            level=known?HuReading.fmt(pct,"%.1f%%"):"";
            AutoRange units=new AutoRange(s);
            range=h!=null&&Double.isFinite(h.rangeKm)?units.miles(h.rangeKm/Guide.KM):"";
            air=h!=null&&Double.isFinite(h.outside)?HuReading.fmt(h.outside,"%.1f °C outside"):"";
            pack=h!=null&&h.thermal(now)?HuReading.fmt(h.temp,"%.1f °C battery"):"";
            kw=h!=null&&h.power(now)?h.volts*h.amps/1000:Double.NaN;
            at=now;sample=Double.isFinite(kw)?h:null;
            String charge=AutoEnergy.charge(s);
            charging=kw>=.3&&!charge.isEmpty();
            stats=charging?s.optJSONObject("chargeStats"):null;
            power=!Double.isFinite(kw)?"":Math.abs(kw)<.05?"Idle":
                    HuReading.fmt(Math.abs(kw),kw<0?"%.1f kW out":charging?"%.1f kW charging":"%.1f kW in");
            boolean remote=s!=null&&(s.optBoolean("maps")||s.optBoolean("external"));
            boolean parked=AutoJourney.stationary(s);
            leg=known?(remote?sharedTrip(s):localTrip(s)):"";
            String spread=h!=null&&parked&&h.spread(now)?HuReading.fmt(h.delta,"%.0f mV spread"):"";
            readings=join(join(pack,spread),air);
            String circuit=parked&&sample!=null?
                join(HuReading.fmt(h.volts,"%.1f V"),HuReading.fmt(h.amps,"%+.1f A")):"";
            flow=join(power,circuit);
            String line=pack;
            if(charging){
                line=charge.contains(" · ")?charge.substring(charge.indexOf(" · ")+3).trim():"";
            }else if(!leg.isEmpty()){
                String rolling=AutoJourney.recent(s);
                String use=rolling.isEmpty()?AutoJourney.efficiency(s):rolling;
                if(use.contains("/"))line=use.replace(" estimated"," est.").replace(" recently"," recent");
            }
            detail=!charging&&leg.isEmpty()&&parked&&!remote?flow:join(power,line);
            if(!leg.isEmpty())conditions=leg;
            else if(remote&&known)conditions=join(air,routeStatus(s));
            else if(known&&(parked||charging)&&!readings.isEmpty())conditions=readings;
            else conditions=join(air,known?"iDrive connected":source);
            summary=known?join(join(level,range.isEmpty()?"":range+" BMW"),power):source;
        }
        // Maps doesn't publish its chosen route to this app. Display only our
        // own plan to the position explicitly sent to Maps and still matched.
        static String routeStatus(JSONObject s){
            if(s==null)return "No shared stop";
            if(s.optBoolean("mapsPending")||s.optBoolean("editing"))return "Route changed";
            if(!s.optBoolean("legSelected")&&!s.optBoolean("legShared"))return "No shared stop";
            if(!s.optBoolean("positionFresh"))return "Waiting for GPS";
            if(!s.optBoolean("valid")||!s.optBoolean("legShared"))
                return s.optString("status").toLowerCase(java.util.Locale.ROOT).contains("unavailable")?
                    "Route unavailable":"Matching route";
            if(!s.optBoolean("live")||!s.optBoolean("batteryKnown"))return "Waiting for battery";
            String first=AutoStops.departure(s);
            if(!first.isEmpty())return first;
            if(s.has("plan"))return "Check charge plan";
            return "Estimate pending";
        }
        static String sharedTrip(JSONObject s){
            return s!=null&&s.optBoolean("external")&&s.optBoolean("legShared")?localTrip(s):"";
        }
        private static String localTrip(JSONObject s){
            if(!AutoJourney.powered(s)||s.optBoolean("simulation")||s.optBoolean("mapsPending")||
               s.optBoolean("review"))return "";
            JSONObject stop=AutoStops.next(s);
            double arrival=EnergyWidget.arrival(s);
            if(!Double.isFinite(arrival))return "";
            if(stop!=null)arrival=stop.optDouble("arrival");
            double miles=stop==null?s.optDouble("miles"):stop.optDouble("distance");
            if(!(arrival>=0&&arrival<=100)||!Double.isFinite(miles)||miles<0)return "";
            String place=stop==null?s.optString("name","Destination"):stop.optString("name","Charge stop");
            String title=AutoGuidance.shortText(place,18);
            return join(join(title,AutoJourney.distance(s,miles)),HuReading.fmt(Math.floor(arrival),"~%.0f%% on arrival"));
        }
        static String join(String a,String b){
            return a.isEmpty()?b:b.isEmpty()?a:a+"  ·  "+b;
        }
        String key(){
            return summary+"|"+conditions+"|"+detail+"|"+range+"|"+charging+"|"+
                    (sample==null?0:sample.powerAt)+"|"+(stats==null?0:stats.optString("points").hashCode());
        }
        WidgetTrace trace(){
            return sample==null?null:new WidgetTrace(HeadUnitFeed.history,at,sample,charging,stats);
        }
    }

    static Snapshot snapshot(AutoHome home){
        return new Snapshot(home.getCarContext(),HeadUnitFeed.current(),home.vehicle(),SystemClock.elapsedRealtime());
    }

    void refresh(){
        if(!rendered.equals(snapshot(home).key()))invalidate();
    }
    @Override public Template onGetTemplate(){
        Snapshot h=snapshot(home);
        rendered=h.key();
        return pane(home,h,false);
    }
    private static Action action(AutoHome home,int icon,String title,boolean primary,Runnable fn){
        return new Action.Builder().setIcon(new CarIcon.Builder(IconCompat.createWithResource(home.getCarContext(),icon)).build())
            .setTitle(title).setFlags(primary?Action.FLAG_PRIMARY:0).setOnClickListener(fn::run).build();
    }
    static PaneTemplate pane(AutoHome home,Snapshot h,boolean launcher){
        Pane.Builder pane=new Pane.Builder();
        int count=3;
        try{
            int limit=home.getCarContext().getCarService(ConstraintManager.class).getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_PANE);
            if(limit>0)count=Math.min(count,limit);
        }catch(RuntimeException unavailable){/* Some older hosts omit this constraint. */}
        // Only subtitles and the illustration change between frames. Android
        // Auto treats renamed rows as new steps, eventually exhausting its task limit.
        String battery=Snapshot.join(h.level,h.range.isEmpty()?"":h.range+" BMW range");
        if(!h.leg.isEmpty())battery=Snapshot.join(battery,h.charging?h.pack:h.air);
        if(count==1)battery=Snapshot.join(battery,h.power);
        pane.addRow(home.item(R.drawable.aa_battery,"Battery and range",
            battery.isEmpty()?(count>=3?"No current reading":h.source):battery,null));
        if(count>=2)pane.addRow(home.item(R.drawable.aa_usage,"Energy",
                count==2&&!h.leg.isEmpty()&&!h.charging?h.leg:
                h.detail.isEmpty()?"Waiting for battery data":h.detail,null));
        if(count>=3)pane.addRow(home.item(R.drawable.aa_route,"Trip and conditions",h.conditions,null));
        // Always keep the essential readings in host text. A narrow host
        // may omit the illustration. Never fill a missing signal with art.
        WidgetTrace trace=h.trace();
        if(trace!=null){
            Bitmap art=AutoDriveArt.picture(home.getCarContext(),trace,(float)h.kw);
            pane.setImage(new CarIcon.Builder(IconCompat.createWithBitmap(art)).build());
        }
        pane.addAction(action(home,R.drawable.aa_battery,"Battery details",true,home::battery));
        pane.addAction(action(home,R.drawable.aa_charge,"Find charger",false,()->home.stops(true)));
        PaneTemplate.Builder template=new PaneTemplate.Builder(pane.build()).setTitle("Live i3");
        if(!launcher)template.setHeaderAction(Action.BACK);
        if(launcher)template.setActionStrip(new ActionStrip.Builder()
            .addAction(action(home,R.drawable.aa_map,"Navigate",false,home::navigate)).build());
        return template.build();
    }
}
