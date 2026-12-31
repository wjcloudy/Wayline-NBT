package dev.wayline;

import static org.junit.Assert.*;
import static org.robolectric.Shadows.shadowOf;
import android.Manifest;
import android.app.Application;
import android.content.Intent;
import android.graphics.Rect;
import android.location.Location;
import android.location.LocationManager;
import android.os.Looper;
import android.os.SystemClock;
import androidx.car.app.*;
import androidx.car.app.model.*;
import androidx.car.app.navigation.NavigationManager;
import androidx.car.app.testing.*;
import androidx.car.app.testing.navigation.TestNavigationManager;
import androidx.lifecycle.Lifecycle;
import java.time.Duration;
import java.util.*;
import org.json.JSONObject;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ServiceController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.LooperMode;
import org.robolectric.shadows.ShadowSystemClock;
import org.robolectric.util.ReflectionHelpers;

/** Exercise host callbacks that can arrive after a session, trip or screen changes. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@LooperMode(LooperMode.Mode.PAUSED)
public class AutoSessionTest {
    private Application app;
    private ServiceController<Drive> controller;
    private final List<SessionController> hosts=new ArrayList<>();
    private final class Projection {
        final TestCarContext host=TestCarContext.createCarContext(app);
        final AutoService.NavigationSession session=new AutoService.NavigationSession();
        final SessionController life=new SessionController(session,host,new Intent(Intent.ACTION_MAIN));
        final ScreenManager screens=host.getCarService(ScreenManager.class);
        final TestNavigationManager nav=(TestNavigationManager)host.getCarService(NavigationManager.class);
        final TestAppManager manager=(TestAppManager)host.getCarService(AppManager.class);
        final AutoHome home;
        Projection(){
            hosts.add(life);
            life.moveToState(Lifecycle.State.RESUMED);
            shadowOf(Looper.getMainLooper()).idle();
            home=(AutoHome)screens.getTop();
        }
    }
    @Before public void setup(){
        app=RuntimeEnvironment.getApplication();
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION,
            Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.POST_NOTIFICATIONS);
        ShadowSystemClock.advanceBy(Duration.ofMinutes(1));
        Drive.active=null;Drive.snapshot="";
    }
    @After public void tearDown(){
        for(SessionController c:hosts)c.moveToState(Lifecycle.State.DESTROYED);
        if(controller!=null)controller.destroy();
        Drive.active=null;Drive.snapshot="";
    }
    // Supply a published route without starting location or network work in Drive.
    private Drive trip()throws Exception{
        controller=Robolectric.buildService(Drive.class).create();
        Drive d=controller.get();
        d.tripId="test";d.generation=5;d.lastFix=d.now();d.name="Oxford";
        d.here=new Road.Point(-.12,51.5);d.dest=new Road.Point(-1.25,51.75);
        Drive.snapshot=CarSessionTest.road().toString();
        return d;
    }
    private static void refresh(Drive d,JSONObject data){
        Drive.snapshot=data.toString();AutoService.changed(d,data);
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(910));
    }
    @Test public void replacementSessionOwnsCallbacksBeforeOldHostIsDestroyed()throws Exception{
        Drive d=trip();
        Projection first=new Projection();
        assertEquals(1,first.nav.getNavigationStartedCount());
        first.life.moveToState(Lifecycle.State.CREATED);
        Projection second=new Projection();
        assertEquals(1,second.nav.getNavigationStartedCount());
        first.session.onStopNavigation();
        first.session.onAutoDriveEnabled();
        first.life.moveToState(Lifecycle.State.RESUMED);
        assertSame(second.session,AutoService.visible);
        assertFalse(first.home.simulate);assertFalse(d.external);
        first.life.moveToState(Lifecycle.State.DESTROYED);hosts.remove(first.life);
        assertNotNull(second.manager.getSurfaceCallback());
        assertEquals(0,second.nav.getNavigationEndedCount());
        second.session.onStopNavigation();
        assertTrue(d.external&&d.muted);
    }
    @Test public void sharedPaneKeepsItsFixButHiddenMapReleasesGpsAndIgnoresLateFixes(){
        Projection p=new Projection();
        LocationManager gps=app.getSystemService(LocationManager.class);
        String provider=LocationManager.GPS_PROVIDER;
        assertEquals(1,shadowOf(gps).getLocationRequests(provider).size());
        p.life.moveToState(Lifecycle.State.STARTED);
        assertSame(p.session,AutoService.visible);
        assertEquals(1,shadowOf(gps).getLocationRequests(provider).size());
        p.life.moveToState(Lifecycle.State.CREATED);
        assertNull(AutoService.visible);
        assertTrue(shadowOf(gps).getLocationRequests(provider).isEmpty());
        Location late=new Location(provider);
        late.setAccuracy(6);late.setLatitude(51.5);late.setLongitude(-.12);
        late.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos());
        p.home.map.onLocationChanged(late);p.home.map.listen();
        assertNull(p.home.map.position());
        assertTrue(shadowOf(gps).getLocationRequests(provider).isEmpty());
        for(int i=0;i<3;i++){
            p.life.moveToState(Lifecycle.State.RESUMED);
            assertEquals(1,shadowOf(gps).getLocationRequests(provider).size());
            p.life.moveToState(Lifecycle.State.CREATED);
            assertTrue(shadowOf(gps).getLocationRequests(provider).isEmpty());
        }
    }
    private static AutoRenderer.Frame pending(AutoMap map){
        return ReflectionHelpers.getField(map,"pending");
    }
    @Test public void surfaceResizeAndRecreationDoNotReuseAnotherPanesInsets(){
        Projection p=new Projection();
        AutoMap map=p.home.map;
        // Drive the host geometry callbacks without a real Android display.
        SurfaceContainer full=new SurfaceContainer(null,1440,540,160);
        SurfaceContainer pane=new SurfaceContainer(null,960,540,160);
        Rect stable=new Rect(347,12,1400,520),visible=new Rect(423,12,1320,490);
        map.onSurfaceAvailable(full);
        map.onStableAreaChanged(stable);map.onVisibleAreaChanged(visible);
        assertEquals(visible,pending(map).visible);
        map.onSurfaceAvailable(full);
        assertEquals(visible,pending(map).visible);
        map.onVisibleAreaChanged(new Rect());
        assertEquals(stable,pending(map).visible);
        map.onSurfaceAvailable(pane);
        assertTrue(pending(map).visible.isEmpty());
        Rect narrow=new Rect(185,32,930,516);
        map.onVisibleAreaChanged(narrow);
        assertEquals(narrow,pending(map).visible);
        map.onSurfaceDestroyed(pane);
        assertNull(pending(map));
        map.onSurfaceAvailable(pane);
        assertTrue(pending(map).visible.isEmpty());
        p.life.moveToState(Lifecycle.State.CREATED);
        map.onVisibleAreaChanged(narrow);
        assertNull(pending(map));
        p.life.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        assertEquals(narrow,pending(map).visible);
    }
    @Test public void hiddenProjectionContinuesOnlyTheExistingGuidanceAndRefreshesOnReturn()throws Exception{
        Drive d=trip();Projection p=new Projection();
        int sent=p.nav.getTripsSent().size();
        JSONObject shown=p.home.frame;
        p.life.moveToState(Lifecycle.State.CREATED);
        JSONObject next=CarSessionTest.road().put("road","B4000");
        refresh(d,next);
        assertEquals(sent+1,p.nav.getTripsSent().size());
        assertSame(shown,p.home.frame);
        p.life.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        assertEquals("B4000",p.home.frame.optString("road"));
        p.life.moveToState(Lifecycle.State.CREATED);
        d.tripId="replacement";
        refresh(d,next.put("tripId",d.tripId));
        assertEquals(1,p.nav.getNavigationEndedCount());
        refresh(d,next);
        assertEquals(1,p.nav.getNavigationStartedCount());
        p.life.moveToState(Lifecycle.State.RESUMED);
        shadowOf(Looper.getMainLooper()).idle();
        assertEquals(2,p.nav.getNavigationStartedCount());
    }
    @Test public void staleTripAndPermissionConfirmationsNeverLaunchMaps()throws Exception{
        Drive d=trip();
        Projection p=new Projection();
        p.home.destination(new AutoPlaces.Place("Station",51.6,-.4));
        AutoHome.Confirm choice=(AutoHome.Confirm)p.screens.getTop();
        shadowOf(app).denyPermissions(Manifest.permission.ACCESS_FINE_LOCATION);
        choice.maps.run();
        TestCarContext.PermissionRequestInfo pending=p.host.getLastPermissionRequestInfo();
        assertNotNull(pending);
        d.tripId="new trip";
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION);
        pending.getListener().onRequestPermissionsResult(pending.getPermissionsRequested(),Collections.emptyList());
        shadowOf(Looper.getMainLooper()).idle();
        assertTrue(p.host.getStartCarAppIntents().isEmpty());
        assertNull(shadowOf(app).getNextStartedService());assertFalse(d.external);
        assertSame(p.home,p.screens.getTop());
        p.session.onStopNavigation();
        assertFalse(d.external);
    }
    @Test public void permissionGrantOutsideTheAppRestartsNearbyLocation(){
        shadowOf(app).denyPermissions(Manifest.permission.ACCESS_FINE_LOCATION);
        Projection p=new Projection();
        assertNull(p.home.map.position());
        p.life.moveToState(Lifecycle.State.CREATED);
        LocationManager gps=app.getSystemService(LocationManager.class);
        Location fix=new Location(LocationManager.GPS_PROVIDER);
        fix.setAccuracy(6);fix.setLatitude(51.5);fix.setLongitude(-.12);
        fix.setElapsedRealtimeNanos(SystemClock.elapsedRealtimeNanos());
        shadowOf(gps).setLastKnownLocation(LocationManager.GPS_PROVIDER,fix);
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION);
        p.life.moveToState(Lifecycle.State.RESUMED);
        assertNotNull(p.home.map.position());
        assertEquals(51.5,p.home.map.position().lat,.0001);
    }
    @Test public void dismissedDestinationCannotLaunchFromALateButtonPress()throws Exception{
        Drive d=trip();Projection p=new Projection();
        p.home.destination(new AutoPlaces.Place("Station",51.6,-.4));
        AutoHome.Confirm old=(AutoHome.Confirm)p.screens.getTop();
        p.screens.pop();
        old.maps.run();
        assertTrue(p.host.getStartCarAppIntents().isEmpty());
        assertFalse(d.external);
    }
    @Test public void checkInCannotBeSkippedByTheProjectedSinglePointIntent()throws Exception{
        Drive d=trip();Projection p=new Projection();
        d.shuttle=true;d.dest=new Road.Point(2.35,48.85);
        p.home.maps(d);
        assertFalse(d.external);assertTrue(p.host.getStartCarAppIntents().isEmpty());
        d.visits.add(new Road.Stop(new Road.Point(.6,51.3),"Kent CCS","50 kW"));
        d.waitingAtCharger=true;p.home.maps(d);
        assertTrue(p.host.getStartCarAppIntents().isEmpty());
        d.waitingAtCharger=false;p.home.maps(d);
        assertEquals(1,p.host.getStartCarAppIntents().size());
        assertEquals("geo:51.300000,0.600000",p.host.getStartCarAppIntents().get(0).getDataString());
    }
    @Test public void roadChangeAndRerouteRefreshHostEvenWithAnIdenticalTurn()throws Exception{
        Drive d=trip();Projection p=new Projection();
        int sent=p.nav.getTripsSent().size();
        JSONObject data=CarSessionTest.road().put("road","B4000");
        refresh(d,data);
        assertEquals(sent+1,p.nav.getTripsSent().size());
        refresh(d,data);
        assertEquals(sent+1,p.nav.getTripsSent().size());
        d.generation++;
        refresh(d,data);
        assertFalse(AutoJourney.fresh(AutoHome.live()));
        assertTrue(p.nav.getTripsSent().get(sent+1).isLoading());
    }
    @Test public void navigateRefreshesTheActualStopAfterArrival()throws Exception{
        Drive d=trip();d.external=d.google=true;
        d.visits.add(new Road.Stop(new Road.Point(-.32,51.6),"First CCS","50 kW"));
        JSONObject data=CarSessionTest.road().put("external",true).put("maps",true);
        Drive.snapshot=data.toString();
        Projection p=new Projection();
        p.home.navigate();
        Screen menu=p.screens.getTop();
        ScreenController screen=new ScreenController(menu);
        screen.moveToState(Lifecycle.State.RESUMED);
        ListTemplate before=(ListTemplate)menu.onGetTemplate();
        assertEquals("First CCS",((Row)before.getSingleList().getItems().get(1)).getTexts().get(0).toString());
        int rendered=screen.getTemplatesReturned().size();
        d.waitingAtCharger=true;
        refresh(d,data.put("chargingNow",true));
        assertTrue("Navigate should refresh from the active feed",screen.getTemplatesReturned().size()>rendered);
        assertSame(menu,p.screens.getTop());
        ListTemplate after=(ListTemplate)screen.getTemplatesReturned().get(rendered);
        assertEquals("Oxford",((Row)after.getSingleList().getItems().get(1)).getTexts().get(0).toString());
    }
    @Test public void optionsRefreshesOnRouteProgressWithoutAnyCarReadings()throws Exception{
        Drive d=trip();Projection p=new Projection();
        p.home.options();
        ScreenController screen=new ScreenController(p.screens.getTop());
        screen.moveToState(Lifecycle.State.RESUMED);
        refresh(d,CarSessionTest.road());
        int before=screen.getTemplatesReturned().size();
        refresh(d,CarSessionTest.road().put("miles",9).put("minutes",12));
        assertTrue(screen.getTemplatesReturned().size()>before);
    }
    @Test public void plannedChargeDurationRefreshesTheHostEta()throws Exception{
        JSONObject plan=new JSONObject().put("possible",true).put("active",true).put("minutes",10).put("finalPct",25);
        JSONObject route=CarSessionTest.road().put("plan",plan);
        AutoGuidance first=new AutoGuidance(route,null);
        String key=AutoHome.guidanceKey(route,first);
        plan.put("minutes",27);
        AutoGuidance second=new AutoGuidance(route,null);
        assertEquals(first.summary,second.summary);assertEquals(first.nextText,second.nextText);
        assertNotEquals(key,AutoHome.guidanceKey(route,second));
    }
}
