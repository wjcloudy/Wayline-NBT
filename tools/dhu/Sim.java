package dev.wayline;

import android.graphics.Canvas;
import android.os.SystemClock;
import androidx.car.app.ScreenManager;
import java.io.*;
import java.net.*;
import android.os.Handler;
import android.os.Looper;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.atomic.AtomicReference;
import org.json.*;

/** USB bench only. Keep the actual parser, charger planner, templates and renderer. */
final class Sim {
    static volatile String scene="approach", profile="low", screen="", problem="";
    static volatile int width,height;
    static volatile boolean hardware;
    private static volatile Road baseline;
    private static final List<SpeedLimits> limits=new ArrayList<>();
    private static final List<Double> first=new ArrayList<>();
    private static boolean showTraffic=false;
    private static double pace=19;
    private static void importLimits(Drive d,Road r)throws Exception{
        StringBuilder json=new StringBuilder();
        try(BufferedReader in=new BufferedReader(new InputStreamReader(d.getAssets().open("oxford-limits.json"),StandardCharsets.UTF_8))){
            for(String line;(line=in.readLine())!=null;)json.append(line);
        }
        JSONArray sections=new JSONObject(json.toString()).getJSONArray("sections");
        limits.clear();first.clear();
        for(int i=0;i<sections.length();i++){
            JSONObject section=sections.getJSONObject(i);
            JSONArray records=section.getJSONArray("edges"),edges=new JSONArray();
            for(int j=0;j<records.length();j++){
                JSONArray e=records.getJSONArray(j);
                edges.put(new JSONObject().put("use","road").put("speed_limit",e.getInt(2))
                    .put("begin_shape_index",e.getInt(0)).put("end_shape_index",e.getInt(1))
                    .put("end_node",new JSONObject().put("admin_index",0)));
            }
            JSONObject slice=new JSONObject().put("units","kilometers").put("shape",section.getString("shape"))
                .put("admins",new JSONArray().put(new JSONObject().put("country_code","GB"))).put("edges",edges);
            first.add(r.at[section.getInt("first")]);
            limits.add(new SpeedLimits(slice,r.at[section.getInt("last")]));
        }
    }
    static void localLimits(Drive d){
        d.retryLimits=Long.MAX_VALUE;d.limits=null;
        for(int i=0;i<limits.size();i++){
            if(d.progress>=first.get(i)&&d.progress<limits.get(i).through){d.limits=limits.get(i);break;}
        }
    }
    private static void roadReports(Drive d){
        if(!showTraffic){d.traffic=null;return;}
        Traffic data=new Traffic();
        for(double start:new double[]{1210,34260,66800,76380,84220}){
            Traffic.Report e=new Traffic.Report();
            e.start=start/Road.METRES;e.end=e.start+.27;e.delay=240;
            e.text="Roadworks · SIM";e.matched=true;
            data.reports.add(e);
        }
        d.traffic=data;d.trafficAt=d.now();
    }
    private static volatile String fixture;
    private static final AtomicReference<String> pending=new AtomicReference<>();
    private static Runnable replay;

    static boolean local(){return true;}
    static void error(Exception e){
        problem=e.getClass().getSimpleName();
        android.util.Log.e("WaylineSIM","Replay failed",e);
    }
    static void command(String action){pending.set(action);}
    static void surface(Canvas c){
        width=c.getWidth();height=c.getHeight();hardware=c.isHardwareAccelerated();
    }
    private static final Handler main=new Handler(Looper.getMainLooper());
    private static final AtomicReference<String> focus=new AtomicReference<>();
    private static volatile String lastView="";
    private static volatile int visibleWidth,visibleHeight,left,top;
    private static volatile String guidance="";
    static void area(android.graphics.Rect rect){visibleWidth=rect.width();visibleHeight=rect.height();left=rect.left;top=rect.top;}
    static void show(String view){focus.set(view);}
    static void observe(AutoHome home,JSONObject data,ScreenManager sm){
        if(sm.getStackSize()==0)return;
        screen=sm.getTop().getClass().getSimpleName();
        guidance=home.guidance==null?"":home.guidance.summary;
        String id=focus.getAndSet(null);
        if(id==null)return;
        main.post(()->{
            try{
                if(sm.getStackSize()==0)return;
                JSONObject trip=AutoHome.live();
                if("apply".equals(id)||"remove".equals(id)){
                    if(!(sm.getTop() instanceof AutoStops.Detail))return;
                    AutoStops.Detail detail=(AutoStops.Detail)sm.getTop();
                    if(trip!=null&&detail.current(trip)!=null)detail.edit("remove".equals(id),null,"");
                    return;
                }
                if("back".equals(id)){
                    if(sm.getStackSize()>1)sm.pop();
                    return;
                }
                if(sm.getStackSize()>1)sm.popToRoot();
                switch(id){
                    case "map":home.map.centre();break;
                    case "traffic":case "clearroad":
                        showTraffic=id.equals("traffic");
                        if(Drive.active!=null){roadReports(Drive.active);Drive.active.publish();}
                        home.map.centre();break;
                    case "learning":case "air":
                        sm.push(new AutoEnergy(home));
                        sm.push(new AutoJourney(home,AutoJourney.Page.EFFICIENCY));
                        sm.push(new AutoLearning(home,"air".equals(id)));break;
                    case "directions":sm.push(new AutoDirections(home));break;
                    case "display":sm.push(new AutoJourney(home,AutoJourney.Page.DISPLAY));break;
                    case "camera":home.map.cycleCamera();home.map.centre();break;
                    case "overview":home.map.overview();break;
                    case "wheels":case "session":case "range":case "pack":case "efficiency":
                        // Preserve the same Back hierarchy as a knob selection.
                        sm.push(new AutoEnergy(home));
                        if("wheels".equals(id))sm.push(new AutoJourney(home,AutoJourney.Page.PACK));
                        sm.push(new AutoJourney(home,AutoJourney.Page.valueOf(id.toUpperCase(Locale.ROOT))));break;
                    case "trip":case "energy":case "tools":
                        sm.push(new AutoJourney(home,AutoJourney.Page.valueOf(id.toUpperCase(Locale.ROOT))));break;
                    case "conditions":sm.push(new AutoJourney(home,AutoJourney.Page.ROAD));break;
                    case "car":case "arrow":
                        if(home.map.carMarker()!=id.equals("car"))home.map.toggleMarker();
                        break;
                    case "battery":sm.push(new AutoEnergy(home));break;
                    case "options":home.options();break;
                    case "nearby":home.stops(true);break;
                    case "search":home.search();break;
                    case "finder":case "filters":case "detail":case "full":case "unknown":case "page2":
                        if(trip==null)return;
                        AutoStops finder=new AutoStops(home,false);
                        if(id.equals("page2"))finder.page=1;
                        sm.push(finder);
                        if(id.equals("filters"))sm.push(new AutoStops.Filters(finder));
                        else if(id.equals("detail")||id.equals("full")||id.equals("unknown")){
                            for(JSONObject item:AutoStops.rows(trip)){
                                int free=item.optInt("free",-1);
                                if(id.equals("full")&&free!=0||id.equals("unknown")&&free>=0)continue;
                                finder.choose(item,trip);break;
                            }
                        }
                        break;
                }
            }catch(RuntimeException e){error(e);}
        });
    }
    static JSONObject report()throws Exception{
        JSONObject q=new JSONObject().put("v",1).put("screen",screen).put("scene",scene)
            .put("left",left).put("top",top).put("visibleWidth",visibleWidth).put("visibleHeight",visibleHeight).put("summary",guidance)
            .put("width",width).put("height",height).put("hardware",hardware).put("error",problem);
        HuReading h=HeadUnitFeed.current();
        long now=SystemClock.elapsedRealtime();
        if(h!=null){
            if(h.level(now))q.put("soc",h.soc).put("source",String.valueOf(h.source));
            if(Double.isFinite(h.rangeKm))q.put("bmwMiles",h.rangeKm/Guide.KM);
            if(h.thermal(now))q.put("temp",h.temp);
            if(h.spread(now))q.put("delta",h.delta);
            if(Double.isFinite(h.outside))q.put("outside",h.outside);
            if(Double.isFinite(h.bar[0]))q.put("wheel",h.bar[0]);
            if(h.power(now))q.put("kw",h.volts*h.amps/1000);
        }
        String s=Drive.snapshot;
        JSONObject d=s==null||s.isEmpty()?null:new JSONObject(s);
        if(d!=null){
            q.put("trip",d.optBoolean("valid")).put("live",d.optBoolean("live"))
                .put("turn",d.optString("turn")).put("miles",d.opt("miles"))
                .put("arrival",d.opt("arrival")).put("chargerCount",AutoStops.rows(d).size());
            JSONObject p=d.optJSONObject("plan");
            JSONArray rows=p==null?null:p.optJSONArray("rows");
            q.put("plan",rows==null?0:rows.length()).put("planned",p!=null&&p.optBoolean("active"))
                .put("edit",d.optString("editError")).put("via",d.optString("via")).put("lane",d.optString("lanes"))
                .put("road",d.optString("road")).put("dist",d.opt("metres")).put("speed",d.opt("speed")).put("charging",!AutoEnergy.charge(d).isEmpty());
            q.put("limit",AutoRange.limit(d,now)).put("limitUnit",d.optString("limitUnit"))
                .put("rangeMax",AutoRange.reserveCap(d,now,System.currentTimeMillis()))
                .put("sign",d.optString("sign")).put("traffic",d.optJSONObject("traffic")!=null);
            if(rows!=null&&rows.length()>0)q.put("target",rows.getJSONObject(0).opt("target"));
        }
        return q;
    }
    static HuReading pull()throws Exception{
        try(Socket socket=new Socket()){
            socket.connect(new InetSocketAddress("127.0.0.1",42751),1500);
            socket.setSoTimeout(1600);
            JSONObject q=report();
            String action=pending.getAndSet(null);
            q.put("action",action==null?"read":action);
            socket.getOutputStream().write((q.toString()+"\n").getBytes(StandardCharsets.UTF_8));
            Reader reader=new BufferedReader(new InputStreamReader(socket.getInputStream(),StandardCharsets.UTF_8));
            StringBuilder line=new StringBuilder();
            for(int c;(c=reader.read())!=-1&&c!='\n';){
                if(line.length()>=6144)throw new IOException("Reply too large");
                line.append((char)c);
            }
            JSONObject o=new JSONObject(line.toString());
            long wall=o.getLong("utc");
            if(o.getInt("v")!=1||Math.abs(System.currentTimeMillis()/1000-wall)>15)throw new IOException("Check clocks");
            profile=o.getString("profile");scene=o.getString("scene");
            String view=o.optString("view"),token=o.optString("request");
            if(!token.isEmpty()&&!token.equals(lastView)){
                lastView=token;
                show(view);
            }
            return HuReading.parse(o.getString("page"),wall,SystemClock.elapsedRealtime());
        }
    }
    static Road.Point origin(){
        Drive d=Drive.active;
        return d!=null&&d.here!=null?d.here:new Road.Point(-.261426,51.509122);
    }
    // Synthetic aggregate history lives only in the isolated SIM process.
    // No observations from the replay reach a real vehicle's saved profile.
    private static void history(Drive d){
        double[] distances={0,4,14,34,55,135,215,232,183,114,50,8};
        double[] factors={1,1.05,1.07,1.05,.97,.97,1.04,1.09,1.12,1.13,1.1,1.04};
        for(int i=0;i<Trim.COUNT;i++){
            d.trim.sampled[i]=distances[i];d.trim.car[i]=d.trim.trip[i]=factors[i];
        }
        d.trim.learnedMiles=478;
        double[] shift={1.29,1.2,1.12,1.06,1,1.01,1.045,1.1};
        double[] sample={11,22,48,36,62,40,24,0};
        for(int g=0;g<4;g++){
            double ref=Guide.consumption(new int[]{32,64,93,112}[g])*Guide.KM/100;
            for(int t=0;t<8;t++){
                double miles=sample[t]*(g==1?1.2:g==2?1:g==3?.8:.55);
                if(g==0&&t==2)miles=7;
                d.airProfile.cells[g][t].add(miles,miles*ref*shift[t],miles*ref);
            }
        }
        d.trim.curve=new Trim.Curve(d.trim);
    }
    static void begin(Drive d)throws Exception{
        history(d);
        stop(d);
        StringBuilder s=new StringBuilder();
        try(BufferedReader in=new BufferedReader(new InputStreamReader(d.getAssets().open("oxford.json"),StandardCharsets.UTF_8))){
            for(String line;(line=in.readLine())!=null;)s.append(line);
        }
        fixture=s.toString();
        Road r=Network.parseRoad(new JSONObject(fixture),0,Collections.emptyList(),-1,null);
        baseline=r;importLimits(d,r);showTraffic=false;
        d.road=r;d.road.guide.curve=d.trim.curve;
        d.routeStatus=d.chargeStatus="";
        d.shape=r.mapLine(0);d.detailedThrough=Road.DETAIL_MILES;
        d.stale=d.routing=d.searching=false;
        d.teslaChecked=-1;
        sites(d);
        replay=new Runnable(){
            long last=d.now();String previous="";
            public void run(){
                if(d.closed||Drive.active!=d||this!=replay)return;
                long t=d.now();
                String next=scene;
                boolean charging=profile.equals("charge");
                if(!previous.equals(next)){
                    previous=next;
                    switch(next){
                        case "fork": d.progress=66500/Road.METRES; break;
                        case "approach": d.progress=890/Road.METRES; break;
                        case "motorway": d.progress=33800/Road.METRES; break;
                        case "lanes": d.progress=75950/Road.METRES; break;
                        case "city": d.progress=84000/Road.METRES; break;
                        case "start": d.progress=0; break;
                    }
                    if(!"hold".equals(next)&&!"drive".equals(next)){
                        pace=next.equals("motorway")?29:next.equals("fork")?25:
                            next.equals("start")||next.equals("approach")?8:next.equals("city")?12:19;
                    }
                    roadReports(d);
                    try{d.shape=d.road.mapLine(d.progress);}catch(JSONException e){error(e);return;}
                    d.detailedThrough=d.progress+Road.DETAIL_MILES;
                }
                d.lastSpeed=charging?0:pace;
                if(next.equals("drive"))d.progress+=d.lastSpeed*Math.min(2,(t-last)/1000.0)/Road.METRES;
                d.progress=Math.min(d.road.miles-.01,Math.max(0,d.progress));
                // A replay seek cannot silently retain a stop it jumped past.
                if(!d.visits.isEmpty()&&d.visits.get(0).plannedAt<d.progress&&!d.editing){
                    d.visits.clear();d.pinned.clear();d.skipped.clear();d.generation++;
                    d.road=baseline;d.trim.resetWindow();sites(d);
                }
                d.here=AutoRenderer.point(d.road,d.progress);
                last=d.lastFix=t;
                android.location.Location fix=new android.location.Location("wayline-replay");
                fix.setAccuracy(4);fix.setSpeed((float)d.lastSpeed);
                fix.setBearing((float)Math.toDegrees(AutoRenderer.bearing(d.road,d.progress)));
                fix.setElapsedRealtimeNanos(t*1000000L);
                d.speedFix=fix;
                d.chargeDetection.motion(t,d.lastSpeed);
                if(t-d.checked>60000)reports(d);
                d.publish();
                d.ui.postDelayed(this,1000);
            }
        };
        replay.run();
    }
    static void stop(Drive d){
        if(replay!=null)d.ui.removeCallbacks(replay);
        replay=null;
    }
    static void reports(Drive d){
        d.checked=d.now();
        for(int i=0;i<d.stations.size();i++){
            Road.Stop s=d.stations.get(i);
            s.status=i%5==3?null:new Availability.Reading(new int[]{3,0,5,0,1}[i%5],s.count,System.currentTimeMillis(),"SIM");
            for(Road.Stop v:d.visits)if(v.coords().equals(s.coords()))v.status=s.status;
        }
    }
    static void resume(Drive d){
        d.stale=d.routing=false;d.routeStatus="";
        sites(d);d.publish();
    }
    static void sites(Drive d){
        String[] names={"Greenford","Northolt","Denham","Beaconsfield","High Wycombe","Stokenchurch",
            "Lewknor","Thame","Wheatley","Headington","Oxford"};
        double[] miles={4.8,7.5,11.7,16,22,27,35,41,47,50,53.3};
        List<Road.Stop> sites=new ArrayList<>();
        for(int i=0;i<names.length;i++){
            Road.Stop s=new Road.Stop(AutoRenderer.point(d.road,miles[i]),names[i]+" · SIM",
                new String[]{"50 kW","150 kW","100 kW"}[i%3]);
            s.count=new int[]{4,6,8,4,6}[i%5];
            s.distance=s.along=miles[i];s.access="yes";s.detourMinutes=0;
            sites.add(s);
        }
        d.stations=sites;d.lastScan=d.now();d.scannedAt=d.progress;
        d.chargeStatus="";d.searching=d.checking=false;d.directoryChanged=false;
        reports(d);
    }
    // Split recorded maneuvers at selected on-route fixtures. No network requests.
    static String offline(String url,String query)throws Exception{
        String prefix=Network.OSRM+"route/v1/driving/";
        Road r=baseline;
        if(r==null||!url.startsWith(prefix))throw new IOException("Replay only");
        String[] coords=url.substring(prefix.length()).split("\\?",2)[0].split(";");
        if(coords.length<2||coords.length>16)throw new IOException("Unsupported itinerary");
        if(coords.length==2)return fixture;
        JSONObject out=new JSONObject(fixture);
        JSONObject route=out.getJSONArray("routes").getJSONObject(0);
        JSONArray steps=route.getJSONArray("legs").getJSONObject(0).getJSONArray("steps");
        JSONArray legs=new JSONArray(),ends=new JSONArray().put(new JSONObject().put("distance",0));
        double start=0;
        for(int n=1;n<coords.length;n++){
            String[] pair=coords[n].split(",");
            Road.Point spot=new Road.Point(Double.parseDouble(pair[0]),Double.parseDouble(pair[1]));
            double end=n==coords.length-1?r.miles*Road.METRES:r.nearest(spot).along*Road.METRES;
            if(end<=start)throw new IOException("Only forward stops in replay");
            double at=0;
            JSONArray slice=new JSONArray();
            for(int i=0;i<steps.length();i++){
                JSONObject step=steps.getJSONObject(i);
                double metres=step.getDouble("distance"),to=at+metres;
                double length=Math.min(to,end)-Math.max(start,at);
                if(length>0){
                    JSONObject copy=new JSONObject(step.toString());
                    copy.put("distance",length).put("duration",step.optDouble("duration",0)*length/metres);
                    if(at<start){copy.getJSONObject("maneuver").put("type","depart");copy.remove("intersections");}
                    slice.put(copy);
                }
                at=to;
            }
            slice.put(new JSONObject().put("distance",0).put("duration",0).put("name","")
                .put("driving_side","left").put("maneuver",new JSONObject().put("type","arrive")));
            legs.put(new JSONObject().put("distance",end-start).put("steps",slice));
            ends.put(new JSONObject().put("distance",0));start=end;
        }
        route.put("legs",legs);
        return out.put("waypoints",ends).toString();
    }
}
