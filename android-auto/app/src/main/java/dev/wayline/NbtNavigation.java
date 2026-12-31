package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.os.*;

/** A user-started connection to the paired head unit. The car supplies the
 * position and performs guidance. No route activity or GPS owner is launched.
 * The user can stop it independently of the battery widget and music. */
public final class NbtNavigation extends Service {
    static final String START="dev.wayline.START_DIAL_NAVIGATION";
    private static final String END="dev.wayline.STOP_DIAL_NAVIGATION",CHANNEL="wayline_dial_navigation";
    private static final int NOTICE=7420;
    static final long LOST_MS=90000;
    private static volatile NbtNavigation active;
    private static volatile String reason="";
    private final Handler timer=new Handler(Looper.getMainLooper());
    private final Runnable poll=this::checkLink;
    private volatile long lastContact;
    private final NbtLink.ContactTimeout contact=new NbtLink.ContactTimeout();
    long since;
    private boolean withTraffic;
    volatile NbtIncidents incidents=new NbtIncidents();
    boolean traffic(){return withTraffic&&permitted()&&TrafficKey.saved(this);}
    static NbtNavigation session(){return active;}
    static boolean running(){return active!=null;}
    static String status(){return reason;}
    static boolean allowed(Context c){
        NotificationManager m=c.getSystemService(NotificationManager.class);
        if(m==null||!m.areNotificationsEnabled()||
            c.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED||
            (Build.VERSION.SDK_INT>=33&&c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED))
            return false;
        NotificationChannel channel=m.getNotificationChannel(CHANNEL);
        return channel==null||channel.getImportance()!=NotificationManager.IMPORTANCE_NONE;
    }
    static void start(Activity a){start(a,false);}
    static void start(Activity a,boolean incidents){
        if(running()||Drive.active!=null||!NbtLink.paired(a)||!allowed(a))return;
        try{a.startForegroundService(new Intent(a,NbtNavigation.class).setAction(START).putExtra("incidents",incidents));}
        catch(RuntimeException blocked){reason="Check location and notifications, then start again here.";}
    }
    static void stop(){
        NbtNavigation s=active;
        if(s!=null)s.finish("iDrive navigation link stopped.");
    }
    private Notification notice(){
        NotificationManager m=getSystemService(NotificationManager.class);
        m.createNotificationChannel(new NotificationChannel(CHANNEL,"iDrive navigation",NotificationManager.IMPORTANCE_LOW));
        int flags=PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT;
        PendingIntent show=PendingIntent.getActivity(this,95,new Intent(this,NbtScreen.class),flags);
        PendingIntent stop=PendingIntent.getService(this,96,new Intent(this,NbtNavigation.class).setAction(END),flags);
        return new Notification.Builder(this,CHANNEL).setSmallIcon(R.drawable.mark)
            .setContentTitle("iDrive navigation")
            .setContentText(withTraffic?"iDrive routes and traffic incident checks":"Handling iDrive searches and routes")
            .setVisibility(Notification.VISIBILITY_PRIVATE).setOnlyAlertOnce(true)
            .setContentIntent(show).setOngoing(true)
            .addAction(new Notification.Action.Builder(null,"Stop navigation link",stop).build()).build();
    }
    @Override public IBinder onBind(Intent i){return null;}
    @Override public int onStartCommand(Intent i,int flags,int id){
        if(i==null||!START.equals(i.getAction())){
            finish("iDrive navigation link stopped.");return START_NOT_STICKY;
        }
        if(active==this)return START_NOT_STICKY;
        if(!NbtLink.paired(this)||!allowed(this)||Drive.active!=null){
            reason="Check pairing, permissions and active phone guidance.";stopSelf();return START_NOT_STICKY;
        }
        withTraffic=i.getBooleanExtra("incidents",false)&&TrafficKey.saved(this);
        try{
            // Android protects the Wi-Fi identity with location permission.
            if(Build.VERSION.SDK_INT>=29)startForeground(NOTICE,notice(),
                ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE|ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION);
            else startForeground(NOTICE,notice());
        }catch(RuntimeException blocked){
            reason="Android blocked the link. Check precise location and notifications.";
            stopSelf();return START_NOT_STICKY;
        }
        since=System.currentTimeMillis()/1000;
        lastContact=SystemClock.elapsedRealtime();
        incidents=new NbtIncidents();reason="";active=this;
        NbtControls.changeOwner();
        timer.post(poll);
        return START_NOT_STICKY;
    }
    boolean permitted(){
        return active==this&&Drive.active==null&&NbtLink.paired(this)&&allowed(this);
    }
    void connected(){if(active==this)lastContact=SystemClock.elapsedRealtime();}
    void checkLink(){
        timer.removeCallbacks(poll);
        if(active!=this)return;
        if(!permitted()){
            finish(Drive.active!=null?"Phone guidance took over.":"Navigation link ended. Check pairing and permissions.");
            return;
        }
        if(contact.expired(lastContact,LOST_MS)){
            finish("No reply from the car. Restart the link when connected.");return;
        }
        NbtControls.poll(this);
        timer.postDelayed(poll,650);
    }
    private void release(){
        timer.removeCallbacks(poll);
        if(active==this){
            active=null;incidents.close();NbtControls.changeOwner();
            stopForeground(STOP_FOREGROUND_REMOVE);
        }
    }
    private void finish(String message){reason=message;release();stopSelf();}
    @Override public void onDestroy(){release();super.onDestroy();}
}
