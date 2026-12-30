package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.content.pm.ServiceInfo;
import android.media.MediaMetadata;
import android.media.session.*;
import android.os.*;
import android.provider.Settings;
import java.io.InterruptedIOException;
import java.util.List;

/** Optional, user-started connection to a paired NBT device. Independent of
 * location, guidance and projection. Never left running after a reboot. */
public final class NbtMusic extends Service {
    static final String YTM="com.google.android.apps.youtube.music";
    private static final String CHANNEL="nbt-music";
    private static final String END="dev.wayline.STOP_MUSIC_LINK";
    private static final int NOTICE=5819;
    private static volatile NbtMusic active;
    private static volatile String last="";
    private final Handler handler=new Handler(Looper.getMainLooper());
    private volatile long deadline,lastReady;
    private volatile String info="Connecting to Wayline…";
    long since;
    private int previous=-1;
    private long nextStatus,nextText;
    private String sent="";
    static NbtMusic session(){return active;}
    static boolean running(){return session()!=null;}
    static String label(){NbtMusic s=active;return s==null?last:s.info;}
    static ComponentName component(Context app){return new ComponentName(app,MusicAccess.class);}
    static boolean granted(Context app){
        if(Build.VERSION.SDK_INT<27){
            String enabled=Settings.Secure.getString(app.getContentResolver(),"enabled_notification_listeners");
            if(enabled!=null)for(String name:enabled.split(":"))
                if(component(app).equals(ComponentName.unflattenFromString(name)))return true;
            return false;
        }
        NotificationManager nm=app.getSystemService(NotificationManager.class);
        return nm!=null&&nm.isNotificationListenerAccessGranted(component(app));
    }
    static void settings(Activity page){
        if(Build.VERSION.SDK_INT>=30){
            try{
                page.startActivity(new Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS)
                    .putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME,component(page).flattenToString()));
                return;
            }catch(ActivityNotFoundException|SecurityException ignored){}
        }
        try{page.startActivity(new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS));}
        catch(ActivityNotFoundException|SecurityException ignored){
            last="Open Android Settings and find Notification access for Wayline Auto.";
        }
    }
    static boolean canShowStop(Context app){
        NotificationManager nm=app.getSystemService(NotificationManager.class);
        if(nm==null||!nm.areNotificationsEnabled()||
           (Build.VERSION.SDK_INT>=33&&app.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                 !=PackageManager.PERMISSION_GRANTED))return false;
        NotificationChannel channel=nm.getNotificationChannel(CHANNEL);
        return channel==null||channel.getImportance()!=NotificationManager.IMPORTANCE_NONE;
    }
    static void start(Activity page){
        if(running()||!NbtLink.paired(page)||!granted(page)||!canShowStop(page))return;
        try{page.startForegroundService(new Intent(page,NbtMusic.class));}
        catch(RuntimeException ex){last="Unable to start the music link. Reopen Wayline and try again.";}
    }
    static void stop(){
        NbtMusic old=active;
        if(old!=null)old.finish("YouTube Music link stopped.");
    }
    private Notification notice(){
        NotificationManager nm=getSystemService(NotificationManager.class);
        nm.createNotificationChannel(new NotificationChannel(CHANNEL,"iDrive music link",NotificationManager.IMPORTANCE_LOW));
        int flags=PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT;
        PendingIntent show=PendingIntent.getActivity(this,90,new Intent(this,NbtScreen.class),flags);
        PendingIntent stop=PendingIntent.getService(this,91,new Intent(this,NbtMusic.class).setAction(END),flags);
        return new Notification.Builder(this,CHANNEL).setContentTitle("Wayline  ·  iDrive music link")
            .setSmallIcon(R.drawable.mark).setContentText("Sharing YouTube Music playback with your paired BMW")
            .setContentIntent(show).setOngoing(true).setOnlyAlertOnce(true)
            .setVisibility(Notification.VISIBILITY_PRIVATE)
            .addAction(new Notification.Action.Builder(null,"Stop",stop).build()).build();
    }
    @Override public IBinder onBind(Intent intent){return null;}
    @Override public int onStartCommand(Intent intent,int flags,int id){
        if(intent==null||END.equals(intent.getAction())){
            finish("YouTube Music link stopped.");return START_NOT_STICKY;
        }
        if(active==this)return START_NOT_STICKY;
        if(!NbtLink.paired(this)||!granted(this)||!canShowStop(this)){
            stopSelf();return START_NOT_STICKY;
        }
        try{
            if(Build.VERSION.SDK_INT>=29)startForeground(NOTICE,notice(),ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE);
            else startForeground(NOTICE,notice());
        }catch(RuntimeException error){
            last="Android blocked the music link. Check notification settings and retry.";
            stopSelf();return START_NOT_STICKY;
        }
        since=System.currentTimeMillis()/1000;
        lastReady=SystemClock.elapsedRealtime();
        deadline=lastReady+7200000L;
        active=this;
        last="";
        handler.post(poll);
        return START_NOT_STICKY;
    }
    private void finish(String message){
        if(active==this){
            active=null;deadline=0;last=message;
            Context app=getApplicationContext();
            // Best effort only. With no network, the car expires the last
            // playhead automatically after twelve seconds.
            NbtLink.worker.execute(()->{
                if(active!=null||!NbtLink.paired(app))return;
                try{
                    NbtProtocol p=NbtLink.connect(app);
                    if(active!=null)return;
                    new MusicPacket(System.currentTimeMillis()/1000,MusicPacket.CLEAR,"","",0,0)
                        .publish(false,p::musicEvent);
                }catch(Exception ignored){}
            });
        }
        handler.removeCallbacks(poll);
        stopForeground(STOP_FOREGROUND_REMOVE);
        stopSelf();
    }
    @Override public void onDestroy(){
        handler.removeCallbacks(poll);
        if(active==this)active=null;
        super.onDestroy();
    }
    private final Runnable poll=new Runnable(){
        public void run(){
            long now=SystemClock.elapsedRealtime();
            if(active!=NbtMusic.this)return;
            if(now>=deadline||!NbtLink.paired(NbtMusic.this)||!granted(NbtMusic.this)||!canShowStop(NbtMusic.this)){
                finish("Music session ended. Start a new link when parked.");return;
            }
            if(now-lastReady>90000&&!NbtLink.busy()){
                finish("No response from Wayline on iDrive. Music link stopped.");return;
            }
            NbtControls.poll(NbtMusic.this);
            handler.postDelayed(this,1250);
        }
    };
    boolean permitted(){
        return active==this&&SystemClock.elapsedRealtime()<deadline&&NbtLink.paired(this)&&granted(this);
    }
    private MediaController player(){
        if(!permitted())return null;
        MediaSessionManager manager=getSystemService(MediaSessionManager.class);
        if(manager==null)return null;
        List<MediaController> sessions=manager.getActiveSessions(component(this));
        MediaController choice=null;
        for(MediaController control:sessions){
            if(!YTM.equals(control.getPackageName()))continue;
            PlaybackState state=control.getPlaybackState();
            if(phase(state)==MusicPacket.PLAYING)return control;
            if(phase(state)!=MusicPacket.WAITING&&choice==null)choice=control;
        }
        return choice;
    }
    static int phase(PlaybackState state){
        if(state!=null)switch(state.getState()){
            case PlaybackState.STATE_PAUSED:return MusicPacket.PAUSED;
            case PlaybackState.STATE_PLAYING:return MusicPacket.PLAYING;
            case PlaybackState.STATE_BUFFERING:case PlaybackState.STATE_CONNECTING:
            case PlaybackState.STATE_SKIPPING_TO_NEXT:case PlaybackState.STATE_SKIPPING_TO_PREVIOUS:
                return MusicPacket.BUFFERING;
            default:break;
        }
        return MusicPacket.WAITING;
    }
    static MusicPacket read(PlaybackState state,MediaMetadata m,long now,long wall){
        long elapsed=state==null?0:Math.max(0,state.getPosition());
        int mode=phase(state);
        if(mode==MusicPacket.PLAYING&&state.getPosition()>=0&&state.getLastPositionUpdateTime()>0&&
                now>state.getLastPositionUpdateTime()&&state.getPlaybackSpeed()>0&&state.getPlaybackSpeed()<=4)
            elapsed+=(long)((now-state.getLastPositionUpdateTime())*state.getPlaybackSpeed());
        String title=m==null?null:m.getString(MediaMetadata.METADATA_KEY_TITLE);
        String artist=m==null?null:m.getString(MediaMetadata.METADATA_KEY_ARTIST);
        if(m!=null&&(title==null||title.isEmpty()))title=m.getString(MediaMetadata.METADATA_KEY_DISPLAY_TITLE);
        if(m!=null&&(artist==null||artist.isEmpty()))artist=m.getString(MediaMetadata.METADATA_KEY_ALBUM_ARTIST);
        return new MusicPacket(wall,mode,title,artist,elapsed,m==null?0:m.getLong(MediaMetadata.METADATA_KEY_DURATION));
    }
    boolean command(char kind){
        MediaController control=player();
        if(control==null)return false;
        PlaybackState state=control.getPlaybackState();
        int mode=phase(state);
        if(mode==MusicPacket.WAITING||!permitted())return false;
        MediaController.TransportControls send=control.getTransportControls();
        long actions=state.getActions();
        switch(kind){
            case 'B':
                if((actions&PlaybackState.ACTION_SKIP_TO_PREVIOUS)==0)return false;
                send.skipToPrevious();break;
            case 'N':
                if((actions&PlaybackState.ACTION_SKIP_TO_NEXT)==0)return false;
                send.skipToNext();break;
            case 'T':
                if(mode==MusicPacket.PAUSED){
                    if((actions&(PlaybackState.ACTION_PLAY|PlaybackState.ACTION_PLAY_PAUSE))==0)return false;
                    send.play();
                }else{
                    if((actions&(PlaybackState.ACTION_PAUSE|PlaybackState.ACTION_PLAY_PAUSE))==0)return false;
                    send.pause();
                }
                break;
            default:return false;
        }
        nextStatus=0;
        return true;
    }
    // Called only on the serial transfer worker. A fresh status is sent
    // before any text and after each track change, even if the title is empty.
    void publish(NbtProtocol client)throws Exception{
        if(!permitted())return;
        long now=SystemClock.elapsedRealtime();
        lastReady=now;
        MediaController c=player();
        MusicPacket m=read(c==null?null:c.getPlaybackState(),c==null?null:c.getMetadata(),
                           now,System.currentTimeMillis()/1000);
        boolean changed=!sent.equals(m.key)||previous!=m.phase;
        if(!changed&&now<nextStatus)return;
        boolean full=changed||now>=nextText;
        m.publish(full,(id,value)->{
            if(!permitted())throw new InterruptedIOException();
            client.musicEvent(id,value);
        });
        sent=m.key;previous=m.phase;
        nextStatus=now+3400L;
        if(full)nextText=now+6900L;
        info=m.phase==MusicPacket.WAITING?"Connected. Start a track in YouTube Music.":
            "Linked to iDrive. Playback details and controls are active.";
    }
    void problem(String explanation){if(active==this)info=explanation;}
}
