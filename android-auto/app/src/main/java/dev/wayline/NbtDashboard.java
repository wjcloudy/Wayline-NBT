package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.*;

/**
 * Optional owner of the existing read-only poller, started on the handset.
 * The Android Auto host can tear down a projected session when Maps takes over.
 * A widget receiver alone must never start polling or keep the phone awake.
 */
public final class NbtDashboard extends Service {
    private static final String CHANNEL="wayline_vehicle",END="dev.wayline.STOP_VEHICLE_HOLD";
    private static final int NOTICE=7416;
    static final long RETRY_MS=45000;
    private static NbtDashboard active;
    private static String message="";
    private final Handler timer=new Handler(Looper.getMainLooper());
    private final Runnable check=this::checkLink;
    private long deadline,lastContact;
    private boolean transfer;

    static boolean running(){return active!=null;}
    static String label(){
        if(active==null)return message;
        if(active.deadline==Long.MAX_VALUE)return "Battery widget active  ·  until stopped or disconnected";
        long mins=Math.max(0,(active.deadline-SystemClock.elapsedRealtime()+59999)/60000);
        return "Battery widget active  ·  car sharing ends in "+mins+" min";
    }
    static boolean allowed(Context c){
        NotificationManager m=c.getSystemService(NotificationManager.class);
        if(m==null||!m.areNotificationsEnabled()||
                c.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED||
                (Build.VERSION.SDK_INT>=33&&c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED))return false;
        NotificationChannel channel=m.getNotificationChannel(CHANNEL);
        return channel==null||channel.getImportance()!=NotificationManager.IMPORTANCE_NONE;
    }
    static void start(Activity a){
        if(!running()&&HeadUnitFeed.enabled(a)&&allowed(a)&&HeadUnitFeed.current()!=null){
            try{a.startForegroundService(new Intent(a,NbtDashboard.class));}
            catch(RuntimeException unavailable){message="Open Wayline on your phone and check location and notifications.";}
        }
    }
    static void stop(){
        if(active!=null)active.end("Background widget stopped.");
    }
    private Notification notice(){
        NotificationManager m=getSystemService(NotificationManager.class);
        m.createNotificationChannel(new NotificationChannel(CHANNEL,"i3 battery widget",NotificationManager.IMPORTANCE_LOW));
        int flags=PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT;
        PendingIntent show=PendingIntent.getActivity(this,93,new Intent(this,NbtScreen.class),flags);
        PendingIntent stop=PendingIntent.getService(this,94,new Intent(this,NbtDashboard.class).setAction(END),flags);
        return new Notification.Builder(this,CHANNEL).setSmallIcon(R.drawable.mark)
            .setContentTitle("Wayline  ·  i3 battery widget")
            .setContentText("Keeping the paired iDrive connection open for this session")
            .setVisibility(Notification.VISIBILITY_PRIVATE).setOnlyAlertOnce(true)
            .setContentIntent(show).setOngoing(true)
            .addAction(new Notification.Action.Builder(null,"Stop background link",stop).build()).build();
    }
    @Override public IBinder onBind(Intent intent){return null;}
    @Override public int onStartCommand(Intent intent,int flags,int startId){
        if(intent==null||END.equals(intent.getAction())){
            end("Background widget stopped.");return START_NOT_STICKY;
        }
        if(active==this)return START_NOT_STICKY;
        HuReading h=HeadUnitFeed.current();
        if(h==null||!HeadUnitFeed.enabled(this)||!allowed(this)){
            message="Wait for fresh readings and enable notifications.";stopSelf();return START_NOT_STICKY;
        }
        try{
            // The paired access point's identity is location-sensitive on Android.
            // There are no GPS requests, route calculations or audio actions here.
            if(Build.VERSION.SDK_INT>=29)startForeground(NOTICE,notice(),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE|ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION);
            else startForeground(NOTICE,notice());
        }catch(RuntimeException unavailable){
            message="Android blocked the widget link. Check location and notification settings.";
            stopSelf();return START_NOT_STICKY;
        }
        active=this;
        lastContact=h.received;
        transfer=false;
        deadline=h.linkUntil; // Respect old cars' explicit LS1 leases. New sessions have no clock cap.
        HeadUnitFeed.watch(this,this);
        checkLink();
        return START_NOT_STICKY;
    }
    void checkLink(){
        timer.removeCallbacks(check);
        if(active!=this)return;
        long now=SystemClock.elapsedRealtime();
        HuReading h=HeadUnitFeed.current();
        if(h!=null){
            lastContact=Math.max(lastContact,h.received);
            deadline=Math.min(deadline,h.linkUntil);
        }
        // Manager serialises file transfers and page reads on one worker. A map
        // upload may take minutes. Expire samples normally, then allow a full
        // reconnect window once the reader actually gets the worker back.
        boolean sending=NbtLink.busy();
        if(transfer&&!sending)lastContact=now;
        transfer=sending;
        if(!HeadUnitFeed.enabled(this)||!allowed(this)||now>=deadline||(!sending&&now-lastContact>=RETRY_MS)){
            end("Background widget ended. Reconnect while parked.");return;
        }
        timer.postDelayed(check,Math.min(2000,deadline-now));
    }
    private void release(){
        timer.removeCallbacks(check);
        if(active==this){
            active=null;
            HeadUnitFeed.leave(this);
            stopForeground(STOP_FOREGROUND_REMOVE);
        }
    }
    private void end(String why){message=why;release();stopSelf();}
    @Override public void onDestroy(){release();super.onDestroy();}
}
