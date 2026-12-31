package dev.wayline;

import static org.junit.Assert.*;
import android.Manifest;
import android.app.*;
import android.content.*;
import android.location.LocationManager;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.navigation.NavigationManager;
import androidx.car.app.testing.*;
import androidx.car.app.testing.navigation.TestNavigationManager;
import androidx.lifecycle.Lifecycle;
import java.time.Duration;
import java.net.*;
import java.io.*;
import java.security.KeyPairGenerator;
import java.nio.charset.StandardCharsets;
import java.util.*;
import org.json.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ServiceController;
import org.robolectric.annotation.*;
import org.robolectric.shadows.*;
import static org.robolectric.Shadows.shadowOf;

/** A complete trip through the real service, with captured Manager telemetry.
 * Keep route and charger inputs local. No Bluetooth grant, GPS hardware or HTTP. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@LooperMode(LooperMode.Mode.PAUSED)
public class DriveFeedTest {
    Application app;
    Drive d;
    ServiceController<Drive> controller;
    TestCarContext host;
    SessionController session;
    Network.Transport savedTransport;
    @Before public void start()throws Exception{
        savedTransport=Network.transport;
        Network.transport=(url,query)->{throw new IOException("Tests have no external network");};
        app=RuntimeEnvironment.getApplication();
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.POST_NOTIFICATIONS);
        shadowOf(app.getSystemService(LocationManager.class)).setProviderEnabled(LocationManager.GPS_PROVIDER,true);
        ShadowSystemClock.advanceBy(Duration.ofMinutes(3));
        app.getSharedPreferences("tesla-access",0).edit().putLong("checked",System.currentTimeMillis())
            .putStringSet("allowed",Collections.singleton("local-only")).apply();
        controller=Robolectric.buildService(Drive.class).create();
        d=controller.get();
        JSONObject o=AutoProfile.options(app,new AutoPlaces.Place("Oxford",51.75,-1.25))
            .put("adapter","00:11:22:33:44:55").put("soc",100).put("muted",true);
        d.onStartCommand(new Intent(app,Drive.class).putExtra("trip",o.toString()),0,1);
        assertFalse(d.closed);assertNotNull(d.energy);assertFalse(d.energy.known());assertFalse(d.fresh());
        Road road=MapTest.oxford();
        double metres=road.miles*Road.METRES;
        JSONArray turns=new JSONArray();
        for(int i=0;i<3;i++)turns.put(new JSONObject()
            .put("distance",i==0?metres*.33:i==1?metres*.67:0).put("duration",i==0?1400:i==1?2300:0)
            .put("name",i==0?"A40":"M40").put("driving_side","left")
            .put("maneuver",new JSONObject().put("type",i==0?"depart":i==1?"merge":"arrive")
                .put("modifier",i==1?"slight left":"straight")));
        road.guide=new Guide(road,turns);
        d.road=road;d.here=road.line[0];d.lastFix=d.now();d.routeStatus="";
        d.lastScan=d.now();d.checked=d.now();
        Road.Point station=AutoRenderer.point(road,7);
        Road.Stop ccs=new Road.Stop(station,"Test CCS","50 kW");
        ccs.distance=ccs.along=7;ccs.count=4;
        ccs.status=new Availability.Reading(3,4,System.currentTimeMillis(),"fixture");
        d.stations=Collections.singletonList(ccs);
        d.publish();
        JSONObject before=new JSONObject(Drive.snapshot);
        assertTrue(before.toString(),before.getBoolean("valid"));
        assertFalse(before.getBoolean("batteryKnown"));assertTrue(before.isNull("soc"));
        assertEquals(1,AutoStops.rows(before).size());
        assertFalse(AutoStops.rows(before).get(0).has("arrival"));
    }
    @After public void finish(){
        if(session!=null)session.moveToState(Lifecycle.State.DESTROYED);
        if(controller!=null)controller.destroy();
        Drive.active=null;Drive.snapshot="";
        Network.transport=savedTransport;
    }
    @Test public void newPageAndPredictionsPublishTogether()throws Exception{
        // Do not idle the main looper between delivery and querying the list.
        for(int i=0;i<4;i++){
            ShadowSystemClock.advanceBy(Duration.ofMillis(1000));
            long stamp=1798477750L+i;
            String page=HuReadingTest.page().replace("1798477750",Long.toString(stamp))
                .replace(" S 673 "," S "+(673-10*i)+" ");
            d.receiveHeadUnit(HuReading.parse(page,stamp,d.now()));
            JSONObject s=AutoHome.live();
            assertNotNull(s);assertTrue(s.optBoolean("live"));
            assertEquals(67.3-i,s.getDouble("soc"),.01);
            assertEquals(d.lastReading,s.getLong("readingAt"));
            assertTrue(AutoStops.rows(s).get(0).has("arrival"));
        }
        d.receiveHeadUnit(null);
        JSONObject lost=AutoHome.live();
        assertFalse(lost.optBoolean("live"));assertFalse(lost.has("soc"));
        assertFalse(lost.has("arrival"));assertFalse(lost.has("plan"));
    }
    @Test public void rangeMaxUsesNextLegDestinationReserveAndCheckIn()throws Exception{
        Road road=d.road;
        double length=road.miles;
        JSONArray steps=new JSONArray().put(new JSONObject().put("distance",length*Road.METRES)
                .put("duration",length*3600/65).put("ref","M40").put("name","M40")
                .put("maneuver",new JSONObject().put("type","depart")))
                .put(new JSONObject().put("distance",0).put("duration",0)
                .put("maneuver",new JSONObject().put("type","arrive")));
        Guide g=new Guide(road,steps);
        double use=g.leg(0,length,60*Guide.KM,1).net;
        Energy e=new Energy(34.11,3.7,12+use*100/34.11+.01,12);
        Itinerary route=new Itinerary(g,0,70*Guide.KM,1,e,0);
        assertEquals(60,route.ceiling(null,false));
        assertEquals(95,route.ceiling(null,true));
        Road.Stop ccs=new Road.Stop(AutoRenderer.point(road,length*.45),"CCS","50 kW");
        ccs.plannedAt=length*.45;
        assertEquals(70,route.ceiling(ccs,false));
        e.destinationPct=e.soc-1;
        Itinerary highGoal=new Itinerary(g,0,70*Guide.KM,1,e,0);
        assertEquals(0,highGoal.ceiling(null,false));
        assertEquals(70,highGoal.ceiling(ccs,false));
        road.checkInAt=length*.25;e.checkInTarget=95;
        assertEquals(0,new Itinerary(g,0,70*Guide.KM,1,e,0).ceiling(ccs,false));
        assertEquals(-1,new Itinerary(g,length-.2,70*Guide.KM,1,e,0).ceiling(null,false));
        assertTrue(new Itinerary(g,0,70*Guide.KM,1.25,new Energy(34.11,3.7,e.soc,12),0).ceiling(null,false)<60);
    }
    @Test public void oldRowCannotSendReplacementOrNextLeg(){
        AutoJourney.TripAction row=new AutoJourney.TripAction(d);
        assertTrue(row.current());
        String id=d.tripId;d.tripId="replacement";
        assertFalse(row.current());
        d.tripId=id;d.visits.add(d.stations.get(0));
        assertFalse(row.current());
        AutoJourney.TripAction changed=new AutoJourney.TripAction(d);
        assertTrue(changed.current());d.waitingAtCharger=true;
        assertFalse(changed.current());d.waitingAtCharger=false;
        d.visits.clear();d.generation++;
        assertFalse(row.current());
    }
    @Test public void serviceToChargerFinderAndLoss()throws Exception{
        HuReading sample=HuReadingTest.example(d.now());
        d.receiveHeadUnit(sample);d.publish();
        JSONObject live=new JSONObject(Drive.snapshot);
        assertTrue(live.toString(),live.getBoolean("live"));assertTrue(live.getBoolean("batteryKnown"));
        assertEquals(67.3,live.getDouble("soc"),.001);
        assertEquals(8,live.getDouble("outsideTemp"),0);
        assertEquals(15,live.getDouble("deltaMv"),0);assertEquals(20.2,live.getJSONObject("packTemp").getDouble("avg"),.001);
        assertEquals(41.096,live.getDouble("kw"),.01);
        JSONObject site=AutoStops.rows(live).get(0);
        assertEquals(3,site.getInt("free"));assertTrue(site.getDouble("arrival")<67.3);
        assertTrue(AutoStops.fits(site,live));assertTrue(Double.isFinite(EnergyWidget.arrival(live)));
        long last=d.lastPower;
        d.receiveHeadUnit(sample);assertEquals(last,d.lastPower);
        ShadowSystemClock.advanceBy(Duration.ofMillis(7100));d.lastFix=d.now();
        d.publish();
        JSONObject lost=new JSONObject(Drive.snapshot);
        assertFalse(lost.getBoolean("live"));assertTrue(lost.isNull("soc"));assertFalse(lost.has("kw"));assertFalse(lost.has("arrival"));
        assertFalse(lost.has("packTemp"));assertFalse(lost.has("outsideTemp"));assertTrue(lost.has("turn"));
        assertFalse(AutoStops.fits(site,lost));assertEquals(1,AutoStops.rows(lost).size());
        d.receiveHeadUnit(null);assertFalse(d.energy.known());assertEquals(0,d.lastPower);
    }
    @Test public void onlyExplicitSharedTargetsCanEstimateAnotherNavigatorsTrip()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        d.handoff(d.mapsUrl());
        assertTrue(d.external&&d.google&&d.muted&&d.legShared());
        JSONObject same=AutoHome.live();
        assertTrue(same.getBoolean("legShared"));
        d.missed=1;d.publish();assertFalse(AutoHome.live().optBoolean("legShared"));
        d.missed=0;d.generation++;d.publish();assertFalse(d.legShared());
        d.handoff(MapsRequest.single(52.1,-1.4));assertFalse(d.legShared());
        d.projectedHandoff(d.dest);assertTrue(d.legShared());
        d.visits.add(d.stations.get(0));assertFalse(d.legShared());
        d.visits.clear();d.passiveNavigation();
        assertFalse(d.legShared());assertTrue(d.muted);
        assertEquals("",AutoCockpit.Snapshot.sharedTrip(AutoHome.live()));
    }
    @Test public void projectedDestinationCanChooseMapsWithoutTakingOverItsGuidance()throws Exception{
        host=TestCarContext.createCarContext(app);
        AutoService.NavigationSession projection=new AutoService.NavigationSession();
        session=new SessionController(projection,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        ScreenManager stack=host.getCarService(ScreenManager.class);
        AutoHome home=(AutoHome)stack.getTop();
        AutoPlaces.Place p=new AutoPlaces.Place("Oxford",51.75,-1.25);
        home.destination(p);
        AutoHome.Confirm confirm=(AutoHome.Confirm)stack.getTop();
        androidx.car.app.model.MessageTemplate chooser=(androidx.car.app.model.MessageTemplate)confirm.onGetTemplate();
        assertEquals(2,chooser.getActions().size());
        assertEquals("Google Maps",chooser.getActions().get(1).getTitle().toString());
        assertTrue(host.getStartCarAppIntents().isEmpty());
        confirm.maps.run();
        assertSame(home,stack.getTop());
        assertEquals(1,host.getStartCarAppIntents().size());
        Intent sent=host.getStartCarAppIntents().get(0);
        assertEquals("com.google.android.apps.maps",sent.getPackage());
        assertEquals("geo:51.750000,-1.250000",sent.getDataString());
        Intent trip=shadowOf(app).getNextStartedService();
        assertNotNull(trip);assertTrue(trip.getBooleanExtra("projected-maps",false));
        Road route=d.road;
        d.onStartCommand(trip,0,2);
        assertTrue(d.google&&d.external&&d.muted);
        assertFalse(d.legShared());
        d.here=route.line[0];d.lastFix=d.now();d.route();
        // Supply the deterministic replay instead of consuming a network response.
        d.road=route;d.routing=false;d.stale=false;
        assertTrue(d.legShared());
        d.generation++;assertFalse(d.legShared());
        assertEquals(0,((TestNavigationManager)host.getCarService(NavigationManager.class)).getNavigationStartedCount());
    }
    @Test public void routeDeviationRecomputesOnlyForTheSameSharedWaypoint()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        d.projectedHandoff(d.dest);
        assertTrue(d.legShared());
        d.missed=2;d.stale=true;d.publish();
        assertFalse(AutoHome.live().optBoolean("legShared"));
        d.route();
        assertFalse(d.legShared());
        // The server failed on the first attempt. A later successful retry
        // replaces this route. No estimate survives the wait.
        d.routing=false;d.stale=true;d.routeFailed=true;
        d.route();assertFalse(d.legShared());
        d.stale=false;d.routing=false;d.missed=0;d.publish();
        assertTrue(AutoHome.live().getBoolean("legShared"));
        assertTrue(d.external&&d.muted);
        d.visits.add(d.stations.get(0));d.route();
        d.routing=false;d.stale=false;
        assertFalse(d.legShared());
        d.visits.clear();d.route();d.routing=false;d.stale=false;
        assertFalse(d.legShared());
        d.projectedHandoff(d.dest);d.routeEdited();
        assertFalse(d.legShared());assertTrue(d.mapsPending);
        d.passiveNavigation();d.route();d.routing=false;d.stale=false;
        assertFalse(d.legShared());
    }
    @Test public void projectedMenuCanResendOnlyTheVisibleStop()throws Exception{
        host=TestCarContext.createCarContext(app);
        AutoService.NavigationSession projection=new AutoService.NavigationSession();
        session=new SessionController(projection,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        ScreenManager stack=host.getCarService(ScreenManager.class);
        AutoHome home=(AutoHome)stack.getTop();
        d.passiveNavigation();d.publish();home.update(AutoHome.live(),null);
        home.navigate();
        androidx.car.app.model.ListTemplate menu=(androidx.car.app.model.ListTemplate)stack.getTop().onGetTemplate();
        List<androidx.car.app.model.Item> rows=menu.getSingleList().getItems();
        assertEquals("Where to?",((androidx.car.app.model.Row)rows.get(0)).getTitle().toString());
        assertEquals("Send stop to Google Maps",((androidx.car.app.model.Row)rows.get(1)).getTitle().toString());
        assertEquals("End Wayline trip",((androidx.car.app.model.Row)rows.get(3)).getTitle().toString());
        String id=d.tripId,oldTarget=d.dest.coords();
        int version=d.generation;
        d.visits.add(d.stations.get(0));
        home.resend(d,id,version,oldTarget);
        assertTrue(host.getStartCarAppIntents().isEmpty());
        assertSame(home,stack.getTop());
        String next=d.onward().coords();
        home.resend(d,id,version-1,next);
        home.resend(d,"old",version,next);
        assertTrue(host.getStartCarAppIntents().isEmpty());
        home.resend(d,id,version,next);
        assertEquals(1,host.getStartCarAppIntents().size());
        assertEquals(String.format(Locale.US,"geo:%.6f,%.6f",d.onward().lat,d.onward().lon),
            host.getStartCarAppIntents().get(0).getDataString());
        assertTrue(d.legShared());
        d.visits.clear();
        assertFalse(AutoHome.live().getBoolean("legShared"));
    }
    @Test public void navigationLifecycleAndHandoff()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        host=TestCarContext.createCarContext(app);
        AutoService.NavigationSession s=new AutoService.NavigationSession();
        session=new SessionController(s,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        TestNavigationManager nav=(TestNavigationManager)host.getCarService(NavigationManager.class);
        assertEquals(1,nav.getNavigationStartedCount());assertFalse(nav.getTripsSent().isEmpty());
        assertEquals(1,nav.getTripsSent().get(0).getSteps().size());
        d.publish();shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(950));
        assertEquals(1,nav.getNavigationStartedCount());
        s.onStopNavigation();assertTrue(d.external);assertTrue(d.muted);assertTrue(d.fresh());
        assertFalse(d.legShared());assertFalse(new JSONObject(Drive.snapshot).getBoolean("legShared"));
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(1050));
        assertEquals(1,nav.getNavigationStartedCount());
        d.mute(false);shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(1050));
        assertEquals(2,nav.getNavigationStartedCount());
        AutoHome home=(AutoHome)host.getCarService(ScreenManager.class).getTop();
        home.maps(d);assertTrue(d.external);assertTrue(d.muted);
        Intent sent=host.getStartCarAppIntents().get(0);
        assertEquals("com.google.android.apps.maps",sent.getPackage());assertEquals("geo",sent.getScheme());
        assertTrue(d.legShared());assertTrue(new JSONObject(Drive.snapshot).getBoolean("legShared"));
        assertFalse(d.overlay.mapsForeground);
        d.missed++;assertFalse(d.legShared());d.missed--;
        d.generation++;assertFalse(d.legShared());d.generation--;
        d.mapsPending=true;assertFalse(d.legShared());d.mapsPending=false;
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(1100));
        assertTrue(nav.getNavigationEndedCount()>0);
    }

    @Test public void phoneReviewWithoutBatteryIsAnExplicitChoice()throws Exception{
        d.reviewing=true;d.routeReview=true;d.publish();
        assertFalse(d.depart(d.tripId,d.generation));
        assertFalse(d.directionsOnly("another trip",d.generation));
        assertFalse(d.directionsOnly(d.tripId,d.generation+1));
        assertTrue(d.directionsOnly(d.tripId,d.generation));
        JSONObject trip=AutoHome.live();
        assertFalse(d.reviewing);assertFalse(d.routeReview);
        assertTrue(trip.has("turn"));assertFalse(trip.optBoolean("live"));
        assertFalse(trip.has("arrival"));assertFalse(trip.has("plan"));
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        assertTrue(AutoHome.live().has("arrival"));
        d.reviewing=true;assertFalse(d.directionsOnly(d.tripId,d.generation));
    }
    @Test public void chooserRechecksBatteryAndRouteBeforeEditing()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        JSONObject trip=AutoHome.live();
        host=TestCarContext.createCarContext(app);
        AutoService.NavigationSession s=new AutoService.NavigationSession();
        session=new SessionController(s,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        ScreenManager manager=host.getCarService(ScreenManager.class);
        AutoHome home=(AutoHome)manager.getTop();
        AutoStops screen=new AutoStops(home,false);
        manager.push(screen);
        assertNotNull(rows(screen));
        assertNotNull(rows(new AutoStops.Filters(screen)));
        AutoStops.Detail detail=new AutoStops.Detail(screen,AutoStops.rows(trip).get(0),trip);
        manager.push(detail);
        androidx.car.app.model.Pane preview=detailPane(detail);
        assertEquals("Add stop",preview.getActions().get(0).getTitle().toString());
        assertTrue(paneText(preview).contains("3 free"));
        assertTrue(paneText(preview).contains("on arrival"));
        ShadowSystemClock.advanceBy(Duration.ofMillis(7100));d.lastFix=d.now();
        assertFalse(d.fresh());assertFalse(d.canEdit(d.tripId,d.generation));
        androidx.car.app.model.Pane offline=detailPane(detail);
        assertFalse(paneText(offline).contains("on arrival"));
        assertEquals("Route here",offline.getActions().get(0).getTitle().toString());
        detail.edit(false,null,"");
        assertFalse(d.editing);assertTrue(d.visits.isEmpty());
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        d.generation++;d.publish();
        assertNull(detail.current(AutoHome.live()));
        assertFalse(d.canEdit(d.tripId,trip.getInt("routeVersion")));
    }
    @Test public void simulationDisablesBothCarDataAndNativeTripExports()throws Exception{
        Road road=d.road;String id=d.tripId;
        String saved=TripResume.store(app).getString("trip","");
        assertTrue(saved.contains(id));
        JSONObject o=AutoProfile.options(app,new AutoPlaces.Place("Oxford",51.75,-1.25)).put("muted",true);
        Intent request=new Intent(app,Drive.class).putExtra("trip",o.toString()).putExtra("car-simulation",true);
        d.onStartCommand(request,0,2);
        assertTrue(d.autoSimulation);assertNotEquals(id,d.tripId);
        d.road=road;d.here=road.line[0];d.lastFix=d.now();
        d.checked=d.lastScan=d.now();d.routeStatus="";
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        d.playRoute.run();
        assertTrue(d.progress>0);assertFalse(d.fresh());
        JSONObject state=AutoHome.live();
        assertTrue(state.getBoolean("simulation"));assertFalse(state.getBoolean("headUnit"));
        assertFalse(state.has("arrival"));assertFalse(state.has("kw"));
        assertTrue(new AutoGuidance(state,d).turn.startsWith("Simulation"));
        NbtLink.send(d);assertTrue(NbtLink.status().contains("Start a route"));
        assertEquals(saved,TripResume.store(app).getString("trip",""));
        d.finishTrip();
        assertEquals(saved,TripResume.store(app).getString("trip",""));
    }

    @Test public void managerPageToRealTripAndRevocation()throws Exception{
        String page=HuReadingTest.page().replace("1798477750",Long.toString(System.currentTimeMillis()/1000L));
        List<String> requests=new ArrayList<>();
        KeyPairGenerator gen=KeyPairGenerator.getInstance("EC");gen.initialize(256);
        NbtProtocol manager=new NbtProtocol(NbtLink.DIRECT,gen.generateKeyPair(),url->new HttpURLConnection(url){
            final ByteArrayOutputStream output=new ByteArrayOutputStream();
            @Override public void connect(){}
            @Override public void disconnect(){}
            @Override public boolean usingProxy(){return false;}
            @Override public int getResponseCode(){return 200;}
            @Override public String getHeaderField(String name){
                return name.equals("X-NBT-Nonce")?String.format(Locale.US,"%064x",1):null;
            }
            @Override public OutputStream getOutputStream(){return output;}
            @Override public InputStream getInputStream()throws IOException{
                String path=url.getPath();requests.add(method+" "+path);
                if(path.equals("/v1/nonce"))return new ByteArrayInputStream("NBT-REQ-1\n".getBytes(StandardCharsets.US_ASCII));
                assertEquals("/v1/companion",path);assertEquals("wayline\n",output.toString("US-ASCII"));
                assertNotNull(getRequestProperty("X-NBT-Signature"));assertNotNull(getRequestProperty("X-NBT-Key"));
                return new ByteArrayInputStream(page.getBytes(StandardCharsets.UTF_8));
            }
        });
        NbtLink.prefs(app).edit().putString("bssid","02:03:04:05:06:07").apply();
        HeadUnitFeed.configure(app,true,false);
        int first=HeadUnitFeed.generation();
        HuReading value=HeadUnitFeed.read(manager);
        assertEquals(Arrays.asList("GET /v1/nonce","POST /v1/companion"),requests);
        assertNotNull(value);
        HeadUnitFeed.complete(first,value,null);d.publish();
        assertTrue(d.fresh());assertEquals(67.3,AutoHome.live().getDouble("soc"),.001);
        assertTrue(AutoStops.fits(AutoStops.rows(AutoHome.live()).get(0),AutoHome.live()));
        ShadowSystemClock.advanceBy(Duration.ofSeconds(2));
        HeadUnitFeed.complete(first,HeadUnitFeed.read(manager),null);
        assertSame("Replayed page must never extend its lease",value,HeadUnitFeed.current());
        HeadUnitFeed.configure(app,false,false);d.publish();
        assertFalse(d.fresh());assertNull(HeadUnitFeed.current());
        assertFalse(AutoHome.live().has("arrival"));
        HeadUnitFeed.configure(app,true,false);
        HeadUnitFeed.complete(first,value,null);
        assertNull("Ignore a delayed worker after re-pairing",HeadUnitFeed.current());
        HeadUnitFeed.configure(app,false,false);
    }

    // A synthetic OSRM response with the original M40 geometry. Exercise the
    // actual parser, asynchronous edit, arrival forecast and rollback policy.
    static String directions(Road road,double... waypoints)throws JSONException{
        JSONArray coordinates=new JSONArray(),legs=new JSONArray(),ends=new JSONArray();
        for(Road.Point p:road.line)coordinates.put(new JSONArray().put(p.lon).put(p.lat));
        ends.put(new JSONObject().put("distance",0));
        double previous=0;
        for(int i=0;i<=waypoints.length;i++){
            double end=i<waypoints.length?waypoints[i]:road.miles;
            double distance=(end-previous)*Road.METRES;
            double seconds=distance/22.35;
            JSONArray steps=new JSONArray();
            for(boolean arrival:new boolean[]{false,true}){
                steps.put(new JSONObject().put("distance",arrival?0:distance).put("duration",arrival?0:seconds)
                    .put("name","A40").put("driving_side","left")
                    .put("maneuver",new JSONObject().put("type",arrival?"arrive":"depart").put("modifier","straight")));
            }
            legs.put(new JSONObject().put("distance",distance).put("steps",steps));
            ends.put(new JSONObject().put("distance",0));previous=end;
        }
        return new JSONObject().put("waypoints",ends).put("routes",new JSONArray().put(new JSONObject()
            .put("distance",road.miles*Road.METRES).put("duration",road.minutes*60)
            .put("geometry",new JSONObject().put("coordinates",coordinates)).put("legs",legs))).toString();
    }
    void waitEdit()throws Exception{
        for(int i=0;i<200&&d.editing;i++){
            Thread.sleep(10);
            shadowOf(Looper.getMainLooper()).idle();
        }
        assertFalse("Route worker did not complete",d.editing);
    }
    private static androidx.car.app.model.Pane detailPane(AutoStops.Detail detail){
        androidx.car.app.model.Pane pane=((androidx.car.app.model.PaneTemplate)detail.onGetTemplate()).getPane();
        assertEquals(3,pane.getRows().size());
        return pane;
    }
    private static String paneText(androidx.car.app.model.Pane pane){
        StringBuilder result=new StringBuilder();
        for(androidx.car.app.model.Row row:pane.getRows())
            result.append(row.getTitle()).append("  ").append(row.getTexts()).append("  ");
        return result.toString();
    }
    // Export only anonymous, synthetic text that actually reached AndroidX templates.
    private JSONObject capture(AutoStops finder,AutoStops.Detail detail)throws Exception{
        JSONObject trip=AutoHome.live();
        androidx.car.app.model.ListTemplate list=rows(finder);
        androidx.car.app.model.Row row=(androidx.car.app.model.Row)list.getSingleList().getItems().get(0);
        androidx.car.app.model.Pane info=detailPane(detail);
        JSONArray actions=new JSONArray();
        for(androidx.car.app.model.Action a:info.getActions())actions.put(a.getTitle().toString());
        JSONObject shown=detail.current(trip);
        boolean live=trip.optBoolean("live");
        return new JSONObject().put("now",live?trip.optDouble("soc",-1.0):-1.0)
            .put("arrival",live?(int)Math.floor(shown.optDouble("arrival",-1.0)):-1)
            .put("minutes",live?shown.optInt("minutes",-1):-1)
            .put("target",live&&shown.has("leg")&&!Itinerary.noTopUp(shown)?shown.optInt("target",-1):-1)
            .put("title",row.getTitle().toString()).put("line",row.getTexts().get(0).toString())
            .put("message",paneText(info)).put("actions",actions)
            .put("live",trip.optBoolean("live")).put("fits",AutoStops.fits(detail.current(trip),trip));
    }
    @Test public void chargerTemplateTracksFeedAndOperatorIndependently()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        host=TestCarContext.createCarContext(app);
        session=new SessionController(new AutoService.NavigationSession(),host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        ScreenManager stack=host.getCarService(ScreenManager.class);
        AutoHome home=(AutoHome)stack.getTop();
        AutoStops finder=new AutoStops(home,false);new ScreenController(finder).moveToState(Lifecycle.State.RESUMED);
        JSONObject trip=AutoHome.live();
        AutoStops.Detail detail=new AutoStops.Detail(finder,AutoStops.rows(trip).get(0),trip);
        new ScreenController(detail).moveToState(Lifecycle.State.RESUMED);
        JSONObject samples=new JSONObject();
        JSONObject live=capture(finder,detail);
        assertTrue(live.toString(),live.getBoolean("fits"));
        assertEquals("Add stop",live.getJSONArray("actions").getString(0));
        assertTrue(live.getString("line").contains("3 free"));
        samples.put("live",live);
        Road.Stop site=d.stations.get(0);
        site.status=new Availability.Reading(0,4,System.currentTimeMillis(),"fixture");d.publish();
        JSONObject busy=capture(finder,detail);
        assertTrue(busy.toString(),busy.getBoolean("live"));
        assertTrue(busy.getString("line").contains("None free"));
        assertFalse(busy.getBoolean("fits"));assertEquals(0,busy.getJSONArray("actions").length());
        samples.put("busy",busy);
        site.status=null;d.publish();
        JSONObject unknown=capture(finder,detail);
        assertTrue(unknown.toString(),unknown.getString("message").contains("Availability unknown"));
        assertFalse(AutoStops.accept(2,detail.current(AutoHome.live()),AutoHome.live()));
        samples.put("unknown",unknown);
        site.status=new Availability.Reading(3,4,System.currentTimeMillis(),"fixture");d.publish();
        ShadowSystemClock.advanceBy(Duration.ofMillis(7100));d.lastFix=d.now();
        JSONObject lost=capture(finder,detail);
        assertFalse(lost.toString(),lost.getBoolean("live"));assertFalse(lost.getBoolean("fits"));
        assertTrue(lost.getString("line").contains("3 free"));assertFalse(lost.getString("line").contains("arrival"));
        assertEquals("Route here",lost.getJSONArray("actions").getString(0));
        samples.put("lost",lost);
        String newer=HuReadingTest.page().replace("1798477750","1798477758");
        d.receiveHeadUnit(HuReading.parse(newer,1798477758L,d.now()));d.publish();
        assertTrue(capture(finder,detail).getBoolean("fits"));
        String with=directions(d.road,7),direct=directions(d.road);
        String point=site.coords();
        Network.transport=(url,query)->{
            if(!url.startsWith(Network.OSRM+"route/v1/driving/")||!url.endsWith("steps=true"))throw new IOException();
            return url.contains(";"+point+";")?with:direct;
        };
        detail.edit(false,null,"");waitEdit();
        assertEquals("",d.editError);assertEquals(1,d.visits.size());
        AutoStops updated=new AutoStops(home,false);new ScreenController(updated).moveToState(Lifecycle.State.RESUMED);
        JSONObject revised=AutoHome.live();
        AutoStops.Detail planned=new AutoStops.Detail(updated,AutoStops.next(revised),revised);new ScreenController(planned).moveToState(Lifecycle.State.RESUMED);
        JSONObject active=capture(updated,planned);
        assertEquals("Remove",active.getJSONArray("actions").getString(0));
        assertTrue(active.toString(),active.getString("message").contains("No charge needed"));
        assertFalse(active.getString("line").contains("→"));
        assertEquals("No charge needed",Companion.field(revised,"target",true,AutoStops.next(revised),null));
        JSONObject topUp=new JSONObject(AutoStops.next(revised).toString()).put("target",80);
        assertTrue(AutoStops.notes(topUp,revised,false).contains("→ 80%"));
        assertFalse(Itinerary.noTopUp(topUp));
        assertFalse(Itinerary.noTopUp(new JSONObject().put("target",50)));
        assertFalse(Itinerary.noTopUp(new JSONObject().put("arrival",60).put("target",60).put("safe",false)));
        samples.put("added",active);
        planned.edit(true,null,"");waitEdit();
        assertEquals("",d.editError);assertTrue(d.visits.isEmpty());
        writeSamples(samples,"finder");
    }
    private void writeSamples(JSONObject samples,String filename)throws Exception{
        File directory=new File("build/auto-checks");
        assertTrue(directory.isDirectory()||directory.mkdirs());
        try(Writer out=new OutputStreamWriter(new FileOutputStream(new File(directory,filename+".json")),StandardCharsets.UTF_8)){
            out.write(samples.toString(2));
        }
    }
    private void stopScenario(boolean low)throws Exception{
        Road.Stop site=d.stations.get(0);
        String page=HuReadingTest.page();
        if(low)page=page.replace(" S 673 "," S 250 ");
        else site.status=null;
        d.receiveHeadUnit(HuReading.parse(page,1798477750L,d.now()));d.publish();
        host=TestCarContext.createCarContext(app);
        session=new SessionController(new AutoService.NavigationSession(),host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        AutoHome home=(AutoHome)host.getCarService(ScreenManager.class).getTop();
        JSONObject trip=AutoHome.live();
        AutoStops finder=new AutoStops(home,false);
        new ScreenController(finder).moveToState(Lifecycle.State.RESUMED);
        AutoStops.Detail detail=new AutoStops.Detail(finder,AutoStops.rows(trip).get(0),trip);
        new ScreenController(detail).moveToState(Lifecycle.State.RESUMED);
        JSONObject before=capture(finder,detail);
        assertTrue(before.toString(),before.getBoolean("fits"));
        assertEquals("Add stop",before.getJSONArray("actions").getString(0));
        String with=directions(d.road,7);
        Network.transport=(url,query)->{
            if(!url.startsWith(Network.OSRM+"route/v1/driving/")||!url.contains(";"+site.coords()+";"))throw new IOException();
            return with;
        };
        detail.edit(false,null,"");waitEdit();
        assertEquals("",d.editError);assertEquals(1,d.visits.size());
        AutoStops updated=new AutoStops(home,false);new ScreenController(updated).moveToState(Lifecycle.State.RESUMED);
        JSONObject revised=AutoHome.live(),next=AutoStops.next(revised);
        assertNotNull(next);
        AutoStops.Detail planned=new AutoStops.Detail(updated,next,revised);
        new ScreenController(planned).moveToState(Lifecycle.State.RESUMED);
        JSONObject after=capture(updated,planned);
        assertEquals("Remove",after.getJSONArray("actions").getString(0));
        if(low){
            assertEquals(25.0,after.getDouble("now"),.001);
            assertTrue(after.toString(),after.getInt("minutes")>0&&after.getInt("target")>after.getInt("arrival"));
            assertTrue(after.getString("message").contains("min charging"));
            assertTrue(revised.getJSONObject("plan").getBoolean("possible"));
            assertTrue(revised.getJSONObject("plan").getDouble("finalPct")>=d.energy.destination());
            writeSamples(new JSONObject().put("low",before).put("topUp",after),"finder-low");
        }else{
            assertTrue(after.toString(),after.getString("line").contains("Availability unknown"));
            assertFalse(AutoStops.accept(2,next,revised));
            writeSamples(new JSONObject().put("addedUnknown",after),"finder-unknown");
        }
    }
    @Test public void lowBatteryOffersAChargingTarget()throws Exception{stopScenario(true);}
    @Test public void anUnreportedSiteNeverBecomesReportedByAddingIt()throws Exception{stopScenario(false);}
    @Test public void chargerCanBeAddedRoutedAndRemoved()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        String with=directions(d.road,7),direct=directions(d.road);
        String site=d.stations.get(0).coords();
        List<String> requests=Collections.synchronizedList(new ArrayList<>());
        Network.transport=(url,query)->{
            if(!url.startsWith(Network.OSRM+"route/v1/driving/")||!url.endsWith("steps=true"))throw new IOException();
            requests.add(url);return url.contains(";"+site+";")?with:direct;
        };
        int original=d.generation;
        d.planStop(d.tripId,original,site,false,"auto-1");
        waitEdit();
        assertEquals("",d.editError);
        assertEquals(1,d.visits.size());assertEquals(site,d.visits.get(0).coords());
        assertTrue(d.generation>original);assertEquals(7,d.visits.get(0).plannedAt,.005);
        JSONObject result=AutoHome.live();JSONObject step=AutoStops.next(result);
        assertNotNull(step);assertEquals(site,step.getString("id"));
        assertTrue(result.getJSONObject("plan").getBoolean("possible"));
        assertEquals(3,step.getInt("free"));assertTrue(step.getDouble("arrival")>=result.getDouble("reserve"));
        assertTrue(requests.get(0).contains(site));
        d.planStop(d.tripId,d.generation,site,true,"auto-2");waitEdit();
        assertEquals("",d.editError);assertTrue(d.visits.isEmpty());assertNull(AutoStops.next(AutoHome.live()));
        assertFalse(requests.get(requests.size()-1).contains(site));
    }
    @Test public void readingLostDuringRouteEditPreservesOldRoute()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));d.publish();
        Road original=d.road;
        String with=directions(original,7);String site=d.stations.get(0).coords();
        Network.transport=(url,query)->{if(url.contains(site))return with;throw new IOException();};
        d.planStop(d.tripId,d.generation,site,false,"auto-9");assertTrue(d.editError,d.editing);
        d.receiveHeadUnit(null);d.publish();
        waitEdit();
        assertFalse(d.editError.isEmpty());assertTrue(d.visits.isEmpty());assertSame(original,d.road);
        assertFalse(AutoHome.live().optBoolean("live"));
    }
    private void rotaryPress(androidx.car.app.model.OnClickDelegate target){
        assertNotNull(target);
        target.sendClick(new OnDoneCallback(){
            @Override public void onFailure(androidx.car.app.serialization.Bundleable failure){
                fail("AndroidX rejected action: "+failure);
            }
        });
        shadowOf(Looper.getMainLooper()).idle();
    }
    @Test public void controllerCanEnterEveryBatteryViewAndReturnWithoutTouch()throws Exception{
        android.location.Location stopped=new android.location.Location("gps");
        stopped.setSpeed(0);stopped.setAccuracy(5);stopped.setElapsedRealtimeNanos(d.now()*1000000L);
        d.speedFix=stopped;
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        host=TestCarContext.createCarContext(app);
        AutoService.NavigationSession service=new AutoService.NavigationSession();
        session=new SessionController(service,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);shadowOf(Looper.getMainLooper()).idle();
        ScreenManager sm=host.getCarService(ScreenManager.class);
        AutoHome root=(AutoHome)sm.getTop();
        androidx.car.app.navigation.model.NavigationTemplate map=
            (androidx.car.app.navigation.model.NavigationTemplate)root.onGetTemplate();
        rotaryPress(map.getActionStrip().getActions().get(1).getOnClickDelegate());
        assertTrue(sm.getTop() instanceof AutoEnergy);
        Screen hub=sm.getTop();
        for(int i=0;i<4;i++){
            chooseRow(hub,i);
            assertTrue(sm.getTop() instanceof AutoJourney);
            androidx.car.app.model.PaneTemplate pane=(androidx.car.app.model.PaneTemplate)sm.getTop().onGetTemplate();
            assertNotNull(pane.getHeaderAction());
            assertTrue(pane.getPane().getRows().size()<=4);
            if(i==0)assertNotNull(pane.getPane().getImage());
            if(i==1){
                assertNotNull(pane.getPane().getImage());
                rotaryPress(pane.getActionStrip().getActions().get(1).getOnClickDelegate());
                assertTrue(sm.getTop() instanceof AutoLearning);
                androidx.car.app.model.PaneTemplate learn=(androidx.car.app.model.PaneTemplate)sm.getTop().onGetTemplate();
                assertNotNull(learn.getPane().getImage());
                rotaryPress(learn.getPane().getActions().get(0).getOnClickDelegate());
                learn=(androidx.car.app.model.PaneTemplate)sm.getTop().onGetTemplate();
                assertTrue(learn.getTitle().toString().startsWith("Outside"));
                assertNotNull(learn.getPane().getImage());
                String prior=paneText(learn.getPane());
                rotaryPress(learn.getPane().getActions().get(1).getOnClickDelegate());
                assertNotEquals(prior,paneText(((androidx.car.app.model.PaneTemplate)sm.getTop().onGetTemplate()).getPane()));
                sm.pop();
            }
            if(i==2){
                assertEquals(1,pane.getPane().getActions().size());
                assertEquals(3,pane.getPane().getRows().size());
                rotaryPress(pane.getPane().getActions().get(0).getOnClickDelegate());
                assertTrue(((androidx.car.app.model.PaneTemplate)sm.getTop().onGetTemplate()).getTitle().toString().startsWith("Tyres"));
                sm.pop();
            }
            sm.pop();assertSame(hub,sm.getTop());
        }
        sm.pop();assertSame(root,sm.getTop());
        rotaryPress(map.getActionStrip().getActions().get(3).getOnClickDelegate());
        assertTrue(sm.getTop().onGetTemplate() instanceof androidx.car.app.model.MessageTemplate);
        assertFalse(d.closed);sm.pop();assertSame(root,sm.getTop());
        rotaryPress(map.getActionStrip().getActions().get(0).getOnClickDelegate());
        assertTrue(sm.getTop() instanceof AutoStops);
        assertFalse(d.closed);
    }
    @Test public void outsideReadingChangesRealRouteAndStaleInputReverts()throws Exception{
        HuReading h=HuReadingTest.example(d.now());
        d.receiveHeadUnit(h);
        double untrained=new JSONObject(Drive.snapshot).getDouble("use");
        d.airProfile=AirProfileTest.trained();d.publish();
        JSONObject live=new JSONObject(Drive.snapshot);
        assertEquals(2,live.getJSONObject("airModel").getInt("current"));
        assertTrue(live.getDouble("use")>untrained);
        d.airProfile.dirty=true;d.saveAir();
        assertTrue(d.history.contains("air-v1:"+d.profileKey));
        d.receiveHeadUnit(null);
        assertEquals(-1,new JSONObject(Drive.snapshot).getJSONObject("airModel").getInt("current"));
        assertEquals(1,d.road.guide.curve.environment(90,null,0,2),1e-6);
        d.resetTrim();
        assertFalse(d.history.contains("air-v1:"+d.profileKey));
        assertEquals(0,d.airProfile.total(),0);
    }
    private HuReading movingFrame(int i,int gpsAge)throws Exception{
        ShadowSystemClock.advanceBy(Duration.ofSeconds(2));
        long now=d.now(),wall=1798477750L+i*2;
        android.location.Location gps=new android.location.Location(LocationManager.GPS_PROVIDER);
        gps.setSpeed(19);gps.setAccuracy(5);gps.setElapsedRealtimeNanos((now-gpsAge)*1000000L);
        d.speedFix=gps;d.lastFix=now;d.lastSpeed=19;
        String page=HuReadingTest.page().replace("1798477750",Long.toString(wall))
            .replace("1113 0 358194989","-410 0 "+(358194989L+2000L*i));
        HuReading reading=HuReading.parse(page,wall,now);
        assertNotNull(reading);d.receiveHeadUnit(reading);
        return reading;
    }
    @Test public void exteriorLearningNeedsMatchedBmwPowerAndRealGps()throws Exception{
        d.airProfile=new AirProfile();
        movingFrame(0,0);
        HuReading h=movingFrame(1,0);
        double miles=38/Road.METRES;
        assertEquals(miles,d.airProfile.cells[1][2].miles,1e-7);
        assertEquals(-h.volts*h.amps/1000*2/3600,d.airProfile.cells[1][2].net,1e-8);
        d.receiveHeadUnit(h);
        movingFrame(2,5000);movingFrame(3,0);
        d.receiveHeadUnit(null);movingFrame(4,0);
        assertEquals(miles,d.airProfile.total(),1e-7);
        movingFrame(5,0);
        assertEquals(miles*2,d.airProfile.total(),1e-7);
        d.editing=true;movingFrame(6,0);d.editing=false;movingFrame(7,0);
        assertEquals(miles*2,d.airProfile.total(),1e-7);
    }
    @Test public void unnamedExitUsesConfirmedNextRoadOnly()throws Exception{
        Guide g=d.road.guide;
        Guide.Turn ramp=g.steps.get(1),link=g.steps.get(2);
        ramp.type="off ramp";ramp.direction="Exit left";ramp.road=ramp.ref="";
        link.type="fork";link.road=link.ref="";link.at=ramp.at+35/Road.METRES;
        Guide.Turn target=new Guide.Turn(new JSONObject().put("ref","A4142").put("distance",120)
            .put("duration",8).put("maneuver",new JSONObject().put("type","merge")),ramp.at+123/Road.METRES);
        g.steps.add(target);
        assertEquals("Exit left for A4142",g.instruction(1));
        assertEquals("Then in 38 yd",AutoDirections.ahead(g,1,2,false,0));
        assertEquals("Then in 96 yd",AutoDirections.ahead(g,1,3,false,0));
        assertEquals("Then in 88 m",AutoDirections.ahead(g,1,3,true,0));
        assertTrue(AutoDirections.ahead(g,2,2,false,0).startsWith("In "));
        JSONObject cues=new JSONObject();d.guidance(cues,g);
        assertEquals("Exit left for A4142",cues.getString("turn"));
        assertEquals("",cues.getString("nextRef"));assertEquals("",cues.getString("exit"));
        target.at=ramp.at+301/Road.METRES;assertEquals("Exit left",g.instruction(1));
        target.at=ramp.at+150/Road.METRES;link.type="turn";assertEquals("Exit left",g.instruction(1));
        link.type="fork";ramp.sign="Oxford";assertEquals("Exit left",g.instruction(1));
        ramp.sign="";link.carried=true;assertEquals("Exit left",g.instruction(1));
    }
    @Test public void parkedDiagramsAndSuggestedStopsFailClosed()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        long now=d.now();
        assertNotNull(AutoEnergyArt.wheels(app,d.liveCar,now));assertNotNull(AutoEnergyArt.thermal(d.liveCar,now));
        assertNull(AutoEnergyArt.wheels(app,d.liveCar,now+7000));assertNull(AutoEnergyArt.thermal(d.liveCar,now+7000));
        JSONObject site=new JSONObject().put("safe",true).put("leg",10).put("distance",10)
            .put("arrival",17).put("target",55).put("free",2);
        JSONObject plan=new JSONObject().put("possible",true).put("active",false).put("rows",new JSONArray().put(site));
        JSONObject s=new JSONObject().put("plan",plan).put("live",true).put("valid",true).put("positionFresh",true)
            .put("batteryKnown",true).put("reserve",12);
        assertTrue(AutoJourney.suggested(s,site));
        site.put("free",0);assertFalse(AutoJourney.suggested(s,site));
        site.put("free",-1);site.put("arrival",10);assertFalse(AutoJourney.suggested(s,site));
        site.put("arrival",17);s.put("batteryKnown",false);assertFalse(AutoJourney.suggested(s,site));
        s.put("batteryKnown",true);plan.put("active",true);assertFalse(AutoJourney.suggested(s,site));
        plan.put("active",false);site.put("full",true);assertFalse(AutoJourney.suggested(s,site));
    }
    private static androidx.car.app.model.Template content(Screen screen){
        androidx.car.app.model.Template t=screen.onGetTemplate();
        if(t instanceof androidx.car.app.navigation.model.MapWithContentTemplate)
            return ((androidx.car.app.navigation.model.MapWithContentTemplate)t).getContentTemplate();
        return t;
    }
    private static androidx.car.app.model.ListTemplate rows(Screen screen){
        return (androidx.car.app.model.ListTemplate)content(screen);
    }
    private void chooseRow(Screen screen,int i){
        androidx.car.app.model.Template t=content(screen);
        if(t instanceof androidx.car.app.model.GridTemplate){
            androidx.car.app.model.GridTemplate tiles=(androidx.car.app.model.GridTemplate)t;
            androidx.car.app.model.GridItem choice=(androidx.car.app.model.GridItem)tiles.getSingleList().getItems().get(i);
            assertNotNull(choice.getImage());rotaryPress(choice.getOnClickDelegate());
        }else{
            androidx.car.app.model.ListTemplate list=(androidx.car.app.model.ListTemplate)t;
            rotaryPress(((androidx.car.app.model.Row)list.getSingleList().getItems().get(i)).getOnClickDelegate());
        }
    }
    @Test public void controllerCanChangeMapAndReturnFromTurnsWithoutTouch()throws Exception{
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        host=TestCarContext.createCarContext(app);
        session=new SessionController(new AutoService.NavigationSession(),host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);shadowOf(Looper.getMainLooper()).idle();
        ScreenManager sm=host.getCarService(ScreenManager.class);
        AutoHome root=(AutoHome)sm.getTop();
        assertFalse("New installs use the navigation arrow",root.map.carMarker());
        int camera=root.map.cameraMode();
        boolean car=root.map.carMarker(),zoom=root.map.autoZoom();
        d.tripLimits(false);
        for(int i:new int[]{0,1,3,2,2}){
            root.options();chooseRow(sm.getTop(),3);chooseRow(sm.getTop(),0);
            assertTrue(sm.getTop() instanceof AutoJourney);
            boolean before=d.showLimits;
            chooseRow(sm.getTop(),i);
            if(i==2&&!before){
                assertFalse(d.showLimits);
                androidx.car.app.model.MessageTemplate ask=(androidx.car.app.model.MessageTemplate)sm.getTop().onGetTemplate();
                rotaryPress(ask.getActions().get(0).getOnClickDelegate());
            }
            assertSame(root,sm.getTop());
            if(i==2)assertNotEquals(before,d.showLimits);
        }
        assertEquals((camera+1)%3,root.map.cameraMode());
        assertNotEquals(car,root.map.carMarker());assertNotEquals(zoom,root.map.autoZoom());
        assertFalse(d.showLimits);assertFalse(new JSONObject(Drive.snapshot).getBoolean("limitsEnabled"));
        root.options();chooseRow(sm.getTop(),3);chooseRow(sm.getTop(),0);
        androidx.car.app.model.ListTemplate display=rows(sm.getTop());
        assertEquals(MapBattery.Mode.TRIP,root.map.batteryMode());
        if(root.limit()>=5)chooseRow(sm.getTop(),4);
        else rotaryPress(display.getActionStrip().getActions().get(0).getOnClickDelegate());
        assertSame(root,sm.getTop());assertEquals(MapBattery.Mode.POWER,root.map.batteryMode());
        root.options();chooseRow(sm.getTop(),0);
        androidx.car.app.model.ListTemplate trip=rows(sm.getTop());
        assertEquals(4,trip.getSingleList().getItems().size());
        androidx.car.app.model.Template full=sm.getTop().onGetTemplate();
        if(full instanceof androidx.car.app.navigation.model.MapWithContentTemplate){
            assertEquals(1,trip.getActionStrip().getActions().size());
            assertNotNull(((androidx.car.app.navigation.model.MapWithContentTemplate)full).getActionStrip());
            rotaryPress(trip.getActionStrip().getActions().get(0).getOnClickDelegate());
        }else rotaryPress(trip.getActionStrip().getActions().get(1).getOnClickDelegate());
        assertTrue(sm.getTop() instanceof AutoDirections);
        androidx.car.app.model.ListTemplate turns=rows(sm.getTop());
        assertEquals(2,turns.getSingleList().getItems().size());
        rotaryPress(turns.getActionStrip().getActions().get(0).getOnClickDelegate());
        assertSame(root,sm.getTop());
    }
    private android.location.Location loc(double lon, double lat, long age, float speed){
        android.location.Location fix = new android.location.Location(LocationManager.GPS_PROVIDER);
        fix.setLongitude(lon); fix.setLatitude(lat); fix.setAccuracy(12f); fix.setSpeed(speed);
        fix.setElapsedRealtimeNanos((d.now()-age)*1000000L);
        return fix;
    }
    @Test public void parallelLegs()throws Exception{
        Road.Point[] p={new Road.Point(-1,51),new Road.Point(-.85,51),
            new Road.Point(-.85,51.0001),new Road.Point(-1,51.0001)};
        Road road=new Road(p,13.05,24);
        double metres=road.miles*Road.METRES;
        JSONArray turns=new JSONArray();
        for(int i=0;i<3;i++)turns.put(new JSONObject()
            .put("distance",i==0?metres*.50:i==1?metres*.50:0).put("duration",i==0?720:i==1?720:0)
            .put("name",i==0?"A40":"M40").put("driving_side","left")
            .put("maneuver",new JSONObject().put("type",i==0?"depart":i==1?"turn":"arrive")
                .put("modifier",i==1?"left":"straight")));
        road.guide=new Guide(road,turns);
        d.road=road;d.routing=false;d.reviewing=false;d.stale=false;
        d.progress=.43;d.here=new Road.Point(-.9901,51);
        Road.Stop stop=new Road.Stop(p[1],"Outbound CCS","50 kW");
        stop.plannedAt=stop.along=stop.distance=road.at[1];stop.count=4;
        d.stations=Collections.singletonList(stop);d.visits.add(stop);d.pinned.add(stop.coords());
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        d.onLocationChanged(loc(-.9901,51,0,10));
        assertEquals(.43,d.progress,.01);assertEquals(1,d.visits.size());
        assertFalse(d.stale);
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        android.location.Location slightlyOff=loc(-.99,51.00008,0,10);
        slightlyOff.setBearing(90f);
        d.onLocationChanged(slightlyOff);
        assertTrue(d.progress<.5&&d.progress>=.43);
        assertSame(stop,d.nextStop());assertTrue(d.pinned.contains(stop.coords()));
        assertFalse(d.stale);assertTrue(AutoHome.live().optBoolean("valid"));
        assertTrue(road.fromStart(new Road.Point(-.9999,51.00009)).along<.1);
        ShadowSystemClock.advanceBy(Duration.ofMinutes(2));
        assertFalse(AutoHome.live().optBoolean("positionFresh"));
        d.onLocationChanged(loc(-.988,51.00009,0,15));
        assertTrue(d.progress<1);assertSame(stop,d.nextStop());
    }
    @Test public void delayedPosition()throws Exception{
        Road.Point p=AutoRenderer.point(d.road,1);
        d.routing=false;d.reviewing=false;
        ShadowSystemClock.advanceBy(Duration.ofSeconds(25));
        d.onLocationChanged(loc(p.lon,p.lat,19000,19f));
        JSONObject out=AutoHome.live();
        assertTrue(d.now()-d.lastFix>=25000);
        assertFalse(out.optBoolean("positionFresh"));assertFalse(new AutoGuidance(out,d).usable);
        assertFalse(d.routing);assertEquals(0,d.progress,0);
        assertFalse(Position.valid(loc(p.lon,p.lat,-1,20),d.now()));
        assertFalse(Position.valid(loc(p.lon,p.lat,8000,20),d.now()));
        assertTrue(Position.valid(loc(p.lon,p.lat,7999,20),d.now()));
    }
    @Test public void outOfOrder()throws Exception{
        d.routing=false;d.reviewing=false;
        d.progress=1;ShadowSystemClock.advanceBy(Duration.ofSeconds(2));
        Road.Point p=AutoRenderer.point(d.road,1);
        d.onLocationChanged(loc(p.lon,p.lat,0,20f));
        Road.Point q=AutoRenderer.point(d.road,.776);
        d.onLocationChanged(loc(q.lon,q.lat,18000,20f));
        d.onLocationChanged(loc(q.lon,q.lat,500,20f)); // within TTL, earlier than last fix
        assertEquals(0,d.here.distance(p),.00001);assertFalse(d.routing);assertFalse(d.stale);
        ShadowSystemClock.advanceBy(Duration.ofSeconds(5));
        d.onLocationChanged(loc(p.lon,p.lat,4000,19f));
        assertEquals(4000,d.now()-d.lastFix);assertFalse(AutoHome.live().optBoolean("speedFresh"));
        ShadowSystemClock.advanceBy(Duration.ofSeconds(4));
        assertFalse(AutoHome.live().optBoolean("positionFresh"));
    }

    @Test public void delayedTransferAndProviderChanges()throws Exception{
        long wall=1798477750900L;
        assertEquals(1798477743L,NbtLink.measurementUtc(wall,30000,22600));
        for(long stamp:new long[]{0,22000,30001,10000})assertEquals(0,NbtLink.measurementUtc(wall,30000,stamp));
        d.reviewing=false;d.routing=false;
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        Road.Point p=AutoRenderer.point(d.road,0);
        d.onLocationChanged(loc(p.lon,p.lat,0,0));
        assertTrue(AutoJourney.stationary(AutoHome.live()));
        long first=d.lastFix;
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        android.location.Location network=loc(p.lon+.1,p.lat,0,0);
        network.setProvider(LocationManager.NETWORK_PROVIDER);d.onLocationChanged(network);
        assertEquals(first,d.lastFix);assertFalse(d.routing);
        android.location.Location poor=loc(p.lon,p.lat,0,0);poor.setSpeedAccuracyMetersPerSecond(8);
        d.onLocationChanged(poor);
        assertFalse(AutoJourney.stationary(AutoHome.live()));
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));d.onLocationChanged(loc(p.lon,p.lat,0,0));
        d.onProviderDisabled(LocationManager.GPS_PROVIDER);
        assertFalse(AutoJourney.stationary(AutoHome.live()));
    }
    @Test public void chargingWithoutTrip()throws Exception{
        controller.destroy();controller=null;
        assertNull(Drive.active);
        host=TestCarContext.createCarContext(app);
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(app,true,false);
        AutoService.NavigationSession service=new AutoService.NavigationSession();
        session=new SessionController(service,host,new Intent(Intent.ACTION_MAIN));
        session.moveToState(Lifecycle.State.RESUMED);
        AutoHome home=(AutoHome)host.getCarService(ScreenManager.class).getTop();
        try {
            for(int i=0;i<12;i++){
                ShadowSystemClock.advanceBy(Duration.ofSeconds(2));
                long stamp=1798477750L+i*2;
                String page=HuReadingTest.page().replace("1798477750 ",""+stamp+" ").replace(" 358194989 "," "+(358194989+i)+" ");
                HuReading h=HuReading.parse(page,stamp,SystemClock.elapsedRealtime());
                assertNotNull(h);
                android.location.Location stopped=new android.location.Location("gps");
                stopped.setSpeed(0f);stopped.setAccuracy(5);stopped.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos());
                stopped.setLatitude(51.5);stopped.setLongitude(-.1);home.map.onLocationChanged(stopped);
                HeadUnitFeed.complete(HeadUnitFeed.generation(),h,null);
            }
            HuReading h=HeadUnitFeed.current();
            assertNotNull(h);
            assertNull(AutoHome.live());assertTrue(AutoJourney.stationary(home.vehicle()));
            assertTrue(AutoEnergy.charge(home.vehicle()).contains("41.1 kW"));
            assertFalse(home.vehicle().optBoolean("valid"));
            for(AutoJourney.Page page:new AutoJourney.Page[]{AutoJourney.Page.RANGE,AutoJourney.Page.PACK, AutoJourney.Page.SESSION,AutoJourney.Page.WHEELS}){
                androidx.car.app.model.Pane pane=((androidx.car.app.model.PaneTemplate)new AutoJourney(home,page).onGetTemplate()).getPane();
                String text=paneText(pane);
                if(page==AutoJourney.Page.SESSION){
                    assertTrue(text,text.contains("41.1 kW")&&text.contains("15 mV"));
                    assertNotNull(pane.getImage());
                }else if(page==AutoJourney.Page.PACK){
                    assertTrue(text,text.contains("19.3")&&text.contains("21.2")&&text.contains("15 mV"));
                    assertEquals(1,pane.getActions().size());
                }else if(page==AutoJourney.Page.WHEELS)assertTrue(text,text.contains("2.25 bar")&&text.contains("17 °C"));
                else assertTrue(text,text.contains("97 mi")&&text.contains("67.3%"));
            }
            ShadowSystemClock.advanceBy(Duration.ofSeconds(4));
            assertFalse(AutoJourney.stationary(home.vehicle()));assertEquals("",AutoEnergy.charge(home.vehicle()));
            android.location.Location moving=new android.location.Location("gps");
            moving.setSpeed(12);moving.setAccuracy(6);moving.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos());
            home.map.onLocationChanged(moving);assertFalse(AutoJourney.stationary(home.vehicle()));
            HeadUnitFeed.configure(app,false,false);assertNull(home.vehicle());
        }finally{
            session.moveToState(Lifecycle.State.DESTROYED);session=null;
            HeadUnitFeed.configure(app,false,false);
            NbtLink.prefs(app).edit().remove("bssid").apply();
        }
    }
    @Test public void absentSpeedNearStation()throws Exception{
        d.routing=false;d.reviewing=false;d.progress=6.995;
        Road.Stop stop=d.stations.get(0);stop.plannedAt=7;
        d.visits.add(stop);
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        android.location.Location fix=loc(stop.lon,stop.lat,0,0);
        fix.removeSpeed();d.onLocationChanged(fix);
        assertFalse(d.waitingAtCharger);assertFalse(AutoHome.live().optBoolean("speedFresh"));
        ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
        d.onLocationChanged(loc(stop.lon,stop.lat,0,0));
        assertTrue(d.waitingAtCharger);
    }
    static void record(File f,String name,byte[] bytes)throws Exception{
        f.mkdirs();
        try(FileOutputStream out=new FileOutputStream(new File(f,name))){out.write(bytes);}
    }
    @Test public void trainedTransfer()throws Exception{
        long utc=1798477750L;
        d.receiveHeadUnit(HuReadingTest.example(d.now()));
        double flat=AutoHome.live().getDouble("use");
        d.airProfile=AirProfileTest.trained();d.publish();
        JSONObject s=AutoHome.live();
        assertNull(d.road.guide.weather);
        assertTrue(s.getDouble("use")>flat);
        File root=new File("build/test-exports");
        record(root,"energy.txt",String.format(Locale.ROOT,"%.8f %.8f",s.getDouble("use"),s.getDouble("arrival")).getBytes(StandardCharsets.UTF_8));
        File folder=new File(root,"cold");
        record(folder,"route0.wlr",NbtTrip.route(d.road,"Oxford",211,utc,d.energy.capacity,3.7,12,80,d.cruise));
        record(folder,"updates.wlf",NbtTrip.feed(211,utc,d.road,0,null,0,Collections.emptyList(),Collections.emptyList(),Collections.emptySet(),null,d.cruise,d.modelFactor));
        Road.Point a=d.road.line[0],b=d.road.line[d.road.line.length-1];
        String page=String.format(Locale.ROOT,"COMPANION\tready\ntext\tWayline link %08x %08x R %d,%d,%d,%d\n",211,utc,Math.round(1e6*a.lat),Math.round(1e6*a.lon),Math.round(1e6*b.lat),Math.round(1e6*b.lon));
        NbtRequest r=NbtRequest.read(page,utc,utc);
        assertNotNull(r);
        AutoProfile.save(app,"{\"capacity\":37.9,\"soh\":80,\"efficiency\":3.1,\"preferredTarget\":85,\"reserve\":15}");
        Energy car=AutoProfile.vehicle(AutoProfile.saved(app));
        assertEquals(30.32,car.capacity,1e-6);
        byte[] dial=r.preview(d.road,utc,car,d.cruise);
        assertArrayEquals(NbtTrip.route(d.road,"iDrive destination",211,utc,30.32,3.1,15,85,d.cruise),dial);
        record(new File(root,"dial"),"route0.wlr",dial);
        record(new File(root,"custom"),"route0.wlr",NbtTrip.route(d.road,"Oxford",211,utc,30.32,3.1,12,80,d.cruise));
    }
    @Test public void warmTransferWithAndWithoutOnlineWeather()throws Exception{
        long utc=1798477750L;
        String page=HuReadingTest.page().replace(" 1560 80 "," 1560 230 ");
        HuReading h=HuReading.parse(page,utc,d.now());
        assertEquals(23,h.outside,0);
        d.airProfile=AirProfileTest.trained();
        for(int g=0;g<4;g++)d.airProfile.cells[g][5].add(100,22.5,25);
        d.receiveHeadUnit(h);
        double previous=0;
        for(int id=212;id<=213;id++){
            if(id==213)d.road.guide.weather=new Conditions(new Conditions.Sample(10,23,1,0,0),
                    new Conditions.Sample(35,18,2,12,270));
            d.publish();
            JSONObject s=AutoHome.live();
            double use=s.getDouble("use");
            if(id==213)assertNotEquals(previous,use,.01);
            previous=use;
            File folder=new File("build/test-exports",id==212?"warm":"forecast");
            record(folder,"energy.txt",String.format(Locale.ROOT,"%.8f %.8f",use,s.getDouble("arrival")).getBytes(StandardCharsets.UTF_8));
            record(folder,"route0.wlr",NbtTrip.route(d.road,"Oxford",id,utc,d.energy.capacity,3.7,12,80,d.cruise));
            record(folder,"updates.wlf",NbtTrip.feed(id,utc,d.road,0,null,0,Collections.emptyList(),
                    Collections.emptyList(),Collections.emptySet(),null,d.cruise,d.modelFactor));
        }
    }
    @Test public void passingAChargerRequiresSuccessivePositions(){
        d.reviewing=false;d.routing=false;d.progress=7.125;
        Road.Stop stop=d.stations.get(0);stop.plannedAt=7;d.visits.add(stop);
        for(int i=0;i<2;i++){
            ShadowSystemClock.advanceBy(Duration.ofSeconds(1));
            Road.Point p=AutoRenderer.point(d.road,7.13+i*.01);
            d.onLocationChanged(loc(p.lon,p.lat,0,16));
            assertEquals(i==0?1:0,d.visits.size());
        }
    }
}
