package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.Intent;
import android.os.SystemClock;
import org.junit.*;
import static org.junit.Assert.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ServiceController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.LooperMode;
import static org.robolectric.Shadows.shadowOf;

/** The test clock advances with the main looper paused. No Wi-Fi requests. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@LooperMode(LooperMode.Mode.PAUSED)
public class DashboardTest {
    private Application app;
    private ServiceController<NbtDashboard> controller;
    private NbtDashboard service;
    private final Object projection=new Object();
    private int token;
    @Before public void setup(){
        SystemClock.sleep(90000);
        app=RuntimeEnvironment.getApplication();
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION,
                Manifest.permission.POST_NOTIFICATIONS);
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(app,true,false);
        HeadUnitFeed.watch(app,projection);
        token=HeadUnitFeed.generation();
        controller=Robolectric.buildService(NbtDashboard.class).create();
        service=controller.get();
    }
    @After public void end(){
        controller.destroy();HeadUnitFeed.leave(projection);
        HeadUnitFeed.configure(app,false,false);
        assertFalse(NbtDashboard.running());assertNull(HeadUnitFeed.current());
    }
    private void reading(int offset,int secs){
        long stamp=1798477750L+offset;
        String packet=HuReadingTest.page().replace("1798477750 ",stamp+" ");
        if(secs>0)packet+="text\tWayline LS1 "+stamp+" "+secs+"\n";
        HuReading h=HuReading.parse(packet,stamp,SystemClock.elapsedRealtime());
        assertNotNull(h);HeadUnitFeed.complete(token,h,null);
    }
    private void open(){
        assertEquals(Service.START_NOT_STICKY,service.onStartCommand(new Intent(app,NbtDashboard.class),0,1));
        assertTrue(NbtDashboard.running());
        HeadUnitFeed.leave(projection);
        assertEquals(token,HeadUnitFeed.generation());
        assertNotNull(HeadUnitFeed.current());
        assertNull(Drive.active);
    }
    @Test public void onlyExplicitWithALivePairedPhone(){
        service.onStartCommand(new Intent(),0,1);
        assertFalse(NbtDashboard.running());
        reading(0,3600);
        shadowOf(app).denyPermissions(Manifest.permission.POST_NOTIFICATIONS);
        service.onStartCommand(new Intent(),0,2);
        assertFalse(NbtDashboard.running());
    }
    @Test public void stopActionLeavesOtherOwnersAlone(){
        reading(0,3600);open();
        HeadUnitFeed.watch(app,projection);
        Notification n=shadowOf(service).getLastForegroundNotification();
        assertNotNull(n);assertEquals(1,n.actions.length);
        Intent stop=shadowOf(n.actions[0].actionIntent).getSavedIntent();
        service.onStartCommand(stop,0,2);
        assertFalse(NbtDashboard.running());
        assertNotNull(HeadUnitFeed.current());
    }
    @Test public void expiryClearsWidgetEvenIfANewerPageOffersMoreTime(){
        reading(0,12);open();
        SystemClock.sleep(6000);reading(6,7200);service.checkLink();
        assertTrue(NbtDashboard.running());
        SystemClock.sleep(6000);reading(12,7200);service.checkLink();
        assertFalse(NbtDashboard.running());assertNull(HeadUnitFeed.current());
    }
    @Test public void shortLossRecoversThenDisconnectStops(){
        reading(0,0);open();
        SystemClock.sleep(10000);service.checkLink();
        assertNull(HeadUnitFeed.current());assertTrue(NbtDashboard.running());
        reading(10,0);service.checkLink();
        assertNotNull(HeadUnitFeed.current());
        SystemClock.sleep(NbtDashboard.RETRY_MS);service.checkLink();
        assertFalse(NbtDashboard.running());assertNull(HeadUnitFeed.current());
    }
    @Test public void freshHeadUnitFeedRunsThroughAMidnightAndBeyondADay(){
        reading(0,0);open();
        for(int elapsed=20;elapsed<=93620;elapsed+=20){
            SystemClock.sleep(20000);
            reading(elapsed,0);service.checkLink();
            assertTrue(NbtDashboard.running());
        }
        assertTrue(NbtDashboard.label().contains("until stopped"));
        NbtDashboard.stop();assertFalse(NbtDashboard.running());
    }
    @Test public void mapTransferPausesPollingButCannotMakeOldDataLive()throws Exception{
        reading(0,0);open();
        java.util.concurrent.CountDownLatch release=new java.util.concurrent.CountDownLatch(1);
        NbtLink.task(null,()->release.await(10,java.util.concurrent.TimeUnit.SECONDS));
        try{
            assertTrue(NbtLink.busy());
            SystemClock.sleep(120000);service.checkLink();
            assertTrue(NbtDashboard.running());assertNull(HeadUnitFeed.current());
        }finally{release.countDown();}
        NbtLink.worker.submit(()->{}).get(5,java.util.concurrent.TimeUnit.SECONDS);
        service.checkLink();
        assertTrue(NbtDashboard.running());assertNull(HeadUnitFeed.current());
        SystemClock.sleep(4000);reading(124,0);service.checkLink();
        assertNotNull(HeadUnitFeed.current());
        SystemClock.sleep(NbtDashboard.RETRY_MS);service.checkLink();
        assertFalse(NbtDashboard.running());
    }
    @Test public void unpairingOrRevokingReadEndsTheService(){
        reading(0,0);open();HeadUnitFeed.configure(app,false,false);
        assertFalse(NbtDashboard.running());assertNull(HeadUnitFeed.current());
    }
}
