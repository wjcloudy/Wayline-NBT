package dev.wayline;

import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.model.*;
import org.json.*;
import java.util.*;
import static dev.wayline.HuReading.fmt;

/** Read the same current trip as the phone. Every page rechecks freshness.
 * Keep the first four rows useful at the i3's 540-pixel display height. */
final class AutoJourney extends Screen {
    enum Page {
        TRIP("Trip overview"), ENERGY("Route energy"), ROAD("Traffic and conditions"),
        RANGE("Driving range"), EFFICIENCY("Energy and efficiency"), PACK("Battery pack"),
        WHEELS("Tyres and outside temperature"), SESSION("Charging session"), TOOLS("Navigation options"),
        DISPLAY("Map display"), DIVERSION("Faster route");
        final String title;
        Page(String title){this.title=title;}
    }
    private final AutoHome home;
    private final Page page;
    private final AutoPreview.Page preview;
    private long refreshAt;
    private String previous="";
    AutoJourney(AutoHome home,Page page){
        super(home.getCarContext());this.home=home;this.page=page;preview=new AutoPreview.Page(home,this);
    }
    static boolean fresh(JSONObject s){
        return s!=null&&s.optBoolean("positionFresh")&&s.optBoolean("valid")&&!s.optBoolean("editing");
    }
    static boolean powered(JSONObject s){
        return fresh(s)&&s.optBoolean("live")&&s.optBoolean("batteryKnown");
    }
    static boolean stationary(JSONObject s){
        return s!=null&&s.optBoolean("positionFresh")&&s.optBoolean("speedFresh")&&!s.optBoolean("motionBlocked")&&
            s.optDouble("gpsAccuracy",100)<=40&&s.optDouble("speed",99)>=0&&s.optDouble("speed",99)<3.6;
    }
    static String distance(JSONObject s,double miles){
        return !Double.isFinite(miles)||miles<0?"—":AutoGuidance.dist(miles*Road.METRES,s.optBoolean("metric"));
    }
    static String duration(double minutes){
        if(!Double.isFinite(minutes)||minutes<0)return "—";
        long total=Math.round(minutes);
        return total<60?total+" min":total/60+" h "+total%60+" min";
    }
    static String stops(JSONObject s){
        if(!powered(s))return "Browse CCS without battery predictions";
        String warning=AutoStops.planWarning(s);
        if(!warning.isEmpty())return warning;
        JSONObject plan=s.optJSONObject("plan");
        if(plan==null)return "Checking charging needs";
        JSONArray stops=plan.optJSONArray("rows");
        JSONObject stop=plan.optBoolean("active")?AutoStops.next(s):stops==null?null:stops.optJSONObject(0);
        if(stop==null)return s.optBoolean("chargingNow")?"No further stop planned":"No charging stop needed";
        String site=AutoGuidance.shortText(stop.optString("name","Charger"),30);
        String dist=distance(s,stop.optDouble("distance"));
        return site+"  ·  "+dist+"  ·  "+duration(stop.optDouble("minutes"));
    }
    static String destination(JSONObject s){
        if(!fresh(s))return "Waiting for route and position";
        double minutes=s.optDouble("minutes");
        JSONObject plan=powered(s)?s.optJSONObject("plan"):null;
        if(plan!=null&&plan.optBoolean("active")&&plan.optBoolean("possible"))minutes+=plan.optDouble("minutes",0);
        return distance(s,s.optDouble("miles"))+"  ·  "+duration(minutes)+"  ·  "+AutoEnergy.destination(s).replace("Review suggested charging stops","Add a stop").replace(" on Wayline route"," at end");
    }
    static String efficiency(JSONObject s){
        if(!powered(s))return "Waiting for a route and verified charge level";
        double kwh=s.optDouble("use"),miles=s.optDouble("miles");
        boolean metric=s.optBoolean("metric");
        if(!Double.isFinite(kwh)||!Double.isFinite(miles)||miles<.03)return "Route estimate pending";
        if(kwh<=0)return "Net recovery predicted";
        return (metric?fmt(kwh*100/(miles*Guide.KM),"%.1f kWh/100 km"):fmt(miles/kwh,"%.1f mi/kWh"))+" estimated";
    }
    static String recent(JSONObject s){
        if(!powered(s)||!s.optBoolean("positionFresh"))return "";
        double power=s.optDouble("rollingWhKm");
        boolean metric=s.optBoolean("metric");
        if(s.optBoolean("powerLive")&&Double.isFinite(power)&&s.optDouble("speed",0)>4){
            if(power<0)return "Regenerating  ·  "+fmt(-power,"%.0f Wh/km");
            if(power>0)return (metric?fmt(power/10,"%.1f kWh/100 km"):fmt(1000/(Guide.KM*power),"%.1f mi/kWh"))+" recently";
        }
        return "";
    }
    static String road(JSONObject s){
        if(!fresh(s))return "Waiting for a position";
        JSONObject traffic=s.optJSONObject("traffic");
        if(traffic==null)return s.optBoolean("trafficEnabled")?s.optString("trafficStatus","Waiting for traffic"):"Traffic updates off";
        int delay=traffic.optInt("delay");
        return (delay>0?delay+" min of delays":"No reported delays ahead")+"  ·  "+Math.max(0,traffic.optInt("age")/60)+" min ago";
    }
    private static final class Entry {
        final String label,detail;
        final Runnable action;
        final int icon;
        Entry(String label,String detail,Runnable action){this(0,label,detail,action);}
        Entry(int icon,String label,String detail,Runnable action){this.icon=icon;this.label=label;this.detail=detail;this.action=action;}
    }
    private void show(Page which){getScreenManager().push(new AutoJourney(home,which));}
    private void route(){
        JSONObject now=AutoHome.live();
        if(!fresh(now)||now.optBoolean("external")||now.optBoolean("review")){home.toast("Resume guidance in Wayline first");return;}
        if(home.map.showingRoute())home.map.centre();
        else{home.map.overview();home.toast("Use recentre to follow the car");}
        getScreenManager().popToRoot();
    }
    private void find(){
        if(AutoHome.live()==null){home.toast("Trip ended");return;}
        getScreenManager().popToRoot();home.stops(false);
    }
    private void trip(List<Entry> rows,JSONObject s){
        if(s==null){rows.add(new Entry("Trip ended","Start another route in Wayline",null));return;}
        JSONObject plan=powered(s)?s.optJSONObject("plan"):null;
        JSONArray legs=plan==null?null:plan.optJSONArray("rows");
        boolean active=plan!=null&&plan.optBoolean("active");
        String name=legs==null||legs.length()==0?"Find chargers":(active?"Charging plan":"Suggested plan")+"  ·  "+legs.length()+(legs.length()==1?" stop":" stops");
        rows.add(new Entry(R.drawable.aa_route,home.map!=null&&home.map.showingRoute()?"Follow car":"Show route  ·  "+s.optString("name"),destination(s),this::route));
        rows.add(new Entry(R.drawable.aa_stations,name,stops(s),this::find));
        rows.add(new Entry(R.drawable.aa_usage,"Route energy",efficiency(s).replace(" estimated","")+(powered(s)?"  ·  "+fmt(s.optDouble("reserve"),"%.0f%% reserve"):""),()->show(Page.ENERGY)));
        rows.add(new Entry(R.drawable.aa_traffic,powered(s)&&s.optJSONObject("faster")!=null?"Compare faster route":"Traffic and conditions",
            road(s),()->show(powered(s)&&s.optJSONObject("faster")!=null?Page.DIVERSION:Page.ROAD)));
        // The Turns action in the header keeps this list to four full rows.
    }
    private void energy(List<Entry> rows,JSONObject s){
        if(!powered(s)){rows.add(new Entry(R.drawable.aa_usage,"Route energy unavailable",efficiency(s),null));return;}
        rows.add(new Entry(R.drawable.aa_road,"Remaining drive  ·  "+distance(s,s.optDouble("miles")),
            fmt(s.optDouble("use"),"%.1f kWh net")+"  ·  "+efficiency(s).replace(" estimated",""),null));
        rows.add(new Entry(R.drawable.aa_location,"Destination",AutoEnergy.destination(s).replace("Review suggested charging stops","Review charging stops"),null));
        rows.add(new Entry(R.drawable.aa_battery,"Battery reserve  ·  "+fmt(s.optDouble("reserve"),"%.0f%%"),
            fmt(s.optDouble("capacity"),"%.1f kWh usable")+"  ·  "+fmt(s.optDouble("soc"),"%.1f%% now"),null));
        rows.add(new Entry(R.drawable.aa_stations,"Charging stops",stops(s),this::find));
    }
    private void conditions(List<Entry> rows,JSONObject s,HuReading h){
        JSONObject faster=powered(s)?s.optJSONObject("faster"):null;
        if(faster!=null)rows.add(new Entry(R.drawable.aa_route,"Faster route available",duration(faster.optDouble("gain"))+" faster  ·  Compare",()->show(Page.DIVERSION)));
        rows.add(new Entry(R.drawable.aa_traffic,"Route traffic",road(s),null));
        if(fresh(s)){
            JSONObject traffic=s.optJSONObject("traffic");
            JSONArray items=traffic==null?null:traffic.optJSONArray("items");
            for(int i=0;items!=null&&i<items.length();i++){
                JSONObject event=items.optJSONObject(i);
                if(event==null||!event.optBoolean("matched"))continue;
                rows.add(new Entry(R.drawable.aa_traffic,distance(s,event.optDouble("distance"))+" ahead",event.optString("text","Reported incident"),null));
                break;
            }
            JSONObject condition=s.optJSONObject("conditions");
            if(condition!=null)rows.add(new Entry(R.drawable.aa_cloud,"Weather forecast",
                fmt(condition.optDouble("temp"),"%.0f °C")+"  ·  "+condition.optInt("age")+" min ago",null));
            if(s.optBoolean("terrain")&&rows.size()<3)rows.add(new Entry(R.drawable.aa_usage,"Elevation ahead",
                fmt(s.optDouble("ascent"),"%.0f m up")+"  ·  "+fmt(s.optDouble("descent"),"%.0f m down"),null));
        }
        rows.add(new Entry(R.drawable.aa_pack,"i3 outside sensor",h==null||!Double.isFinite(h.outside)?"Reading unavailable":fmt(h.outside,"%.1f °C"),null));
    }
    static String tyre(HuReading h,int i){
        if(h==null||!Double.isFinite(h.bar[i])&&!Double.isFinite(h.tyre[i]))return "No current reading";
        return fmt(h.bar[i],"%.2f bar")+"  ·  "+fmt(h.tyre[i],"%.0f °C");
    }
    private void wheels(List<Entry> rows,JSONObject s,HuReading h){
        if(!stationary(s)){rows.add(new Entry("Tyre details","Available when stopped with a fresh position",null));return;}
        String[] corners={"Front left","Front right","Rear left","Rear right"};
        for(int i=0;i<4;i++)rows.add(new Entry(corners[i],tyre(h,i),null));
    }
    static String axle(HuReading h,int first){
        return tyre(h,first)+"   /   "+tyre(h,first+1);
    }
    private void range(List<Entry> rows,JSONObject s,HuReading h){
        AutoRange r=new AutoRange(s);
        long now=SystemClock.elapsedRealtime();
        boolean fromCar=HeadUnitFeed.usable(getCarContext(),h,now);
        String pct=r.known?fmt(r.pct,"%.1f%%"):fromCar?h.battery(now):"";
        String bmw=h==null?r.miles(r.bmwMiles):r.miles(h.rangeKm/Guide.KM);
        String outside=h==null||!Double.isFinite(h.outside)?"":fmt(h.outside,"  ·  %.1f °C outside");
        rows.add(new Entry("BMW range",bmw.equals("—")?"Waiting for iDrive range":bmw+outside,null));
        if(!r.known){
            rows.add(new Entry("Battery",pct.isEmpty()?HeadUnitFeed.status(getCarContext()):pct,null));
            rows.add(new Entry("Wayline range","Needs a trip and a verified battery reading",null));
            return;
        }
        rows.add(new Entry("Wayline estimate to empty",r.miles(r.estimate())+"  ·  "+r.rate()+"  ·  "+fmt(r.stored(),"%.1f kWh left"),null));
        rows.add(new Entry("Distance to reserve",r.miles(r.safe())+"  ·  "+fmt(r.reserve,"Keep %.0f%%")+"  ·  "+fmt(r.capacity*r.reserve/100,"%.1f kWh"),null));
        String where=rangeForecast(s);
        if(s.optBoolean("external")||s.optBoolean("maps")){
            rows.add(new Entry("Wayline trip",where,null));
        }else rows.add(s.optBoolean("vehicleOnly")?new Entry("Battery",pct,null):new Entry("On this route",where,null));
    }
    static String rangeForecast(JSONObject s){
        String warning=AutoStops.planWarning(s);
        if(!warning.isEmpty())return warning;
        if(s!=null&&(s.optBoolean("external")||s.optBoolean("maps"))){
            String estimate=AutoCockpit.Snapshot.sharedTrip(s);
            return estimate.isEmpty()?AutoCockpit.Snapshot.routeStatus(s):estimate;
        }
        JSONObject next=AutoStops.next(s);
        return next!=null&&powered(s)?shortSite(next):AutoEnergy.destination(s);
    }
    static boolean suggested(JSONObject s,JSONObject site){
        if(!powered(s)||site==null||site.optBoolean("atStart")||site.optBoolean("full")||
            !(site.optDouble("distance")>=0)||!AutoStops.fits(site,s))return false;
        JSONObject plan=s.optJSONObject("plan");
        return plan!=null&&plan.optBoolean("possible")&&!plan.optBoolean("active")&&
            site.optInt("target",-1)>site.optDouble("arrival")&&site.optInt("target")<=100;
    }
    static String shortSite(JSONObject next){
        double v=next.optDouble("arrival");
        return AutoGuidance.shortText(next.optString("name","Next stop"),32)+(v>=0&&v<=100?"  ·  "+(int)Math.floor(v)+"% on arrival":"");
    }
    private void efficiencyPage(List<Entry> rows,JSONObject s,HuReading h){
        AutoRange r=new AutoRange(s);
        String recent=recent(s);
        rows.add(new Entry("Recent consumption",recent.isEmpty()?"Waiting for driving samples":recent,null));
        String trip=powered(s)?fmt(s.optDouble("use"),"%.1f kWh remaining drive")+"  ·  "+efficiency(s):s!=null&&s.optBoolean("vehicleOnly")?"Start a trip for a forecast":"Waiting for position, battery and route";
        rows.add(new Entry("Route forecast",trip,null));
        rows.add(new Entry("Battery energy",r.known?fmt(r.stored(),"%.1f kWh left")+"  ·  "+fmt(r.capacity,"%.1f kWh usable")+"  ·  "+r.rate()+" profile":"Awaiting iDrive battery",null));
        double outside=h!=null?h.outside:Double.NaN;
        String pack=h!=null&&h.thermal(SystemClock.elapsedRealtime())?fmt(h.temp,"%.1f °C pack"):"Pack unavailable";
        rows.add(new Entry("Temperature",fmt(outside,"%.1f °C outside")+"  ·  "+pack,null));
    }
    private void pack(List<Entry> rows,JSONObject s,HuReading h){
        long time=SystemClock.elapsedRealtime();
        String power="Waiting for live power";
        if(h!=null&&h.power(time)){
            double kw=h.volts*h.amps/1000;
            power=fmt(Math.abs(kw),"%.1f kW")+(kw<0?" out":" in");
            if(stationary(s))power+=fmt(h.volts,"  ·  %.1f V")+fmt(h.amps,"  ·  %+.1f A");
        }
        AutoRange r=new AutoRange(s);
        rows.add(new Entry("Battery power",r.known?fmt(r.pct,"%.1f%%  ·  ")+power:power,null));
        if(stationary(s)){
            rows.add(new Entry("Cell temperature  ·  Low / mean / high",h!=null&&h.thermal(time)?
                fmt(h.low,"%.1f")+"  /  "+fmt(h.temp,"%.1f")+"  /  "+fmt(h.high,"%.1f °C"):"Waiting for temperatures",null));
            rows.add(new Entry("Cell voltage difference",h!=null&&h.spread(time)?fmt(h.delta,"%.0f mV")+"  ·  Highest to lowest":"Waiting for cell readings",null));
        }else{
            rows.add(new Entry("Battery temperature",h!=null&&h.thermal(time)?fmt(h.temp,"%.1f °C mean"):"No fresh reading",null));
            rows.add(new Entry("Cell and tyre details","Available when stopped with a fresh position",null));
        }
        // The actionable Tyres footer leaves space for three full rows on a 540-pixel screen.
        if(!stationary(s))rows.add(new Entry("Usable capacity",r.known?fmt(r.capacity,"%.1f kWh")+"  ·  "+fmt(s.optDouble("soh"),"%.0f%% health setting"):"Profile unavailable",null));
    }
    private void session(List<Entry> rows,JSONObject s){
        String charge=AutoEnergy.charge(s);
        if(charge.isEmpty()){
            String reason=s==null?HeadUnitFeed.status(getCarContext()):!stationary(s)?
                (!home.location()?"Allow precise location while parked":!s.optBoolean("speedFresh")?"Waiting for a fresh GPS speed":"Available when stationary"):
                !s.optBoolean("live")?HeadUnitFeed.status(getCarContext()):!s.optBoolean("powerLive")?"Waiting for fresh pack power":
                s.optDouble("kw",0)<.3?"No charging power detected":"Confirming steady charge power";
            rows.add(new Entry("Charging session",reason,null));
            if(s==null||s.optBoolean("vehicleOnly")){
                if(s!=null&&s.optBoolean("batteryKnown"))rows.add(new Entry("Battery",fmt(s.optDouble("soc"),"%.1f%% now")+
                    "  ·  "+s.optInt("preferredTarget",80)+"% target",null));
                if(s!=null&&stationary(s)&&s.optBoolean("powerLive"))rows.add(new Entry("Pack power",fmt(s.optDouble("kw"),"%+.1f kW"),null));
                return;
            }
            rows.add(new Entry("Charge plan",stops(s),null));
            rows.add(new Entry(R.drawable.aa_location,"Destination",AutoEnergy.destination(s),null));
            return;
        }
        JSONObject stats=s.optJSONObject("chargeStats");
        AutoEnergyArt.Trace trace=new AutoEnergyArt.Trace(stats);
        rows.add(new Entry("Charge speed",charge,null));
        rows.add(new Entry("Session",trace.size<2?"Gathering power samples":fmt(trace.peak,"%.1f kW peak")+"  ·  "+trace.elapsed()+" recorded",null));
        rows.add(new Entry("Battery and target",fmt(s.optDouble("soc"),"%.1f%% now")+(stats.optInt("target")>0?"  ·  "+stats.optInt("target")+"% plan":"  ·  No target"),null));
        JSONObject t=s.optJSONObject("packTemp");
        String cells=t==null?"Temperature unavailable":fmt(t.optDouble("avg"),"%.1f °C mean");
        rows.add(new Entry("Battery cells",cells+(s.has("deltaMv")?fmt(s.optDouble("deltaMv"),"  ·  %.0f mV spread"):""),null));
    }
    // Drive is a service. A different trip can reuse the same instance while
    // the host still holds a previous row or confirmation.
    static final class TripAction {
        final Drive owner;
        final String id,point;
        final int version;
        TripAction(Drive d){
            owner=d;id=d.tripId;version=d.generation;
            Road.Point onward=d.onward();
            point=onward==null?"":onward.coords();
        }
        boolean current(){
            if(owner!=Drive.active||owner.closed||owner.editing||owner.reviewing||
                    !id.equals(owner.tripId)||version!=owner.generation)return false;
            Road.Point onward=owner.onward();
            return point.equals(onward==null?"":onward.coords());
        }
    }
    private boolean current(TripAction action){
        if(getLifecycle().getCurrentState()==androidx.lifecycle.Lifecycle.State.DESTROYED)return false;
        if(action.current())return true;
        home.toast("Trip changed · choose again");invalidate();return false;
    }
    private void tools(List<Entry> rows){
        Drive d=Drive.active;
        TripAction action=d==null?null:new TripAction(d);
        if(home.map!=null)rows.add(new Entry(R.drawable.aa_map,"Map display",AutoMap.viewName(home.map.cameraMode()),()->show(Page.DISPLAY)));
        if(d!=null)rows.add(new Entry(R.drawable.aa_refresh,"Refresh route",d.name,()->{
            if(current(action)){d.retry();getScreenManager().popToRoot();}
        }));
        if(d!=null&&!d.autoSimulation&&!d.reviewing&&!d.external)
            rows.add(new Entry(R.drawable.aa_location,"Google Maps + Wayline","Send stop · Wayline estimates",()->{
                if(current(action)&&!d.external&&!d.autoSimulation)home.maps(d);
            }));
        rows.add(new Entry(R.drawable.aa_map,"Map data",AutoGuidance.shortText(AutoPack.status(getCarContext()),30),null));
    }
    private void changeLimit(TripAction action,boolean on){
        if(!current(action))return;
        Drive d=action.owner;
        if(d.external||d.google||d.showLimits==on){home.toast("Trip settings changed");return;}
        d.tripLimits(on);home.toast(on?"Mapped limits on for this trip":"Speed signs off for this trip");
        getScreenManager().popToRoot();
    }
    private void display(List<Entry> rows){
        AutoMap map=home.map;
        if(map==null){rows.add(new Entry("Waiting for the map","Reopen Wayline",null));return;}
        rows.add(new Entry(R.drawable.aa_map,"Map view",AutoMap.viewName(map.cameraMode()),()->{
            map.cycleCamera();home.toast(AutoMap.viewName(map.cameraMode()));getScreenManager().popToRoot();
        }));
        rows.add(new Entry(R.drawable.aa_marker,"Map marker",map.carMarker()?"Blue i3  ·  Matches map view":"Direction arrow",()->{
            map.toggleMarker();home.toast(map.carMarker()?"Blue i3 selected":"Arrow selected");getScreenManager().popToRoot();
        }));
        Drive d=Drive.active;
        if(d!=null&&!d.reviewing&&!d.external&&!d.google){
            boolean allowed=d.showLimits;
            TripAction action=new TripAction(d);
            rows.add(new Entry(R.drawable.aa_speed,"Mapped speed limits",allowed?"On · Follow road signs":"Off  ·  Enable for this trip",()->{
                if(!current(action))return;
                if(d.showLimits!=allowed){home.toast("Trip settings changed");invalidate();return;}
                if(allowed){changeLimit(action,false);return;}
                getScreenManager().push(new AutoHome.Confirm(getCarContext(),"Show mapped speed limits?",
                    "Send short route sections to Valhalla for this trip? Limits can miss variable or temporary signs.",
                    "Enable",()->changeLimit(action,true)));
            }));
        }else rows.add(new Entry(R.drawable.aa_speed,"Mapped speed limits","Set in the phone’s navigation preferences",null));
        rows.add(new Entry(R.drawable.aa_search,"Automatic zoom",map.autoZoom()?"On  ·  Closer at turns":"Off  ·  Use the map zoom controls",()->{
            map.toggleZoom();home.toast(map.autoZoom()?"Automatic zoom on":"Automatic zoom off");getScreenManager().popToRoot();
        }));
        if(home.limit()>=5)rows.add(new Entry(R.drawable.aa_battery,"Battery panel",map.batteryMode().title,this::cycleBattery));
    }
    private void cycleBattery(){
        home.map.cycleBattery();
        home.toast(home.map.batteryMode().title);
        getScreenManager().popToRoot();
    }
    private void diversion(Drive owner,String id,boolean accept){
        JSONObject s=AutoHome.live();
        JSONObject offer=powered(s)?s.optJSONObject("faster"):null;
        if(owner==null||owner!=Drive.active||offer==null||id.isEmpty()||!id.equals(offer.optString("id"))){
            home.toast("Route choice expired");finish();return;
        }
        owner.respondToRoad(id,accept);
        getScreenManager().popToRoot();
    }
    private List<Entry> entries(){
        JSONObject s=pane(page)?home.vehicle():AutoHome.live();
        HuReading h=s!=null&&s.optBoolean("simulation")?null:HeadUnitFeed.current();
        List<Entry> rows=new ArrayList<>();
        switch(page){
            case TRIP:trip(rows,s);break;
            case ENERGY:energy(rows,s);break;
            case ROAD:conditions(rows,s,h);break;
            case RANGE:range(rows,s,h);break;
            case EFFICIENCY:efficiencyPage(rows,s,h);break;
            case PACK:pack(rows,s,h);break;
            case SESSION:session(rows,s);break;
            case WHEELS:wheels(rows,s,h);break;
            case TOOLS:tools(rows);break;
            case DISPLAY:display(rows);break;
            case DIVERSION:{
                JSONObject alt=powered(s)?s.optJSONObject("faster"):null;
                if(alt==null){rows.add(new Entry("Alternative expired","Following the current route",null));break;}
                Drive driver=Drive.active;String id=alt.optString("id");
                String via=AutoGuidance.shortText(alt.optString("via","Alternative road"),36);
                String benefit=duration(alt.optDouble("gain"))+" faster  ·  "+duration(alt.optDouble("after"))+" total";
                rows.add(new Entry(R.drawable.aa_route,"Switch via "+via,benefit,()->diversion(driver,id,true)));
                rows.add(new Entry(R.drawable.aa_route,"Keep this route",duration(alt.optDouble("before"))+" remaining",()->diversion(driver,id,false)));
                rows.add(new Entry(R.drawable.aa_location,"Arrival on new route",fmt(alt.optDouble("arrival"),"%.0f%%")+"  ·  "+duration(alt.optDouble("newCharge"))+" charging",null));
                break;
            }
        }
        return rows;
    }
    void refresh(){
        long now=SystemClock.elapsedRealtime();
        if(now<refreshAt)return;
        refreshAt=now+1500;
        StringBuilder text=new StringBuilder();
        for(Entry row:entries())text.append(row.label).append(row.detail);
        if(page==Page.TOOLS||page==Page.DISPLAY){
            Drive d=Drive.active;
            if(d!=null)text.append('|').append(d.tripId).append('|').append(d.generation).append('|')
                    .append(new TripAction(d).point).append('|').append(d.editing);
        }
        if(page==Page.SESSION){
            JSONObject s=home.vehicle();
            if(!AutoEnergy.charge(s).isEmpty())text.append(s.optString("chargeStats").hashCode());
        }
        if(page==Page.EFFICIENCY){
            JSONObject data=AutoHome.live();
            if(data!=null)text.append(data.optString("speedBands").hashCode());
        }
        if(page==Page.WHEELS){
            HuReading current=HeadUnitFeed.current();
            if(current!=null)text.append(current.outside);
        }
        if(!text.toString().equals(previous)){previous=text.toString();invalidate();}
    }
    static boolean pane(Page p){
        return p==Page.RANGE||p==Page.EFFICIENCY||p==Page.PACK||p==Page.SESSION||p==Page.WHEELS;
    }
    private Template readout(){
        Pane.Builder b=new Pane.Builder();
        int count=4;
        try{
            int n=getCarContext().getCarService(androidx.car.app.constraints.ConstraintManager.class)
                .getContentLimit(androidx.car.app.constraints.ConstraintManager.CONTENT_LIMIT_TYPE_PANE);
            if(n>0)count=Math.min(count,n);
        }catch(RuntimeException ignored){}
        JSONObject s=home.vehicle();
        if(page==Page.WHEELS&&stationary(s)&&count<4){
            HuReading h=s.optBoolean("simulation")?null:HeadUnitFeed.current();
            b.addRow(AutoHome.row("Front  ·  Left / right",axle(h,0),null));
            if(count>1)b.addRow(AutoHome.row("Rear  ·  Left / right",axle(h,2),null));
        }else for(Entry e:entries())if(count-->0)b.addRow(AutoHome.row(e.label,e.detail,null));
        boolean onTrip=s!=null&&!s.optBoolean("vehicleOnly");
        AutoRange r=new AutoRange(s);
        String title=page.title;
        if(page==Page.EFFICIENCY&&s!=null&&s.optBoolean("sampleHistory"))title+="  ·  SIM";
        CarIcon image=null;
        if(page==Page.RANGE)image=AutoEnergyArt.range(r.pct,r.reserve);
        if(page==Page.SESSION&&!AutoEnergy.charge(s).isEmpty())image=new AutoEnergyArt.Trace(s.optJSONObject("chargeStats")).chart();
        if(page==Page.EFFICIENCY)image=AutoEnergyArt.speed(AutoLearning.snapshot(home,s),-1);
        if(page==Page.PACK||page==Page.WHEELS){
            HuReading h=s!=null&&s.optBoolean("simulation")?null:HeadUnitFeed.current();
            if(stationary(s)){
                long now=SystemClock.elapsedRealtime();
                image=page==Page.PACK?AutoEnergyArt.thermal(h,now):AutoEnergyArt.wheels(getCarContext(),h,now);
            }else if(page==Page.PACK)image=AutoEnergyArt.range(r.pct,r.reserve);
        }
        if(image==null&&page==Page.SESSION)image=AutoInstruments.image(AutoInstruments.Art.CHARGE,r.pct,r.reserve);
        if(image==null&&page==Page.EFFICIENCY)image=AutoInstruments.image(AutoInstruments.Art.USE,r.pct,r.reserve);
        if(image==null&&page==Page.PACK)image=AutoInstruments.image(AutoInstruments.Art.PACK,r.pct,r.reserve);
        if(image!=null)b.setImage(image);
        if(page==Page.PACK){
            if(stationary(s))b.addAction(AutoHome.title("Tyres",()->{
                if(stationary(home.vehicle()))show(Page.WHEELS);else home.toast("Tyre details available when stopped");
            }));
        }
        if(page==Page.WHEELS){
            HuReading h=s!=null&&s.optBoolean("simulation")?null:HeadUnitFeed.current();
            title="Tyres"+(h!=null&&Double.isFinite(h.outside)?fmt(h.outside,"  ·  %.1f °C outside"):"");
        }
        if(!onTrip&&!home.location()&&(page==Page.PACK||page==Page.SESSION))
            b.addAction(AutoHome.title("Allow location",()->home.requestLocation(this::invalidate)));
        if(r.known&&page==Page.PACK&&stationary(s))title+=fmt(r.capacity,"  ·  %.1f kWh usable");
        PaneTemplate.Builder result=new PaneTemplate.Builder(b.build()).setTitle(title).setHeaderAction(Action.BACK);
        ActionStrip.Builder strip=new ActionStrip.Builder();
        if(onTrip)strip.addAction(home.mapAction());
        if(page==Page.RANGE||page==Page.SESSION)strip.addAction(home.icon(R.drawable.aa_charge,()->{
            getScreenManager().popToRoot();
            home.stops(AutoHome.live()==null);
        }));
        if(page==Page.EFFICIENCY)strip.addAction(AutoHome.title("Learning",()->getScreenManager().push(new AutoLearning(home,false))));
        if(onTrip||page==Page.RANGE||page==Page.SESSION||page==Page.EFFICIENCY)result.setActionStrip(strip.build());
        return result.build();
    }
    @Override public Template onGetTemplate(){
        if(pane(page))return readout();
        ItemList.Builder items=new ItemList.Builder();int count=home.limit();
        for(Entry row:entries())if(count-->0)items.addItem(home.item(row.icon,row.label,row.detail,row.action));
        ListTemplate.Builder list=new ListTemplate.Builder().setTitle(page.title).setHeaderAction(Action.BACK).setSingleList(items.build());
        boolean shortDisplay=page==Page.DISPLAY&&home.map!=null&&home.limit()<5;
        if(AutoHome.live()!=null||shortDisplay){
            ActionStrip.Builder actions=new ActionStrip.Builder();
            if(shortDisplay)actions.addAction(AutoHome.title("Battery",this::cycleBattery));
            Runnable turns=()->getScreenManager().push(new AutoDirections(home));
            boolean narrow=page==Page.TRIP&&AutoPreview.supported(home,AutoHome.live());
            if(narrow)actions.addAction(home.icon(R.drawable.aa_turns,turns));
            actions.addAction(home.mapAction());
            if(page==Page.TRIP&&!narrow)actions.addAction(AutoHome.title("Turns",turns));
            list.setActionStrip(actions.build());
        }
        return preview.beside(list.build(),AutoHome.live(),page!=Page.DISPLAY&&page!=Page.TOOLS,Collections.emptyList());
    }
}
