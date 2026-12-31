package dev.wayline;

import static org.junit.Assert.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.model.*;
import androidx.car.app.navigation.*;
import androidx.car.app.navigation.model.*;
import androidx.car.app.testing.*;
import androidx.car.app.testing.navigation.TestNavigationManager;
import androidx.lifecycle.Lifecycle;
import org.json.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.LooperMode;
import static org.robolectric.Shadows.shadowOf;
import java.util.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@LooperMode(LooperMode.Mode.PAUSED)
public class CarSessionTest {
    TestCarContext host;
    Context app;
    @Before public void setup(){
        app=RuntimeEnvironment.getApplication();
        host=TestCarContext.createCarContext(app);
        Drive.active=null;Drive.snapshot="";
    }
    @After public void clear(){Drive.active=null;Drive.snapshot="";}
    @Test public void carLauncherResolvesExactlyOneProjectedNavigationApp()throws Exception{
        PackageManager pm=app.getPackageManager();
        Intent request=new Intent("androidx.car.app.CarAppService")
                .addCategory("androidx.car.app.category.NAVIGATION").setPackage(app.getPackageName());
        List<ResolveInfo> handlers=pm.queryIntentServices(request,PackageManager.GET_META_DATA);
        assertEquals(1,handlers.size());
        ServiceInfo link=handlers.get(0).serviceInfo;
        assertTrue(link.exported);
        assertEquals(AutoService.class.getName(),link.name);
        assertEquals("Wayline Auto",link.loadLabel(pm).toString());
        assertNotNull(link.loadIcon(pm));
        ApplicationInfo info=pm.getApplicationInfo(app.getPackageName(),PackageManager.GET_META_DATA);
        int desc=info.metaData.getInt("com.google.android.gms.car.application");
        assertEquals(R.xml.automotive_app_desc,desc);
        boolean template=false;
        try(android.content.res.XmlResourceParser xml=app.getResources().getXml(desc)){
            while(xml.next()!=org.xmlpull.v1.XmlPullParser.END_DOCUMENT)
                if(xml.getEventType()==org.xmlpull.v1.XmlPullParser.START_TAG&&"uses".equals(xml.getName()))
                    template|="template".equals(xml.getAttributeValue(null,"name"));
        }
        assertTrue(template);
        assertNotNull(pm.getLaunchIntentForPackage(app.getPackageName()));
        assertFalse(HeadUnitFeed.enabled(app));
        AutoHome first=new AutoHome(host,null);
        Row live=(Row)((ListTemplate)first.onGetTemplate()).getSingleList().getItems().get(0);
        assertEquals("Live i3",live.getTitle().toString());assertNotNull(live.getOnClickDelegate());
        assertEquals(Action.BACK,((PaneTemplate)new AutoCockpit(first).onGetTemplate()).getHeaderAction());
    }
    @Test public void productionHostValidationIsPresent(){
        String[] hosts=app.getResources().getStringArray(R.array.wayline_auto_hosts);
        assertEquals(3,hosts.length);
        for(String host:hosts)assertTrue(host.endsWith(",com.google.android.projection.gearhead"));
        org.robolectric.android.controller.ServiceController<AutoService> service=Robolectric.buildService(AutoService.class).create();
        try{
            androidx.car.app.validation.HostValidator validator=service.get().createHostValidator();
            assertNotNull(validator);
            assertFalse(validator.isValidHost(new HostInfo("dev.wayline.unregistered",30212)));
        }
        finally{service.destroy();}
    }
    @Test public void noBluetoothPermissions()throws Exception{
        assertEquals("dev.wayline.autopreview",host.getPackageName());
        PackageInfo info=app.getPackageManager().getPackageInfo(app.getPackageName(),PackageManager.GET_PERMISSIONS);
        for(String p:info.requestedPermissions)assertFalse(p,p.contains("BLUETOOTH"));
        assertTrue(Arrays.asList(info.requestedPermissions).contains("androidx.car.app.NAVIGATION_TEMPLATES"));
    }
    static JSONObject road()throws Exception{
        return new JSONObject().put("name","Oxford").put("turn","Take the second exit").put("kind","roundabout")
            .put("drivingSide","left").put("road","A40").put("metres",586).put("roundExit",2).put("minutes",25)
            .put("arrival",34.4).put("soc",67.3).put("live",true).put("batteryKnown",true).put("miles",14)
            .put("valid",true).put("positionFresh",true).put("speedFresh",true).put("gpsAccuracy",5).put("reserve",12).put("tripId","test").put("routeVersion",5);
    }
    @Test public void sharedStopUsesTheNextChargerAndRejectsAmbiguousOrOldTrips()throws Exception{
        JSONObject s=road().put("external",true).put("legShared",true);
        assertTrue(AutoCockpit.Snapshot.sharedTrip(s).contains("Oxford"));
        for(String key:new String[]{"valid","positionFresh","live","batteryKnown","legShared","external"}){
            s.put(key,false);assertEquals(key,"",AutoCockpit.Snapshot.sharedTrip(s));s.put(key,true);
        }
        for(String key:new String[]{"review","editing","mapsPending","simulation"}){
            s.put(key,true);assertEquals(key,"",AutoCockpit.Snapshot.sharedTrip(s));s.put(key,false);
        }
        JSONObject stop=new JSONObject().put("name","Oxford Services").put("distance",7.2).put("arrival",18.9);
        JSONObject plan=new JSONObject().put("possible",true).put("active",true).put("finalPct",29)
                .put("rows",new JSONArray().put(stop));
        s.put("plan",plan);
        String leg=AutoCockpit.Snapshot.sharedTrip(s);
        assertTrue(leg,leg.contains("Oxford Services")&&leg.contains("18%")&&!leg.contains("29%"));
        plan.put("active",false);assertEquals("",AutoCockpit.Snapshot.sharedTrip(s));
        plan.put("active",true);stop.put("arrival",-3);assertEquals("",AutoCockpit.Snapshot.sharedTrip(s));
    }
    @Test public void delayedHeadUnitPowerMustFallWithinTheStationaryWindow(){
        ChargeDetection detector=new ChargeDetection();
        detector.motion(900,10);
        detector.motion(1000,0);
        assertFalse(detector.stopped(999));
        for(int i=1000;i<=15000;i+=1000){
            detector.motion(i,0);
            if(i%2000==0)detector.sample(i-900,41.1);
            if(i<11000)assertFalse(detector.confirmed(i));
        }
        assertTrue(detector.confirmed(15000));
        assertFalse(detector.confirmed(21000));
        detector.motion(22000,4);
        assertFalse(detector.confirmed(22001));
        detector.motion(24000,0);
        detector.sample(21000,35);
        assertEquals(0,detector.session(24000));
        detector.motion(34000,0);
        assertFalse(detector.stopped(32000));
    }
    @Test public void ordinaryTurnsHaveImagesWithoutLaneData()throws Exception{
        JSONObject data=road().put("kind","turn").put("side","slight left").put("turn","Bear left");
        Step step=new AutoGuidance(data,null).info.getCurrentStep();
        assertNotNull(step.getManeuver().getIcon());
        assertEquals(Maneuver.TYPE_TURN_SLIGHT_LEFT,step.getManeuver().getType());
        assertEquals(Maneuver.TYPE_U_TURN_RIGHT,AutoGuidance.maneuver(data.put("side","uturn")).getType());
        assertEquals(Maneuver.TYPE_U_TURN_LEFT,AutoGuidance.maneuver(data.put("drivingSide","right")).getType());
        for(String kind:new String[]{"off ramp","on ramp","fork","merge","turn","roundabout","arrive","charging stop"}){
            data.put("kind",kind).put("side","right");
            assertNotNull(kind,AutoGuidance.maneuver(data).getIcon());
        }
    }
    @Test public void overviewFitsEveryRemainingBendInSplitAndFullWidths(){
        Road route=new Road(new Road.Point[]{new Road.Point(-.25,51.5),new Road.Point(-.66,51.38),
                new Road.Point(-.96,51.83),new Road.Point(-1.257,51.75)},65,75);
        for(int width:new int[]{506,888,1336}){
            android.graphics.Rect area=new android.graphics.Rect(430,42,430+width,472);
            for(double progress:new double[]{0,21,route.miles-.01}){
                AutoRenderer.Camera cam=AutoRenderer.Camera.fit(route,progress,area,1800,516);
                assertFalse(cam.perspective);
                for(double at=progress;at<=route.miles;at+=.25){
                    cam.project(AutoRenderer.point(route,at));
                    assertTrue(area.contains(Math.round(cam.x),Math.round(cam.y)));
                }
            }
        }
    }
    @Test public void tripPagesAvoidStaleForecastsAndDistinguishSamples()throws Exception{
        JSONObject s=road().put("use",4);
        assertTrue(AutoJourney.destination(s).contains("34%"));
        assertEquals("3.5 mi/kWh estimated",AutoJourney.efficiency(s));
        s.put("rollingWhKm",155).put("powerLive",true).put("speed",54);
        assertEquals("3.5 mi/kWh estimated",AutoJourney.efficiency(s));
        assertEquals("4.0 mi/kWh recently",AutoJourney.recent(s.put("positionFresh",true)));
        assertEquals("",AutoJourney.recent(s.put("positionFresh",false)));
        s.put("positionFresh",true);
        assertFalse(AutoJourney.stationary(s));
        assertTrue(AutoJourney.stationary(s.put("speed",0)));
        s.put("live",false);
        assertFalse(AutoJourney.destination(s).contains("%"));
        assertFalse(AutoJourney.stops(s).contains("%"));
        assertFalse(AutoJourney.efficiency(s).contains("kWh"));
        assertFalse(AutoJourney.stationary(s.put("positionFresh",false)));
        assertEquals("No current reading",AutoJourney.tyre(null,0));
        AutoHome home=new AutoHome(host,null);
        for(AutoJourney.Page p:AutoJourney.Page.values()){
            Template page=new AutoJourney(home,p).onGetTemplate();
            assertTrue(p.toString(),AutoJourney.pane(p)?page instanceof PaneTemplate:page instanceof ListTemplate);
        }
    }
    @Test public void guidanceAndExpiry()throws Exception{
        JSONObject trip=road();
        assertEquals("",AutoDriveHud.eventText(trip.put("linkMinutes",11)));
        assertEquals("iDrive link · 10 min left",AutoDriveHud.eventText(trip.put("linkMinutes",10)));
        AutoGuidance g=new AutoGuidance(trip,null);
        assertTrue(g.usable);assertEquals(2,g.info.getCurrentStep().getManeuver().getRoundaboutExitNumber());
        assertEquals(Maneuver.TYPE_ROUNDABOUT_ENTER_AND_EXIT_CW,g.info.getCurrentStep().getManeuver().getType());
        assertEquals("34% at arrival",g.summary);
        assertEquals(1,g.trip.getSteps().size());assertEquals(1,g.trip.getDestinations().size());
        trip.put("plan",new JSONObject().put("possible",true).put("active",true).put("minutes",12).put("finalPct",45));
        g=new AutoGuidance(trip,null);
        assertEquals(37*60,g.arrival.getRemainingTimeSeconds());assertEquals("45% at arrival",g.summary);
        trip.getJSONObject("plan").put("rows",new JSONArray().put(new JSONObject().put("target",83)));
        assertEquals("45% arrival · Charge to 83%",new AutoGuidance(trip,null).summary);
        trip.getJSONObject("plan").getJSONArray("rows").getJSONObject(0).put("arrival",85);
        assertEquals("45% at arrival",new AutoGuidance(trip,null).summary);
        trip.put("plan",new JSONObject().put("possible",true).put("active",false).put("rows",new JSONArray().put(new JSONObject())));
        assertTrue(Double.isNaN(EnergyWidget.arrival(trip)));
        assertEquals("Charge stop needed",new AutoGuidance(trip,null).summary);
        trip.put("plan",new JSONObject().put("possible",false));
        assertTrue(Double.isNaN(EnergyWidget.arrival(trip)));
        trip.put("live",false);g=new AutoGuidance(trip,null);
        assertEquals("",g.summary);assertTrue(g.usable);assertTrue(Double.isNaN(EnergyWidget.arrival(trip)));
        trip.put("positionFresh",false);g=new AutoGuidance(trip,null);
        assertFalse(g.usable);assertTrue(g.info.isLoading());assertTrue(g.trip.isLoading());
    }
    @Test public void unearnedChargeIsNeverAnOnwardArrival()throws Exception{
        JSONObject here=new JSONObject().put("name","First").put("target",75).put("arrival",18).put("distance",0);
        JSONObject next=new JSONObject().put("name","Second").put("target",62).put("arrival",40)
                .put("directPct",-17).put("reachable",false).put("minutes",15).put("distance",41);
        JSONArray rows=new JSONArray().put(here).put(next);
        JSONObject s=road().put("soc",18).put("chargingNow",true).put("external",true).put("legShared",true)
                .put("plan",new JSONObject().put("possible",true).put("active",true).put("finalPct",22).put("rows",rows));
        for(int i=0;i<2;i++){
            assertTrue(Double.isNaN(EnergyWidget.arrival(s)));
            assertEquals("",AutoCockpit.Snapshot.sharedTrip(s));
            assertEquals("Charge to 75% first",AutoCockpit.Snapshot.routeStatus(s));
            assertEquals("Charge to 75% first",AutoJourney.stops(s));
            assertEquals("Charge to 75% first",AutoEnergy.destination(s));
            assertNull(MapBattery.read(s,MapBattery.Mode.TRIP));
            assertEquals("Charge to 75% first",MapBattery.read(s.put("external",false),MapBattery.Mode.TRIP).first);
            s.put("external",true).put("soc",75);
            assertEquals(22,EnergyWidget.arrival(s),0);
            assertTrue(AutoJourney.stops(s).startsWith(i==0?"Second":"No further stop"));
            s.put("soc",18);
            rows.remove(1);
        }
    }
    @Test public void greenMaxOnlyFollowsAFreshMatchedLeg()throws Exception{
        JSONObject s=road().put("speed",80).put("gpsTime",1000).put("speedUntil",5100).put("limitUnit","mph")
                .put("speedLimit",70).put("ceiling",96).put("metric",true).put("roadCeiling",60);
        assertEquals(60,AutoRange.reserveCap(s,2000,2100));
        assertEquals(60,AutoRange.sharedMax(s,2000,2100).value);
        s.put("speedLimit",50);
        assertEquals(50,AutoRange.sharedMax(s,2000,2100).value);
        s.put("external",true);
        assertNull(AutoRange.sharedMax(s,2000,2100));
        s.put("legShared",true);
        assertEquals(50,AutoRange.sharedMax(s,2000,2100).value);
        assertNull(AutoRange.sharedMax(s,5000,2100));
        assertNull(AutoRange.sharedMax(s,2000,5100));
        for(String key:new String[]{"valid","live","positionFresh","speedFresh","batteryKnown","legShared","limitsEnabled"}){
            s.put(key,false);assertNull(key,AutoRange.sharedMax(s,2000,2100));s.put(key,true);
        }
        for(String key:new String[]{"simulation","editing","mapsPending","review","motionBlocked","aboard","chargingNow"}){
            s.put(key,true);assertNull(key,AutoRange.sharedMax(s,2000,2100));s.put(key,false);
        }
        for(int unavailable:new int[]{-1,0})assertNull(AutoRange.sharedMax(s.put("roadCeiling",unavailable),2000,2100));
    }
    @Test public void liveI3KeepsFocusWhileDrivingAndWhenAnotherNavigatorTakesOver()throws Exception{
        SystemClock.sleep(90000);
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(app,true,false);
        AutoService.NavigationSession session=new AutoService.NavigationSession();
        SessionController control=new SessionController(session,host,new Intent(Intent.ACTION_MAIN));
        control.moveToState(Lifecycle.State.RESUMED);
        try{
            int token=HeadUnitFeed.generation();
            ScreenManager stack=host.getCarService(ScreenManager.class);
            AutoHome home=(AutoHome)stack.getTop();
            JSONObject shared=road().put("external",true).put("speed",65).put("speedFresh",true);
            home.update(shared,null);
            PaneTemplate opened=(PaneTemplate)home.onGetTemplate();
            assertEquals("Live i3",opened.getTitle().toString());
            assertNull(opened.getHeaderAction());
            assertEquals("Navigate",opened.getActionStrip().getActions().get(0).getTitle().toString());
            assertNotNull(opened.getActionStrip().getActions().get(0).getOnClickDelegate());
            assertEquals(1,opened.getActionStrip().getActions().size());
            assertNull(opened.getPane().getImage());
            home.navigate();
            ListTemplate navigation=(ListTemplate)stack.getTop().onGetTemplate();
            assertEquals("Navigate",navigation.getTitle().toString());
            assertEquals(Action.BACK,navigation.getHeaderAction());
            stack.pop();assertSame(home,stack.getTop());
            session.onStopNavigation();
            List<String> stable=Arrays.asList("Battery and range","Energy","Trip and conditions");
            for(int i=0;i<25;i++){
                SystemClock.sleep(2000);
                long stamp=1798477750L+i;
                String page=HuReadingTest.page().replace("1798477750 ",stamp+" ").replace(" S 673 "," S "+(673-i)+" ");
                if(i%2==0)page=page.replace(" 1113 "," -410 ");
                HuReading h=HuReading.parse(page,stamp,SystemClock.elapsedRealtime());
                assertNotNull(h);
                HeadUnitFeed.complete(token,h,null);
                home.update(shared,null);
                PaneTemplate screen=(PaneTemplate)home.onGetTemplate();
                assertEquals("Live i3",screen.getTitle().toString());
                Pane pane=screen.getPane();
                assertEquals(stable.size(),pane.getRows().size());
                assertEquals(2,pane.getActions().size());
                assertNotNull(pane.getImage());
                for(int j=0;j<stable.size();j++)assertEquals(stable.get(j),pane.getRows().get(j).getTitle().toString());
                assertTrue(pane.getRows().get(0).getTexts().get(0).toString().contains(HuReading.fmt(h.soc,"%.1f%%")));
                String power=pane.getRows().get(1).getTexts().get(0).toString();
                assertTrue(power,power.contains(i%2==0?"15.1 kW out":"41.1 kW in"));
                assertFalse(power.contains("charging"));
                assertNull(Drive.active);
                assertSame(home,stack.getTop());
                assertEquals(1,stack.getStackSize());
                if(i==11)control.moveToState(Lifecycle.State.CREATED);
                if(i==12)control.moveToState(Lifecycle.State.RESUMED);
                assertEquals(token,HeadUnitFeed.generation());
            }
            SystemClock.sleep(HuReading.LINK_MS);
            Pane gone=((PaneTemplate)home.onGetTemplate()).getPane();
            assertNull(gone.getImage());
            for(int i=0;i<stable.size();i++){
                Row r=gone.getRows().get(i);
                assertEquals(stable.get(i),r.getTitle().toString());
                assertFalse(r.getTexts().toString().contains("kW"));
                assertFalse(r.getTexts().toString().contains(" mi"));
                assertFalse(r.getTexts().toString().contains("°C"));
                assertFalse(r.getTexts().toString().contains("%"));
            }
            assertSame(home,stack.getTop());
            assertEquals(0,((TestNavigationManager)host.getCarService(NavigationManager.class)).getNavigationStartedCount());
        }finally{control.moveToState(Lifecycle.State.DESTROYED);}
        assertNull(HeadUnitFeed.current());
    }

    @Test public void projectedSessionAloneKeepsTheFeedWithoutAHandsetScreenOrRoute(){
        // Inject at the Companion delivery boundary with the looper paused. No network calls.
        SystemClock.sleep(30000);
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(app,true,false);
        Object handset=new Object();
        HeadUnitFeed.watch(app,handset);
        AutoService.NavigationSession session=new AutoService.NavigationSession();
        SessionController control=new SessionController(session,host,new Intent(Intent.ACTION_MAIN));
        control.moveToState(Lifecycle.State.RESUMED);
        try{
            int token=HeadUnitFeed.generation();
            HeadUnitFeed.leave(handset);
            assertNull(Drive.active);
            assertEquals(token,HeadUnitFeed.generation());
            HeadUnitFeed.complete(token,HuReadingTest.example(SystemClock.elapsedRealtime()),null);
            assertEquals("Live iDrive · SME",HeadUnitFeed.status(app));
            AutoHome home=(AutoHome)host.getCarService(ScreenManager.class).getTop();
            ListTemplate projected=(ListTemplate)new AutoHome.Options(home).onGetTemplate();
            Row battery=(Row)projected.getSingleList().getItems().get(0);
            assertEquals("BMW i3  ·  Battery",battery.getTitle().toString());
            assertTrue(battery.getTexts().get(0).toString().contains("67.3%"));
            assertTrue(battery.getTexts().get(0).toString().contains("8.0 °C"));
            // Another valid page can arrive after leaving the handset view.
            String later=HuReadingTest.page().replace(" S 673 "," S 674 ").replace("1798477750 ","1798477751 ");
            HuReading update=HuReading.parse(later,1798477751L,SystemClock.elapsedRealtime());
            assertNotNull(update);
            HeadUnitFeed.complete(token,update,null);
            assertTrue(HeadUnitFeed.details(app).contains("67.4%"));
            SystemClock.sleep(HuReading.LINK_MS);
            assertNull(HeadUnitFeed.current());
            assertFalse(HeadUnitFeed.details(app).contains("67.4%"));
        }finally{
            control.moveToState(Lifecycle.State.DESTROYED);
            HeadUnitFeed.leave(handset);
            HeadUnitFeed.configure(app,false,false);
            NbtLink.prefs(app).edit().remove("bssid").apply();
        }
        assertNull(AutoService.visible);
        assertNull(HeadUnitFeed.current());
    }
    @Test public void hostCreatesAndClosesSurfaceAndSession()throws Exception{
        AutoService.NavigationSession s=new AutoService.NavigationSession();
        SessionController control=new SessionController(s,host,new Intent(Intent.ACTION_MAIN));
        control.moveToState(Lifecycle.State.RESUMED);
        try{
            shadowOf(Looper.getMainLooper()).idle();
            assertNotNull(((TestAppManager)host.getCarService(AppManager.class)).getSurfaceCallback());
            assertSame(s,AutoService.visible);
            AutoHome home=(AutoHome)host.getCarService(ScreenManager.class).getTop();
            assertTrue(home.onGetTemplate() instanceof ListTemplate);
            assertFalse(home.simulate);s.onAutoDriveEnabled();assertTrue(home.simulate);
            home.simulate=false;
            JSONObject active=road();
            home.update(active,new AutoGuidance(active,null));
            NavigationTemplate template=(NavigationTemplate)home.onGetTemplate();
            assertEquals(4,template.getActionStrip().getActions().size());
            assertNotNull(template.getDestinationTravelEstimate());
            assertTrue(template.getNavigationInfo() instanceof RoutingInfo);
            Template menu=new AutoHome.Options(home).onGetTemplate();
        assertTrue(menu instanceof ListTemplate||menu instanceof GridTemplate||menu instanceof androidx.car.app.navigation.model.MapWithContentTemplate);
            assertTrue(new AutoPlaces(home,"").onGetTemplate() instanceof SearchTemplate);
            Template nearby=new AutoStops(home,false).onGetTemplate();
        assertTrue(nearby instanceof ListTemplate||nearby instanceof androidx.car.app.navigation.model.MapWithContentTemplate);
            assertTrue(new AutoHome.Confirm(host,"Charger","Add this stop?","Add",()->{}).onGetTemplate() instanceof MessageTemplate);
            s.onNewIntent(new Intent(CarContext.ACTION_NAVIGATE,Uri.parse("geo:0,0?q=51.75,-1.25(Oxford)")));
            shadowOf(Looper.getMainLooper()).idle();
            assertTrue(host.getCarService(ScreenManager.class).getTop() instanceof AutoHome.Confirm);
        }finally{control.moveToState(Lifecycle.State.DESTROYED);}
        assertNull(AutoService.visible);
        assertNull(((TestAppManager)host.getCarService(AppManager.class)).getSurfaceCallback());
    }
    @Test public void incomingGeoIsAProposalOnly()throws Exception{
        AutoPlaces.Place p=AutoPlaces.intent(new Intent(CarContext.ACTION_NAVIGATE,Uri.parse("geo:0,0?q=51.752,-1.25(Oxford)")));
        assertTrue(p.valid());assertEquals("Oxford",p.name);
        assertEquals("Fleet Services",AutoPlaces.intent(new Intent(Intent.ACTION_VIEW,Uri.parse("geo:0,0?q=Fleet+Services"))).name);
        assertNull(AutoPlaces.intent(new Intent(Intent.ACTION_VIEW,Uri.parse("https://example.com/?q=foo"))));
        assertNull(AutoPlaces.parse("91,181"));assertNull(AutoPlaces.parse("0,0"));
        assertTrue(AutoPlaces.parse("52.1, -1.02").valid());
        AutoPlaces.remember(app,p);AutoPlaces.remember(app,p);
        assertEquals(1,AutoPlaces.recent(app).size());
        AutoProfile.save(app,new JSONObject().put("adapter","not-a-reader").put("soc",96).put("capacity",37.9)
            .put("reserve",17).put("efficiency",55).put("key","secret").toString());
        JSONObject options=AutoProfile.options(app,p);
        assertEquals(17,options.getInt("reserve"));assertEquals(3.7,options.getDouble("efficiency"),0);
        assertFalse(options.has("key"));assertFalse(options.has("adapter"));assertFalse(options.has("soc"));
        assertTrue(options.getBoolean("headUnit"));assertFalse(options.getBoolean("maps"));
    }
    @Test public void ccsDataDoesNotAssumeAvailabilityOrRange()throws Exception{
        JSONObject s=road();
        JSONObject near=new JSONObject().put("id","near").put("arrival",34.1).put("reachable",true).put("distance",1.0)
            .put("power","22kW;150kW").put("free",-1);
        JSONObject next=new JSONObject().put("id","far").put("arrival",6).put("distance",5.0).put("free",2);
        s.put("stops",new JSONArray().put(near).put(next));
        assertTrue(AutoStops.fits(near,s));assertFalse(AutoStops.fits(next,s));
        assertTrue(AutoStops.accept(3,near,s));assertFalse(AutoStops.accept(2,near,s));
        assertTrue(AutoStops.notes(near,s,false).contains("Availability unknown"));
        near.put("free",0);assertFalse(AutoStops.fits(near,s));
        near.put("free",1);
        s.put("plan",new JSONObject().put("active",true).put("rows",new JSONArray().put(near)));
        assertEquals(2,AutoStops.rows(s).size());
        s.put("live",false);
        assertEquals(2,AutoStops.rows(s).size());
        assertFalse(AutoStops.fits(near,s));assertFalse(AutoStops.notes(near,s,false).contains("%"));
        s.put("positionFresh",false);assertTrue(AutoStops.rows(s).isEmpty());
    }
    @Test public void cdsRequiresVerificationAndResetsOnForget()throws Exception{
        long now=90000;
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(app,true,false);
        HuReading h=HuReading.parse(HuReadingTest.page().replace(" S 673 "," C 655 "),1798477750L,now);
        assertFalse(HeadUnitFeed.usable(app,h,now));assertTrue(HeadUnitFeed.usable(app,HuReadingTest.example(now),now));
        HeadUnitFeed.configure(app,true,true);
        assertTrue(HeadUnitFeed.usable(app,h,now));assertFalse(HeadUnitFeed.usable(app,h,now+8000));
        HeadUnitFeed.configure(app,false,false);assertFalse(HeadUnitFeed.verified(app));
    }

    @Test public void chargingTemplateRequiresMeasuredPowerAndStoppedPosition()throws Exception{
        JSONObject s=road().put("speed",0).put("powerLive",true).put("kw",41.096)
                .put("chargeStats",new JSONObject().put("receiving",true).put("minutes",9).put("target",80));
        assertEquals("41.1 kW into battery  ·  ~9 min to 80%",AutoEnergy.charge(s));
        assertEquals("",AutoEnergy.charge(s.put("speedFresh",false)));
        assertEquals("",AutoEnergy.charge(s.put("speedFresh",true).put("gpsAccuracy",70)));
        assertEquals("",AutoEnergy.charge(s.put("gpsAccuracy",4).put("speed",6)));
        assertEquals("",AutoEnergy.charge(s.put("speed",0).put("live",false)));
        assertEquals("",AutoEnergy.charge(s.put("live",true).put("powerLive",false)));
        assertEquals("",AutoEnergy.charge(s.put("powerLive",true).put("positionFresh",false)));
        assertTrue(new AutoEnergy(new AutoHome(host,null)).onGetTemplate() instanceof ListTemplate);
    }
    @Test public void fullSuggestionAndActiveNextAreDifferentActions()throws Exception{
        JSONObject s=road();
        JSONArray rows=new JSONArray();
        for(String key:new String[]{"two","three"})rows.put(new JSONObject().put("leg",19).put("id",key).put("distance",20)
            .put("safe",true).put("arrival",15).put("free",-1));
        JSONObject plan=new JSONObject().put("possible",true).put("active",false).put("rows",rows);
        s.put("plan",plan);
        assertNull(AutoStops.next(s));assertEquals("two|three",AutoStops.proposal(s));
        rows.getJSONObject(1).put("free",0);assertEquals("",AutoStops.proposal(s));
        rows.getJSONObject(1).put("free",1);
        assertEquals("",AutoStops.proposal(s.put("editing",true)));
        s.put("editing",false);assertEquals("",AutoStops.proposal(s.put("positionFresh",false)));
        s.put("positionFresh",true);
        plan.put("active",true);assertEquals("",AutoStops.proposal(s));
        assertEquals("two",AutoStops.next(s).getString("id"));
        assertEquals("three",AutoStops.next(s.put("chargingNow",true)).getString("id"));
        JSONObject site=new JSONObject().put("arrival",17).put("free",1).put("reachable",true).put("reachableWithStops",false);
        assertFalse(AutoStops.fits(site,s));
    }
    @Test public void batterySourcesAndShortPaneHaveDistinctLabels()throws Exception{
        JSONObject s=road().put("capacity",34.11).put("efficiency",3.7).put("bmwRangeKm",141);
        AutoRange r=new AutoRange(s);
        assertEquals("88 mi",r.miles(r.bmwMiles));assertEquals("70 mi",r.miles(r.safe()));
        assertEquals("85 mi",r.miles(r.estimate()));assertEquals(22.954,r.stored(),.01);
        assertEquals("34% arrival",r.leg(s,true));
        s.put("plan",new JSONObject().put("possible",true).put("active",false)
            .put("rows",new JSONArray().put(new JSONObject())));
        assertEquals("Stop needed",AutoRange.outlook(s));
        assertEquals(0,new AutoRange(s.put("soc",7)).safe(),0);
        r=new AutoRange(s.put("metric",true));
        assertEquals("141 km",r.miles(r.bmwMiles));
        s.put("live",false);
        assertFalse(new AutoRange(s).known);
        assertTrue(Double.isNaN(new AutoRange(s).safe()));
        assertEquals("",AutoRange.outlook(s));
        assertEquals("—",new AutoRange(s).miles(new AutoRange(s).bmwMiles));
    }
    @Test public void speedUsesOnlyFreshFixAndMatchingLimit()throws Exception{
        JSONObject s=road().put("speed",68.4).put("gpsTime",1000)
            .put("gpsAccuracy",5).put("speedFresh",true);
        assertEquals(43,AutoRange.speed(s,1700));assertEquals(-1,AutoRange.limit(s,1700));
        s.put("limitUnit","mph").put("speedLimit",50);
        assertEquals(50,AutoRange.limit(s,1700));
        assertEquals(-1,AutoRange.limit(s,5000));assertEquals(-1,AutoRange.speed(s,999));
        s.put("metric",true);assertEquals(43,AutoRange.speed(s,1700));assertEquals(50,AutoRange.limit(s,1700));
        s.put("limitUnit","km/h").put("speedLimit",80).put("metric",false);
        assertEquals(68,AutoRange.speed(s,1700));assertEquals(80,AutoRange.limit(s,1700));
        s.put("speedLimit",80.3);assertEquals(-1,AutoRange.limit(s,1700));
        s.put("speedLimit",80).put("limitsEnabled",false);assertEquals(-1,AutoRange.limit(s,1700));
        s.put("limitsEnabled",true).put("gpsAccuracy",30);assertEquals(-1,AutoRange.limit(s,1700));
        s.put("motionBlocked",true);assertEquals(-1,AutoRange.speed(s,1700));
    }
    @Test public void fourRotaryTargetsKeepTitlesAndOrder()throws Exception{
        AutoHome home=new AutoHome(host,null);
        AutoEnergy screen=new AutoEnergy(home);
        ListTemplate first=(ListTemplate)screen.onGetTemplate();
        ListTemplate again=(ListTemplate)screen.onGetTemplate();
        List<Item> items=first.getSingleList().getItems();
        assertEquals(4,items.size());
        String[] labels={"Driving range","Energy and efficiency","Battery pack and tyres","Charging"};
        for(int i=0;i<items.size();i++){
            Row row=(Row)items.get(i);
            assertEquals(labels[i],row.getTitle().toString());assertNotNull(row.getOnClickDelegate());
            assertEquals(row.getTitle().toString(),((Row)again.getSingleList().getItems().get(i)).getTitle().toString());
        }
    }
}
