package dev.wayline;

import android.annotation.SuppressLint;
import android.app.*;
import android.content.*;
import android.content.pm.ServiceInfo;
import android.location.*;
import android.os.*;
import android.speech.tts.TextToSpeech;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;
import static dev.wayline.Road.*;

public class Drive extends Service implements LocationListener {
    static volatile String snapshot="";
    static final TripUpdates updates=new TripUpdates();
    static volatile Drive active;
    static final androidx.lifecycle.MutableLiveData<Long> fixes=new androidx.lifecycle.MutableLiveData<>();
    final Handler ui=new Handler(Looper.getMainLooper());
    final ExecutorService io=Executors.newFixedThreadPool(4);
    LocationManager gps;
    NotificationManager notifications;
    static boolean obdPaused(android.content.Context context){
        return context.getSharedPreferences("diagnostics",MODE_PRIVATE).getBoolean("paused",false);
    }
    boolean paused;
    Energy energy;
    Road road;
    SpeedLimits limits;
    Location speedFix;
    boolean showLimits,loadingLimits;
    long retryLimits;
    private long limitRequest;
    private int limitRoute=-1;
    private Road limitRoad;
    private void resetLimits(){
        limitRequest++;
        retryLimits=0;loadingLimits=false;limits=null;
        limitRoute=generation;limitRoad=road;
    }
    void tripLimits(boolean enabled){
        if(closed||reviewing||external||google)return;
        resetLimits();showLimits=enabled;
        // The projection setting lasts only for this trip. It never changes the
        // phone default and a resumed trip must not start a surprise lookup.
        if(!enabled&&resumeOptions!=null)try{resumeOptions.put("limits",false);lastCheckpoint="";}catch(JSONException ignored){}
        publish();
    }

    void speedDisplay(JSONObject out,boolean valid)throws JSONException{
        long age=speedFix==null?Long.MAX_VALUE:now()-speedFix.getElapsedRealtimeNanos()/1000000;
        boolean freshFix=valid && age>=0 && age<4000;
        if(limitRoad!=road||limitRoute!=generation)resetLimits();
        out.put("speedFresh",freshFix && speedFix.hasSpeed()).put("limitsEnabled",showLimits);
        if(speedFix!=null&&valid){
            out.put("gpsTime",speedFix.getElapsedRealtimeNanos()/1000000)
               .put("gpsAt",System.currentTimeMillis()-age)
               .put("gpsAccuracy",speedFix.getAccuracy())
               .put("motionBlocked",missed!=0||road.guide.onTransport(progress));
            if(speedFix.hasBearing()&&(!speedFix.hasBearingAccuracy()||speedFix.getBearingAccuracyDegrees()<45))
                out.put("course",speedFix.getBearing());
        }
        if(!freshFix)return;
        out.put("speedUntil",System.currentTimeMillis()+4000-age);
        boolean mapsOverlay=overlay.visible(external,Main.inFront);
        if(!showLimits || ((google || external) && !mapsOverlay) || waitingAtCharger || missed!=0 ||
           editing || reviewing || !speedFix.hasAccuracy() || speedFix.getAccuracy()<=0 ||
           road.guide.onTransport(progress) || speedFix.getAccuracy()>20 || road.miles-progress<.025)return;
        if(!loadingLimits && now()>=retryLimits &&
           (limits==null || (limits.through<road.miles-.001 && limits.through-progress<.45))){
            final Road model=road;
            final double at=progress;
            final int token=generation;
            long request=++limitRequest;
            loadingLimits=true;retryLimits=now()+20000;
            io.execute(()->{
                try{
                    SpeedLimits slice=SpeedLimits.fetch(model,at);
                    ui.post(()->{
                        if(closed || request!=limitRequest || !showLimits || generation!=token || model!=road)return;
                        loadingLimits=false;limits=slice;publish();
                    });
                }catch(Exception unavailable){
                    ui.post(()->{
                        if(closed || request!=limitRequest || generation!=token || model!=road)return;
                        loadingLimits=false;retryLimits=now()+60000;
                    });
                }
            });
        }
        if(limits==null)return;
        double bearing=speedFix.hasBearing() && lastSpeed>2?speedFix.getBearing():Double.NaN;
        SpeedLimits.Sign sign=limits.at(road,progress,here,speedFix.getAccuracy(),bearing);
        if(sign!=null)out.put("speedLimit",sign.value).put("limitUnit",sign.unit);
    }
    Point here,dest,previous;
    final List<Stop> visits=new ArrayList<>();
    final Set<String> pinned=new HashSet<>();
    String editToken="",editError="";
    boolean editing,mapsPending;
    List<Stop> suggestions=Collections.emptyList();
    boolean waitingAtCharger,routeFailed;
    private int stopTarget;
    private String targetKey="";
    private String currentChargeKey(long time){
        if(waitingAtCharger && nextStop()!=null)return tripId+"|stop|"+nextStop().coords();
        long session=chargeDetection.session(time);
        return session>0?tripId+"|power|"+session:"";
    }
    void setChargeTarget(String key,int percent){
        if(closed || reviewing || !stoppedFix() || key==null || key.isEmpty() ||
           !key.equals(currentChargeKey(now())) || percent<0 || percent>100)return;
        targetKey=key;stopTarget=percent;lastCheckpoint="";
        publish();
    }
    Trim trim;
    Brands brands;
    Future<TeslaAccess> teslaAccess;
    long teslaChecked;
    String profile,profileKey;
    double initialEfficiency,volts,amps;
    long lastPower;
    PackTemperature packTemperature;
    final ChargeRate chargeRate=new ChargeRate();
    final ChargeTrace chargeTrace=new ChargeTrace();
    final DrivingAverage drivingAverage=new DrivingAverage();
    final BatteryProjection batteryProjection=new BatteryProjection();
    final ChargeDetection chargeDetection=new ChargeDetection();
    SharedPreferences history;
    Traffic traffic;
    TrafficMeter trafficMeter;
    TrafficVoice trafficVoice;
    boolean spokenTraffic,spokenFaster;
    long stoppedSince;
    boolean fetchingTraffic;
    long trafficAt,trafficRequest;
    String trafficStatus="";
    boolean forecasts,fetchingWeather,spokenAlerts;
    boolean spokenRange;
    RangeVoice rangeVoice=new RangeVoice();
    long weatherAt,weatherRequest;
    String preferred="";
    final Set<String> stars=new HashSet<>();
    Map<String,Match> favouriteLocations=Collections.emptyMap();
    void locateFavourites(){
        favouriteLocations=Collections.emptyMap();
        if(road==null||stars.isEmpty())return;
        Road base=road;
        Set<String> saved=new HashSet<>(stars);
        io.execute(()->{
            Map<String,Match> matches=base.favouriteLocations(saved);
            ui.post(()->{
                if(closed||road!=base||!stars.equals(saved))return;
                favouriteLocations=matches;
                publish();
            });
        });
    }
    void readStars(JSONArray saved){
        stars.clear();
        if(saved!=null)for(int i=0;i<saved.length();i++)stars.add(saved.optString(i));
        locateFavourites();
    }
    int minimum;
    Decision decision=new Decision();
    JSONObject pendingChoice;
    Logbook log;
    void updateWeather(){
        if(!forecasts||fetchingWeather||road==null||stale||routing)return;
        final Road model=road;final double start=progress;
        fetchingWeather=true;weatherRequest=now();
        io.execute(()->{
            try{
                Conditions report=Conditions.fetch(model,start);
                ui.post(()->{
                    if(closed||model!=road)return;
                    fetchingWeather=false;if(!forecasts)return;
                    weatherAt=now();model.guide.weather=report;trim.resetWindow();publish();
                });
            }catch(Exception ignored){ui.post(()->{if(road==model)fetchingWeather=false;});}
        });
    }
    void announce(JSONObject alert){
        if(alert!=null&&"reserve".equals(alert.optString("cause")))return;
        if(reviewing||alert==null||!spokenAlerts||!ready||!alert.optBoolean("urgent")||!fresh()||
           (!external && muted)||speech.busy()||decision.announced.contains(alert.optString("key")))return;
        if(!external && road!=null && road.guide.steps.get(road.guide.next(progress)).at-progress<.38)return;
        String id=alert.optString("key");
        String turn=alert.has("turnOff")?" Approach exit in "+(int)Math.ceil(alert.optDouble("turnOff")*(metric?Guide.KM:1))+(metric?" kilometres.":" miles."):"";
        if(!external&&!google&&speech.speak(alert.optString("title")+". "+alert.optString("name")+", "+
           (int)Math.ceil(alert.optDouble("miles")*(metric?Guide.KM:1))+(metric?" kilometres":" miles")+
           " ahead."+turn+" Check charging options.",false))decision.announced.add(id);
    }
    boolean rangePrompt(JSONObject out,Stop stop,JSONObject alert)throws JSONException{
        if(stop==null||!energy.known()||reviewing||editing||mapsPending||parked()||lastSpeed<2||missed!=0||road.guide.onTransport(progress)||
           now()-lastFix>=8000||!fresh())return false;
        JSONObject risk=alert!=null&&"reserve".equals(alert.optString("cause"))?alert:null;
        if(alert!=null&&alert.optBoolean("urgent")&&risk==null)return false;
        int speed=RangeVoice.slowerCruise(road.guide,progress,stop.plannedAt,modelFactor,energy,out);
        if(risk!=null){
            if(speed>0)risk.put("slowerCruise",speed);
            risk.put("noCruise",out.optInt("ceiling")==0);
        }
        if(!spokenRange||!ready||(!external&&muted)||speech.busy()||
           out.optDouble("metres",0)<Math.max(400,lastSpeed*25))return false;
        String name=stop.network().isEmpty()?stop.name:stop.network();
        if(name.length()>36)name="the next charger";
        String message=rangeVoice.message(now(),stop.coords(),name,risk,speed,metric);
        if(message.isEmpty())return false;
        return !external&&!google&&speech.speak(message,false);
    }
    void speakRoadUpdate(JSONObject out){
        if((!spokenTraffic && !spokenFaster) || reviewing || editing || mapsPending ||
           (pendingChoice!=null && pendingChoice.optBoolean("urgent")) || missed!=0 || !ready || (muted&&!external) || speech.busy() ||
           now()-lastFix>=8000 || road.guide.onTransport(progress) || parked() ||
           out.optDouble("metres",0)<Math.max(500,lastSpeed*38))return;
        JSONObject report=spokenTraffic && trafficStatus.isEmpty()?out.optJSONObject("traffic"):null;
        String message=trafficVoice.message(now(),report,spokenFaster?out.optJSONObject("faster"):null,external||google,metric);
        if(!external&&!google&&!message.isEmpty())speech.speak(message,false);
    }
    boolean parked(){
        return waitingAtCharger || chargeDetection.confirmed(now()) || (stoppedSince>0 && now()-stoppedSince>=90000);
    }
    int pollMinutes(int used,JSONObject report){
        if(road==null || key.isEmpty())return 0;
        boolean busy=report!=null && (report.optInt("delay")>=Diversion.MIN_GAIN || report.optBoolean("severe"));
        return TrafficPolicy.minutes(road.guide,progress,parked(),busy,used);
    }
    Stop nextStop(){return visits.isEmpty()?null:visits.get(0);}
    Point parkedPosition(){
        return reviewing&&visits.isEmpty()&&stoppedFix()?here:null;
    }
    Stop selectedStart(){
        if(firstId.isEmpty())return null;
        Point position=parkedPosition();
        for(Stop s:stations)if(s.atStart(position) && firstId.equals(s.coords()))return s;
        return null;
    }
    void archiveCharge(){
        if(log!=null && (waitingAtCharger || log.plug>=0 || chargeDetection.session(now())>0))
            log.archive(chargeTrace);
    }
    void advance(){
        passing=null;passingAt=0;
        archiveCharge();
        if(!visits.isEmpty())pinned.remove(visits.remove(0).coords());
        waitingAtCharger=false;stopTarget=0;targetKey="";chargeTrace.clear();chargeDetection.reset();
    }
    AirProfile airProfile=new AirProfile();
    private String airKey;
    private long airStored;
    void saveAir(){
        if(autoSimulation||!airProfile.dirty||airKey==null||history==null)return;
        try{
            history.edit().putString(airKey,airProfile.encode()).apply();
            airProfile.dirty=false;airStored=now();
        }catch(JSONException ignored){}
    }
    double exterior(){
        HuReading h=liveCar;
        return !autoSimulation&&h!=null&&h.live(now())&&AirProfile.bucket(h.outside)>=0?h.outside:Double.NaN;
    }
    private void learnAir(HuReading h,double kw,long age){
        long t=now();
        if(autoSimulation||reviewing||editing||waitingAtCharger||road==null||stale||routing||missed!=0||
           road.guide.onTransport(progress)||!HeadUnitFeed.usable(this,h,t)||!h.power(t)||
           age< -1500||age>=4000||t-lastFix>=4000||speedFix==null||!speedFix.hasSpeed()||
           !LocationManager.GPS_PROVIDER.equals(speedFix.getProvider())||speedFix.isFromMockProvider()||
           !speedFix.hasAccuracy()||!(speedFix.getAccuracy()>0&&speedFix.getAccuracy()<=30)||
           (speedFix.hasSpeedAccuracy()&&speedFix.getSpeedAccuracyMetersPerSecond()>3)){
            airProfile.interrupt();return;
        }
        airProfile.observe(h.powerId,h.powerAt,speedFix.getSpeed()*3.6,kw,h.outside);
        if(t-airStored>=60000)saveAir();
    }
    void resetTrim(){
        airProfile=new AirProfile();airKey=null;
        TrimHistory.reset(history,profileKey);
        loadTrim(false);
    }
    void loadTrim(boolean resuming){
        saveAir();
        airKey="air-v1:"+profileKey;
        airProfile=autoSimulation?new AirProfile():AirProfile.load(history.getString(airKey,null));
        airStored=now();
        trim=TrimHistory.load(history,profileKey,initialEfficiency,resuming?tripId:null);
        if(road!=null)road.guide.curve=trim.curve;
        modelFactor=trim.factor();energy.efficiency=3.7/modelFactor;
    }
    void learn(double value,long measured){
        long time=now();
        if(stoppedFix())chargeRate.observe(time,value,energy.capacity);
        else chargeRate.reset();
        boolean transport=road!=null && road.guide.onTransport(progress);
        boolean charging=waitingAtCharger || (stoppedFix() && time-lastPower<ChargeDetection.POWER_MS && volts*amps>1000);
        boolean located=time-lastFix<8000 && !routing && !stale && road!=null;
        JSONArray adjustment=null;
        if(!fresh() || !located || charging || transport || reviewing || loadingTerrain ||
            speedFix==null || !speedFix.hasSpeed() || speedFix.getAccuracy()>40 ||
            time-speedFix.getElapsedRealtimeNanos()/1000000>5000 ||
            (speedFix.hasSpeedAccuracy() && speedFix.getSpeedAccuracyMetersPerSecond()>3)){
            trim.resetWindow();
        }else if(trim.observe(value,progress,time,energy.capacity,road.guide,lastSpeed*3.6)){
            double before=modelFactor;
            modelFactor=trim.factor();energy.efficiency=3.7/modelFactor;
            TrimHistory.save(history,profileKey,tripId,trim,System.currentTimeMillis());
            Stop next=nextStop();
            double end=next==null?road.miles:Math.max(progress,next.plannedAt);
            double old=road.guide.leg(progress,end,cruise,before).arrival(value,energy.capacity);
            trim.curve=new Trim.Curve(trim,airProfile,exterior(),progress);
            road.guide.curve=trim.curve;
            double revised=road.guide.leg(progress,end,cruise,modelFactor).arrival(value,energy.capacity);
            try{
                adjustment=new JSONArray().put(before).put(modelFactor).put(trim.recent).put(trim.baseline)
                    .put(trim.windowMiles).put(revised-old).put(next!=null).put(trim.windowRatio).put(trim.windowSpeed);
            }catch(JSONException ignored){}
        }
        if(log!=null && !reviewing){
            if(!located || !fresh() || transport || loadingTerrain)
                log.newLeg(transport?"After crossing":"Readings resumed");
            if(located && !transport && !loadingTerrain)
                log.record(road.guide,progress,value,energy.capacity,cruise,modelFactor,charging,adjustment);
        }
        energy.soc=value;lastReading=measured;gotReading=true;
        batteryProjection.level(lastReading,value);
        ui.removeCallbacks(expireLevel);
        ui.postDelayed(expireLevel,Math.max(0,Math.min(Math.min(liveCar.linkUntil,liveCar.base+HuReading.LINK_MS),measured+(liveCar.source=='S'?15000:60000))-now()));
    }
    boolean fasterRoutes,lookingForRoad;
    long lastSearchForRoad,quietUntil,checkedRouteAt;
    String routeCheck="",shownDiversion="";
    List<Diversion> alternatives=Collections.emptyList();
    void resetDiversions(){
        alternatives=Collections.emptyList();lookingForRoad=false;lastSearchForRoad=checkedRouteAt=0;
        shownDiversion=routeCheck="";
    }
    boolean mayCompare(){
        return fasterRoutes && !closed && !reviewing && !routing && !stale && !editing && !mapsPending
            && road!=null && !waitingAtCharger && !loadingTerrain && !road.guide.onTransport(progress)
            && here!=null && now()-lastFix<8000 && missed==0 && energy.known() && fresh();
    }
    void checkRoads(int interval,JSONObject report){
        if(!mayCompare() || lookingForRoad || now()<quietUntil || lastSpeed<2 || searching)return;
        long atTime=now();
        boolean delayed=false;
        if(!key.isEmpty()){
            if(interval==0 || fetchingTraffic || report==null || !trafficStatus.isEmpty())return;
            delayed=report.optInt("delay")>=Diversion.MIN_GAIN;
        }
        long spacing=delayed?Math.max(2,interval)*TrafficPolicy.MINUTE:Diversion.REGULAR;
        if(lastSearchForRoad!=0 && atTime-lastSearchForRoad<spacing)return;
        double end=Diversion.searchEnd(road,progress);
        if(end-progress<6)return;
        try{
            JSONObject plan=new JSONObject(snapshot).getJSONObject("plan");
            if(!plan.optBoolean("possible") || !plan.optBoolean("active") && plan.getJSONArray("rows").length()>0)return;
        }catch(Exception invalid){return;}
        lastSearchForRoad=atTime;lookingForRoad=true;
        int version=generation;
        Road original=road;
        Trim.Curve curve=original.guide.curve;
        double pos=progress,pace=cruise,factor=modelFactor;
        Point start=here,target=dest;
        boolean terminal=needsTerminal(),terrain=road.guide.heights!=null,weather=road.guide.weather!=null;
        Energy battery=Diversion.copy(energy);
        List<Stop> fixed=new ArrayList<>(visits);
        Set<String> avoid=new HashSet<>(skipped),saved=new HashSet<>(stars);
        Future<TeslaAccess> access=teslaAccess;
        String api=key,networks=preferred;
        int minSize=minimum;
        io.execute(()->{
            List<Diversion> found=new ArrayList<>();
            String note="No faster route found";
            try{
                List<Road> branches=Diversion.branches(original,pos,start,end);
                boolean checked=false;
                for(Road branch:branches){
                    if(version!=generation || closed)return;
                    try{
                        List<Stop> proposed=new ArrayList<>(fixed);
                        Road candidate=Network.routeVia(start,target,proposed,terminal,branch);
                        if(!Diversion.sameCrossing(original.guide,pos,candidate.guide))continue;
                        if(terrain)candidate.guide.heights=Network.elevation(candidate);
                        if(weather)candidate.guide.weather=Conditions.fetch(candidate,0);
                        candidate.guide.curve=curve;
                        Itinerary trial=new Itinerary(candidate.guide,0,pace,factor,battery,System.currentTimeMillis());
                        trial.report(proposed,candidate.checkpoints);
                        if(!trial.possible){
                            List<Stop> extra=lookUpSites(candidate,0,start,saved,accessFor(access));
                            Itinerary revised=new Itinerary(candidate.guide,0,pace,factor,battery,System.currentTimeMillis());
                            revised.stars=saved;revised.minimum=minSize;revised.preferred=networks;
                            proposed=Diversion.withExtra(revised,fixed,extra,avoid);
                            if(proposed==null || proposed.size()<=fixed.size())continue;
                            List<Stop> additions=new ArrayList<>(proposed);additions.removeAll(fixed);
                            Map<Stop,Availability.Reading> occupancy=readAvailability(additions,api);
                            for(Stop s:additions)s.status=occupancy.get(s);
                            candidate=Network.routeVia(start,target,proposed,terminal,candidate);
                            if(!Diversion.sameCrossing(original.guide,pos,candidate.guide))continue;
                            if(terrain)candidate.guide.heights=Network.elevation(candidate);
                            if(weather)candidate.guide.weather=Conditions.fetch(candidate,0);
                        }
                        double fork=Diversion.fork(original,candidate);
                        checked=true;
                        if(fork<1 || candidate.shaping==null || candidate.shapeAt<fork)continue;
                        Diversion option=new Diversion(candidate,proposed,fork,branch.summary);
                        option.id=version+"-"+atTime+"-"+found.size();
                        found.add(option);
                    }catch(Exception ignored){ /* Never offer an unverified alternative. */ }
                }
                if(!checked&&!branches.isEmpty())note="No verified alternative";
                if(!found.isEmpty() && !api.isEmpty()){
                    List<Road> roads=new ArrayList<>();roads.add(original);
                    for(Diversion d:found)roads.add(d.road);
                    double[] positions=new double[roads.size()];positions[0]=pos;
                    JSONObject data=Traffic.area(roads,positions,start,api,trafficMeter);
                    Traffic main=Traffic.parse(data,original,pos);
                    for(Diversion d:found){
                        d.existing=main;d.alternate=Traffic.parse(data,d.road,0);
                    }
                }
            }catch(Exception failed){
                found.clear();note="Route comparison unavailable";
            }
            long checkedAt=now();
            for(Diversion d:found)d.stamp=checkedAt;
            final String status=note;
            ui.post(()->{
                if(closed || generation!=version)return;
                lookingForRoad=false;checkedRouteAt=checkedAt;routeCheck=status;
                if(!mayCompare() || !visits.equals(fixed) || !skipped.equals(avoid) || checkedAt-atTime>90000)return;
                alternatives=found;
                if(!found.isEmpty() && !api.isEmpty()){
                    traffic=found.get(0).existing;trafficAt=trafficRequest=checkedAt;trafficStatus="";
                }
                publish();
            });
        });
    }
    JSONObject faster(Itinerary trip,JSONObject plan)throws Exception{
        if(alternatives.isEmpty() || !mayCompare() || now()<quietUntil || !plan.optBoolean("possible")
            || visits.isEmpty() && plan.getJSONArray("rows").length()>0)return null;
        JSONObject best=null;
        for(Diversion d:alternatives){
            if(!key.isEmpty() && (!trafficStatus.isEmpty() || trafficAt>d.stamp))continue;
            if(!d.stops.containsAll(visits) || d.stops.stream().anyMatch(s->!visits.contains(s)&&s.plannedAt>0))continue;
            JSONObject test=d.assess(trip,plan,energy,here,now(),lastSpeed,!key.isEmpty(),skipped);
            if(test!=null && (best==null || test.getDouble("after")<best.getDouble("after")))best=test;
        }
        return best;
    }
    void respondToRoad(String id,boolean accept){
        if(id.isEmpty() || !shownDiversion.equals(id))return;
        if(!accept){
            alternatives=Collections.emptyList();quietUntil=now()+Diversion.REGULAR;
            routeCheck="Keeping current route";publish();return;
        }
        if(!mayCompare())return;
        try{
            Itinerary current=new Itinerary(road.guide,progress,cruise,modelFactor,energy,System.currentTimeMillis());
            current.tariffs=tariffs;
            JSONObject offer=faster(current,current.report(visits));
            if(offer==null || !id.equals(offer.optString("id")))return;
            for(Diversion d:alternatives)if(d.id.equals(id)){
                JSONArray line=d.road.mapLine(d.road.fromStart(here).along);
                generation++;clearChoices();speech.stop();spoken="";
                visits.clear();visits.addAll(d.stops);suggestions=Collections.emptyList();
                if(google||external){google=true;external=false;mapsPending=true;}
                checking=fetchingTraffic=searching=routeFailed=false;
                traffic=d.alternate;trafficAt=d.stamp;trafficStatus="";
                installRoad(d.road,line);quietUntil=now()+Diversion.REGULAR;
                scan();publish();return;
            }
        }catch(Exception invalid){ /* Preserve the current route on validation failure. */ }
    }
    void trafficUpdate(){
        if(fetchingTraffic || key.isEmpty() || road==null || stale || routing || here==null)return;
        int token=generation;Road r=road;Point pos=here;double at=progress;String api=key;
        fetchingTraffic=true;long requestedAt=trafficRequest=now();
        io.execute(()->{
            try{
                Traffic report=Traffic.fetch(r,at,pos,api,trafficMeter);
                ui.post(()->{
                    if(closed || token!=generation)return;
                    fetchingTraffic=false;
                    if(trafficAt>requestedAt || !api.equals(key))return;
                    traffic=report;trafficAt=now();trafficStatus="";publish();
                });
            }catch(Exception error){
                ui.post(()->{
                    if(closed || token!=generation)return;
                    fetchingTraffic=false;if(trafficAt>requestedAt || !api.equals(key))return;trafficStatus=Traffic.problem(error);publish();
                });
            }
        });
    }
    String name,ble,routeStatus,chargeStatus,previousNotice="";
    double progress,scannedAt;
    long lastFix,lastReading,lastRequest,lastScan;
    volatile int generation;
    boolean routing,searching,stale,gotReading,closed;
    JSONArray shape;
    double detailedThrough;
    final Set<String> skipped=new HashSet<>();
    List<Stop> stations=Collections.emptyList();
    static final int ID=41;
    TextToSpeech voice;
    GuidanceSpeech speech;
    boolean ready,muted,checking,metric,inFrance,external;
    String tripId="";
    JSONObject resumeOptions;
    JSONObject booking;
    long checkpointAt;
    String lastCheckpoint="";
    boolean restoredParked;
    Point resumeShape;
    int resumeIndex;
    void finishTrip(){
        resumeOptions=null;if(!autoSimulation)TripResume.clear(this);stopSelf();
    }
    void checkpoint(){
        if(autoSimulation || reviewing || closed || resumeOptions==null || here==null)return;
        String signature=generation+"|"+visits.size()+"|"+waitingAtCharger+"|"+external+"|"+mapsPending+"|"+muted+"|"+overlay.enabled+"|"+overlay.dismissed+"|"+skipped.size();
        if(signature.equals(lastCheckpoint) && now()-checkpointAt<(waitingAtCharger||log.plug>=0?5000:10000))return;
        try{
            JSONObject data=resumeOptions;
            data.put("savedAt",System.currentTimeMillis()).put("maps",google).put("external",external)
                .put("mapsPending",mapsPending).put("muted",muted).put("floating",overlay.enabled).put("cardWanted",overlay.enabled)
                .put("cardDismissed",overlay.dismissed)
                .put("remaining",TripResume.stops(visits)).put("pins",new JSONArray(pinned)).put("skipped",new JSONArray(skipped))
                .put("savedSites",new JSONArray(stars)).put("atStop",waitingAtCharger).put("trace",chargeTrace.data()).put("thermal",chargeTrace.thermal())
                .put("stopTarget",waitingAtCharger && targetKey.equals(currentChargeKey(now()))?stopTarget:0)
                .put("targetMph",targetMph).put("capacity",energy.nominal).put("soh",energy.soh)
                .put("efficiency",initialEfficiency).put("preferredTarget",energy.preferredTarget)
                .put("maxChargeKw",energy.maxChargeKw).put("destinationPct",energy.destinationPct)
                .put("reserveUnit",energy.reserveUnit).put("reserveAmount",energy.reserveAmount).put("reserve",energy.reserve);
            if(road!=null&&!routing&&!stale){
                Point branch=road.aheadShape(progress);
                if(branch==null)data.remove("branch");
                else{
                    int index=0;
                    for(Stop s:visits)if(s.plannedAt<road.shapeAt)index++;
                    data.put("branch",new JSONArray().put(branch.lon).put(branch.lat).put(index));
                }
            }
            // Save both in one edit. Keep the history out of the Android launch intent.
            data.put("keepLog",log.enabled);
            TripResume.store(this).edit().putString("trip",data.toString())
                .putString("history",log.checkpoint(tripId)).apply();
            checkpointAt=now();lastCheckpoint=signature;
        }catch(JSONException ignored){}
    }
    RangeCard rangeCard;
    CardStyle appearance=new CardStyle(null);
    void configureCard(JSONObject settings){
        if(rangeCard!=null)rangeCard.hide();
        rangeCard=null;appearance=new CardStyle(settings);
        if(resumeOptions!=null && settings!=null)try{
            resumeOptions.put("appearance",settings);lastCheckpoint="";
        }catch(JSONException ignored){}
    }
    @Override public void onConfigurationChanged(android.content.res.Configuration config){
        super.onConfigurationChanged(config);
        if(rangeCard!=null && !closed){rangeCard.hide();rangeCard=null;publish();}
    }
    boolean google,reviewing,shuttle,loadingTerrain;
    boolean autoSimulation;
    final OverlaySession overlay=new OverlaySession();
    String firstId="";
    boolean needsTerminal(){
        return shuttle && here!=null && Guide.france(here)!=Guide.france(dest) && (road==null || !road.guide.onTransport(progress));
    }
    String mapsUrl(){
        return MapsRequest.remaining(dest,visits,needsTerminal(),waitingAtCharger);
    }
    boolean directionsOnly(String id,int version){
        if(!reviewing||editing||closed||!tripId.equals(id)||generation!=version||routing||stale||here==null||
            now()-lastFix>=8000||road==null||fresh()||!visits.isEmpty())return false;
        dropLevel();
        clearChoices();reviewing=false;routeReview=false;majorPending=false;firstId="";spoken="";publish();
        return true;
    }
    boolean depart(String id,int version){
        if(!reviewing || editing || routeReview || majorPending || !tripId.equals(id) || generation!=version || routing || stale || here==null ||
           now()-lastFix>=8000 || road==null || !fresh() || loadingTerrain)return false;
        try{
            JSONObject view=new JSONObject(snapshot);
            JSONObject plan=view.getJSONObject("plan");
            if(!view.optBoolean("valid") || !plan.optBoolean("possible") ||
               (!plan.optBoolean("active") && plan.getJSONArray("rows").length()>0))return false;
        }catch(Exception e){return false;}
        clearChoices();reviewing=false;firstId="";spoken="";publish();
        return true;
    }
    void setFloating(boolean value){
        // Keep the preference through a navigator switch or a visit to Android settings.
        // RangeCard.show checks permission before attaching a window.
        overlay.configure(value);
        publish();
    }
    void dismissCard(){
        overlay.dismissed=true;
        if(rangeCard!=null)rangeCard.hide();
        publish();
    }
    void waylineVisible(){
        overlay.mapsForeground=false;
        ui.removeCallbacks(retryCard);
        if(rangeCard!=null)rangeCard.hide();
    }
    void prepareMapsWindow(){
        ui.removeCallbacks(retryCard);
        overlay.launchMaps();
        if(rangeCard!=null)rangeCard.hide();
        rangeCard=null;
    }
    final Runnable retryCard=()->{
        if(!closed && overlay.visible(external,Main.inFront))publish();
    };
    void updateCard(Companion c,JSONObject view){
        if(closed || !overlay.visible(external,Main.inFront)){
            ui.removeCallbacks(retryCard);
            if(rangeCard!=null)rangeCard.hide();
            return;
        }
        if(!overlay.canAttach(now()))return;
        try{
            if(rangeCard==null)rangeCard=new RangeCard(this,appearance);
            rangeCard.show(c,view);
            if(rangeCard.attached)overlay.attached();
        }catch(RuntimeException failure){
            android.util.Log.w("Wayline","Overlay unavailable: "+failure.getClass().getSimpleName());
            if(rangeCard!=null)rangeCard.hide();
            rangeCard=null;
            ui.removeCallbacks(retryCard);
            ui.postDelayed(retryCard,overlay.failed(now()));
        }
    }
    // The projected host has no callback for destinations entered in Maps.
    // Keep only a local waypoint match, never infer that a takeover picked it.
    private String sharedLeg="";
    private int sharedGeneration=-1;
    private boolean firstProjectedRoute;
    void passiveNavigation(){
        sharedLeg="";sharedGeneration=-1;firstProjectedRoute=false;
        waylineVisible();
        external=true;google=true;mapsPending=false;mute(true);
    }
    Point onward(){
        return waitingAtCharger&&visits.size()>1?visits.get(1):
               !waitingAtCharger&&nextStop()!=null?nextStop():dest;
    }
    void projectedHandoff(Point p){
        if(p==null||closed||reviewing)return;
        waylineVisible();
        sharedLeg=p.coords();sharedGeneration=generation;firstProjectedRoute=false;
        google=true;external=true;mapsPending=false;mute(true);
    }
    private boolean sameHandoff(){
        if(!external||!google||mapsPending||sharedLeg.isEmpty()||sharedGeneration!=generation||editing||reviewing||closed)return false;
        Point stop=onward();
        return stop!=null&&sharedLeg.equals(stop.coords());
    }
    boolean legSelected(){
        return firstProjectedRoute&&external&&google&&!mapsPending||sameHandoff();
    }
    boolean legShared(){
        return road!=null&&!stale&&missed==0&&!routing&&sameHandoff();
    }
    void handoff(String request){
        firstProjectedRoute=false;
        // Only an exact, successful handoff of the route we just planned can
        // authorise an estimate. A link to another charger or a Maps takeover
        // supplies no evidence of the destination being followed.
        Point stop=onward();
        if(!closed&&!reviewing&&!editing&&dest!=null&&stop!=null&&request!=null&&request.equals(mapsUrl())){
            sharedLeg=stop.coords();sharedGeneration=generation;
        }else{sharedLeg="";sharedGeneration=-1;}
        prepareMapsWindow();
        google=true;external=true;mapsPending=false;mute(true);
    }
    volatile String key="";
    String unit="auto",efficiencyUnit="auto",spoken="";
    long checked;
    double lastSpeed,cruise=70*Guide.KM,modelFactor=1,observedPace;
    int targetMph=70;
    Tariffs tariffs;
    void setPace(int mph){
        targetMph=Speeds.mph(mph);cruise=targetMph*Guide.KM;
    }
    double measuredPace(){return observedPace>0?Math.max(80,observedPace):cruise;}
    int missed;
    void mute(boolean value){
        if(reviewing)return;
        if(!value){external=false;google=false;mapsPending=false;sharedLeg="";sharedGeneration=-1;firstProjectedRoute=false;}
        muted=value;
        if(muted && voice!=null)speech.stop();
        publish();
    }
    void guidance(JSONObject out,Guide g)throws Exception{
        int next=g.next(progress);
        Guide.Turn turn=g.steps.get(next);
        Guide.LaneGroup lanes=g.lanesAhead(progress);
        double metres=Math.max(0,(turn.at-progress)*METRES);
        boolean arrived=road.miles-progress<.025;
        String action=arrived?"Arrived":g.instruction(next);
        String following=next+1<g.steps.size()?g.instruction(next+1):"";
        out.put("turn",action).put("metres",metres).put("side",turn.side).put("kind",turn.type)
            .put("sign",turn.sign).put("exit",turn.exit).put("bend",turn.bend)
            .put("nextRoad",turn.road).put("nextRef",turn.ref).put("turnIndex",next)
            .put("roundExit",turn.roundExit).put("drivingSide",turn.drivingSide)
            .put("lanes",lanes!=null&&Math.abs(lanes.at-turn.at)*METRES<=50?lanes.valid:"")
            .put("nextMetres",next+1<g.steps.size()?Math.max(0,(g.steps.get(next+1).at-turn.at)*METRES):0)
            .put("following",following).put("road",g.steps.get(Math.max(0,next-1)).road);
        int stage=arrived?0:metres<Math.max(65,lastSpeed*5)?1:metres<Math.max(300,lastSpeed*25)?2:3;
        String id=generation+"-"+next+"-"+stage;
        if(reviewing || waitingAtCharger || chargeDetection.confirmed(now()) || stage==3 || muted || !ready || spoken.equals(id))return;
        String distance=metric?Math.round(metres/50)*50+" metres":Math.round(metres*1.09361/50)*50+" yards";
        if(!external&&!google&&speech.speak((stage==2?"In "+distance+", ":"")+action,true))spoken=id;
    }
    private int availabilityRound;
    static Map<Stop,Availability.Reading> readAvailability(List<Stop> list,String apiKey){
        return readAvailability(list,apiKey,-1);
    }
    static Map<Stop,Availability.Reading> readAvailability(List<Stop> list,String apiKey,int round){
        Map<Stop,Availability.Reading> found=new HashMap<>();
        if(list.stream().anyMatch(s->s.ids.length>0)){
            try{found.putAll(Availability.france(list));}catch(Exception ignored){}
        }
        if(!apiKey.isEmpty())Availability.supplement(list,found,s->Availability.tom(s,apiKey),System.currentTimeMillis(),round);
        return found;
    }
    void refreshAvailability(){
        if(checking || (stations.isEmpty() && visits.isEmpty()))return;
        int token=generation;
        String apiKey=key;
        List<Stop> list=new ArrayList<>(visits);
        for(Stop s:reviewing&&visits.isEmpty()?firstChoices(stations,progress,parkedPosition()):firstChoices(stations,progress))if(!planned(s))list.add(s);
        list.removeIf(s->skipped.contains(s.coords()));
        if(list.isEmpty())return;
        // Keep a nearby fallback in the refresh even on a multi-stop plan.
        if(visits.size()>1 && list.size()>visits.size())list.add(1,list.remove(visits.size()));
        int round=availabilityRound++;
        checking=true;checked=now();
        io.execute(()->{
            Map<Stop,Availability.Reading> found=readAvailability(list,apiKey,round);
            ui.post(()->{
                if(closed || generation!=token)return;
                checking=false;
                for(Stop s:list){
                    Availability.Reading r=found.get(s);
                    if(r!=null||s.status==null||!s.status.valid(System.currentTimeMillis()))s.status=r;
                    log.observe(s,System.currentTimeMillis());
                }
                publish();
            });
        });
    }
    long now(){return SystemClock.elapsedRealtime();}
    public IBinder onBind(Intent i){return null;}
    @Override public void onCreate(){
        try{brands=new Brands(getAssets().open("networks.json"));brands.loadServices(getAssets().open("services.json"));}catch(Exception ignored){}
        trafficMeter=TrafficMeter.open(this);
        active=this;history=getSharedPreferences(TrimHistory.FILE,MODE_PRIVATE);
        voice=new TextToSpeech(this,status->ui.post(()->{
            if(!closed && status==TextToSpeech.SUCCESS){
                ready=voice.setLanguage(Locale.UK)>=0;
                speech.configure();
            }
        }));
        speech=new GuidanceSpeech(voice,ui,getSystemService(android.media.AudioManager.class));
        gps=getSystemService(LocationManager.class);
        notifications=getSystemService(NotificationManager.class);
        notifications.createNotificationChannel(new NotificationChannel("trip","Trip progress",NotificationManager.IMPORTANCE_LOW));
    }
    @SuppressLint("MissingPermission")
    @Override public int onStartCommand(Intent intent,int flags,int startId){
        if(intent==null || "stop".equals(intent.getAction())){finishTrip();return START_NOT_STICKY;}
        try{
            saveAir();airProfile.interrupt();airKey=null;
            paused=false;lastFrame=-1;lastPowerId=-1;liveCar=null;
            availabilityRound=0;
            gps.removeUpdates(this);
            ui.removeCallbacksAndMessages(null);
            resetDiversions();quietUntil=0;
            clearChoices();generation++;visits.clear();waitingAtCharger=routeFailed=false;passing=null;passingAt=0;
            pinned.clear();editToken=editError="";editing=mapsPending=false;
            suggestions=Collections.emptyList();traffic=null;trafficStatus="";fetchingTraffic=false;closed=false; road=null;shape=null;previous=here=null;
            packTemperature=null;
            batteryProjection.reset();drivingAverage.reset();lastPower=lastFix=lastReading=lastRequest=lastScan=0;chargeRate.reset();progress=scannedAt=0;
            searching=routing=gotReading=stale=false;skipped.clear();
            stations=Collections.emptyList();
            JSONObject options=new JSONObject(intent.getStringExtra("trip"));
            autoSimulation=intent.getBooleanExtra("car-simulation",false);
            boolean resuming=options.has("savedAt");
            if(!resuming&&!autoSimulation)TripResume.clear(this);
            resumeOptions=TripResume.options(options);lastCheckpoint="";checkpointAt=0;restoredParked=false;
            booking=options.optBoolean("shuttle")?options.optJSONObject("booking"):null;
            resumeShape=null;resumeIndex=0;
            fasterRoutes=options.optBoolean("fasterRoutes",true);
            spokenTraffic=options.optBoolean("spokenTraffic",true);
            spokenFaster=options.optBoolean("spokenFaster",true);
            trafficVoice=new TrafficVoice();trafficAt=trafficRequest=stoppedSince=0;
            chargeTrace.clear();chargeDetection.reset();
            expandSites=false;external=false;sharedLeg="";sharedGeneration=-1;tripId=options.optString("tripId","");stopTarget=0;targetKey="";
            google=options.optBoolean("maps",false);
            reviewing=options.optBoolean("review");shuttle=options.optBoolean("shuttle");firstId="";loadingTerrain=false;
            preferMajor=options.optBoolean("preferMajor");
            routeReview=reviewing;
            majorPending=routeReview && preferMajor;
            showLimits=options.optBoolean("limits",false);speedFix=null;limits=null;loadingLimits=false;
            if(log!=null)log.finish();
            log=new Logbook(getSharedPreferences("logbook",MODE_PRIVATE),!autoSimulation&&options.optBoolean("keepLog"));
            forecasts=options.optBoolean("forecasts");spokenAlerts=options.optBoolean("spokenAlerts");
            spokenRange=options.optBoolean("spokenRange",true);rangeVoice=new RangeVoice();
            readStars(options.optJSONArray("savedSites"));minimum=options.optInt("minimum");preferred=options.optString("networks",options.optString("preferred")).trim();
            decision=new Decision();pendingChoice=null;fetchingWeather=false;weatherAt=weatherRequest=0;
            configureCard(options.optJSONObject("appearance"));
            overlay.configure(TripResume.wantsCard(options,android.provider.Settings.canDrawOverlays(this)));
            overlay.dismissed=resuming&&options.optBoolean("cardDismissed");
            overlay.mapsForeground=false;
            firstProjectedRoute=google&&!resuming&&!reviewing&&!autoSimulation&&intent.getBooleanExtra("projected-maps",false);
            if(firstProjectedRoute)external=true;
            muted=google || options.optBoolean("muted",false);speech.stop();
            if(resuming){
                log.restore(tripId,TripResume.store(this).getString("history",null));
                TripResume.restore(options,visits,pinned,skipped);
                external=options.optBoolean("external");mapsPending=options.optBoolean("mapsPending");
                restoredParked=options.optBoolean("atStop")&&!visits.isEmpty();
                if(restoredParked){
                    targetKey=tripId+"|stop|"+visits.get(0).coords();
                    stopTarget=Math.max(0,Math.min(100,options.optInt("stopTarget")));
                }
                JSONArray branch=options.optJSONArray("branch");
                if(branch!=null){
                    resumeShape=new Point(branch.getDouble(0),branch.getDouble(1));resumeIndex=branch.getInt(2);
                }
                chargeTrace.restore(options.optJSONArray("trace"),options.optJSONObject("thermal"));
            }
            key=options.optString("key","").trim();unit=options.optString("unit","auto");
            efficiencyUnit=options.optString("efficiencyUnit","auto");
            lastSpeed=0;observedPace=0;checked=0;checking=false;spoken="";missed=0;
            name=options.getString("name");
            dest=new Point(options.getDouble("lon"),options.getDouble("lat"));
            energy=AutoProfile.vehicle(options);
            setPace(options.optInt("targetMph",70));tariffs=new Tariffs(options);
            energy.checkInTarget=Crossing.target(booking);
            profile=options.optString("profile","My i3").trim();
            if(profile.isEmpty())profile="My i3";
            // Old consumption windows used a rescaled SOC delta. Keep them separate.
            profileKey=Trim.profileKey(profile);
            initialEfficiency=energy.efficiency;loadTrim(resuming);
            ble=HeadUnitFeed.status(this);
            routeStatus="Waiting for GPS";chargeStatus="";
            Notification first=notice((reviewing?"Planning route to ":"Starting trip to ")+name,routeStatus);
            if(Build.VERSION.SDK_INT>=29){
                int types=ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION;
                startForeground(ID,first,types);
            }else startForeground(ID,first);
            teslaChecked=-1;
            teslaAccess=io.submit(()->{
                TeslaAccess updated=TeslaAccess.load(this);
                ui.post(()->{
                    if(!closed&&updated.checked!=teslaChecked)directoryChanged=true;
                });
                return updated;
            });
            gps.requestLocationUpdates(LocationManager.GPS_PROVIDER,1000,0,this);
            if(gps.isProviderEnabled(LocationManager.NETWORK_PROVIDER))gps.requestLocationUpdates(LocationManager.NETWORK_PROVIDER,8000,0,this);
            if(autoSimulation){
                HeadUnitFeed.leave(this);
                ble="Android Auto simulation";
                ui.postDelayed(playRoute,1000);
            }else{
                HeadUnitFeed.watch(this,this);
                receiveHeadUnit(HeadUnitFeed.current());
            }
            tick.run();
        }catch(Exception e){
            android.widget.Toast.makeText(this,"Allow precise location and notifications on your phone",android.widget.Toast.LENGTH_LONG).show();
            stopSelf();
        }
        return START_NOT_STICKY;
    }
    // Enabled only by the host's Auto Drive callback plus an explicit new
    // destination confirmation. Use a genuine fix as the origin, then only
    // local route progress. Simulated positions never go to the native app.
    final Runnable playRoute=new Runnable(){
        public void run(){
            if(!autoSimulation||closed)return;
            if(road!=null&&!routing&&!stale&&!routeFailed){
                double rate=Math.max(6,Math.min(29,road.miles*Road.METRES/(60*Math.max(1,road.minutes))));
                progress=Math.min(road.miles,progress+rate/Road.METRES);
                here=AutoRenderer.point(road,progress);lastFix=now();speedFix=null;
                lastSpeed=progress>=road.miles?0:rate;
                routeStatus="";publish();fixes.postValue(lastFix);
                if(progress>=road.miles){ui.postDelayed(()->{if(autoSimulation&&!closed)finishTrip();},5000);return;}
            }
            ui.postDelayed(this,1000);
        }
    };
    HuReading liveCar;
    long lastFrame=-1,lastPowerId=-1;
    void receiveHeadUnit(HuReading h){
        if(autoSimulation||closed||energy==null)return;
        long t=now();
        ble=HeadUnitFeed.status(this);
        if(h!=null&&!h.live(t))h=null;
        liveCar=h;
        if(h==null||!h.power(t)){
            airProfile.interrupt();
            if(lastPower>0){
                chargeTrace.interruptInput();batteryProjection.reset();drivingAverage.reset();
                chargeDetection.interrupted();lastPower=0;
            }
        }else if(lastPowerId!=h.powerId){
            lastPowerId=h.powerId;
            samplePower(h);
        }
        if(h!=null&&h.thermal(t)){
            packTemperature=new PackTemperature(h.low,h.high,h.temp,h.tempAt);
            if(!reviewing&&stoppedFix()&&(waitingAtCharger||chargeDetection.stopped(t)))
                chargeTrace.temperature(System.currentTimeMillis()-(t-h.tempAt),h.temp);
        }else packTemperature=null;
        if(!HeadUnitFeed.usable(this,h,t)){
            dropLevel();
        }else if(lastFrame!=h.stamp){
            lastFrame=h.stamp;
            learn(h.soc,h.levelAt);
        }
        // The HU sends one complete EV1 page. Publish the matching route and
        // battery generation before Android Auto can query or act on either.
        publish();
    }
    void dropLevel(){
        gotReading=false;energy.soc=Double.NaN;lastReading=0;
        trim.resetWindow();chargeRate.reset();batteryProjection.reset();
        ui.removeCallbacks(expireLevel);
    }
    void samplePower(HuReading h){
        volts=h.volts;amps=h.amps;lastPower=h.powerAt;
        double v=volts,a=amps;
        // Do not keep showing live power until the next five-second service tick.
        ui.removeCallbacks(expirePower);
        double kw=v*a/1000;
        batteryProjection.power(lastPower,kw);
        long age=speedFix==null?Long.MAX_VALUE:lastPower-speedFix.getElapsedRealtimeNanos()/1000000;
        learnAir(h,kw,age);
        // GPS may arrive first while the head unit page is in transit.
        if(!reviewing && age>=-1500 && age<4000 && now()-lastFix<4000 && speedFix.hasSpeed() && speedFix.getAccuracy()<=40)
            drivingAverage.sample(lastPower,kw,lastSpeed*3.6);
        else drivingAverage.reset();
        if(!reviewing)chargeDetection.sample(lastPower,kw);
        if(stoppedFix() && !reviewing && (waitingAtCharger || chargeDetection.stopped(lastPower))){
            if(log!=null)log.peak=Math.max(log.peak,kw);
            if(waitingAtCharger || kw>=.3 || chargeDetection.session(lastPower)>0){
                long stamp=System.currentTimeMillis()-(now()-lastPower);
                if(chargeTrace.expired(stamp))archiveCharge();
                chargeTrace.reading(lastPower,stamp,kw);
            }else chargeTrace.interruptInput();
        }else chargeTrace.interruptInput();
        schedulePowerExpiry();
    }
    void adjust(double capacity,double efficiency,double soc,double reserve,String reserveUnit,double reserveAmount,double destinationPct,double maxChargeKw,double soh,int targetMph,int preferredTarget){
        if(log!=null && (Math.abs(energy.nominal-capacity)>.001 || Math.abs(energy.soh-soh)>.001
                || Math.abs(initialEfficiency-efficiency)>.005))log.newLeg("Car settings changed");
        energy=new Energy(capacity,efficiency,fresh()?energy.soc:Double.NaN,reserve);
        energy.health(soh);setPace(targetMph);
        energy.preferredTarget=Math.max(50,Math.min(95,preferredTarget));
        energy.setChargeLimit(maxChargeKw);
        energy.checkInTarget=Crossing.target(booking);
        energy.destinationPct=destinationPct;energy.setReserve(reserveUnit,reserveAmount);chargeRate.reset();
        if(Math.abs(initialEfficiency-efficiency)>.005){
            initialEfficiency=efficiency;
            if(trim.learnedMiles==0)loadTrim(false);
        }
        trim.resetWindow();energy.efficiency=3.7/modelFactor;publish();
    }
    boolean fresh(){return gotReading&&HeadUnitFeed.usable(this,liveCar,now());}
    void schedulePowerExpiry(){
        long time=now(),liveEnd=lastPower+ChargeDetection.POWER_MS,holdEnd=chargeTrace.holdUntil();
        long next=liveEnd>time?liveEnd:holdEnd;
        if(holdEnd>time)next=Math.min(next,holdEnd);
        if(next>time)ui.postDelayed(expirePower,next-time);
    }
    final Runnable expirePower=()->{
        if(closed || lastPower<=0)return;
        publish();
        schedulePowerExpiry();
    };
    final Runnable expireLevel=()->{if(!closed && gotReading && !fresh()){dropLevel();publish();}};
    final Runnable tick=new Runnable(){public void run(){
        if(closed)return;
        if(here!=null && now()-lastFix<8000){
            if(road!=null&&road.guide.weather!=null&&now()-weatherAt>3600000){road.guide.weather=null;trim.resetWindow();}
            if(forecasts&&now()-weatherRequest>1800000)updateWeather();
            if(!reviewing){
                JSONObject report=null;
                try{
                    if(traffic!=null && now()-trafficAt<Traffic.EXPIRE)report=traffic.snapshot(progress,now()-trafficAt);
                }catch(Exception ignored){}
                int interval=key.isEmpty()?0:pollMinutes(trafficMeter.used(),report);
                checkRoads(interval,report);
                // A comparison refreshes all roads with a single incident request.
                boolean comparingNow=lookingForRoad && now()-lastSearchForRoad<15000;
                if(interval>0 && !comparingNow && now()-trafficRequest>=interval*TrafficPolicy.MINUTE)trafficUpdate();
            }
            if(road!=null && !stale && !routing && !searching && now()-checked>=300000)refreshAvailability();
            if((road==null||stale) && !routing && now()-lastRequest>30000)route();
            if(road!=null && !routing && !stale && !searching && !checking && (directoryChanged || now()-lastScan>60000 && (progress-scannedAt>10 || (progress-scannedAt>1 && ahead(stations,progress).size()<2) || now()-lastScan>600000 || (stations.isEmpty() && now()-lastScan>120000))))scan();
        }
        publish();ui.postDelayed(this,5000);
    }};
    private Stop passing;
    private long passingAt;
    private boolean confirmedPass(Stop stop,boolean past){
        if(stop==null||!past||!motionKnown()||lastSpeed<1){
            passing=null;passingAt=0;return false;
        }
        if(passing!=stop||lastFix-passingAt>6000){passing=stop;passingAt=lastFix;return false;}
        return lastFix-passingAt>=700;
    }
    private boolean motionKnown(){
        return speedFix!=null&&speedFix.hasSpeed()&&speedFix.getAccuracy()<=40&&
            now()>=lastFix&&now()-lastFix<4000;
    }
    private boolean stoppedFix(){return motionKnown()&&lastSpeed<1;}
    @Override public void onLocationChanged(Location fix){
        if(closed||autoSimulation&&road!=null)return;
        long time=now(),stamp=fix.getElapsedRealtimeNanos()/1000000L;
        if(!Position.valid(fix,time)||stamp<=lastFix||fix.getAccuracy()>40)return;
        boolean gpsFix=LocationManager.GPS_PROVIDER.equals(fix.getProvider());
        // Network positions can initialise the route but never take over a
        // live GPS match or mark a charging stop as visited.
        if(!gpsFix&&here!=null&&(road!=null||time-lastFix<12000))return;
        long elapsed=lastFix>0?stamp-lastFix:0;
        if(time-lastFix>=8000)trim.resetWindow();
        speedFix=gpsFix?new Location(fix):null;
        if(speedFix!=null&&!Position.speedKnown(fix))speedFix.removeSpeed();
        lastSpeed=Position.speedKnown(speedFix)?speedFix.getSpeed():0;
        if(speedFix==null || lastSpeed*3.6<8 || time-lastFix>=4000)drivingAverage.reset();
        lastFix=stamp;
        if(!stoppedFix())stoppedSince=0;
        else if(stoppedSince==0 || elapsed>=4000)stoppedSince=stamp;
        if(motionKnown())chargeDetection.motion(stamp,lastSpeed);
        else chargeDetection.reset();
        if(lastSpeed>=1){
            chargeRate.reset();chargeTrace.interruptInput();
            if(!waitingAtCharger){archiveCharge();chargeTrace.clear();}
        }
        here=new Point(fix.getLongitude(),fix.getLatitude());
        inFrance=Guide.france(here);
        metric=unit.equals("km") || (unit.equals("auto") && inFrance);
        double reference=lastSpeed*3.6;
        if(lastSpeed*3.6>=80 && lastSpeed*3.6<=145){
            observedPace=observedPace==0?reference:.95*observedPace+.05*lastSpeed*3.6;
        }
        if(previous==null) previous=here;
        double delta=previous.distance(here);
        if(delta>.035){
            if(!fresh()&&energy.known())dropLevel();
            previous=here;
        }
        if(road==null){
            if(restoredParked && nextStop()!=null){
                if(here.distance(nextStop())>.15){
                    if(!confirmedPass(nextStop(),true)){publish();return;}
                    advance();resumeIndex=Math.max(0,resumeIndex-1);
                }else if(stoppedFix())waitingAtCharger=true;
                else if(!motionKnown()){publish();return;}
                restoredParked=false;
            }
            if(!routing && (lastRequest==0 || now()-lastRequest>30000))route();
        }else{
            // Passing a site is a separate observation from finding a close
            // road segment. Require two successive measured moving fixes.
            Stop next=nextStop();
            double near=next==null?Double.POSITIVE_INFINITY:here.distance(next);
            if(waitingAtCharger&&!routing){
                if(confirmedPass(next,near>.08)){
                    advance();stale=true;route();publish();return;
                }
                // Hold the first departure candidate. Rerouting through the
                // stop here would race confirmation on the next GPS fix.
                if(passing!=null){publish();return;}
            }
            double bearing=motionKnown()&&lastSpeed>=3&&fix.hasBearing()&&
                (!fix.hasBearingAccuracy()||fix.getBearingAccuracyDegrees()<45)?fix.getBearing():Double.NaN;
            Match match=road.follow(here,progress,elapsed,lastSpeed,bearing);
            missed=match.away>.035 || match.along<progress-.09 ? missed+1:0;
            stale=routeFailed || missed>=2 || match.away>.09 || match.along<progress-.18;
            if(stale)speech.stop();
            if(stale && !routing && now()-lastRequest>15000)route();
            if(!stale&&!routing&&missed==0){
                progress=Math.max(progress,match.along);routeStatus="";
                if(next!=null&&!reviewing&&!waitingAtCharger){
                    if(near<.065&&Math.abs(next.plannedAt-progress)<.12&&stoppedFix()){
                        waitingAtCharger=true;passing=null;trim.resetWindow();
                    }else if(confirmedPass(next,progress>next.plannedAt+.12&&near>.08))advance();
                }
            }else if(!waitingAtCharger)passing=null;
        }
        publish();
        // Wake the foreground map immediately, retaining the normal poll for other trip data.
        fixes.postValue(lastFix);
    }
    public void onProviderDisabled(String p){
        if(LocationManager.GPS_PROVIDER.equals(p)&&!autoSimulation){
            speedFix=null;lastSpeed=0;stoppedSince=0;passing=null;
            chargeDetection.reset();chargeRate.reset();chargeTrace.interruptInput();
            drivingAverage.reset();
        }
        publish();
    }
    public void onProviderEnabled(String p){}
    public void onStatusChanged(String p,int s,Bundle b){}
    void skip(double lat,double lon){
        if(Double.isNaN(lat))skipped.clear();
        else skipped.add(new Point(lon,lat).coords());
        publish();
    }
    void retry(){
        if(here==null||now()-lastFix>=8000)return;
        if(road==null || stale){if(!routing)route();}else if(!searching)scan();
    }
    boolean planned(Stop s){
        for(Stop v:visits)if(v.distance(s)<.04)return true;
        return false;
    }
    void routeEdited(){
        // A manual change does not modify a route already open in Maps.
        if(external){google=true;external=false;mapsPending=true;}
        waitingAtCharger=stoppedFix()&&nextStop()!=null&&nextStop().atStart(here);
        stale=true;route();publish();
    }
    // Apply only the section being edited. In particular, never restore a battery
    // reading from the time the settings dialog was opened.
    private void tripPreferences(JSONObject v)throws JSONException{
        if(closed || !tripId.equals(v.optString("trip")))return;
        String fields;
        switch(v.getString("page")){
            case "carOptions":
                lastCheckpoint="";
                adjust(v.getDouble("capacity"),v.getDouble("efficiency"),energy.soc,v.getDouble("reserve"),
                    v.getString("reserveUnit"),v.getDouble("reserveAmount"),v.getDouble("destinationPct"),
                    v.getDouble("maxChargeKw"),v.getDouble("soh"),v.getInt("targetMph"),v.getInt("preferredTarget"));
                return;
            case "navPrefs":
                unit=v.getString("unit");metric=unit.equals("km") || (unit.equals("auto") && inFrance);
                efficiencyUnit=v.optString("efficiencyUnit","auto");
                if(showLimits!=v.getBoolean("limits"))resetLimits();
                showLimits=v.getBoolean("limits");fields="unit efficiencyUnit limits";break;
            case "drivePrefs":
                minimum=v.getInt("minimum");preferred=v.getString("networks").trim();fields="minimum networks";break;
            case "tariffPrefs":
                tariffs=new Tariffs(v);
                fields="rates priceNetwork refreshRates price currency";break;
            case "journeyPrefs":
                fasterRoutes=v.getBoolean("fasterRoutes");spokenTraffic=v.getBoolean("spokenTraffic");
                spokenFaster=v.getBoolean("spokenFaster");spokenAlerts=v.getBoolean("spokenAlerts");
                spokenRange=v.optBoolean("spokenRange",true);
                forecasts=v.getBoolean("forecasts");
                if(!forecasts && road!=null){road.guide.weather=null;trim.resetWindow();}
                if(forecasts && road!=null && road.guide.weather==null)updateWeather();
                if(log!=null)log.enabled=v.getBoolean("keepLog");
                fields="fasterRoutes spokenTraffic spokenFaster spokenAlerts spokenRange forecasts keepLog";break;
            case "moreSettings":
                String nextKey=v.optString("key","").trim();
                if(v.optBoolean("useSavedKey"))try{nextKey=TrafficKey.read(this);}catch(Exception unavailable){return;}
                if(!key.equals(nextKey)){
                    key=nextKey;traffic=null;trafficAt=trafficRequest=0;trafficStatus="";
                    trafficUpdate();
                }
                fields="useSavedKey";break;
            default:return;
        }
        if(resumeOptions!=null)for(String field:fields.split(" "))resumeOptions.put(field,v.opt(field));
        lastCheckpoint="";publish();
    }
    private void prepareItinerary(Itinerary trip,double requiredPct){
        trip.stars=stars;trip.preferred=preferred;trip.minimum=minimum;trip.tariffs=tariffs;
        trip.netRate=fresh()&&lastPower>0&&now()-lastPower<ChargeDetection.POWER_MS?volts*amps/1000:fresh()?chargeRate.kw:0;
        trip.firstId=firstId;
        trip.startSite=selectedStart();
        if(visits.isEmpty() && (trip.soc<requiredPct || !firstId.isEmpty()))trip.suggest(stations,skipped);
        trip.atCharger=waitingAtCharger;
        if(waitingAtCharger && targetKey.equals(currentChargeKey(now())))trip.stopTarget=stopTarget;
    }
    // Preview the same stops and charge curve as live guidance without changing the booking.
    JSONObject previewCrossing(String id,JSONObject proposal)throws Exception{
        if(closed || !tripId.equals(id) || !shuttle || road==null || routing || stale || here==null ||
           now()-lastFix>=8000 || !energy.known() || editing || loadingTerrain || road.checkInAt<progress ||
           road.guide.onTransport(progress) || (visits.isEmpty() && searching))return new JSONObject();
        Energy copy=Diversion.copy(energy);
        copy.checkInTarget=Crossing.target(proposal);
        Itinerary trial=new Itinerary(road.guide,progress,cruise,modelFactor,Crossing.currentStops(copy,road.checkInAt,nextStop()),System.currentTimeMillis());
        prepareItinerary(trial,trial.needed(trial.leg(progress,road.miles,0,0),trial.destination));
        JSONObject summary=trial.report(visits);
        return Crossing.prediction(proposal,!Guide.france(dest),trial,summary,now()-trafficAt<Traffic.EXPIRE?traffic:null)
            .put("possible",trial.possible);
    }
    void editPlan(String action,String id){
        if(action.equals("booking")){
            try{
                JSONObject v=new JSONObject(id);
                if(closed || !shuttle || !tripId.equals(v.optString("trip")))return;
                booking=v.optJSONObject("booking");
                energy.checkInTarget=Crossing.target(booking);
                if(resumeOptions!=null)resumeOptions.put("booking",booking);
                lastCheckpoint="";publish();
            }catch(JSONException ignored){}
            return;
        }
        if(action.equals("preferences")){
            try{tripPreferences(new JSONObject(id));}catch(JSONException ignored){}
            return;
        }
        if(action.equals("faster")||action.equals("keepRoad")){respondToRoad(id,action.equals("faster"));return;}
        if(action.equals("routes") || action.equals("useRoute")){
            if(!reviewing || !visits.isEmpty() || !firstId.isEmpty() || editing || routing || stale ||
                road==null || here==null || now()-lastFix>=8000 || !id.equals(tripId+"|"+generation))return;
            boolean showRoutes=action.equals("routes");
            if(showRoutes==routeReview)return;
            if(!showRoutes){
                // Keep the road the driver saw, even if a recommendation arrives later.
                if(!energy.known())return;
                if(comparing)clearChoices();
                majorPending=false;
            }
            routeReview=showRoutes;publish();
            return;
        }
        if(routeReview && (action.equals("first") || action.equals("apply")))return;
        if(!routeReview && reviewing && (action.equals("compare") || action.equals("road")))return;
        if(majorPending && action.equals("road"))return;
        if(action.equals("compare")){compareRoads(id);publish();return;}
        if(action.equals("road")){useRoad(id);return;}
        if(action.equals("favourites")){
            if(closed)return;
            try{readStars(new JSONArray(id));publish();}catch(JSONException ignored){}
            return;
        }
        if(here==null || routing)return;
        if(action.equals("speed")){
            if(!reviewing || !visits.isEmpty() || stale || !id.matches("[0-9]{2}"))return;
            setPace(Integer.parseInt(id));publish();return;
        }
        if(action.equals("first")){
            if(!reviewing || !visits.isEmpty() || stale)return;
            if(id.isEmpty() || firstChoices(stations,progress,parkedPosition()).stream().anyMatch(s->s.coords().equals(id)&&!skipped.contains(id))){
                firstId=id;publish();
            }
            return;
        }
        if(action.equals("dismiss")){
            if(pendingChoice!=null && pendingChoice.optString("key").equals(id)){
                decision.dismissed=id;decision.until=now()+300000;publish();
            }
            return;
        }
        if(reviewing && !action.equals("apply") && !action.equals("clear"))return;
        if(action.equals("replace")){
            if(stale||now()-lastFix>=8000||visits.isEmpty()||waitingAtCharger||pendingChoice==null ||
               !id.equals(pendingChoice.optString("replace")))return;
            Stop choice=null;
            for(Stop s:ahead(stations,progress))if(s.coords().equals(id))choice=s;
            if(choice==null || skipped.contains(id) || Decision.fresh(choice,System.currentTimeMillis())&&choice.status.free==0)return;
            pinned.remove(visits.set(0,choice).coords());pinned.add(id);
        }else if(action.equals("apply")){
            if(stale || now()-lastFix>=8000)return;
            if(suggestions.isEmpty() || !visits.isEmpty())return;
            if(suggestions.get(0).startOnly && selectedStart()!=suggestions.get(0))return;
            if(reviewing){
                java.util.StringJoiner expected=new java.util.StringJoiner("|");
                for(Stop s:suggestions)expected.add(s.coords());
                if(loadingTerrain || !expected.toString().equals(id))return;
            }
            if(!firstId.isEmpty())pinned.add(firstId);
            visits.addAll(suggestions);firstId="";
        }else if(action.equals("remove")){
            if(!visits.removeIf(s->s.coords().equals(id)))return;
            pinned.remove(id);
        }else if(action.equals("clear")){
            visits.clear();pinned.clear();firstId="";
            routeReview=reviewing;majorPending=routeReview && preferMajor;
        }
        else return;
        routeEdited();
    }
    void via(double lat,double lon,boolean cancel){
        if(reviewing || here==null || routing)return;
        if(cancel){editPlan("clear","");return;}
        if(stale || now()-lastFix>=8000)return;
        for(Stop s:ahead(stations,progress))if(s.lat==lat && s.lon==lon && !planned(s)){
            int i=0;
            while(i<visits.size() && visits.get(i).plannedAt<s.along)i++;
            visits.add(i,s);pinned.add(s.coords());routeEdited();return;
        }
    }
    void route(){
        // Maps can choose different roads to the waypoint we sent. A GPS
        // reroute or retry must keep that waypoint, never the old estimate.
        // Manual edits, passive takeovers and changed stops break the link.
        final boolean first=firstProjectedRoute&&external&&google&&!mapsPending&&
                !editing&&!reviewing&&!closed&&dest!=null&&visits.isEmpty();
        final boolean keep=first||sameHandoff();
        clearChoices();cancelEdit(editToken);
        int token=++generation;
        if(first)sharedLeg=dest.coords();
        if(!keep)sharedLeg="";
        sharedGeneration=keep?token:-1;
        firstProjectedRoute=false;
        trim.resetWindow();traffic=null;trafficStatus="";fetchingTraffic=false;routeFailed=false;
        suggestions=Collections.emptyList();
        speech.stop();checking=false;routing=true;searching=false;lastRequest=now();routeStatus=road==null?"Finding route…":"Rerouting…";
        Point from=here,to=dest;List<Stop> vias=new ArrayList<>(visits);
        // Keep the charging checkpoint for the energy plan only. Routing back
        // to the site pin can send a parked driver around a one-way loop.
        boolean parked=waitingAtCharger && !vias.isEmpty();
        if(parked)vias.remove(0);
        boolean throughTerminal=needsTerminal();
        // A real off-route reroute must not direct the driver back to an old branch.
        Road chosen=road!=null && road.aheadShape(progress)!=null && missed==0
            && road.nearest(from).away<.1?road:null;
        Point branch=resumeShape;
        int branchIndex=Math.max(0,resumeIndex-(parked?1:0));
        resumeShape=null;
        io.execute(()->{
            try{
                Road r=branch!=null?Network.routeVia(from,to,vias,throughTerminal,branch,branchIndex):
                    Network.routeVia(from,to,vias,throughTerminal,chosen);
                if(parked)r.checkpoints.add(0,0d);
                JSONArray line=r.mapLine(0);
                ui.post(()->{
                    if(closed || token!=generation)return;
                    installRoad(r,line);
                    loadingTerrain=true;scan();publish();
                    io.execute(()->{
                        try{
                            double[] profile=Network.elevation(r);
                            ui.post(()->{if(!closed && token==generation){r.guide.heights=profile;loadingTerrain=false;trim.resetWindow();publish();}});
                        }catch(Exception ignored){
                            ui.post(()->{if(!closed && token==generation){loadingTerrain=false;publish();}});
                        }
                    });
                });
            }catch(Exception e){ui.post(()->{
                if(closed || token!=generation)return;
                routing=false;routeFailed=stale=true;routeStatus="Route unavailable · retry";publish();
            });}
        });
    }
    void installRoad(Road r,JSONArray line){
        resetDiversions();
        limits=null;loadingLimits=false;road=r;road.guide.curve=trim.curve;shape=line;detailedThrough=Road.DETAIL_MILES;routing=false;stale=false;routeStatus="";
        passing=null;
        Match initial=road.fromStart(here);
        progress=initial.away<=.09?initial.along:0;
        if(initial.away>.09)stale=true;
        stations=Collections.emptyList();missed=0;
        outerSites=null;outerBusy=outerDone=outerFailed=wideBusy=false;
        locateFavourites();
        for(int i=0;i<visits.size();i++)visits.get(i).plannedAt=r.checkpoints.get(i);
        log.newLeg("Route changed");fetchingWeather=false;
        if(r.guide.weather==null)weatherAt=0;
        trim.resetWindow();
        if(traffic==null || now()-trafficAt>=Traffic.EXPIRE)trafficUpdate();
        else trafficRequest=trafficAt;
        updateWeather();
    }
    void cancelEdit(String token){
        if(!editing || !token.equals(editToken))return;
        editing=false;editError="Change cancelled";
    }
    void rejectEdit(String reason){
        editing=false;editError=reason+" Your route is unchanged.";publish();
    }
    boolean canEdit(String trip,int version){
        return !closed && !routeReview && !majorPending && tripId.equals(trip) && version==generation && road!=null && !routing && !stale &&
            !loadingTerrain && here!=null && now()-lastFix<8000 && fresh();
    }
    void recalculate(String trip,int version,String token){
        if(closed || !tripId.equals(trip) || editing)return;
        editToken=token;editError="";
        if(!canEdit(trip,version)){rejectEdit("Wait for GPS, battery and route checks.");return;}
        Stop startSite=selectedStart(),first=null;
        boolean parked=waitingAtCharger || startSite!=null;
        Set<String> keep=new HashSet<>(pinned),avoid=new HashSet<>(skipped),saved=new HashSet<>(stars);
        String choice=firstId;
        if(!choice.isEmpty()){
            for(Stop s:firstChoices(stations,progress,parkedPosition()))if(choice.equals(s.coords()))first=s;
            if(first==null){rejectEdit("Your chosen first stop is no longer ahead.");return;}
            keep.add(choice);
        }
        final List<Stop> fixed;
        try{fixed=TripResume.forReplan(visits,keep,parked,first);}
        catch(JSONException e){rejectEdit("Couldn’t read the chosen stops.");return;}
        Point start=here,end=dest;
        boolean terminal=needsTerminal();
        Road chosen=road.aheadShape(progress)!=null?road:null;
        Future<TeslaAccess> directory=teslaAccess;
        String api=key;
        Map<String,Availability.Reading> recent=new HashMap<>();
        for(Stop s:stations)if(s.status!=null)recent.put(s.coords(),s.status);
        for(Stop s:visits)if(s.status!=null)recent.put(s.coords(),s.status);
        editing=true;publish();
        io.execute(()->{
            try{
                // Start with only the driver's choices, freeing automatic stops for replacement.
                List<Stop> onward=parked?fixed.subList(1,fixed.size()):fixed;
                Road base=Network.routeVia(start,end,onward,terminal,chosen);
                if(parked)base.checkpoints.add(0,0d);
                for(int i=0;i<fixed.size();i++)fixed.get(i).plannedAt=base.checkpoints.get(i);
                try{base.guide.heights=Network.elevation(base);}catch(Exception ignored){}
                List<Stop> found=lookUpSites(base,0,start,saved,accessFor(directory));
                List<Stop> check=new ArrayList<>(fixed);check.addAll(ahead(found,0));
                Map<Stop,Availability.Reading> updates=readAvailability(check,api);
                for(Stop s:check){
                    Availability.Reading value=updates.get(s);
                    if(value==null)value=recent.get(s.coords());
                    if(value!=null&&value.valid(System.currentTimeMillis()))s.status=value;
                }
                ui.post(()->{
                    if(closed||!editing||!token.equals(editToken))return;
                    if(!canEdit(trip,version)||!firstId.equals(choice)||startSite!=selectedStart()||
                            parked!=(waitingAtCharger||startSite!=null)||!avoid.equals(skipped)){
                        rejectEdit("Trip changed during recalculation.");return;
                    }
                    Match position=base.fromStart(here);
                    if(position.away>.1){rejectEdit("Location changed. Try again.");return;}
                    base.guide.curve=trim.curve;
                    Itinerary trial=new Itinerary(base.guide,position.along,cruise,modelFactor,energy,System.currentTimeMillis());
                    trial.stars=stars;trial.minimum=minimum;trial.preferred=preferred;trial.atCharger=parked;
                    trial.suggest(found,avoid,fixed,keep);
                    if(!trial.possible){rejectEdit("No complete plan with your reserve and chosen stops.");return;}
                    routeProposal(trip,version,token,startSite,parked,keep,trial.selected,0,0);
                });
            }catch(Exception failed){
                ui.post(()->{if(!closed&&editing&&token.equals(editToken))rejectEdit("Couldn’t refresh the route and chargers.");});
            }
        });
    }
    // Confirm exactly the ordered alternatives the projection showed, then route
    // and recheck every leg and reserve before changing the current itinerary.
    void applySuggested(String trip,int version,String ids,String token){
        if(editing||closed||!tripId.equals(trip))return;
        editToken=token;editError="";
        StringJoiner shown=new StringJoiner("|");
        for(Stop s:suggestions)shown.add(s.coords());
        if(!canEdit(trip,version)||searching||!visits.isEmpty()||ids.isEmpty()||!shown.toString().equals(ids)||
            selectedStart()!=null||suggestions.get(0).startOnly){rejectEdit("Suggested stops changed.");return;}
        routeProposal(trip,version,token,null,false,new HashSet<>(pinned),new ArrayList<>(suggestions),0,0);
    }
    void planStop(String trip,int version,String id,boolean remove,String token){
        planStop(trip,version,id,remove,token,null,-1);
    }
    void planStop(String trip,int version,String id,boolean remove,String token,String replace,int later){
        planStop(trip,version,id,remove,token,replace,later,0);
    }
    void planStop(String trip,int version,String id,boolean remove,String token,String replace,int later,int slower){
        if(closed || !tripId.equals(trip))return;
        if(editing)cancelEdit(editToken);
        editToken=token;editError="";
        if(!canEdit(trip,version)){rejectEdit("Wait for a current route and battery reading.");return;}
        Stop startSite=selectedStart();
        boolean parked=waitingAtCharger || startSite!=null;
        if(parked && (startSite!=null?startSite:nextStop()).coords().equals(id)){rejectEdit("Already at this charger.");return;}
        Set<String> keep=new HashSet<>(pinned),avoid=new HashSet<>(skipped);
        if(replace!=null){
            int index=later>=0?later:parked?1:0;
            String old=visits.size()>index?visits.get(index).coords():"";
            if((reviewing&&visits.isEmpty()) || !replace.equals(old)){rejectEdit("Next stop changed. Choose again.");return;}
        }else if(!firstId.isEmpty())keep.add(firstId);
        if(remove){
            if(visits.stream().noneMatch(s->s.coords().equals(id))){rejectEdit("Stop no longer on route.");return;}
            keep.remove(id);avoid.add(id);
        }else keep.add(id);
        boolean picking=replace!=null && later<0 && !reviewing;
        long topUp=picking && !parked && stoppedFix()?chargeDetection.session(now()):0;
        if(slower!=0 && (!picking || slower>=targetMph || (slower!=60 && slower!=50) || !parked && topUp==0)){
            rejectEdit("Charging or speed setting changed.");return;
        }
        double pace=slower>0?slower*Guide.KM:cruise;
        Itinerary trial=new Itinerary(road.guide,progress,pace,modelFactor,energy,System.currentTimeMillis());
        trial.stars=stars;trial.minimum=minimum;trial.preferred=preferred;trial.atCharger=parked;
        trial.firstId=firstId;
        trial.startSite=startSite;
        if(later>=0){
            trial.replaceLater(later,id,stations,avoid,visits,keep);
            if(!trial.possible){rejectEdit("This replacement would change earlier stops or miss a reserve. Choose a different site.");return;}
        }else if(replace!=null){
            if(topUp>0)trial.chooseFromCharge(here,id,stations,avoid,visits,keep);
            else trial.chooseNext(id,stations,avoid,visits,keep);
            if(!trial.possible){rejectEdit("Can’t reach this stop first and keep your reserve and later chosen stops. Try a closer charger.");return;}
        }else trial.suggest(stations,avoid,visits,keep);
        if(!trial.possible){rejectEdit("No complete plan with your reserve and chosen stops.");return;}
        routeProposal(trip,version,token,startSite,parked||topUp>0,keep,trial.selected,topUp,slower);
    }
    void routeProposal(String trip,int version,String token,Stop startSite,boolean parked,Set<String> keep,List<Stop> proposed,long topUp,int slower){
        String originalFirst=firstId;
        int oldMph=targetMph;
        List<Stop> onward=parked?proposed.subList(1,proposed.size()):proposed;
        Point start=here,end=dest;
        double startProgress=progress;
        boolean terminal=needsTerminal();
        Road chosen=road.aheadShape(progress)!=null?road:null;
        editing=true;publish();
        io.execute(()->{
            try{
                Road candidate=Network.routeVia(start,end,onward,terminal,chosen);
                if(parked)candidate.checkpoints.add(0,0d);
                JSONArray line=candidate.mapLine(0);
                try{candidate.guide.heights=Network.elevation(candidate);}catch(Exception ignored){}
                ui.post(()->{
                    if(closed || !editing || !token.equals(editToken))return;
                    if(!canEdit(trip,version) || !firstId.equals(originalFirst) || startSite!=selectedStart() ||
                       oldMph!=targetMph || (topUp>0 && (waitingAtCharger || topUp!=chargeDetection.session(now()) || lastSpeed>=1)) ||
                       parked!=(waitingAtCharger || startSite!=null || topUp>0)){
                        rejectEdit("Trip changed. Check the latest route.");return;
                    }
                    // The car may have advanced during routing and elevation lookups.
                    Match position=candidate.fromStart(here);
                    if(position.away>.1 || (!parked && !proposed.isEmpty() && position.along>candidate.checkpoints.get(0))){
                        rejectEdit("The car passed this turn or stop. Choose a stop ahead.");return;
                    }
                    try{
                        if(road.guide.heights!=null && candidate.guide.heights==null){
                            rejectEdit("Couldn’t check elevation. Try again.");return;
                        }
                        if(road.guide.weather!=null){
                            Conditions.Sample[] samples=road.guide.weather.samples.clone();
                            for(int i=0;i<samples.length;i++){
                                Conditions.Sample s=samples[i];
                                samples[i]=new Conditions.Sample(s.mile-startProgress,s.temp,s.rain,s.wind,s.from);
                            }
                            candidate.guide.weather=new Conditions(samples);
                        }
                        candidate.guide.curve=trim.curve;
                        Itinerary check=new Itinerary(candidate.guide,position.along,slower>0?slower*Guide.KM:cruise,modelFactor,energy,System.currentTimeMillis());
                        check.atCharger=parked;check.tariffs=tariffs;
                        check.report(proposed,candidate.checkpoints);
                        if(!check.possible){rejectEdit("The new route fails a reserve or availability check.");return;}
                    }catch(Exception invalid){rejectEdit("Couldn’t verify the new legs.");return;}
                    clearChoices();editing=false;generation++;firstId="";spoken="";speech.stop();
                    pinned.clear();pinned.addAll(keep);
                    visits.clear();visits.addAll(proposed);suggestions=Collections.emptyList();
                    if(slower>0)setPace(slower);
                    waitingAtCharger=parked;
                    if(topUp>0 && targetKey.equals(tripId+"|power|"+topUp))targetKey=currentChargeKey(now());
                    if(!reviewing && (google||external)){google=true;external=false;mapsPending=true;}
                    checking=fetchingTraffic=routeFailed=false;traffic=null;trafficStatus="";
                    installRoad(candidate,line);scan();publish();
                });
            }catch(Exception unavailable){
                ui.post(()->{if(!closed && editing && token.equals(editToken))rejectEdit("Couldn’t get a new route. Try again.");});
            }
        });
    }
    // Request prices only for proposed or confirmed stops, off the GPS thread.
    void priceStops(List<Stop> path){
        Tariffs book=tariffs;
        if(!book.refresh || path.isEmpty())return;
        long stamp=System.currentTimeMillis();
        for(Stop site:path){
            String id=site.coords();
            if(stamp-book.attempts.getOrDefault(id,0L)<Tariffs.HOUR)continue;
            book.attempts.put(id,stamp);
            if("Manual".equals(book.forSite(site).source))continue;
            io.execute(()->{
                try{
                    String url=book.url(site);
                    if(url.isEmpty())return;
                    double price=Tariffs.parse(url,Network.read(url,null),site);
                    if(!(price>0 && price<=3))return;
                    Tariffs.Rate quote=new Tariffs.Rate(site.frenchSite?"EUR":"GBP",price,site.network(),System.currentTimeMillis());
                    ui.post(()->{
                        if(closed || tariffs!=book)return;
                        book.published.put(id,quote);publish();
                    });
                }catch(Exception unavailable){ /* Keep the labelled fallback estimate. */ }
            });
        }
    }
    final List<RouteChoices> choices=new ArrayList<>();
    boolean comparing,preferMajor,majorPending,routeReview;
    String comparisonNote="";
    volatile int comparisonId;
    void clearChoices(){
        comparisonId++;choices.clear();comparing=false;comparisonNote="";
    }
    boolean canCompare(){
        return reviewing && routeReview && !closed && visits.isEmpty() && firstId.isEmpty() && !editing && !routing && !stale
            && road!=null && here!=null && now()-lastFix<8000;
    }
    void compareRoads(String version){
        if(!canCompare() || comparing || !version.equals(tripId+"|"+generation))return;
        clearChoices();comparing=true;
        final int id=comparisonId;
        final Road base=road;final Point start=here,end=dest;
        final String api=key;final double origin=progress;
        boolean terminal=needsTerminal(),weather=forecasts;
        final Set<String> saved=new HashSet<>(stars);
        Future<TeslaAccess> directory=teslaAccess;
        io.execute(()->{
            try{
                List<Road> options=RouteChoices.find(base,start,end,terminal);
                if(options.isEmpty()){
                    finishComparison(id,"Only one distinct route found.");return;
                }
                List<RouteChoices> list=new ArrayList<>();
                list.add(new RouteChoices(base,null));
                for(Road r:options)list.add(new RouteChoices(r,null));
                ui.post(()->{
                    if(closed || id!=comparisonId)return;
                    choices.addAll(list);publish();
                });
                for(int i=1;i<list.size();i++){
                    if(id!=comparisonId || closed)return;
                    RouteChoices item=list.get(i);
                    Road r=item.road;
                    try{r.guide.heights=Network.elevation(r);}catch(Exception ignored){}
                    if(weather)try{r.guide.weather=Conditions.fetch(r,0);}catch(Exception ignored){}
                    List<Stop> found=null;
                    try{found=lookUpSites(r,0,start,saved,accessFor(directory));}catch(Exception ignored){}
                    final List<Stop> checked=found;
                    ui.post(()->{
                        if(closed || id!=comparisonId)return;
                        item.sites=checked;item.failed=checked==null;publish();
                    });
                }
                if(!api.isEmpty() && id==comparisonId)try{
                    List<Road> roads=new ArrayList<>();
                    for(RouteChoices choice:list)roads.add(choice.road);
                    double[] positions=new double[roads.size()];positions[0]=origin;
                    JSONObject data=Traffic.area(roads,positions,start,api,trafficMeter);
                    List<Traffic> reports=new ArrayList<>();
                    for(int i=0;i<roads.size();i++)reports.add(Traffic.parse(data,roads.get(i),positions[i]));
                    long stamp=now();
                    ui.post(()->{
                        if(closed || id!=comparisonId)return;
                        for(int i=0;i<list.size();i++){
                            list.get(i).traffic=reports.get(i);list.get(i).checkedAt=stamp;
                        }
                        traffic=reports.get(0);trafficAt=trafficRequest=stamp;trafficStatus="";
                    });
                }catch(Exception unavailable){ /* All cards fall back to traffic-free estimates. */ }
                finishComparison(id,"");
            }catch(Exception e){finishComparison(id,"Couldn’t check other routes. Your current route is unchanged.");}
        });
    }
    void finishComparison(int id,String note){
        ui.post(()->{
            if(closed || id!=comparisonId)return;
            comparing=false;comparisonNote=note;
            if(majorPending){
                majorPending=false;
                if(note.isEmpty() && !choices.isEmpty() && canCompare() && !searching && energy.known()){
                    try{
                        Itinerary current=new Itinerary(road.guide,progress,cruise,modelFactor,energy,System.currentTimeMillis());
                        current.stars=stars;current.minimum=minimum;current.preferred=preferred;current.tariffs=tariffs;
                        JSONArray rows=compareReport(current);
                        int best=RouteChoices.preferredIndex(rows);
                        if(best>=0 && choices.get(best).road!=road){
                            useRoad(tripId+"|"+generation+"|"+best);
                            return;
                        }
                    }catch(Exception unavailable){
                        comparisonNote="Couldn’t select a major-road route. Check the alternatives.";
                    }
                }
            }
            publish();
        });
    }
    void useRoad(String request){
        if(!canCompare() || comparing || searching || loadingTerrain)return;
        for(int i=0;i<choices.size();i++){
            if(!request.equals(tripId+"|"+generation+"|"+i))continue;
            RouteChoices choice=choices.get(i);
            if(choice.road==road || choice.sites==null)return;
            if(choice.road.fromStart(here).away>.1){
                clearChoices();comparisonNote="Start location changed. Check the routes again.";publish();return;
            }
            JSONArray nextLine;
            try{nextLine=choice.road.mapLine(0);}catch(JSONException invalid){return;}
            generation++;cancelEdit(editToken);
            suggestions=Collections.emptyList();spoken="";speech.stop();
            checking=fetchingTraffic=searching=routeFailed=false;traffic=null;trafficStatus="";
            if(choice.traffic!=null && now()-choice.checkedAt<Traffic.EXPIRE){
                traffic=choice.traffic;trafficAt=choice.checkedAt;
            }
            installRoad(choice.road,nextLine);
            stations=choice.sites;chargeStatus="";lastScan=now();scannedAt=progress;directoryChanged=true;
            refreshAvailability();publish();return;
        }
    }
    JSONArray compareReport(Itinerary current)throws Exception{
        JSONArray rows=new JSONArray();
        long stamp=now();
        for(RouteChoices choice:choices){
            if(choice.road==road)choice.sites=stations;
            boolean active=choice.road==road;
            Match match=active?null:choice.road.fromStart(here);
            double at=active?progress:match.along;
            JSONObject row=!active && match.away>.1
                ?choice.preview(at,cruise,false).put("failed",true)
                :choice.summary(current,energy,skipped,active,at);
            if(choice.traffic!=null && stamp-choice.checkedAt<Traffic.EXPIRE){
                int delay=choice.traffic.snapshot(at,stamp-choice.checkedAt).getInt("delay");
                row.put("delay",delay).put("uncertain",choice.traffic.uncertain(at));
                if(row.has("total"))row.put("total",row.getDouble("total")+delay);
            }
            rows.put(row);
        }
        if(preferMajor && !comparing){
            int best=RouteChoices.preferredIndex(rows);
            if(best>=0)rows.getJSONObject(best).put("majorPick",true);
        }
        return rows;
    }
    TeslaAccess accessFor(Future<TeslaAccess> directory){
        try{
            TeslaAccess ready=directory.get(2,TimeUnit.SECONDS);
            return ready.current(System.currentTimeMillis())?ready:
                TeslaAccess.cached(getSharedPreferences("tesla-access",MODE_PRIVATE));
        }
        catch(Exception unavailable){
            android.content.SharedPreferences cache=getSharedPreferences("tesla-access",MODE_PRIVATE);
            return TeslaAccess.cached(cache);
        }
    }
    List<Stop> lookUpSites(Road r,double at,Point origin,Set<String> saved,TeslaAccess access)throws Exception{
        return lookUpSites(r,at,origin,saved,access,null,Double.NaN);
    }
    List<Stop> lookUpSites(Road r,double at,Point origin,Set<String> saved,TeslaAccess access,List<Stop> wider,double endOfLeg)throws Exception{
        OperatorDirectory operators=new OperatorDirectory(getSharedPreferences("operators",MODE_PRIVATE));
        try(java.io.InputStream in=AutoPack.ccs(this,operators.merge("ccs",getAssets().open("ccs.jsonl")));
            java.io.InputStream fr=operators.merge("fr",getAssets().open("fr.jsonl"));
            java.io.InputStream tesla=access.rows()){
            List<Stop> result=Network.stations(r,at,origin,in,fr,tesla,access,saved,wider,endOfLeg);
            if(brands!=null)for(Stop s:result)brands.apply(s,r.guide);
            return result;
        }
    }
    // Reserve the outer band for a manual search. Changing the list filter
    // never replaces the normal search or discards an already verified site.
    List<Stop> outerSites;
    boolean expandSites,outerBusy,outerDone,outerFailed,wideBusy;
    void searchFarther(String trip,int version,boolean enabled){
        if(closed || !tripId.equals(trip) || version!=generation || road==null)return;
        expandSites=enabled;
        if(enabled && !searching && !wideBusy){
            if(outerSites==null)scan();
            else checkOuter();
        }
        publish();
    }
    double departureForSearch(){
        String key=currentChargeKey(now());
        if(reviewing || key.isEmpty())return energy.soc;
        int target=targetKey.equals(key)&&stopTarget>0?stopTarget:energy.preferredTarget;
        return Math.max(energy.soc,target);
    }
    void checkOuter(){
        if(!expandSites || outerSites==null || outerBusy || outerDone)return;
        outerFailed=false;
        if(outerSites.isEmpty()){outerDone=true;return;}
        outerBusy=true;
        int token=generation;
        Road r=road;
        double at=progress;
        List<Stop> pool=outerSites;
        Itinerary leg=new Itinerary(new Guide(r.guide),at,cruise,modelFactor,energy,System.currentTimeMillis());
        double departure=departureForSearch();
        Set<String> saved=new HashSet<>(stars);
        io.execute(()->{
            List<Stop> additions=new ArrayList<>();
            try{
                List<Stop> ahead=new ArrayList<>();
                for(Stop s:pool)if(s.along>at+.05)ahead.add(s);
                additions.addAll(Network.localDetours(r,at,Network.widerBatch(ahead,at,saved,leg.searchMile(departure))));
                if(brands!=null)for(Stop s:additions)brands.apply(s,r.guide);
            }catch(Exception unavailable){
                ui.post(()->{
                    if(closed || generation!=token || outerSites!=pool)return;
                    outerBusy=false;outerFailed=true;publish();
                });
                return;
            }
            ui.post(()->{
                if(closed || generation!=token || outerSites!=pool)return;
                outerBusy=false;outerDone=true;
                if(!additions.isEmpty()){
                    List<Stop> combined=new ArrayList<>(stations);
                    combined.addAll(additions);stations=combined;
                    refreshAvailability();
                }
                publish();
            });
        });
    }
    boolean directoryChanged;
    void scan(){
        directoryChanged=false;
        int token=generation;
        searching=true;lastScan=now();scannedAt=progress;chargeStatus="Checking CCS stops…";
        final Road r=road;final double at=progress;final Point origin=here;
        Itinerary leg=new Itinerary(new Guide(r.guide),at,cruise,modelFactor,energy,System.currentTimeMillis());
        double departure=departureForSearch();
        final Set<String> saved=new HashSet<>(stars);
        final Future<TeslaAccess> directory=teslaAccess;
        io.execute(()->{
            try{
                TeslaAccess access=accessFor(directory);
                final long checkedAt=access.checked;
                List<Stop> wider=new ArrayList<>();
                double endOfLeg=leg.searchMile(departure);
                List<Stop> result=lookUpSites(r,at,origin,saved,access,wider,endOfLeg);
                List<Stop> outer=Network.takeOuter(wider);
                ui.post(()->{
                    if(closed || token!=generation)return;
                    for(Stop candidate:result)for(Stop old:stations)if(old.coords().equals(candidate.coords())&&old.brand.equals(candidate.brand))candidate.status=old.status;
                    outerSites=outer;outerBusy=outerDone=outerFailed=false;wideBusy=!wider.isEmpty();
                    if(!wideBusy)checkOuter();
                    teslaChecked=checkedAt;searching=false;stations=result;chargeStatus="";publish();
                    if(wider.isEmpty())refreshAvailability();
                    else io.execute(()->{
                        List<Stop> additions=new ArrayList<>();
                        try{
                            additions.addAll(Network.localDetours(r,at,Network.widerBatch(wider,at,saved,endOfLeg)));
                            if(brands!=null)for(Stop s:additions)brands.apply(s,r.guide);
                        }catch(Exception ignored){ /* Keep close sites when the wider lookup fails. */ }
                        ui.post(()->{
                            if(closed || token!=generation || stations!=result)return;
                            // Use a copy so reverse-access checks can finish on the original list.
                            if(!additions.isEmpty()){
                                List<Stop> combined=new ArrayList<>(result);
                                combined.addAll(additions);stations=combined;
                            }
                            wideBusy=false;checkOuter();publish();
                            refreshAvailability();
                        });
                    });
                    io.execute(()->{
                        try{
                            Map<Stop,String> checked=Network.opposite(r,result);
                            ui.post(()->{
                                if(closed || generation!=token || road!=r || checked.isEmpty())return;
                                for(Map.Entry<Stop,String> item:checked.entrySet()){
                                    item.getKey().access=item.getValue();
                                    for(Stop s:visits)if(s.coords().equals(item.getKey().coords()))s.access=item.getValue();
                                }
                                publish();
                            });
                        }catch(Exception ignored){ /* An unknown reverse approach is not a road closure. */ }
                    });
                });
            }catch(Exception e){ui.post(()->{
                if(closed || token!=generation)return;
                searching=false;chargeStatus=stations.isEmpty()?"Station lookup failed · retry":"Earlier results · retry";publish();
            });}
        });
    }
    Notification notice(String title,String message){
        int flags=PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT;
        return new Notification.Builder(this,"trip").setSmallIcon(R.drawable.mark).setContentTitle(title)
            .setContentText(message).setStyle(new Notification.BigTextStyle().bigText(message))
            .setOnlyAlertOnce(true).setOngoing(true).setShowWhen(false)
            .setContentIntent(PendingIntent.getActivity(this,0,new Intent(this,Main.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP|Intent.FLAG_ACTIVITY_CLEAR_TOP),flags))
            .addAction(new Notification.Action.Builder(null,"End trip",PendingIntent.getService(this,1,new Intent(this,Drive.class).setAction("stop"),flags)).build()).build();
    }
    String distanceText(double mi){return (int)Math.round(mi*(metric?Guide.KM:1))+(metric?" km":" mi");}
    void publish(){
        if(closed || energy==null)return;
        try{
            boolean lost=here==null || now()-lastFix>=8000;
            boolean valid=!lost && !stale && !routing && road!=null;
            String status=lost?"Waiting for precise GPS":stale && routeStatus.isEmpty()?"Off route · recalculating":routeStatus;
            if(shuttle && routeFailed)status="LeShuttle route unavailable · check the destination or retry";
            if(!gps.isProviderEnabled(LocationManager.GPS_PROVIDER))status="Turn on phone location";
            if(!status.isEmpty())valid=false;
            if(valid && detailedThrough<road.miles && progress+4>=detailedThrough){
                shape=road.mapLine(progress);
                detailedThrough=progress+Road.DETAIL_MILES;
            }
            energy.refreshReserve();pendingChoice=null;shownDiversion="";
            double left=road==null?0:Math.max(0,road.miles-progress);
            if(!fresh()&&energy.known())dropLevel();
            boolean knownBattery=energy.known();
            double outside=exterior();
            double appliedAir=knownBattery&&valid&&fresh()&&now()-lastFix<8000?outside:Double.NaN;
            trim.curve=new Trim.Curve(trim,airProfile,appliedAir,progress);
            if(road!=null)road.guide.curve=trim.curve;
            // Find roads alongside the initial charger and terrain lookup. Only automatic
            // major-road selection needs the complete energy estimate before comparison.
            if(routeReview && !comparing && choices.isEmpty() && comparisonNote.isEmpty() && valid
                    && (!majorPending || knownBattery && !searching && !loadingTerrain) && canCompare()){
                compareRoads(tripId+"|"+generation);
            }
            String source=ble=autoSimulation?"Android Auto simulation":HeadUnitFeed.status(this);
            JSONObject out=new JSONObject().put("name",name).put("lat",dest.lat).put("lon",dest.lon)
              .put("nominal",energy.nominal).put("soh",energy.soh).put("preferredTarget",energy.preferredTarget).put("targetMph",targetMph)
              .put("tripId",tripId).put("external",external).put("legShared",legShared()).put("legSelected",legSelected())
              .put("hasAdapter",false).put("headUnit",!autoSimulation).put("simulation",autoSimulation).put("obdPaused",false)
              .put("batteryKnown",knownBattery).put("soc",knownBattery?(Object)energy.soc:JSONObject.NULL).put("efficiency",energy.efficiency).put("capacity",energy.capacity).put("maxChargeKw",energy.maxChargeKw).put("reserve",energy.reserve)
              .put("ble",ble).put("source",source).put("live",fresh()).put("status",status).put("valid",valid).put("positionFresh",!lost && now()-lastFix<8000)
              .put("miles",left).put("progress",progress).put("minutes",road==null?0:road.guide.eta(progress,cruise))
              .put("routeVersion",generation).put("teslaChecked",teslaChecked).put("chargeStatus",chargeStatus).put("skipped",skipped.size());
            out.put("preferMajor",preferMajor).put("majorPending",majorPending).put("routeReview",routeReview);
            if(routeReview){
                out.put("comparing",comparing).put("comparisonNote",comparisonNote);
                if(valid && !knownBattery && !choices.isEmpty()){
                    JSONArray previews=new JSONArray();
                    for(RouteChoices c:choices)previews.put(c.preview(c.road==road?progress:0,cruise,c.road==road).put("pending",true));
                    out.put("roads",previews);
                }
            }
            out.put("siteRadius",SITE_RADIUS).put("maxDetour",MAX_DETOUR)
               .put("wideBusy",wideBusy).put("outerBusy",outerBusy).put("outerFailed",outerFailed)
               .put("expandedSearch",expandSites);
            if(valid&&!favouriteLocations.isEmpty())out.put("outsideRoute",outsideCorridor(favouriteLocations,progress));
            out.put("destinationPct",energy.destinationPct).put("destinationReserve",energy.destination())
               .put("readingAt",gotReading?lastReading:-1).put("readingAge",gotReading?(now()-lastReading)/1000:-1).put("adjustments",log.adjustments).put("effective",modelFactor).put("keepLog",log.enabled)
               .put("spokenAlerts",spokenAlerts).put("forecasts",forecasts);
            out.put("reserveUnit",energy.reserveUnit).put("reserveAmount",energy.reserveAmount);
            if(liveCar!=null&&liveCar.live(now())){
                if(liveCar.linkMinutes(now())>0)out.put("linkMinutes",liveCar.linkMinutes(now()));
                if(Double.isFinite(liveCar.outside))out.put("outsideTemp",liveCar.outside);
                if(Double.isFinite(liveCar.rangeKm))out.put("bmwRangeKm",liveCar.rangeKm);
                if(liveCar.spread(now()))out.put("deltaMv",liveCar.delta);
            }
            if(liveCar!=null&&liveCar.thermal(now())&&packTemperature!=null && packTemperature.fresh(now()))out.put("packTemp",packTemperature.json());
            if(liveCar!=null&&liveCar.power(now())&&lastPower>0 && now()-lastPower<ChargeDetection.POWER_MS){
                double rolling=drivingAverage.whPerKm(now());
                if(Double.isFinite(rolling))out.put("rollingWhKm",rolling);
                out.put("projection",batteryProjection.snapshot(now()));
                out.put("powerLive",true).put("kw",volts*amps/1000).put("volts",volts).put("amps",amps);
            }
            if(fresh() && chargeRate.kw>0 && stoppedFix())out.put("chargeRate",chargeRate.kw);
            Stop waypoint=nextStop();
            if(waypoint!=null)out.put("via",waypoint.brand.isEmpty()?waypoint.name:waypoint.network()).put("viaMiles",Math.max(0,waypoint.plannedAt-progress));
            out.put("profile",profile).put("initialEfficiency",initialEfficiency).put("recent",trim.recent)
               .put("learnedAt",trim.learnedAt).put("trimResumed",trim.resumed).put("partialCoverage",trim.partialCoverage)
               .put("airModel",airProfile.view(outside,now()-lastFix<4000?lastSpeed*3.6:Double.NaN,
                   Double.isFinite(appliedAir)?trim.curve:null))
               .put("speedBands",trim.bands()).put("baseline",trim.baseline).put("learnedMiles",trim.learnedMiles).put("shortMiles",trim.shortMiles)
               .put("chargingNow",waitingAtCharger).put("trafficEnabled",!key.isEmpty());
            long age=now()-trafficAt;
            if(valid && traffic!=null && age<Traffic.EXPIRE){
                JSONObject report=traffic.snapshot(progress,age);
                out.put("traffic",report).put("minutes",out.getDouble("minutes")+report.optDouble("delay",0));
            }
            JSONObject usage=key.isEmpty()?null:trafficMeter.status();
            if(usage!=null){
                out.put("trafficUsage",usage);
                if(valid && !reviewing)out.put("pollMinutes",pollMinutes(usage.optInt("used"),out.optJSONObject("traffic")));
            }
            out.put("trafficStatus",usage==null?"Traffic key needed":usage.optBoolean("paused")?TrafficMeter.PAUSED:!valid?"Waiting for route":
                !trafficStatus.isEmpty()?trafficStatus:traffic==null?"Checking traffic…":age>=Traffic.EXPIRE?"Traffic data expired":"");
            if(here!=null)out.put("here",new JSONArray().put(here.lon).put(here.lat));
            speedDisplay(out,valid);
            out.put("metric",metric).put("efficiencyUnit",efficiencyUnit).put("muted",muted).put("voiceReady",ready).put("speed",lastSpeed*3.6);
            JSONArray stops=new JSONArray();
            String title=name+" · "+status,body=source+" · "+ble;
            if(booking!=null)out.put("booking",booking);
            boolean approaching=valid && shuttle && road.checkInAt>=progress && !road.guide.onTransport(progress);
            if(approaching)out.put("crossing",Crossing.forecast(booking,!Guide.france(dest),System.currentTimeMillis(),Double.NaN));
            if(!knownBattery){
                if(valid)guidance(out,road.guide);
                title=valid?out.optString("turn")+" · "+distanceText(left)+" to go":title;
                body=ble+" · Range pending";
                if(valid)for(Stop s:ahead(stations,progress)){
                    if(skipped.contains(s.coords()) || planned(s))continue;
                    stops.put(Availability.describe(s,System.currentTimeMillis()).put("id",s.coords()).put("name",s.name).put("brand",s.network()).put("logo",s.logo).put("teslaSite",s.teslaSite).put("service",s.service).put("motorwayService",s.motorwayService).put("access",s.access)
                        .put("lat",s.lat).put("lon",s.lon).put("power",s.power)
                        .put("distance",s.distance-progress).put("extra",s.extra).put("offset",s.offset).put("detourMinutes",Math.ceil(s.delay())));
                }
            }else if(valid){
                Guide g=road.guide;
                guidance(out,g);
                if(g.crosses)out.put("crossingMiles",g.carriedMiles(progress,road.miles)).put("aboard",g.onTransport(progress));
                if(g.weather!=null){
                    Conditions.Sample sample=g.weather.near(progress);
                    double difference=g.flat(progress,road.miles,cruise,modelFactor)-g.flat(progress,road.miles,cruise,modelFactor,false);
                    out.put("conditions",new JSONObject().put("difference",difference).put("temp",sample.temp).put("wind",sample.wind).put("rain",sample.rain).put("age",(now()-weatherAt)/60000));
                }
                Guide.Forecast forecast=new Guide.Forecast(energy.soc,energy.capacity);
                Guide.Leg direct=g.leg(progress,road.miles,cruise,modelFactor,forecast);
                double arrival=direct.arrival(energy.soc,energy.capacity);
                double draw=(energy.soc-arrival)*energy.capacity/100;
                long stamp=System.currentTimeMillis();
                Itinerary trip=new Itinerary(g,progress,cruise,modelFactor,Crossing.currentStops(energy,road.checkInAt,waypoint),stamp);
                trip.withCheckIn(direct,progress,road.miles,0);
                double requiredPct=direct.need(energy.destination(),energy.reserve,energy.capacity);
                out.put("requiredPct",requiredPct);
                if(reviewing && g.heights!=null){
                    double to=Math.min(road.miles,progress+8);
                    double[] profile=g.terrain(progress,to);
                    if(profile[1]-profile[0]>=100){
                        Guide.Leg descent=g.leg(progress,to,cruise,modelFactor);
                        out.put("downhill",new JSONObject().put("miles",to-progress)
                            .put("drop",Math.round(profile[1]-profile[0]))
                            .put("arrival",descent.arrival(energy.soc,energy.capacity))
                            .put("limited",energy.soc-descent.low*100/energy.capacity>100));
                    }
                }
                double remaining=arrival*energy.full()/100;
                double[] terrain=g.terrain(progress,road.miles);
                int ceiling=g.ceiling(progress,waypoint==null?road.miles:Math.max(progress,waypoint.plannedAt),energy.capacity*(energy.soc-(waypoint==null?energy.destination():energy.reserve))/100,energy.capacity*(100-(waypoint==null?energy.destination():energy.reserve))/100,modelFactor,inFrance);
                if(ceiling>0 && inFrance!=metric)ceiling=(int)Math.floor(ceiling*(metric?Guide.KM:1/Guide.KM));
                out.put("pace",(int)Math.round(cruise/(metric?1:Guide.KM)));
                out.put("arrival",arrival).put("ceiling",ceiling).put("terrain",g.heights!=null)
                    .put("ascent",Math.round(terrain[0])).put("descent",Math.round(terrain[1])).put("use",draw);
                String first="";
                prepareItinerary(trip,requiredPct);
                trip.forecast=forecast;
                JSONObject summary=trip.report(visits);
                out.put("energyAhead",forecast.points());
                trip.nextArrival(summary,out.has("traffic")?traffic:null);
                if(approaching && booking!=null && !editing && !loadingTerrain && (!visits.isEmpty()||!searching)){
                    out.put("crossing",Crossing.prediction(booking,!Guide.france(dest),trip,summary,out.has("traffic")?traffic:null));
                }
                suggestions=trip.possible?trip.selected:Collections.emptyList();
                out.put("plan",summary);
                if(routeReview && !choices.isEmpty())out.put("roads",compareReport(trip));
                priceStops(visits.isEmpty()?suggestions:visits);
                if(reviewing && !routeReview && visits.isEmpty() && !searching && !loadingTerrain){
                    double delay=out.has("traffic")?out.getJSONObject("traffic").optDouble("delay",0):0;
                    out.put("speeds",Speeds.compare(trip,summary,energy,stations,skipped,delay,targetMph));
                }
                if(waitingAtCharger && waypoint!=null){
                    JSONObject leg=summary.getJSONArray("rows").getJSONObject(0);
                    int target=leg.getInt("target");
                    out.put("turn",leg.getBoolean("tooFar")?"Next leg too far":energy.soc>=target?(fresh()?"Charge target reached":"Verify "+target+"% on dash"):"Charge to "+target+"%").put("metres",0).put("kind","charging stop");
                }
                boolean choosing=reviewing && visits.isEmpty();
                JSONArray extraChoices=new JSONArray();
                out.put("firstDetours",extraChoices);
                for(Stop s:choosing?firstChoices(stations,progress,parkedPosition()):firstChoices(stations,progress)){
                    if(skipped.contains(s.coords()) || planned(s))continue;
                    Tariffs.Rate budget=tariffs.forSite(s);
                    double distance=s.startOnly?0:s.distance-progress;
                    Guide.Leg approach=trip.leg(progress,s.along,0,s.extraIn());
                    double directPct=approach.arrival(energy.soc,energy.capacity);
                    double pct=directPct;
                    boolean onwardSafe=true;
                    boolean reachableWithStops=energy.soc>=trip.needed(approach,energy.reserve);
                    JSONArray rows=summary.getJSONArray("rows");
                    for(int k=0;k<visits.size();k++){
                        Stop prev=visits.get(k);
                        if(prev.plannedAt>=s.along)break;
                        JSONObject leg=rows.getJSONObject(k);
                        if(!leg.getBoolean("safe"))onwardSafe=false;
                        Guide.Leg branch=trip.leg(Math.max(progress,prev.plannedAt),s.along,0,s.extraIn());
                        double departure=Math.max(leg.getDouble("arrival"),leg.getDouble("target"));
                        pct=branch.arrival(departure,energy.capacity);
                        reachableWithStops=onwardSafe && departure>=trip.needed(branch,energy.reserve);
                    }
                    if(!onwardSafe)pct=-1;
                    int target=(int)Math.ceil(trip.needed(trip.leg(s.along,road.miles,s.extraOut(),0),energy.destination()));
                    JSONObject siteInfo=Availability.describe(s,stamp);
                    int free=siteInfo.getInt("free");
                    boolean manualOnly=s.startOnly || s.wider || s.extra>MAX_DETOUR;
                    double need=trip.needed(approach,energy.reserve);
                    if(!reviewing && lastSpeed<1 && (waitingAtCharger || chargeDetection.session(now())>0) &&
                            need>95 && need<=130 && free!=0 && !s.startOnly){
                        // Test only marginal legs, and only offer speeds allowed by the trip settings.
                        for(int slower=targetMph>60?60:50;slower<targetMph && slower>=50;slower-=10){
                            double reduced=trip.neededAt(s,slower);
                            if(reduced<=100 && reduced<need){
                                siteInfo.put("slowerMph",slower).put("slowerPct",Math.ceil(reduced));break;
                            }
                        }
                    }
                    (manualOnly?extraChoices:stops).put(siteInfo.put("id",s.coords()).put("name",s.name).put("lon",s.lon).put("lat",s.lat).put("arrival",pct)
                        .put("atStart",s.startOnly).put("wider",s.wider).put("manualOnly",manualOnly).put("offset",s.offset).put("detourMinutes",Math.ceil(s.delay()))
                        .put("preferredSite",trip.favourite(s)).put("rateSource",budget.source).put("rateTime",budget.checked).put("rate",budget.value).put("currency",budget.unit).put("directPct",directPct).put("requiredPct",trip.needed(approach,energy.reserve)).put("reachable",energy.soc>=trip.needed(approach,energy.reserve)).put("reachableWithStops",reachableWithStops).put("along",s.along-progress).put("brand",s.network()).put("logo",s.logo).put("teslaSite",s.teslaSite).put("service",s.service).put("motorwayService",s.motorwayService).put("access",s.access).put("target",target)
                        .put("power",s.power).put("distance",distance).put("extra",s.extra));
                    if(!manualOnly && first.isEmpty() && energy.soc>=trip.needed(approach,energy.reserve) && free!=0)
                        first=(s.brand.isEmpty()?s.name:s.network())+" · "+distanceText(distance);
                }
                title=left<.025?"Near "+name:remaining<0?distanceText(-remaining)+" short · charge needed":distanceText(remaining)+" at "+name+" · "+(int)Math.floor(arrival)+"%";
                body=out.optString("turn")+" · "+distanceText(left)+" to go · "+source;
                if(out.has("traffic") && out.getJSONObject("traffic").getInt("delay")>0)body+=" · Traffic +"+out.getJSONObject("traffic").getInt("delay")+" min";
                if(waypoint!=null){
                    body+=" · Via "+out.optString("via");
                    title=trip.possible?visits.size()+" charge stops · "+(int)trip.finalPct+"% planned at arrival":"Check charge plan";
                }
                else if(energy.soc<requiredPct){
                    title="Charge needed to keep reserve";
                    body+=" · "+(first.isEmpty()?"No CCS stop confirmed within reserve":"Check "+first);
                }
                JSONObject backups=Fallbacks.assess(stops,summary,energy.reserve,waitingAtCharger);
                pendingChoice=decision.evaluate(trip,visits,stations,skipped,summary,backups,now());
                // A user-picked site stays the focus while it is viable. Advisories
                // must not mask a faster-route offer or interrupt Maps guidance.
                if(pendingChoice!=null && !pendingChoice.optBoolean("urgent") &&
                    (external || waypoint!=null && pinned.contains(waypoint.coords())))pendingChoice=null;
                if(pendingChoice==null && !reviewing && fasterRoutes){
                    try{
                        JSONObject offer=faster(trip,summary);
                        if(offer!=null){
                            shownDiversion=offer.optString("id");
                            out.put("faster",offer);
                            body+=" · "+offer.optInt("gain")+" min faster route available";
                        }
                    }catch(Exception ignored){}
                }
                if(pendingChoice!=null){
                    out.put("decision",pendingChoice);
                    announce(pendingChoice);
                }
                if(backups!=null){
                    out.put("fallbacks",backups);
                    if(waypoint!=null || energy.soc<requiredPct)body+=" · "+Fallbacks.summary(backups);
                }
            }
            if(valid&&!rangePrompt(out,waypoint,pendingChoice))speakRoadUpdate(out);
            long sampleTime=now();
            boolean stationaryInput=chargeDetection.confirmed(sampleTime) && out.has("kw");
            if(!reviewing && lastSpeed<1 && (waitingAtCharger || chargeDetection.session(sampleTime)>0)){
                JSONObject plan=out.optJSONObject("plan");
                JSONArray rows=plan==null?null:plan.optJSONArray("rows");
                JSONObject stop=waitingAtCharger && rows!=null?rows.optJSONObject(0):null;
                String key=currentChargeKey(sampleTime);
                int choice=key.equals(targetKey)?stopTarget:0;
                int goal=0,automatic=0,minimumTarget=1;
                if(stop!=null && !stop.optBoolean("tooFar")){
                    automatic=stop.optInt("autoTarget");
                    minimumTarget=stop.optInt("minimumTarget",1);
                    goal=stop.optInt("target");
                }else if(!waitingAtCharger){
                    double need=rows!=null && rows.length()>0 && plan.optBoolean("active")?
                        rows.getJSONObject(0).optDouble("requiredPct",0):out.optDouble("requiredPct",0);
                    if(need<=100)minimumTarget=Math.max(1,(int)Math.ceil(need-1e-7));
                    automatic=Math.max(80,minimumTarget);
                    goal=choice>0?Math.max(minimumTarget,choice):automatic;
                    if(need>100 && plan!=null && plan.optBoolean("active"))goal=0;
                }
                double limit=stop==null?energy.maxChargeKw:stop.optDouble("limitKw",energy.maxChargeKw);
                out.put("chargeStats",chargeTrace.stats(out,goal,limit,sampleTime)
                    .put("key",key).put("choice",choice).put("autoTarget",automatic).put("minimumTarget",minimumTarget)
                    .put("session",chargeDetection.session(sampleTime)).put("receiving",stationaryInput));
            }
            out.put("fasterRoutes",fasterRoutes).put("checkingRoads",lookingForRoad)
               .put("routeCheck",routeCheck).put("checkAge",checkedRouteAt>0?(now()-checkedRouteAt)/1000:-1);
            out.put("alternative",road!=null && road.alternative).put("maps",google).put("floating",overlay.enabled).put("stops",stops)
               .put("pinned",new JSONArray(pinned)).put("editing",editing).put("editToken",editToken).put("editError",editError)
               .put("mapsPending",mapsPending).put("mapsNextOnly",visits.size()-(waitingAtCharger?1:0)+(needsTerminal()?1:0)>3)
               .put("review",reviewing).put("firstId",firstId).put("searching",searching)
               .put("shuttle",road!=null && road.guide.shuttle()).put("useShuttle",shuttle).put("ukBound",!Guide.france(dest)).put("viaCount",visits.size())
               .put("loadingTerrain",loadingTerrain).put("routeFailed",routeFailed);
            if(reviewing){title="Review trip · "+name;body=valid?"Review route and start guidance":status;}
            Companion card=Companion.from(out);
            if(external){
                title=card.estimate+" · "+card.heading;
                body=card.detail+" · Wayline route estimate";
            }
            snapshot=updates.publish(out,shape,log);
            AutoService.changed(this,out);
            EnergyWidget.updateAll(this,false);
            if(!autoSimulation)NbtLink.update(this,out);
            checkpoint();
            if(overlay.visible(external,Main.inFront))card=Companion.overlay(out,appearance,card);
            updateCard(card,out);
            if(!(title+body).equals(previousNotice)){
                notifications.notify(ID,notice(title,body));previousNotice=title+body;
            }
        }catch(Exception error){
            android.util.Log.w("Wayline","Trip display update failed: "+error.getClass().getSimpleName());
        }
    }
    @Override public void onDestroy(){
        saveAir();
        NbtLink.end(this);
        HeadUnitFeed.leave(this);
        ui.removeCallbacks(retryCard);
        lastCheckpoint="";checkpoint();
        if(log!=null){archiveCharge();log.finish();}closed=true;if(rangeCard!=null)rangeCard.hide();speech.stop();voice.shutdown();key="";generation++;snapshot="";updates.clear();active=null;AutoService.changed(this,null);EnergyWidget.updateAll(this,true);
        gps.removeUpdates(this);ui.removeCallbacksAndMessages(null);io.shutdownNow();stopForeground(true);super.onDestroy();
    }
}
