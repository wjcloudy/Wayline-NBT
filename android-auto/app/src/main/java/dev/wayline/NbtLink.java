package dev.wayline;

import android.content.*;
import android.net.Uri;
import android.os.SystemClock;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import java.io.*;
import java.security.*;
import java.security.spec.ECGenParameterSpec;
import java.util.*;
import java.util.concurrent.*;
import java.util.zip.*;
import org.json.JSONObject;

/** The navigation service owns location and route lifetime. The optional
 * music link uses the same paired network, never a process-wide binding. */
final class NbtLink {
    static final String DIRECT="172.16.222.1:8080", HOTSPOT="172.16.224.1:8080";
    static final String ALIAS="wayline.nbt.car.v1";
    static final ExecutorService worker=Executors.newSingleThreadExecutor();
    private static final java.util.concurrent.atomic.AtomicBoolean busy=new java.util.concurrent.atomic.AtomicBoolean();
    private static volatile String status="Ready to connect";
    private static volatile long sentTime;
    private static volatile int sentId,change;
    private static volatile long feedSent,backoff,eventAfter,pendingUntil;
    private static volatile String pendingBssid="",pendingHost="",pin="";
    private static long lastTry;
    private static volatile boolean paused;
    private static Road lastRoad;
    private static String lastTitle="";
    private static int nextId,slot,version;
    private static long origin;
    private static double lastCapacity,lastEfficiency,lastCruise;
    private static int lastReserve,lastTarget;
    private static long trafficKey,lastCheck;
    private static int stopKey;
    private static int owner;
    private static final SecureRandom random=new SecureRandom();
    private static final class RouteState {
        final Road road;
        final String name;
        final double capacity,efficiency,cruise;
        final int reserve,target,id,slot;
        final long created;
        RouteState(Drive d){
            road=d.road;name=NbtTrip.roadName(d.name);
            capacity=d.energy.capacity;efficiency=d.initialEfficiency>=1?d.initialEfficiency:d.energy.efficiency;
            reserve=(int)Math.max(0,Math.ceil(d.energy.reserve));target=d.energy.preferredTarget;cruise=d.cruise;
            if(road!=lastRoad || d.generation!=version || !name.equals(lastTitle)||
                    capacity!=lastCapacity||efficiency!=lastEfficiency||cruise!=lastCruise||
                    reserve!=lastReserve||target!=lastTarget){
                lastRoad=road;lastTitle=name;version=d.generation;
                lastCapacity=capacity;lastEfficiency=efficiency;lastReserve=reserve;
                lastTarget=target;lastCruise=cruise;
                do{nextId=random.nextInt();}while(nextId==0);
                origin=System.currentTimeMillis()/1000;
                SharedPreferences preferences=prefs(d);
                NbtLink.slot=(preferences.getInt("slot",-1)+1)%3;
                preferences.edit().putInt("slot",NbtLink.slot).apply();
            }
            id=nextId;slot=NbtLink.slot;created=origin;
        }
        byte[] geometry(){return NbtTrip.route(road,name,id,created,capacity,efficiency,reserve,target,cruise);}
        String file(){return "route"+slot+".wlr";}
    }
    static SharedPreferences prefs(Context c){return c.getSharedPreferences("nbt-link",Context.MODE_PRIVATE);}
    static boolean paired(Context c){return !prefs(c).getString("bssid","").isEmpty();}
    static boolean enabled(Context c){return paired(c)&&prefs(c).getBoolean("transfer",false);}
    static boolean busy(){return busy.get();}
    // File jobs own the single Manager connection. Time spent waiting for
    // the worker is not evidence that a control session lost the car.
    static final class ContactTimeout {
        private long contact=-1,pausedAt=-1,blocked;
        boolean expired(long seen,long limit){
            long now=SystemClock.elapsedRealtime();
            if(contact!=seen){contact=seen;pausedAt=-1;blocked=0;}
            if(busy()){
                if(pausedAt<0)pausedAt=now;
                return false;
            }
            if(pausedAt>=0){blocked+=now-pausedAt;pausedAt=-1;}
            return now-contact-blocked>=limit;
        }
    }
    static boolean pending(){return !pin.isEmpty()&&SystemClock.elapsedRealtime()<pendingUntil;}
    static String pairingCode(){return pending()?pin:"";}
    static String status(){
        if(!pin.isEmpty()&&!pending())return "Pairing expired. Open Pair a phone again.";
        return status;
    }
    static long lastSent(){return sentTime;}
    static void enable(Context c,boolean value){
        prefs(c).edit().putBoolean("transfer",value).apply();
        ++change;sentId=0;lastTry=backoff=eventAfter=sentTime=0;
        status=value?"Waiting for active phone guidance":"Automatic transfer off";
    }
    private static KeyStore store()throws Exception{
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");ks.load(null);return ks;
    }
    private static KeyPair keys(boolean create)throws Exception{
        KeyStore ks=store();
        if(create){
            if(ks.containsAlias(ALIAS))ks.deleteEntry(ALIAS);
            KeyPairGenerator g=KeyPairGenerator.getInstance(KeyProperties.KEY_ALGORITHM_EC,"AndroidKeyStore");
            g.initialize(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_SIGN)
                .setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1"))
                .setDigests(KeyProperties.DIGEST_SHA256).build());
            return g.generateKeyPair();
        }
        if(!ks.containsAlias(ALIAS))throw new NbtProtocol.Problem(-4);
        return new KeyPair(ks.getCertificate(ALIAS).getPublicKey(),(PrivateKey)ks.getKey(ALIAS,null));
    }
    private static NbtProtocol connect(Context c,boolean create,String host,String bssid)throws Exception{
        NbtWifi link=NbtWifi.resolve(c,host,bssid);
        return new NbtProtocol(host,keys(create),url->link.open(c,host,url));
    }
    static NbtProtocol connect(Context c)throws Exception{
        SharedPreferences p=prefs(c);
        return connect(c,false,p.getString("host",""),p.getString("bssid",""));
    }
    interface Operation {void run()throws Exception;}
    static void task(String message,Operation op){
        if(!busy.compareAndSet(false,true))return;
        if(message!=null)status=message;
        worker.execute(()->{
            try{op.run();}
            catch(Exception e){status=explain(e);backoff=SystemClock.elapsedRealtime()+20000;}
            finally{busy.set(false);}
        });
    }
    static String explain(Exception ex){
        if(ex instanceof NbtStorage.Limit)return ex.getMessage();
        if(ex instanceof NbtProtocol.Problem){
            switch(((NbtProtocol.Problem)ex).code){
                case -2:return "Pairing declined or identity mismatch. Cancel on iDrive.";
                case -3:return "Install Wayline NBT 0.5 or later and enable Files.";
                case -4:return "Phone signing key unavailable. Forget this link and pair again.";
                case -5:return "Connect car Wi-Fi and allow precise location so Wayline can identify this network.";
                case -6:return "Join the paired car Wi-Fi. Check Wi-Fi Direct or hotspot selection.";
                case 403:return "Access refused. Check the pairing on iDrive.";
                case 404:return "Install Wayline NBT and grant Files access.";
                case 409:return "Manager busy. Retry after other transfers finish.";
                case 507:return "Manager reports insufficient space on iDrive.";
                case 413:return "Check file size and free space in NBT Manager.";
            }
        }
        if(ex instanceof SecurityException)return "Permission denied. Check location and file access.";
        if(ex instanceof IllegalArgumentException)return "Unsupported route, vehicle profile or file.";
        return "No transfer. Check the car network and open NBT Manager.";
    }
    static void pair(Context app,String host){
        if(paired(app)||pending())return;
        pin="";
        task("Contacting NBT Manager…",()->{
            String b=NbtWifi.resolve(app,host,null).bssid;
            NbtProtocol protocol=connect(app,true,host,b);
            String result=protocol.pair();
            pendingHost=host;pendingBssid=b;pendingUntil=SystemClock.elapsedRealtime()+60000;
            status="If both codes match, confirm on iDrive. Then check confirmation here.";
            pin=result;
        });
    }
    static void confirm(Context app){
        if(!pending())return;
        task("Checking confirmation…",()->{
            if(!pending())return;
            String address;
            try{address=connect(app,false,pendingHost,pendingBssid).paired();}
            catch(NbtProtocol.Problem error){
                // A declined or invalid request needs a new code. Keep the
                // existing code for Wi-Fi errors and show the specific fix.
                if(error.code==-2||error.code==-4||error.code==403)pin="";
                throw error;
            }
            if(!pending())return;
            if(address==null){status="Waiting for confirmation on iDrive";return;}
            pin="";
            if(!address.equals(pendingBssid))throw new NbtProtocol.Problem(-2);
            prefs(app).edit().putString("host",pendingHost).putString("bssid",address)
                .putBoolean("transfer",false).apply();
            status="Paired. Automatic transfer is off.";
        });
    }
    static void forget(Context app){
        if(busy())return;
        CarWifiRequest.stop();
        HeadUnitFeed.configure(app,false,false);NbtNavigation.stop();NbtControls.stop();NbtMusic.stop();enable(app,false);pin="";
        MapUpdater.disconnected();
        prefs(app).edit().remove("host").remove("bssid").remove("map-sent").apply();
        task("Removing the local key…",()->{
            NbtWifi.release();store().deleteEntry(ALIAS);
            status="Link removed. Also remove Wayline Auto in NBT Manager.";
        });
    }
    static void test(Context app){
        task("Checking access…",()->{status=MapUpdater.inspect(app).summary();});
    }
    private static byte[] feed(Drive d,RouteState r,JSONObject plan){
        long age=d.now()-d.trafficAt;
        return NbtTrip.feed(r.id,System.currentTimeMillis()/1000,d.road,d.progress,d.traffic,age,
                d.visits,d.stations,d.skipped,plan,d.cruise,d.modelFactor);
    }
    // Manager progress uses wall seconds. Convert the sensor's elapsed time
    // once, before the files are uploaded, retaining its age across the link.
    static long measurementUtc(long wallMs,long tick,long stamp){
        if(stamp<=0||stamp>tick||tick-stamp>=8000)return 0;
        return (wallMs-(tick-stamp))/1000L;
    }
    private static boolean usable(Drive d){
        return d!=null&&!d.autoSimulation&&!d.closed&&d.road!=null&&d.road.guide!=null&&!d.stale&&!d.routing&&
             d.here!=null&&d.lastFix>0&&d.now()>=d.lastFix&&d.now()-d.lastFix<8000;
    }
    static boolean routeReady(Drive d){return usable(d)&&!d.reviewing;}
    private static JSONObject plan(){
        try{return new JSONObject(Drive.snapshot).optJSONObject("plan");}
        catch(Exception ignored){return null;}
    }
    // Called on Drive's main thread. Capture small mutable data before the
    // handoff. Geometry and parsed turn instructions do not change in place.
    static void update(Drive d,JSONObject out){
        try{
            NbtControls.poll(d);
            if(!enabled(d)||d.reviewing||busy())return;
            long now=SystemClock.elapsedRealtime();
            if(now<lastTry+2500||now<backoff)return;
            if(d.road==null||d.road.guide==null)return;
            owner=System.identityHashCode(d);
            boolean ok=usable(d)&&out.optBoolean("valid");
            if(!ok && (lastRoad!=d.road||sentId==0||paused))return;
            lastTry=now;
            publish(d,out.optJSONObject("plan"),false,ok);
        }catch(Exception e){status=explain(e);backoff=SystemClock.elapsedRealtime()+30000;}
    }
    static void end(Drive d){
        NbtControls.stop();
        if(lastRoad==d.road||owner==System.identityHashCode(d)){
            change++;owner=0;lastRoad=null;sentId=0;lastTry=0;
        }
    }
    static void send(Drive d){
        if(!routeReady(d)){status="Start a route and wait for an accurate GPS fix.";return;}
        try{publish(d,plan(),true,true);}catch(Exception e){status=explain(e);}
    }
    private static void publish(Drive d,JSONObject plan,boolean force,boolean ok){
        RouteState r=new RouteState(d);
        Context app=d.getApplicationContext();
        long tick=SystemClock.elapsedRealtime();
        boolean sendRoute=ok&&(force||r.id!=sentId);
        final long traffic=d.trafficAt,check=d.checked;
        int stops=1;
        for(Road.Stop s:d.visits)stops=31*stops+s.coords().hashCode();
        final int key=stops;
        boolean changed=traffic!=trafficKey||check!=lastCheck||key!=stopKey;
        boolean refresh=ok&&(sendRoute||tick-feedSent>=180000||
                    (changed&&tick-feedSent>=15000));
        if(!refresh&&tick<eventAfter)return;
        byte[] info=refresh?feed(d,r,plan):null;
        int position=ok&&d.speedFix!=null&&d.speedFix.getAccuracy()<=40?
            Math.min(NbtTrip.metres(d.road.miles),NbtTrip.metres(d.progress)):-1;
        long wall=System.currentTimeMillis(),fix=d.lastFix;
        long stamp=ok?measurementUtc(wall,tick,fix):wall/1000;
        String event=stamp<r.created?null:NbtTrip.progress(r.id,stamp,position,Double.NaN,false);
        int token=change;
        task(sendRoute?"Sending route…":null,()->{
            if(token!=change||(!force&&!enabled(app)))return;
            NbtProtocol client=connect(app);
            if(sendRoute){
                byte[] line=r.geometry();
                if(token!=change)return;
                client.checkFiles();client.put(r.file(),line);
                if(token!=change)return;
                sentId=r.id;
            }
            if(token!=change)return;
            if(info!=null){
                client.put("updates.wlf",info);
                if(token!=change)return;
                feedSent=tick;trafficKey=traffic;lastCheck=check;stopKey=key;
                sentTime=System.currentTimeMillis();
                status="Route and charger update delivered.";
            }
            if(token!=change||!enabled(app)||tick<eventAfter||ok&&position<0)return;
            try{
                if(event!=null&&SystemClock.elapsedRealtime()-tick<6500&&(!ok||SystemClock.elapsedRealtime()-fix<8000)){
                    client.progress(event);paused=!ok;
                    status=ok?"Synced with Wayline NBT":"Waiting for a valid route";
                }
            }catch(NbtProtocol.Problem e){
                if(e.code!=404&&e.code!=409&&e.code!=400)throw e;
                eventAfter=tick+30000;
                status="Files sent. Open Wayline on iDrive for phone progress.";
            }
        });
    }
    static void export(Drive d,Uri uri){
        if(!routeReady(d)){status="No current route to export.";return;}
        try{
            RouteState r=new RouteState(d);byte[] info=feed(d,r,plan());
            Context app=d.getApplicationContext();
            task("Saving route…",()->{
                byte[] bytes=r.geometry();
                OutputStream raw=app.getContentResolver().openOutputStream(uri,"wt");
                if(raw==null)throw new IOException();
                try(ZipOutputStream zip=new ZipOutputStream(new BufferedOutputStream(raw))){
                    zip.putNextEntry(new ZipEntry(r.file()));zip.write(bytes);zip.closeEntry();
                    zip.putNextEntry(new ZipEntry("updates.wlf"));zip.write(info);zip.closeEntry();
                }
                status="Saved. Import the ZIP into Wayline Files in NBT Manager.";
            });
        }catch(Exception e){status=explain(e);}
    }
    static void localPack(Context app,Uri uri){
        task("Checking offline files…",()->{
            try{
                NbtPack input=new NbtPack(()->app.getContentResolver().openInputStream(uri),
                    (file,n,all)->status="On phone · "+file+" · "+(n*100/all)+"%");
                if(input.files.size()==1&&input.files.get(0).name.equals("uk.wlg")){
                    status="uk.wlg is for native iDrive. Use Send to iDrive.";return;
                }
                AutoPack.install(app,input);
                status="Phone and Android Auto updated. The map on iDrive is unchanged.";
            }catch(Exception bad){status="Update failed. Check the pack and available storage.";}
        });
    }
    static void pack(Context app,Uri uri){
        task("Checking the offline file…",()->{
            int token=change;
            final boolean[] sending={false};
            NbtPack pack;
            try{
                pack=new NbtPack(()->app.getContentResolver().openInputStream(uri),
                    (file,n,all)->status=(sending[0]?"Sending ":"Checking ")+file+" · "+n*100/all+"%");
            }catch(IOException error){
                status="Choose a valid regional map ZIP or a Wayline .wlv, .wlc, .wlh, .wlx or .wlg file.";
                return;
            }
            if(token!=change||!paired(app))return;
            sending[0]=true;
            NbtStorage result=MapUpdater.transfer(app,MapUpdater.cap(app),()->{
                if(token!=change||!paired(app))throw new java.util.concurrent.CancellationException();
            },pack);
            status=pack.region().name+" · "+(pack.files.size()==1?pack.files.get(0).name:"Map and search")+
                " stored. Allow 15 seconds to reload.\n"+result.summary();
        });
    }
}
