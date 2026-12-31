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
    private final AutoService.NavigationSession projection;
    JSONObject frame;
    AutoGuidance guidance;
    private String rendered="",editResult="";
    private long starting;
    boolean simulate;

    AutoHome(CarContext c,AutoMap map){this(c,map,null);}
    AutoHome(CarContext c,AutoMap map,AutoService.NavigationSession owner){
        super(c);this.map=map;projection=owner;frame=live();
    }
    private boolean attached(){return projection==null||projection.active();}
    static JSONObject live(){
        try{
            Drive d=Drive.active;
            if(d==null||d.closed)return null;
            JSONObject s=new JSONObject(Drive.snapshot);
            if(!d.tripId.equals(s.optString("tripId")))return null;
            if(d.now()-d.lastFix>=8000)s.put("positionFresh",false);
            if(d.generation!=s.optInt("routeVersion")||d.routing||d.stale){
                s.put("valid",false).put("legShared",false).put("speedFresh",false);
                s.remove("plan");s.remove("arrival");
            }else if(!d.legShared())s.put("legShared",false);
            if(!d.legSelected())s.put("legSelected",false);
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
    // Keep the host's trip and the foreground template in step. Lanes,
    // road names and charge time can change with no change in turn text.
    static String guidanceKey(JSONObject s,AutoGuidance g){
        if(g==null)return "";
        JSONObject plan=s.optJSONObject("plan");
        return s.optString("tripId")+"|"+s.optInt("routeVersion")+"|"+g.name+"|"+g.usable+"|"+
            g.turn+"|"+g.nextText+"|"+g.summary+"|"+g.road+"|"+s.optString("nextRoad")+"|"+
            s.optInt("turnIndex")+"|"+s.optString("lanes")+"|"+s.optString("following")+"|"+
            s.optInt("minutes")+"|"+(plan==null?0:plan.optInt("minutes"))+"|"+
            AutoJourney.distance(s,s.optDouble("miles"));
    }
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
            guidanceKey(data,g);
        if(data==null||data.optBoolean("external")||data.optBoolean("maps"))
            marker+=dashboard(data)+"|"+AutoCockpit.snapshot(this).key();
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
        if(nearby&&map!=null)map.listen();
        getScreenManager().push(new AutoStops(this,nearby));
    }
    void options(){getScreenManager().push(new Options(this));}
    Action mapAction(){return icon(R.drawable.aa_centre,()->{
        if(map!=null)map.centre();
        getScreenManager().popToRoot();
    });}
    void battery(){getScreenManager().push(new AutoEnergy(this));}
    void cockpit(){getScreenManager().push(new AutoCockpit(this));}
    void confirmEnd(){
        if(!attached())return;
        Drive owner=Drive.active;
        if(owner==null)return;
        final String tripId=owner.tripId;
        boolean other=owner.external||owner.google;
        String question="Stop the Wayline route to "+owner.name+"?"+(other?" Google Maps stays open.":"");
        getScreenManager().push(new Confirm(getCarContext(),other?"End Wayline trip?":"End guidance?",question,"End",()->{
            if(owner==Drive.active&&tripId.equals(owner.tripId))end();else getScreenManager().popToRoot();
        }));
    }
    void end(){
        if(!attached())return;
        Drive d=Drive.active;if(d==null)return;
        if(frame!=null&&d.tripId.equals(frame.optString("tripId"))){d.finishTrip();getScreenManager().popToRoot();}
    }
    void resume(JSONObject s){
        if(!attached())return;
        Drive d=Drive.active;
        String id=s.optString("tripId");
        int generation=s.optInt("routeVersion");
        if(d==null||!d.tripId.equals(id)||d.generation!=generation||d.closed){toast("Trip changed · choose again");return;}
        if(d.reviewing&&!d.fresh()){
            getScreenManager().push(new Confirm(getCarContext(),"Directions only",
                "No verified battery level. Start without range or a charging plan? Estimates resume when iDrive sends a fresh reading.",
                "Start",()->{
                    if(!attached())return;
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
        if(!attached())return;
        Screen origin=getScreenManager().getTop();
        List<String> p=new ArrayList<>(Arrays.asList(Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION));
        if(Build.VERSION.SDK_INT>=33)p.add(Manifest.permission.POST_NOTIFICATIONS);
        getCarContext().requestPermissions(p,(granted,denied)->{
            if(!attached()||getScreenManager().getStackSize()==0||getScreenManager().getTop()!=origin)return;
            if(location()){if(map!=null)map.listen();then.run();}
            else toast("Allow precise location on the phone while parked");
        });
    }
    void destination(AutoPlaces.Place p){
        if(!attached())return;
        if(!p.valid()){getScreenManager().push(new AutoPlaces(this,p.name));return;}
        Drive before=Drive.active;
        String trip=before==null?"":before.tripId;
        boolean demo=simulate;
        String text=(before!=null?"Replace the current trip? ":"")+
                (demo?"Simulate directions from this location. No vehicle readings or iDrive transfers.":
                "Choose who guides. With Google Maps, Wayline estimates the same destination on its own route.");
        Runnable primary=()->startTrip(p,before,trip,demo,false);
        Runnable other=demo?null:()->startTrip(p,before,trip,false,true);
        getScreenManager().push(new Confirm(getCarContext(),p.name,text,demo?"Simulate":"Wayline",primary,other));
    }
    private boolean openMaps(double lat,double lon){
        try{
            Uri target=Uri.parse(String.format(Locale.US,"geo:%.6f,%.6f",lat,lon));
            getCarContext().startCarApp(new Intent(CarContext.ACTION_NAVIGATE,target).setPackage("com.google.android.apps.maps"));
            return true;
        }catch(RuntimeException unsupported){
            toast("Open Google Maps from Wayline on the phone while parked");return false;
        }
    }
    private void startTrip(AutoPlaces.Place p,Drive before,String trip,boolean demo,boolean maps){
        if(!attached()||!p.valid()||demo&&maps)return;
        Runnable go=()->{
            if(!attached())return;
            // Android can reuse a single Drive service for multiple trips.
            if(Drive.active!=before||before!=null&&(before.closed||!trip.equals(before.tripId))){
                toast("Trip changed · select again");getScreenManager().popToRoot();return;
            }
            if(SystemClock.elapsedRealtime()<starting)return;
            try{
                CarContext c=getCarContext();
                JSONObject o=AutoProfile.options(c,p);
                if(maps){
                    if(!openMaps(p.lat,p.lon))return;
                    if(before!=null&&!before.closed&&!before.reviewing)before.passiveNavigation();
                    o.put("maps",true).put("muted",true);
                }
                c.startForegroundService(new Intent(c,Drive.class).putExtra("trip",o.toString())
                        .putExtra("car-simulation",demo).putExtra("projected-maps",maps));
                starting=SystemClock.elapsedRealtime()+2400;
                if(!demo)AutoPlaces.remember(c,p);
                getScreenManager().popToRoot();
                toast(maps?"Wayline will estimate this destination":"Finding a route");
            }catch(Exception denied){toast("Open Wayline Auto on the phone while parked, then retry");}
        };
        if(!location()||(Build.VERSION.SDK_INT>=33&&getCarContext().checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED))requestLocation(go);
        else go.run();
    }
    void maps(Drive d){
        if(!attached()||d==null||d!=Drive.active||d.closed||d.reviewing||d.editing||d.autoSimulation||d.dest==null)return;
        // A projected geo intent carries a single destination. The phone
        // directions link also carries LeShuttle passenger check-in.
        if(d.shuttle){
            if(d.here==null){toast("Wait for GPS to check the LeShuttle route");return;}
            List<Road.Stop> ahead=d.waitingAtCharger&&!d.visits.isEmpty()?d.visits.subList(1,d.visits.size()):d.visits;
            if(d.needsTerminal()&&Network.checkIn(ahead,d.dest)==0){
                toast("LeShuttle check-in comes first. Send the full route from your phone while parked.");
                return;
            }
        }
        Road.Point p=d.onward();
        if(p==null||!openMaps(p.lat,p.lon))return;
        d.projectedHandoff(p);
        getScreenManager().popToRoot();
    }
    // Open directly on the car when the user paired the read-only iDrive
    // link. Keep that layout through loss/recovery. New and unpaired users
    // still see search, charger discovery and the Live i3 entry in the list.
    boolean dashboard(JSONObject s){
        return !simulate&&HeadUnitFeed.enabled(getCarContext())&&
                (s==null||!s.optBoolean("review")&&(s.optBoolean("maps")||s.optBoolean("external")));
    }
    void navigate(){
        getScreenManager().push(new Navigate(this));
    }
    static final class Navigate extends Screen {
        private final AutoHome home;
        private String previous="";
        Navigate(AutoHome home){super(home.getCarContext());this.home=home;}
        private String signature(){
            JSONObject s=home.frame;
            Drive d=Drive.active;
            Road.Point p=d==null?null:d.onward();
            String stop=p==null?"":p.coords()+(p instanceof Road.Stop?((Road.Stop)p).name:"");
            return HeadUnitFeed.status(getCarContext())+"|"+stop+"|"+(s==null?"":s.optString("tripId")+"|"+
                s.optInt("routeVersion")+"|"+s.optString("name")+"|"+s.optBoolean("live")+s.optBoolean("review")+
                s.optBoolean("external")+s.optBoolean("maps")+s.optBoolean("chargingNow"));
        }
        void refresh(){
            String key=signature();
            if(!key.equals(previous)){previous=key;invalidate();}
        }
        @Override public Template onGetTemplate(){
            previous=signature();
            return home.homeList(home.frame,true);
        }
    }
    // Recheck the actual stop at click time. A rendered list can outlive
    // an automatic reroute or the handover to the next charging leg.
    void resend(Drive owner,String id,int version,String point){
        if(!attached())return;
        Road.Point stop=owner==null?null:owner.onward();
        if(owner!=Drive.active||owner==null||owner.closed||!id.equals(owner.tripId)||
           version!=owner.generation||owner.editing||owner.reviewing||owner.autoSimulation||
           !(owner.google||owner.external)||stop==null||!point.equals(stop.coords())){
            toast("Stop changed · choose again");getScreenManager().popToRoot();return;
        }
        maps(owner);
    }
    private ListTemplate homeList(JSONObject s,boolean child){
        ItemList.Builder items=new ItemList.Builder();int count=limit();
        // The first detent opens the vehicle even with another navigator
        // active. Only an explicit route action may take over guidance.
        if(!child&&(s==null||!s.optBoolean("review"))&&count>0){
            items.addItem(item(R.drawable.aa_battery,"Live i3",AutoCockpit.snapshot(this).summary,this::cockpit));
            count--;
        }
        Drive owner=Drive.active;
        boolean other=child&&s!=null&&owner!=null&&!s.optBoolean("review")&&
                (s.optBoolean("maps")||s.optBoolean("external"))&&owner.tripId.equals(s.optString("tripId"));
        if(other){
            if(count-->0)items.addItem(item(R.drawable.aa_search,"Where to?","New destination",this::search));
            Road.Point stop=owner.onward();
            if(stop!=null&&count-->0){
                String id=owner.tripId,point=stop.coords();
                int generation=owner.generation;
                String name=stop instanceof Road.Stop?((Road.Stop)stop).name:owner.name;
                items.addItem(item(R.drawable.aa_location,"Send stop to Google Maps",name,
                    ()->resend(owner,id,generation,point)));
            }
        }
        if(s!=null&&count-->0){
            boolean review=s.optBoolean("review");
            items.addItem(item(R.drawable.aa_route,review?s.optBoolean("live")?"Use phone route":"Start directions only":"Resume Wayline guidance",review?s.optString("name"):"Wayline route · "+s.optString("name"),()->{if(child)getScreenManager().popToRoot();resume(s);}));
        }
        if(other&&count-->0){
            String id=owner.tripId;
            items.addItem(item(R.drawable.aa_end,"End Wayline trip","Keep Google Maps open",()->{
                if(owner==Drive.active&&id.equals(owner.tripId))confirmEnd();else getScreenManager().popToRoot();
            }));
        }
        if(!other&&count-->0)items.addItem(item(R.drawable.aa_search,"Where to?","Address, postcode or recent places",this::search));
        if(count-->0)items.addItem(item(R.drawable.aa_stations,s==null?"Find a charger":"Charging stops",s==null?"Nearby CCS chargers":"Check your Wayline route",()->stops(s==null)));
        if(count-->0)items.addItem(item(R.drawable.aa_battery,"Journey and battery",HeadUnitFeed.status(getCarContext()),this::options));
        return new ListTemplate.Builder().setTitle(child?"Navigate":simulate?"Wayline  ·  Simulation":"Wayline  ·  BMW i3").setHeaderAction(child?Action.BACK:Action.APP_ICON)
            .setSingleList(items.build()).build();
    }
    @Override public Template onGetTemplate(){
        if(map!=null)map.followRoot();
        JSONObject s=frame;
        if(dashboard(s))return AutoCockpit.pane(this,AutoCockpit.snapshot(this),true);
        if(s==null||s.optBoolean("review")||s.optBoolean("maps")||s.optBoolean("external"))
            return homeList(s,false);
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
        final Runnable action,maps;
        Confirm(CarContext c,String heading,String message,String yes,Runnable action){
            this(c,heading,message,yes,action,null);
        }
        Confirm(CarContext c,String heading,String message,String yes,Runnable action,Runnable maps){
            super(c);this.heading=heading;this.message=message;this.yes=yes;
            this.action=whenCurrent(action);
            this.maps=maps==null?null:whenCurrent(maps);
        }
        private Runnable whenCurrent(Runnable action){
            return ()->{
                ScreenManager stack=getScreenManager();
                if(stack.getStackSize()>0&&stack.getTop()==this)action.run();
            };
        }
        @Override public Template onGetTemplate(){
            return new MessageTemplate.Builder(message).setTitle(heading).setHeaderAction(Action.BACK)
                .addAction(title(yes,action)).addAction(maps==null?title("Cancel",this::finish):title("Google Maps",maps)).build();
        }
    }
    static final class Options extends Screen {
        final AutoHome home;
        private String previous="";
        private final AutoPreview.Page preview;
        Options(AutoHome h){super(h.getCarContext());home=h;preview=new AutoPreview.Page(h,this);}
        void refresh(){
            JSONObject s=home.frame;
            String signature=HeadUnitFeed.details(getCarContext())+"|"+(s==null?"":s.optString("tripId")+"|"+
                s.optInt("routeVersion")+"|"+s.optBoolean("muted")+s.optBoolean("external")+s.optBoolean("maps")+
                s.optBoolean("review")+s.optBoolean("chargingNow")+"|"+AutoJourney.destination(s))+
                "|"+(home.map==null?-1:home.map.cameraMode());
            if(!signature.equals(previous)){previous=signature;invalidate();}
        }
        @Override public Template onGetTemplate(){
            ItemList.Builder list=new ItemList.Builder();
            Drive d=Drive.active;CarContext c=getCarContext();
            HuReading h=d!=null&&d.autoSimulation?null:HeadUnitFeed.current();long now=SystemClock.elapsedRealtime();
            int count=home.limit();
            ListTemplate.Builder builder=new ListTemplate.Builder().setTitle("Journey and battery").setHeaderAction(Action.BACK);
            ActionStrip.Builder actions=new ActionStrip.Builder().addAction(home.icon(R.drawable.aa_search,home::search));
            if(d!=null){
                String trip=d.tripId;
                boolean muted=d.muted;
                actions.addAction(home.icon(muted?R.drawable.aa_mute:R.drawable.aa_sound,()->{
                    if(!home.attached())return;
                    if(d==Drive.active&&trip.equals(d.tripId)&&d.muted==muted&&!d.external&&!d.google)d.mute(!muted);
                    finish();
                }));
            }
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
            if(count-->0){
                AutoCockpit.Snapshot status=AutoCockpit.snapshot(home);
                String reading=AutoCockpit.Snapshot.join(status.level,status.range);
                String label=AutoCockpit.Snapshot.join(reading,status.air);
                list.addItem(home.item(R.drawable.aa_battery,"BMW i3  ·  Battery",
                        label.isEmpty()?status.source:label,home::battery));
            }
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
