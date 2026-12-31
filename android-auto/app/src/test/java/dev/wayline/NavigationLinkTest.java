package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.Intent;
import android.os.SystemClock;
import java.io.*;
import java.net.HttpURLConnection;
import java.nio.charset.StandardCharsets;
import java.security.KeyPairGenerator;
import java.util.*;
import org.junit.*;
import static org.junit.Assert.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ServiceController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.LooperMode;
import static org.robolectric.Shadows.shadowOf;

/** No phone, Wi-Fi or live routing service is used by these lifecycle tests. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@LooperMode(LooperMode.Mode.PAUSED)
public class NavigationLinkTest {
    private Application app;
    private ServiceController<NbtNavigation> controller;
    private NbtNavigation service;
    @Before public void setup(){
        SystemClock.sleep(90000);
        app=RuntimeEnvironment.getApplication();
        shadowOf(app).grantPermissions(Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION,
                Manifest.permission.POST_NOTIFICATIONS);
        NbtLink.prefs(app).edit().putString("bssid","02:01:02:03:04:05").apply();
        controller=Robolectric.buildService(NbtNavigation.class).create();
        service=controller.get();
    }
    @After public void end(){
        controller.destroy();
        NbtLink.prefs(app).edit().remove("bssid").apply();
        assertFalse(NbtNavigation.running());
    }
    private void start(){
        Intent intent=new Intent(app,NbtNavigation.class).setAction(NbtNavigation.START);
        assertEquals(Service.START_NOT_STICKY,service.onStartCommand(intent,0,1));
    }
    @Test public void needsExplicitActionAndStopNotification(){
        service.onStartCommand(new Intent(app,NbtNavigation.class),0,1);
        assertFalse(NbtNavigation.running());
        shadowOf(app).denyPermissions(Manifest.permission.POST_NOTIFICATIONS);
        start();assertFalse(NbtNavigation.running());
    }
    @Test public void clientCanStopWithoutSetupActivity(){
        start();assertTrue(NbtNavigation.running());assertTrue(service.permitted());
        assertFalse(NbtControls.enabled());assertNull(Drive.active);
        assertFalse(NbtMusic.running());assertFalse(NbtDashboard.running());
        Notification n=shadowOf(service).getLastForegroundNotification();
        assertNotNull(n);assertEquals(1,n.actions.length);
        SystemClock.sleep(14400000);service.connected();
        assertTrue(service.permitted());
        Intent stop=shadowOf(n.actions[0].actionIntent).getSavedIntent();
        service.onStartCommand(stop,0,2);
        assertFalse(service.permitted());assertFalse(NbtNavigation.running());
    }
    @Test public void currentDialRouteOnlyAndStopDropsProgress(){
        long epoch=1798477750L;
        int routeId=0xb0a700fa;
        String command="COMPANION\tready\ntext\tWayline link 7ab5def0 "+
            Long.toHexString(epoch)+" I ";
        for(String bad:new String[]{"00000000,100","B0A700FA,119","-1,100","B0A700FA,5500000",
                "B0A700FA,0,51.15","B0A700FA,-100","B0A700FA,00000100","B0A700FA,"})
            assertNull(NbtRequest.read(command+bad,epoch,0));
        NbtRequest valid=NbtRequest.read(command+"B0A700FA,1300",epoch,0);
        assertNotNull(valid);assertNull(NbtRequest.read(command+"B0A700FA,1300",epoch+18,0));
        Road road=new Road(new Road.Point[]{new Road.Point(-1,52),new Road.Point(-1,52.05)},4,12);
        NbtIncidents cache=new NbtIncidents();
        assertNull(cache.take(valid,50));
        cache.remember(routeId,road);
        assertNull(cache.take(NbtRequest.read(command+"B0A700FA,6900",epoch,0),100));
        NbtIncidents.Query q=cache.take(valid,100);
        assertNotNull(q);
        assertEquals(1300/Road.METRES,q.progress,1e-8);
        assertTrue(q.here.lat>52&&q.here.lat<52.05);
        assertNull(cache.take(valid,10000));
        NbtRequest replacement=NbtRequest.read(command+"B0A700FB,100",epoch,0);
        cache.remember(routeId+1,road);
        assertNotNull(cache.take(replacement,11000));
        assertNull(cache.take(valid,12000));
        cache.remember(routeId,road);
        assertNull(cache.take(replacement,13000));
        assertNull(cache.take(valid,13000));
        assertNotNull(cache.take(valid,240000));
        cache.close();cache.remember(routeId,road);
        assertNull(cache.take(valid,620000));
    }
    @Test public void linkWithoutSavedKeyDoesNotAdvertiseTraffic(){
        Intent i=new Intent(app,NbtNavigation.class).setAction(NbtNavigation.START).putExtra("incidents",true);
        service.onStartCommand(i,0,1);assertTrue(service.permitted());
        assertFalse(service.traffic());
    }
    @Test public void lostCarAndRevocation(){
        start();assertTrue(service.permitted());
        SystemClock.sleep(NbtNavigation.LOST_MS);service.checkLink();
        assertFalse(NbtNavigation.running());
        start();assertTrue(service.permitted());
        NbtLink.prefs(app).edit().remove("bssid").apply();service.checkLink();
        assertFalse(service.permitted());assertFalse(NbtNavigation.running());
    }
    @Test public void navigationCanReconnectAfterALargeMapUpload()throws Exception{
        start();
        java.util.concurrent.CountDownLatch release=new java.util.concurrent.CountDownLatch(1);
        NbtLink.task(null,()->release.await(10,java.util.concurrent.TimeUnit.SECONDS));
        try{
            SystemClock.sleep(15000);service.checkLink();
            SystemClock.sleep(180000);service.checkLink();
            assertTrue(NbtNavigation.running());
        }finally{release.countDown();}
        NbtLink.worker.submit(()->{}).get(5,java.util.concurrent.TimeUnit.SECONDS);
        service.checkLink();assertTrue(NbtNavigation.running());
        // The 15 seconds of missed replies before the upload still count.
        SystemClock.sleep(NbtNavigation.LOST_MS-15000);service.checkLink();
        assertFalse(NbtNavigation.running());
    }
    @Test public void navOnlyIsSeparateFromMediaAndReview(){
        assertEquals(4,NbtControls.mode(true,false,false));
        assertEquals(3,NbtControls.mode(true,false,true));
        assertEquals(2,NbtControls.mode(false,true,true));
        assertEquals(1,NbtControls.mode(false,false,true));
        assertEquals(0,NbtControls.mode(false,false,false));
        assertTrue(NbtRequest.event(1798477750,1,1,4).endsWith("14"));
        assertEquals(5,NbtControls.mode(true,false,false,true));
        assertEquals(6,NbtControls.mode(true,false,true,true));
        assertEquals(1,NbtControls.mode(false,false,true,true));
        assertEquals(4,NbtControls.mode(true,false,false,false));
        assertTrue(NbtRequest.event(1798477750,1,1,5).endsWith("15"));
    }
    @Test public void allDialCapabilitiesReachManager()throws Exception{
        // Exercise the last validation step and the signed request, not just
        // the helper that generates the capability string.
        List<String> sent=new ArrayList<>();
        KeyPairGenerator generator=KeyPairGenerator.getInstance("EC");generator.initialize(256);
        NbtProtocol manager=new NbtProtocol(NbtLink.DIRECT,generator.generateKeyPair(),url->new HttpURLConnection(url){
            final ByteArrayOutputStream body=new ByteArrayOutputStream();
            @Override public void connect(){}
            @Override public void disconnect(){}
            @Override public boolean usingProxy(){return false;}
            @Override public int getResponseCode(){return 200;}
            @Override public String getHeaderField(String key){
                return key.equals("X-NBT-Nonce")?String.format(Locale.ROOT,"%064x",sent.size()+1):null;
            }
            @Override public OutputStream getOutputStream(){return body;}
            @Override public InputStream getInputStream()throws IOException{
                if(url.getPath().equals("/v1/nonce"))return new ByteArrayInputStream("NBT-REQ-1\n".getBytes(StandardCharsets.US_ASCII));
                assertEquals("/v1/companion/event",url.getPath());assertEquals("POST",method);
                assertNotNull(getRequestProperty("X-NBT-Signature"));
                sent.add(body.toString("US-ASCII"));
                return new ByteArrayInputStream("OK\n".getBytes(StandardCharsets.US_ASCII));
            }
        });
        for(int mode=0;mode<=6;mode++){
            String value=NbtRequest.event(1798477750,0,0,mode);
            manager.controlEvent(value);
            assertEquals("wayline\tdesk\t"+value+"\n",sent.get(mode));
        }
        for(String malformed:new String[]{null,"","6b3297b60000000007","6b3297b60000000060","6b3297b60000000005\n"})
            assertThrows(IllegalArgumentException.class,()->manager.controlEvent(malformed));
        assertEquals(7,sent.size());
    }
}
