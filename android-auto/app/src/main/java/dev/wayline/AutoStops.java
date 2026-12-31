package dev.wayline;

import android.content.*;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.model.*;
import androidx.lifecycle.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.regex.*;
import org.json.*;
import static dev.wayline.Road.*;

/** CCS search is independent of a live battery. Arrival and reserve claims are
 * only made for the current, routable plan using the verified car reading. */
final class AutoStops extends Screen {
    static final String[] FILTER={"All CCS","Within reserve","Reported free","50 kW or more","Favourites"};
    static final Pattern POWER=Pattern.compile("([0-9]{1,3})(?:[.,][0-9]+)?\\s*kw",Pattern.CASE_INSENSITIVE);
    final AutoHome home;
    final boolean nearby;
    private final AutoPreview.Page preview;
    private int filter,page,sequence;
    private long next,locatedAt,occupancyAt;
    private boolean loading,closed;
    private String reason="Waiting for a location",last="";
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final List<Stop> local=new ArrayList<>();
    private Point origin;
    private Set<String> stars=new HashSet<>();

    AutoStops(AutoHome home,boolean nearby){
        super(home.getCarContext());this.home=home;this.nearby=nearby;preview=new AutoPreview.Page(home,this);
        getLifecycle().addObserver((LifecycleEventObserver)(o,e)->{
            if(e==Lifecycle.Event.ON_DESTROY){closed=true;sequence++;ui.removeCallbacksAndMessages(null);}
            if(e==Lifecycle.Event.ON_START)refresh();
        });
        if(nearby)load();
    }
    static List<Stop> closest(Context app,Point here)throws Exception{
        ArrayList<Stop> result=new ArrayList<>();
        Brands brands=new Brands(app.getAssets().open("networks.json"));
        brands.loadServices(app.getAssets().open("services.json"));
        OperatorDirectory data=new OperatorDirectory(app.getSharedPreferences("operators",Context.MODE_PRIVATE));
        SharedPreferences pref=app.getSharedPreferences("tesla-access",Context.MODE_PRIVATE);
        TeslaAccess allowed=TeslaAccess.cached(pref);
        Set<String> seen=new HashSet<>();
        for(String region:MapRegion.usa(here.lon,here.lat)?new String[]{"us"}:new String[]{"ccs","fr","tesla"}){
            if(region.equals("fr")&&(here.lat>51.7||here.lon< -6))continue;
            InputStream raw=region.equals("tesla")?allowed.rows():data.merge(region,app.getAssets().open(region+".jsonl"));
            try(BufferedReader in=new BufferedReader(new InputStreamReader(region.equals("ccs")?AutoPack.ccs(app,raw):raw,StandardCharsets.UTF_8))){
                for(String line;(line=in.readLine())!=null;){
                    JSONArray a=new JSONArray(line);
                    Point p=new Point(a.getDouble(0),a.getDouble(1));
                    double distance=here.distance(p);
                    if(distance>100||!Double.isFinite(distance)||"checkAccess".equals(a.optString(7)))continue;
                    Stop s=new Stop(p,a.getString(2),a.getString(3));
                    s.brand=a.getString(4);s.count=a.getInt(5);s.distance=distance;
                    s.frenchSite="fr".equals(region);
                    if(region.equals("tesla")){
                        if(!allowed.allows(a))continue;
                        s.teslaSite=a.getString(7);s.frenchSite=s.teslaSite.startsWith("FR:");
                    }else if(s.brand.toLowerCase(Locale.ROOT).contains("tesla"))continue;
                    if(!seen.add(s.coords()))continue;
                    JSONArray ids=a.optJSONArray(6);
                    if(ids!=null){s.ids=new String[ids.length()];for(int i=0;i<ids.length();i++)s.ids[i]=ids.getString(i);}
                    brands.apply(s);result.add(s);
                }
            }
        }
        result.sort(Comparator.comparingDouble(s->s.distance));
        return new ArrayList<>(result.subList(0,Math.min(result.size(),50)));
    }
    private void load(){
        if(closed||loading)return;
        final Point fix=home.map.position();
        if(fix==null){reason="Waiting for an accurate location";return;}
        final int id=++sequence;
        loading=true;locatedAt=SystemClock.elapsedRealtime();origin=fix;
        Context app=getCarContext().getApplicationContext();
        AutoPlaces.io.execute(()->{
            try{
                List<Stop> sites=closest(app,fix);
                JSONObject prefs=new JSONObject(AutoPlaces.prefs(app).getString("profile","{}"));
                JSONArray pinned=prefs.optJSONArray("savedSites");
                Set<String> saved=new HashSet<>();
                for(int i=0;pinned!=null&&i<pinned.length();i++)saved.add(pinned.getString(i));
                ui.post(()->{
                    if(closed||sequence!=id)return;
                    loading=false;local.clear();local.addAll(sites);stars=saved;page=0;
                    reason="No matching CCS locations nearby";invalidate();
                });
                if(sites.isEmpty())return;
                String key="";
                if(prefs.optBoolean("useSavedKey")&&TrafficKey.saved(app))key=TrafficKey.read(app);
                Map<Stop,Availability.Reading> reports=Drive.readAvailability(new ArrayList<>(sites.subList(0,Math.min(6,sites.size()))),key);
                ui.post(()->{
                    if(closed||sequence!=id)return;
                    for(Stop s:local)s.status=reports.get(s);
                    occupancyAt=SystemClock.elapsedRealtime();invalidate();
                });
            }catch(Exception failed){
                ui.post(()->{if(!closed&&id==sequence){loading=false;reason="Cannot read charger directory";invalidate();}});
            }
        });
    }
    void refresh(){
        long now=SystemClock.elapsedRealtime();
        if(now<next||closed)return;
        next=now+2500;
        if(nearby){
            Point current=home.map.position();
            if(current==null){
                if(origin!=null){origin=null;local.clear();sequence++;loading=false;reason="Waiting for a fresh location";invalidate();}
                return;
            }
            if(origin!=null&&current.distance(origin)>1){
                sequence++;origin=null;loading=false;local.clear();invalidate();
            }
            if(origin==null||now-locatedAt>300000)load();
            if(occupancyAt>0&&now-occupancyAt>=60000){occupancyAt=now;invalidate();}
            return;
        }
        JSONObject s=AutoHome.live();
        if(filter==1&&(s==null||!s.optBoolean("live"))){filter=page=0;invalidate();}
        String signature=s==null?"":s.optString("tripId")+s.optInt("routeVersion")+"/"+s.optBoolean("valid")+s.optBoolean("positionFresh")+
            s.optBoolean("live")+s.optBoolean("searching")+s.optBoolean("wideBusy")+s.optBoolean("outerBusy")+s.optString("stops").hashCode()+
            s.optString("plan").hashCode()+s.optString("firstDetours").hashCode()+"|"+planWarning(s)+"|"+s.optBoolean("editing");
        if(!last.equals(signature)){last=signature;invalidate();}
    }
    static List<JSONObject> rows(JSONObject trip){
        LinkedHashMap<String,JSONObject> all=new LinkedHashMap<>();
        if(trip==null||!trip.optBoolean("valid")||!trip.optBoolean("positionFresh"))return new ArrayList<>();
        JSONObject plan=trip.optJSONObject("plan");
        JSONArray planned=trip.optBoolean("live")&&plan!=null?plan.optJSONArray("rows"):null;
        for(JSONArray a:new JSONArray[]{planned,trip.optJSONArray("stops"),trip.optJSONArray("firstDetours")}){
            if(a==null)continue;
            for(int i=0;i<a.length();i++){
                JSONObject s=a.optJSONObject(i);
                if(s!=null&&!s.optString("id").isEmpty()&&!s.optBoolean("atStart")&&Double.isFinite(s.optDouble("distance")))
                    all.putIfAbsent(s.optString("id"),s);
            }
        }
        return new ArrayList<>(all.values());
    }
    static boolean fits(JSONObject s,JSONObject trip){
        if(trip==null||!trip.optBoolean("live")||!trip.optBoolean("batteryKnown")||!trip.optBoolean("valid")||
            !trip.optBoolean("positionFresh")||trip.optBoolean("editing")||trip.optBoolean("loadingTerrain")||trip.optBoolean("routeReview")||blocked(s))return false;
        if(s.has("leg")&&!planWarning(trip).isEmpty())return false;
        if(directOnly(s,trip))return s.optBoolean("reachable")&&s.optDouble("directPct")>=trip.optDouble("reserve",101);
        return s.optDouble("arrival",Double.NaN)>=trip.optDouble("reserve",101)&&
            (s.has("leg")?s.optBoolean("safe"):s.optBoolean("reachableWithStops",s.optBoolean("reachable")));
    }
    static boolean accept(int index,JSONObject s,JSONObject trip){
        switch(index){
            case 1:return fits(s,trip);
            case 2:return s.optInt("free",-1)>0;
            case 3:
                Matcher m=POWER.matcher(s.optString("power"));
                while(m.find())if(Integer.parseInt(m.group(1))>=50)return true;
                return false;
            case 4:return s.optBoolean("preferredSite");
            default:return true;
        }
    }
    static String label(JSONObject s){
        String name=s.optString("name"),brand=s.optString("brand");
        String n=brand.isEmpty()||name.toLowerCase(Locale.ROOT).contains(brand.toLowerCase(Locale.ROOT))?name:brand+" · "+name;
        if(n.isEmpty())n="CCS charger";
        return (s.has("leg")?"Plan  ·  ":"")+n;
    }
    static String notes(JSONObject s,JSONObject trip,boolean nearby){
        int free=s.optInt("free",-1);
        String value=free<0?"Availability unknown":free==0?"None free":(s.optBoolean("partial")?"≥":"")+free+" free";
        if(free>=0&&s.has("age"))value+=" · "+(s.optInt("age")<1?"just now":s.optInt("age")+"m ago");
        if(!nearby&&AutoJourney.powered(trip)){
            String warning=siteWarning(s,trip);
            if(!warning.isEmpty())return warning+" · "+value;
            double pct=siteArrival(s,trip);
            if(!Double.isFinite(pct))return value;
            int arrival=(int)Math.floor(pct);
            String range=arrival<0?"Out of range":arrival<trip.optDouble("reserve")?"Below reserve":arrival+"% on arrival";
            if(s.has("leg")&&s.has("target")){
                if(Itinerary.noTopUp(s))range+=" · No charge needed";
                else if(arrival>=0&&arrival<s.optInt("target")&&!s.optBoolean("tooFar"))
                    range+=" → "+s.optInt("target")+"%";
            }
            value=range+" · "+value;
        }
        return value;
    }
    static JSONObject next(JSONObject trip){
        JSONObject plan=trip==null?null:trip.optJSONObject("plan");
        if(plan==null||!plan.optBoolean("active"))return null;
        JSONArray rows=plan.optJSONArray("rows");
        return rows==null?null:rows.optJSONObject(trip.optBoolean("chargingNow")?1:0);
    }
    private static boolean blocked(JSONObject stop){
        return stop!=null&&(stop.optBoolean("full")||stop.optBoolean("tooFar")||
                !stop.optBoolean("safe",true)||stop.optInt("free",-1)==0);
    }
    // Keep the actual stop available for plan edits, even when the driver
    // cannot rely on an arrival prediction or a requested charge target.
    static String planWarning(JSONObject trip){
        if(!AutoJourney.powered(trip))return "";
        String first=departure(trip);
        if(!first.isEmpty())return first;
        if(trip.optBoolean("mapsPending"))return "Route changed";
        if((trip.optBoolean("external")||trip.optBoolean("maps"))&&
                (!trip.optBoolean("external")||!trip.optBoolean("legShared")))return "No shared stop";
        JSONObject plan=trip.optJSONObject("plan");
        if(plan!=null&&(!plan.optBoolean("possible")||blocked(next(trip))))return "Check charge plan";
        return "";
    }
    private static String siteWarning(JSONObject site,JSONObject trip){
        if(!site.has("leg"))return "";
        String warning=planWarning(trip);
        return !warning.isEmpty()?warning:blocked(site)?"Check charge plan":"";
    }
    // While waiting for charge, alternatives must use the actual battery
    // level, not the energy the current plan expects us to add here.
    private static boolean directOnly(JSONObject site,JSONObject trip){
        return !site.has("leg")&&!departure(trip).isEmpty();
    }
    private static double siteArrival(JSONObject site,JSONObject trip){
        return site.optDouble(directOnly(site,trip)?"directPct":"arrival");
    }
    // 'chargingNow' means that we are at a planned charger. The first
    // row's target is not energy in the pack. Never report the onward
    // arrival until the measured level covers that planned departure.
    static String departure(JSONObject s){
        if(!AutoJourney.powered(s)||!s.optBoolean("chargingNow")||s.optBoolean("review")||
           s.optBoolean("mapsPending"))return "";
        JSONObject plan=s.optJSONObject("plan");
        JSONArray rows=plan==null?null:plan.optJSONArray("rows");
        JSONObject here=rows==null?null:rows.optJSONObject(0);
        int target=here==null?0:here.optInt("target");
        double soc=s.optDouble("soc");
        if(here==null||!plan.optBoolean("active")||!plan.optBoolean("possible")||
           here.optBoolean("tooFar")||target<1||target>100||!(soc>=0&&soc<=100))return "Check charge plan";
        return soc<target?"Charge to "+target+"% first":"";
    }
    static String proposal(JSONObject trip){
        JSONObject plan=trip==null?null:trip.optJSONObject("plan");
        if(plan==null||plan.optBoolean("active")||!plan.optBoolean("possible")||!trip.optBoolean("live")||
           !trip.optBoolean("valid")||!trip.optBoolean("positionFresh")||trip.optBoolean("editing")||
           trip.optBoolean("loadingTerrain")||trip.optBoolean("routeReview")||trip.optBoolean("searching"))return "";
        JSONArray stops=plan.optJSONArray("rows");
        StringJoiner ids=new StringJoiner("|");
        for(int i=0;stops!=null&&i<stops.length();i++){
            JSONObject s=stops.optJSONObject(i);
            if(s==null||s.optString("id").isEmpty()||s.optBoolean("atStart")||!fits(s,trip))return "";
            ids.add(s.optString("id"));
        }
        return ids.toString();
    }
    private void choose(JSONObject s,JSONObject trip){
        if(nearby){
            if(origin==null||home.map.position()==null||home.map.position().distance(origin)>1){
                home.toast("Location changed · select again");refresh();return;
            }
            home.destination(new AutoPlaces.Place(label(s),s.optDouble("lat"),s.optDouble("lon")));return;
        }
        getScreenManager().push(new Detail(this,s,trip));
    }
    static final class Detail extends Screen {
        final AutoStops search;
        final AutoHome home;
        final String id,owner,heading;
        final int version;
        private String previous="";
        Detail(AutoStops parent,JSONObject site,JSONObject trip){
            super(parent.getCarContext());search=parent;home=parent.home;
            id=site.optString("id");owner=trip.optString("tripId");version=trip.optInt("routeVersion");
            heading=AutoGuidance.shortText(label(site),60);
        }
        JSONObject current(JSONObject view){
            if(view==null||!owner.equals(view.optString("tripId"))||version!=view.optInt("routeVersion"))return null;
            for(JSONObject item:rows(view))if(id.equals(item.optString("id")))return item;
            return null;
        }
        void refresh(){
            JSONObject trip=AutoHome.live(),site=current(trip);
            String key=site==null?"missing":notes(site,trip,false)+fits(site,trip)+proposal(trip)+site.optInt("minutes");
            if(!previous.equals(key)){previous=key;invalidate();}
        }
        void edit(boolean remove,String replace,String proposal){
            Drive d=Drive.active;JSONObject live=AutoHome.live(),site=current(live);
            boolean planned=site!=null&&site.has("leg")&&live.optJSONObject("plan")!=null&&live.optJSONObject("plan").optBoolean("active");
            if(d==null||site==null||d.editing||!d.canEdit(owner,version)||planned!=remove||
                !remove&&!fits(site,live)||replace!=null&&(next(live)==null||!replace.equals(next(live).optString("id")))||
                !proposal.isEmpty()&&!proposal.equals(proposal(live))){
                home.toast("Route or readings changed · choose again");finish();return;
            }
            String token="auto-"+SystemClock.elapsedRealtime();
            if(!proposal.isEmpty())d.applySuggested(owner,version,proposal,token);
            else d.planStop(owner,version,id,remove,token,replace,-1);
            getScreenManager().popToRoot();
            if(d.editing)home.toast("Checking your charge plan");
        }
        @Override public Template onGetTemplate(){
            JSONObject trip=AutoHome.live(),site=current(trip);
            if(site==null)return new MessageTemplate.Builder("Location or route changed. Check the updated list.")
                .setTitle(heading).setHeaderAction(Action.BACK).build();
            boolean planned=site.has("leg")&&trip.optJSONObject("plan")!=null&&trip.optJSONObject("plan").optBoolean("active");
            String match=proposal(trip);
            String warning=siteWarning(site,trip);
            boolean ready=AutoJourney.powered(trip)&&warning.isEmpty();
            boolean eligible=fits(site,trip);
            double arrival=ready?siteArrival(site,trip):Double.NaN;
            int target=site.optInt("target",-1);
            boolean topping=site.has("leg")&&arrival>=0&&target>arrival&&target<=100&&!Itinerary.noTopUp(site)&&!site.optBoolean("tooFar");
            Pane.Builder b=new Pane.Builder();
            String power=site.optString("power");
            b.addRow(AutoHome.row("CCS charging"+(power.isEmpty()?"":"  ·  "+power),notes(site,null,true),null));
            String distance=AutoJourney.distance(trip,site.optDouble("distance"));
            if(site.optInt("detourMinutes")>0)distance+="  ·  +"+site.optInt("detourMinutes")+" min detour";
            String energy=!warning.isEmpty()?warning:arrival<0?"Out of range":!Double.isFinite(arrival)?"No verified charge level":
                (int)Math.floor(arrival)+"% on arrival"+(arrival<trip.optDouble("reserve")?"  ·  Below reserve":"");
            if(topping)energy+="  →  "+target+"% target";
            b.addRow(AutoHome.row("Route  ·  "+distance,energy,null));
            String plan=planned?"On your route":site.has("leg")?"Suggested stop":"Charge plan";
            String timing=site.has("leg")&&ready&&Itinerary.noTopUp(site)?"No charge needed":
                site.optInt("minutes")>0&&ready?site.optInt("minutes")+" min charging":"Duration after routing";
            if(!warning.isEmpty())timing="Review charging stops";
            else if(!planned&&!eligible){
                timing=site.optInt("free",-1)==0?"Choose another site":!ready?"Route without an energy estimate":
                    trip.optBoolean("routeReview")?"Confirm the route first":trip.optBoolean("loadingTerrain")?"Checking elevation":"Check reserve and availability";
            }else if(!planned&&site.has("leg")&&match.contains("|")){
                JSONObject full=trip.optJSONObject("plan");
                timing+="  ·  "+full.optJSONArray("rows").length()+" stops  ·  "+(int)Math.floor(full.optDouble("finalPct"))+"% at destination";
            }
            if(planned)timing+="  ·  Removing replans the route";
            b.addRow(AutoHome.row(plan,timing,null));
            CarIcon art=AutoEnergyArt.stop(arrival,topping?target:-1,trip.optDouble("reserve"));
            if(art!=null)b.setImage(art);
            if(planned)b.addAction(AutoHome.title("Remove",()->edit(true,null,"")));
            else if(fits(site,trip)){
                JSONObject old=next(trip);
                b.addAction(AutoHome.title("Add stop",()->edit(false,null,"")));
                if(site.has("leg")&&match.contains("|"))b.addAction(AutoHome.title("Use full plan",()->edit(false,null,match)));
                else if(old!=null&&site.optBoolean("reachable")&&!old.optString("id").isEmpty())
                    b.addAction(AutoHome.title("Replace next",()->edit(false,old.optString("id"),"")));
            }else if(!trip.optBoolean("live")&&site.optInt("free",-1)!=0){
                b.addAction(AutoHome.title("Route here",()->home.destination(new AutoPlaces.Place(heading,site.optDouble("lat"),site.optDouble("lon")))));
            }
            return new PaneTemplate.Builder(b.build()).setTitle(heading).setHeaderAction(Action.BACK)
                .setActionStrip(new ActionStrip.Builder().addAction(home.mapAction()).build()).build();
        }
    }
    void widen(JSONObject data){
        if(nearby){load();invalidate();return;}
        Drive d=Drive.active;
        if(d!=null&&data!=null&&d.tripId.equals(data.optString("tripId"))&&d.generation==data.optInt("routeVersion")){
            d.searchFarther(data.optString("tripId"),data.optInt("routeVersion"),true);
            d.refreshAvailability();home.toast("Checking more CCS sites");
        }
    }
    static final class Filters extends Screen {
        private final AutoStops search;
        private final AutoPreview.Page preview;
        Filters(AutoStops s){super(s.getCarContext());search=s;preview=new AutoPreview.Page(s.home,this);}
        @Override public Template onGetTemplate(){
            JSONObject trip=AutoHome.live();ItemList.Builder items=new ItemList.Builder();
            int count=search.home.limit();
            for(int i=0;i<FILTER.length;i++){
                if(i==1&&(search.nearby||trip==null||!trip.optBoolean("live")))continue;
                if(count--==0)break;
                int choice=i;
                items.addItem(search.home.item(i==search.filter?R.drawable.aa_check:R.drawable.aa_filter,FILTER[i],i==search.filter?"Selected":"",()->{
                    search.filter=choice;search.page=0;search.invalidate();finish();
                }));
            }
            ListTemplate.Builder b=new ListTemplate.Builder().setTitle("Charger filters").setHeaderAction(Action.BACK);
            ListTemplate filters=b.setActionStrip(new ActionStrip.Builder().addAction(AutoHome.title(search.nearby?"Refresh":"Widen search",()->{
                search.widen(trip);finish();
            })).build()).setSingleList(items.build()).build();
            return preview.beside(filters,trip,true,Collections.emptyList());
        }
    }
    @Override public Template onGetTemplate(){
        JSONObject data=nearby?null:AutoHome.live();
        boolean metric=data!=null&&data.optBoolean("metric");
        List<JSONObject> candidates=nearby?new ArrayList<>():rows(data);
        if(nearby)for(Stop s:local)try{
            candidates.add(Availability.describe(s,System.currentTimeMillis()).put("name",s.name).put("brand",s.network())
                .put("lat",s.lat).put("lon",s.lon).put("power",s.power).put("distance",s.distance).put("preferredSite",stars.contains(s.coords())));
        }catch(JSONException ignored){}
        candidates.removeIf(s->!accept(filter,s,data));
        String empty=nearby?reason:data==null?"Start a trip to see CCS ahead":!data.optBoolean("positionFresh")?"Waiting for location":
            data.optBoolean("searching")?"Finding route chargers":"No matches · change filter or widen the search";
        // Three detailed sites fit on the narrower map panel. The
        // fourth row of a full-screen list is still available on older hosts.
        JSONObject route=nearby?AutoHome.live():data;
        boolean beside=AutoPreview.supported(home,route);
        int max=home.limit();
        boolean pagingRow=beside&&max>=2;
        int size= Math.min(pagingRow?3:4,pagingRow?max-1:max),pages=Math.max(1,(candidates.size()+size-1)/size);
        page=Math.min(page,pages-1);
        String heading=(nearby?"Nearby":"Route")+"  ·  "+FILTER[filter]+(pages>1?"  "+(page+1)+"/"+pages:"");
        ListTemplate.Builder b=new ListTemplate.Builder().setTitle(heading).setHeaderAction(Action.BACK);
        ActionStrip.Builder actions=new ActionStrip.Builder().addAction(home.icon(R.drawable.aa_filter,()->getScreenManager().push(new Filters(this))));
        Runnable advance=()->{page=(page+1)%pages;invalidate();};
        if(pages>1&&!pagingRow)actions.addAction(AutoHome.title(page+1<pages?"Next":"First",advance));
        else if(pages==1)actions.addAction(home.icon(R.drawable.aa_refresh,()->widen(data)));
        b.setActionStrip(actions.build());
        if(loading&&local.isEmpty())return b.setLoading(true).build();
        ItemList.Builder list=new ItemList.Builder().setNoItemsMessage(empty);
        List<AutoPreview.Pin> pins=new ArrayList<>();
        for(int i=page*size;i<Math.min((page+1)*size,candidates.size());i++){
            JSONObject s=candidates.get(i);
            String dist=AutoGuidance.dist(s.optDouble("distance")*METRES,metric)+(nearby?" direct":"");
            String power=s.optString("power");
            String title=dist+" · "+label(s);
            String detail=(power.isEmpty()?"":power+" · ")+notes(s,data,nearby);
            AutoPreview.Pin pin=beside?AutoPreview.Pin.site(s,i%size+1):null;
            if(pin==null)list.addItem(home.item(s.has("leg")?R.drawable.aa_charge:R.drawable.aa_stations,title,detail,()->choose(s,data)));
            else{
                pins.add(pin);
                list.addItem(new Row.Builder().setTitle(AutoGuidance.shortText(title,66))
                    .addText(AutoGuidance.shortText(detail.replace(" on arrival","").replace(" · just now","")
                        .replace("Availability unknown","Unknown").replace(" · None free"," · Full"),56))
                    .setImage(pin.badge(),Row.IMAGE_TYPE_SMALL)
                    .setOnClickListener(()->choose(s,data)).build());
            }
        }
        if(pages>1&&pagingRow)list.addItem(home.item(R.drawable.aa_next,page+1<pages?"Next chargers":"First chargers","",advance));
        return preview.beside(b.setSingleList(list.build()).build(),route,true,pins);
    }
}
