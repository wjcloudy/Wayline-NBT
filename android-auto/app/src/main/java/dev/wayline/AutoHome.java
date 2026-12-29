package dev.wayline;

import android.Manifest;
import android.content.*;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.constraints.ConstraintManager;
import androidx.car.app.model.*;
import androidx.car.app.navigation.model.*;
import androidx.core.graphics.drawable.IconCompat;
import static dev.wayline.AutoInstruments.Art;
import java.util.*;
import org.json.*;

final class AutoHome extends Screen {
    final AutoMap map;
    JSONObject frame;
    AutoGuidance guidance;
    private String rendered="",editResult="";
    private long starting;
    boolean simulate;

    AutoHome(CarContext c,AutoMap map){super(c);this.map=map;frame=live();}
    static JSONObject live(){
        try{
            Drive d=Drive.active;
            if(d==null||d.closed)return null;
            JSONObject s=new JSONObject(Drive.snapshot);
            if(!d.tripId.equals(s.optString("tripId")))return null;
            if(d.now()-d.lastFix>=8000)s.put("positionFresh",false);
            long gpsAge=d.now()-s.optLong("gpsTime",-1);
            if(gpsAge<0||gpsAge>=4000||!s.has("gpsTime"))s.put("speedFresh",false);
            if(!d.fresh()||s.optLong("readingAt",-1)!=d.lastReading){
                s.put("live",false).put("batteryKnown",false);
                s.remove("soc");s.remove("plan");s.remove("arrival");
            }
            HuReading h=d.liveCar;long now=d.now();
            if(h==null||!h.power(now)){s.remove("kw");s.remove("amps");s.remove("volts");s.remove("powerLive");}
            if(h==null||!h.thermal(now))s.remove("packTemp");
            if(h==null||!h.spread(now))s.remove("deltaMv");
            if(h==null||!h.live(now)){
                s.remove("outsideTemp");s.remove("bmwRangeKm");s.remove("linkMinutes");
                JSONObject air=s.optJSONObject("airModel");
                if(air!=null)air.put("current",-1);
            }
            return s;
        }catch(JSONException e){return null;}
    }
    // A battery view may exist without a trip. Keep it separate so that the
    // host never receives navigationStarted or an invented destination.
    JSONObject vehicle(){
        JSONObject trip=live();
        if(Drive.active!=null)return trip;
        return HeadUnitFeed.parked.snapshot(getCarContext(),HeadUnitFeed.current(),SystemClock.elapsedRealtime());
    }
    int limit(){
        try{return Math.min(6,Math.max(1,getCarContext().getCarService(ConstraintManager.class).getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_LIST)));}
        catch(RuntimeException noLimit){return 5;}
    }
    void toast(String s){CarToast.makeText(getCarContext(),AutoGuidance.shortText(s,88),CarToast.LENGTH_LONG).show();}
    void update(JSONObject data,AutoGuidance g){
        frame=data;guidance=g;
        if(data!=null&&!data.optBoolean("editing")&&data.optString("editToken").startsWith("auto-")&&!editResult.equals(data.optString("editToken"))){
            editResult=data.optString("editToken");
            JSONObject stop=AutoJourney.powered(data)?AutoStops.next(data):null;
            String result=stop==null?"Charge plan updated":"Next stop  ·  "+
                AutoGuidance.shortText(stop.optString("name","CCS charger"),34)+"  ·  "+
                AutoJourney.distance(data,stop.optDouble("distance"));
            toast(data.optString("editError").isEmpty()?result:data.optString("editError"));
        }
        map.update(data);
        String marker=data==null?"idle"+HeadUnitFeed.status(getCarContext()):
            data.optString("tripId")+data.optBoolean("muted")+data.optBoolean("review")+data.optBoolean("external")+data.optBoolean("maps")+
            data.optInt("routeVersion")+data.optBoolean("live")+data.optString("editError")+data.optString("status")+data.optBoolean("chargingNow")+
            (g==null?"":g.turn+g.nextText+g.summary+g.usable+data.optInt("minutes")+data.optString("lanes"));
        if(!marker.equals(rendered)){rendered=marker;invalidate();}
    }
    static Action title(String label,Runnable r){return new Action.Builder().setTitle(label).setOnClickListener(r::run).build();}
    Action icon(int id,Runnable r){
        return new Action.Builder().setIcon(new CarIcon.Builder(IconCompat.createWithResource(getCarContext(),id)).build())
            .setOnClickListener(r::run).build();
    }
    static Row row(String label,String detail,Runnable action){
        Row.Builder b=new Row.Builder().setTitle(AutoGuidance.shortText(label,66));
        if(!detail.isEmpty())b.addText(AutoGuidance.shortText(detail,105));
        if(action!=null)b.setOnClickListener(action::run);
        return b.build();
    }
    Row item(int icon,String label,String detail,Runnable action){
        return AutoStyle.item(getCarContext(),icon,label,detail,action);
    }
    void search(){getScreenManager().push(new AutoPlaces(this,""));}
    void stops(boolean nearby){
        if(nearby&&!location()){
            requestLocation(()->stops(true));return;
        }
        getScreenManager().push(new AutoStops(this,nearby));
    }
    void options(){getScreenManager().push(new Options(this));}
    Action mapAction(){return icon(R.drawable.aa_centre,()->{
        if(map!=null)map.centre();
        getScreenManager().popToRoot();
    });}
    void battery(){getScreenManager().push(new AutoEnergy(this));}
    void confirmEnd(){
        Drive owner=Drive.active;
        if(owner==null)return;
        getScreenManager().push(new Confirm(getCarContext(),"End guidance?","Stop the Wayline route to "+owner.name+"?","End",()->{
            if(owner==Drive.active)end();else getScreenManager().popToRoot();
        }));
    }
    void end(){
        Drive d=Drive.active;if(d==null)return;
        if(frame!=null&&d.tripId.equals(frame.optString("tripId"))){d.finishTrip();getScreenManager().popToRoot();}
    }
    void resume(JSONObject s){
        Drive d=Drive.active;
        String id=s.optString("tripId");
        int generation=s.optInt("routeVersion");
        if(d==null||!d.tripId.equals(id)||d.generation!=generation||d.closed){toast("Trip changed · choose again");return;}
        if(d.reviewing&&!d.fresh()){
            getScreenManager().push(new Confirm(getCarContext(),"Directions only",
                "No verified battery level. Start without range or a charging plan? Estimates resume when iDrive sends a fresh reading.",
                "Start",()->{
                    if(Drive.active!=d||!d.directionsOnly(id,generation)){toast("Check the trip and iDrive connection again");getScreenManager().popToRoot();return;}
                    d.mute(false);getScreenManager().popToRoot();
                }));
            return;
        }
        if(d.reviewing&&d.routeReview&&!d.majorPending&&!d.editing&&!d.routing&&!d.stale){
            d.editPlan("useRoute",id+"|"+generation);
        }
        if(d.reviewing&&!d.depart(id,generation)){
            toast("Check the charging stops or finish route review on the phone while parked");return;
        }
        d.mute(false);
    }
    boolean location(){return getCarContext().checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED;}
    void requestLocation(Runnable then){
        List<String> p=new ArrayList<>(Arrays.asList(Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION));
        if(Build.VERSION.SDK_INT>=33)p.add(Manifest.permission.POST_NOTIFICATIONS);
        getCarContext().requestPermissions(p,(granted,denied)->{
            if(location()){map.listen();then.run();}
            else toast("Allow precise location on the phone while parked");
        });
    }
    void destination(AutoPlaces.Place p){
        if(!p.valid()){getScreenManager().push(new AutoPlaces(this,p.name));return;}
        Drive before=Drive.active;
        String text=(before!=null?"Replace the current trip? ":"")+(simulate?"Simulate directions from this location. No vehicle readings or iDrive transfers.":"Directions use the phone’s location and online routing. Battery estimates use iDrive.");
        getScreenManager().push(new Confirm(getCarContext(),p.name,text,simulate?"Simulate":before==null?"Start":"Replace",()->{
            Runnable go=()->{
                if(Drive.active!=before){toast("Trip changed · select again");return;}
                if(SystemClock.elapsedRealtime()<starting)return;
                try{
                    CarContext c=getCarContext();
                    JSONObject o=AutoProfile.options(c,p);
                    c.startForegroundService(new Intent(c,Drive.class).putExtra("trip",o.toString()).putExtra("car-simulation",simulate));
                    starting=SystemClock.elapsedRealtime()+2400;if(!simulate)AutoPlaces.remember(c,p);
                    getScreenManager().popToRoot();toast("Finding a route");
                }catch(Exception denied){toast("Open Wayline Auto on the phone while parked, then retry");}
            };
            if(!location()||(Build.VERSION.SDK_INT>=33&&getCarContext().checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED))requestLocation(go);
            else go.run();
        }));
    }
    void maps(Drive d){
        if(d==null||d!=Drive.active||d.closed||d.autoSimulation||d.dest==null)return;
        Road.Point p=d.waitingAtCharger&&d.visits.size()>1?d.visits.get(1):
            !d.waitingAtCharger&&d.nextStop()!=null?d.nextStop():d.dest;
        try{
            Uri target=Uri.parse(String.format(Locale.US,"geo:%.6f,%.6f",p.lat,p.lon));
            getCarContext().startCarApp(new Intent(CarContext.ACTION_NAVIGATE,target).setPackage("com.google.android.apps.maps"));
            d.projectedHandoff(p);
            getScreenManager().popToRoot();
        }catch(RuntimeException unsupported){toast("Open Google Maps from Wayline on the phone while parked");}
    }
    @Override public Template onGetTemplate(){
        if(map!=null)map.followRoot();
        JSONObject s=frame;
        if(s==null||s.optBoolean("review")||s.optBoolean("maps")||s.optBoolean("external")){
            ItemList.Builder items=new ItemList.Builder();int count=limit();
            if(s!=null&&count-->0){
                boolean review=s.optBoolean("review");
                items.addItem(item(R.drawable.aa_route,review?s.optBoolean("live")?"Use phone route":"Start directions only":"Resume Wayline guidance",review?s.optString("name"):"Wayline route · "+s.optString("name"),()->resume(s)));
            }
            if(count-->0)items.addItem(item(R.drawable.aa_search,"Where to?","Address, postcode or recent places",this::search));
            if(count-->0)items.addItem(item(R.drawable.aa_stations,s==null?"Find a charger":"Charging stops",s==null?"Nearby CCS chargers":"Check your Wayline route",()->stops(s==null)));
            if(count-->0)items.addItem(item(R.drawable.aa_battery,"Journey and battery",HeadUnitFeed.status(getCarContext()),this::options));
            return new ListTemplate.Builder().setTitle(simulate?"Wayline  ·  Simulation":"Wayline  ·  BMW i3").setHeaderAction(Action.APP_ICON)
                .setSingleList(items.build()).build();
        }
        // Charger and battery are direct rotary targets. Keep End separate
        // and require a deliberate confirmation if focus lands there.
        ActionStrip strip=new ActionStrip.Builder()
            .addAction(icon(R.drawable.aa_charge,()->stops(false)))
            .addAction(icon(R.drawable.aa_battery,this::battery))
            .addAction(icon(R.drawable.aa_more,this::options))
            .addAction(icon(R.drawable.aa_end,this::confirmEnd)).build();
        NavigationTemplate.Builder b=new NavigationTemplate.Builder().setActionStrip(strip)
            .setBackgroundColor(CarColor.createCustom(0xff185577,AutoStyle.MANOEUVRE))
            .setMapActionStrip(new ActionStrip.Builder().addAction(Action.PAN)
                .addAction(icon(R.drawable.aa_plus,()->map.zoom(1.45f)))
                .addAction(icon(R.drawable.aa_minus,()->map.zoom(1/1.45f)))
                .addAction(icon(R.drawable.aa_centre,map::centre)).build())
            .setPanModeListener(map::panMode);
        if(guidance!=null&&guidance.usable)b.setNavigationInfo(guidance.info).setDestinationTravelEstimate(guidance.arrival);
        else b.setNavigationInfo(new MessageInfo.Builder(guidance==null?"Finding route":guidance.turn).build());
        return b.build();
    }
    static final class Confirm extends Screen {
        final String heading,message,yes;
        final Runnable action;
        Confirm(CarContext c,String heading,String message,String yes,Runnable action){
            super(c);this.heading=heading;this.message=message;this.yes=yes;this.action=action;
        }
        @Override public Template onGetTemplate(){
            return new MessageTemplate.Builder(message).setTitle(heading).setHeaderAction(Action.BACK)
                .addAction(title(yes,action)).addAction(title("Cancel",this::finish)).build();
        }
    }
    static final class Options extends Screen {
        final AutoHome home;
        private String previous="";
        private final AutoPreview.Page preview;
        Options(AutoHome h){super(h.getCarContext());home=h;preview=new AutoPreview.Page(h,this);}
        void refresh(){
            String signature=HeadUnitFeed.details(getCarContext())+Drive.active;
            if(!signature.equals(previous)){previous=signature;invalidate();}
        }
        @Override public Template onGetTemplate(){
            ItemList.Builder list=new ItemList.Builder();
            Drive d=Drive.active;CarContext c=getCarContext();
            HuReading h=d!=null&&d.autoSimulation?null:HeadUnitFeed.current();long now=SystemClock.elapsedRealtime();
            int count=home.limit();
            ListTemplate.Builder builder=new ListTemplate.Builder().setTitle("Journey and battery").setHeaderAction(Action.BACK);
            ActionStrip.Builder actions=new ActionStrip.Builder().addAction(home.icon(R.drawable.aa_search,home::search));
            if(d!=null)actions.addAction(home.icon(d.muted?R.drawable.aa_mute:R.drawable.aa_sound,()->{
                if(d==Drive.active&&!d.external&&!d.google)d.mute(!d.muted);
                finish();
            }));
            if(d!=null&&AutoInstruments.grid(home)){
                JSONObject s=AutoHome.live();AutoRange range=new AutoRange(s);
                double pct=range.known?range.pct:HeadUnitFeed.usable(c,h,now)?h.soc:Double.NaN;
                String battery=h!=null&&h.live(now)&&Double.isFinite(h.rangeKm)?range.miles(h.rangeKm/Guide.KM)+" BMW":"Range and pack";
                String trip=AutoJourney.fresh(s)?AutoJourney.distance(s,s.optDouble("miles"))+" · "+AutoJourney.duration(s.optDouble("minutes")):"Route details";
                GridTemplate tiles=AutoInstruments.menu("Journey and battery",actions.build(),
                    AutoInstruments.tile(Art.TRIP,"Trip overview",trip,pct,range.reserve,
                        ()->getScreenManager().push(new AutoJourney(home,AutoJourney.Page.TRIP))),
                    AutoInstruments.tile(Art.RANGE,"Battery",battery,pct,range.reserve,home::battery),
                    AutoInstruments.tile(Art.NEARBY,"Nearby chargers","CCS search",pct,range.reserve,()->home.stops(true)),
                    AutoInstruments.tile(Art.PREFERENCES,"Navigation",AutoMap.viewName(home.map.cameraMode()).replace("3D · follow the road","3D · heading up"),pct,range.reserve,
                        ()->getScreenManager().push(new AutoJourney(home,AutoJourney.Page.TOOLS))));
                return preview.beside(tiles,s,false,Collections.emptyList());
            }
            if(d!=null&&count-->0)list.addItem(home.item(R.drawable.aa_turns,"Trip overview",AutoJourney.destination(AutoHome.live()),
                ()->getScreenManager().push(new AutoJourney(home,AutoJourney.Page.TRIP))));
            if(count-->0)list.addItem(home.item(R.drawable.aa_battery,h!=null&&HeadUnitFeed.usable(c,h,now)?"Battery  ·  "+h.battery(now):"BMW i3  ·  Battery",
                d!=null&&d.autoSimulation?"Simulation · car data off":h==null?HeadUnitFeed.status(c):
                    HuReading.fmt(h.rangeKm/Guide.KM,"%.0f mi range")+"  ·  "+HuReading.fmt(h.outside,"%.1f °C outside"),
                ()->getScreenManager().push(new AutoEnergy(home))));
            if(d!=null&&count-->0)list.addItem(home.item(R.drawable.aa_stations,"Find chargers nearby","Search around your current position",()->home.stops(true)));
            if(count-->0)list.addItem(home.item(R.drawable.aa_controls,"Navigation options",d==null?"Map display and offline data":"Map view, speed signs and guidance",
                ()->getScreenManager().push(new AutoJourney(home,AutoJourney.Page.TOOLS))));
            if(d==null&&count-->0)list.addItem(home.item(R.drawable.aa_map,"Map data",AutoPack.status(c),null));
            if(d==null&&count-->0)list.addItem(home.item(R.drawable.aa_end,"Clear recent destinations","Remove recent places from Android Auto",()->{
                AutoPlaces.prefs(c).edit().remove("recent").apply();home.toast("Recent places removed");finish();
            }));
            return builder.setActionStrip(actions.build()).setSingleList(list.build()).build();
        }
    }
}
