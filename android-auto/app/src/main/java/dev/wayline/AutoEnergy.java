package dev.wayline;

import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.model.*;
import org.json.*;
import java.util.*;
import static dev.wayline.AutoInstruments.Art;

/** Read-only journey energy and charging context. Charge targets are Wayline
 * planning preferences. They never control the car or a charging point. */
final class AutoEnergy extends Screen {
    private final AutoHome home;
    private final AutoPreview.Page preview;
    private String previous="";
    private long next;
    AutoEnergy(AutoHome parent){super(parent.getCarContext());home=parent;preview=new AutoPreview.Page(parent,this);}
    void refresh(){
        long now=SystemClock.elapsedRealtime();
        if(now<next)return;
        next=now+1500;
        JSONObject s=home.vehicle();
        String key=HeadUnitFeed.details(getCarContext())+refreshKey(s);
        if(!previous.equals(key)){previous=key;invalidate();}
    }
    static String refreshKey(JSONObject s){
        if(s==null)return "";
        // A site can fill up, the car can reach its charge target or Maps can
        // take over while the route version, speed and final arrival stay put.
        return s.optString("tripId")+"|"+s.optBoolean("live")+"|"+s.optInt("routeVersion")+"|"+s.optInt("arrival")+
            "|"+s.optBoolean("positionFresh")+"|"+s.optBoolean("speedFresh")+"|"+s.optInt("speed")+
            "|"+s.optString("chargeStats").hashCode()+"|"+s.optString("rollingWhKm")+
            "|"+s.optBoolean("chargingNow")+"|"+s.optBoolean("mapsPending")+"|"+s.optBoolean("legShared")+
            "|"+AutoJourney.stops(s)+"|"+sessionLabel(s);
    }
    static String charge(JSONObject s){
        if(!AutoJourney.stationary(s)||!s.optBoolean("live"))return "";
        JSONObject stats=s.optJSONObject("chargeStats");
        if(stats==null||!s.optBoolean("powerLive")||!stats.optBoolean("receiving")||s.optDouble("kw",0)<.3)return "";
        String message=HuReading.fmt(s.optDouble("kw"),"%.1f kW into battery");
        int mins=stats.optInt("minutes",-1),target=stats.optInt("target");
        if(target>0&&target<=100&&mins>=0)message+=mins==0?(s.optDouble("soc",-1)>=target?"  ·  Target reached":"  ·  <1 min to "+target+"%"):"  ·  ~"+mins+" min to "+target+"%";
        return message;
    }
    static String destination(JSONObject s){
        if(s==null||!s.optBoolean("live")||!s.optBoolean("positionFresh")||!s.optBoolean("valid"))return "Waiting for route, location and battery";
        JSONObject plan=s.optJSONObject("plan");
        if(s.optBoolean("editing"))return "Checking the charge plan";
        String warning=AutoStops.planWarning(s);
        if(!warning.isEmpty())return warning;
        if(plan!=null&&!plan.optBoolean("active")&&plan.optJSONArray("rows")!=null&&plan.optJSONArray("rows").length()>0)
            return "Review suggested charging stops";
        double pct=EnergyWidget.arrival(s);
        return Double.isFinite(pct)?HuReading.fmt(Math.floor(pct),"%.0f%% on Wayline route"):"Arrival estimate unavailable";
    }
    static String sessionLabel(JSONObject s){
        if(!charge(s).isEmpty())return HuReading.fmt(s.optDouble("kw"),"%.1f kW");
        if(s==null||s.optBoolean("vehicleOnly"))return "Charge monitor";
        String warning=AutoStops.planWarning(s);
        if(!warning.isEmpty())return warning;
        JSONObject stop=AutoJourney.powered(s)?AutoStops.next(s):null;
        return stop!=null?"Next "+AutoJourney.distance(s,stop.optDouble("distance")):
            AutoJourney.stationary(s)?"Session details":"Charging plan";
    }
    private GridItem tile(Art art,String name,String detail,double pct,double reserve,AutoJourney.Page page){
        return AutoInstruments.tile(art,name,detail,pct,reserve,()->getScreenManager().push(new AutoJourney(home,page)));
    }
    private Row open(String title,String value,int icon,AutoJourney.Page page){
        return AutoStyle.item(getCarContext(),icon,title,value,
                ()->getScreenManager().push(new AutoJourney(home,page)));
    }
    @Override public Template onGetTemplate(){
        JSONObject s=home.vehicle();
        boolean sim=s!=null&&s.optBoolean("simulation");
        HuReading h=sim?null:HeadUnitFeed.current();
        long now=SystemClock.elapsedRealtime();
        if(h!=null&&!h.live(now))h=null;
        AutoRange r=new AutoRange(s);
        boolean live=HeadUnitFeed.usable(getCarContext(),h,now);
        String wait=sim?"Simulation · no vehicle readings":HeadUnitFeed.status(getCarContext());
        String batt=r.known?HuReading.fmt(r.pct,"%.1f%%"):live?h.battery(now):"";
        String estimate=h!=null&&Double.isFinite(h.rangeKm)?r.miles(h.rangeKm/Guide.KM)+" BMW":"";
        String a=batt.isEmpty()?wait:batt+(estimate.isEmpty()?"":"  ·  "+estimate)+
            (Double.isFinite(r.safe())?"  ·  "+r.miles(r.safe())+" to reserve":"");
        String use=AutoJourney.recent(s);
        if(use.isEmpty())use=AutoJourney.powered(s)?AutoJourney.efficiency(s):"No current trip estimate";
        if(r.known&&Double.isFinite(r.stored()))use=HuReading.fmt(r.stored(),"%.1f kWh left")+"  ·  "+use;
        if(h!=null&&Double.isFinite(h.outside))use+="  ·  "+HuReading.fmt(h.outside,"%.1f °C outside");
        String pack=h==null?wait:h.thermal(now)?HuReading.fmt(h.temp,"%.1f °C pack"):"Pack temperature unavailable";
        if(h!=null&&h.spread(now)&&AutoJourney.stationary(s))pack+="  ·  "+HuReading.fmt(h.delta,"%.0f mV spread");
        if(h!=null&&h.power(now))pack+="  ·  "+HuReading.fmt(h.volts*h.amps/1000,"%+.1f kW");
        String charging=charge(s);
        if(charging.isEmpty())charging=s!=null&&s.optBoolean("vehicleOnly")?"Charge monitor":AutoJourney.stops(s);
        boolean route=s!=null&&!s.optBoolean("vehicleOnly");
        if(AutoInstruments.grid(home)){
            double level=r.known?r.pct:live?h.soc:Double.NaN;
            String range=h!=null&&h.live(now)&&Double.isFinite(h.rangeKm)?r.miles(h.rangeKm/Guide.KM)+" BMW":
                Double.isFinite(r.safe())?r.miles(r.safe())+" to reserve":"No BMW range";
            String rate=AutoJourney.recent(s);
            if(rate.isEmpty())rate=AutoJourney.powered(s)?AutoJourney.efficiency(s):"No route estimate";
            rate=rate.replace(" recently","").replace(" estimated"," est.");
            String temperature=h!=null&&h.thermal(now)?HuReading.fmt(h.temp,"%.1f °C pack"):"No pack reading";
            if(h!=null&&h.spread(now)&&AutoJourney.stationary(s)&&h.thermal(now))
                temperature=HuReading.fmt(h.temp,"%.1f °C")+" · "+HuReading.fmt(h.delta,"%.0f mV");
            String session=sessionLabel(s);
            GridTemplate tiles=AutoInstruments.menu("Battery and range",!route?null:new ActionStrip.Builder().addAction(home.mapAction()).build(),
                tile(Art.RANGE,"Driving range",range,level,r.reserve,AutoJourney.Page.RANGE),
                tile(Art.USE,"Efficiency",rate,level,r.reserve,AutoJourney.Page.EFFICIENCY),
                tile(Art.PACK,"Pack and tyres",temperature,level,r.reserve,AutoJourney.Page.PACK),
                tile(Art.CHARGE,"Charging",session,level,r.reserve,AutoJourney.Page.SESSION));
            return preview.beside(tiles,s,false,Collections.emptyList());
        }
        // Titles and order are stable. A charge starting, ending or going stale
        // must not change the meaning of the focused item under a rotary knob.
        Row[] rows={
            open("Driving range",a,R.drawable.aa_battery,AutoJourney.Page.RANGE),
            open("Energy and efficiency",use,R.drawable.aa_usage,AutoJourney.Page.EFFICIENCY),
            open("Battery pack and tyres",pack,R.drawable.aa_pack,AutoJourney.Page.PACK),
            open("Charging",charging,R.drawable.aa_charge,AutoJourney.Page.SESSION)
        };
        int count=home.limit();
        ItemList.Builder list=new ItemList.Builder();
        for(Row row:rows)if(count-->0)list.addItem(row);
        ActionStrip.Builder actions=new ActionStrip.Builder();
        if(count<0)actions.addAction(home.icon(R.drawable.aa_charge,()->getScreenManager().push(new AutoJourney(home,AutoJourney.Page.SESSION))));
        if(route)actions.addAction(home.mapAction());
        ListTemplate.Builder page=new ListTemplate.Builder().setTitle("Battery and range").setHeaderAction(Action.BACK).setSingleList(list.build());
        if(route||count<0)page.setActionStrip(actions.build());
        return page.build();
    }
}
