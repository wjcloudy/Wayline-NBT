package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.navigation.*;
import androidx.car.app.notification.*;
import androidx.car.app.validation.HostValidator;
import androidx.core.app.NotificationCompat;
import androidx.lifecycle.*;
import org.json.JSONObject;

/** A native Android Auto navigation app. The ordinary phone app and the
 * projected experience observe one Drive and the same consented HU feed. */
public final class AutoService extends CarAppService {
    static volatile NavigationSession visible;
    private static NavigationSession current;
    @Override public HostValidator createHostValidator(){
        // Only Android Auto host signatures from the bundled AndroidX version.
        // Check for signing-key changes on each Car App Library upgrade.
        return new HostValidator.Builder(this).addAllowedHosts(R.array.wayline_auto_hosts).build();
    }
    @Override public Session onCreateSession(){return new NavigationSession();}
    static void changed(Drive owner,JSONObject out){
        NavigationSession s=current;
        if(s!=null&&(Drive.active==owner||out==null&&Drive.active==null))s.request();
    }
    static final class NavigationSession extends Session implements NavigationManagerCallback {
        static final int TBT_ID=7333;
        private final Handler main=new Handler(Looper.getMainLooper());
        private NavigationManager nav;
        private boolean guiding,closed;
        private long next;
        private String sent="",notice="";
        private AutoHome home;
        private AutoMap map;
        private final Runnable refresh=this::sync;
        @Override public Screen onCreateScreen(Intent intent){
            CarContext c=getCarContext();
            nav=c.getCarService(NavigationManager.class);
            nav.setNavigationManagerCallback(this);
            map=new AutoMap(c);
            home=new AutoHome(c,map);
            current=this;
            getLifecycle().addObserver((LifecycleEventObserver)(owner,event)->{
                if(event==Lifecycle.Event.ON_START){visible=this;request();}
                if(event==Lifecycle.Event.ON_STOP&&visible==this)visible=null;
                if(event==Lifecycle.Event.ON_DESTROY)close();
            });
            HeadUnitFeed.watch(c,this);
            c.getCarService(AppManager.class).setSurfaceCallback(map);
            map.listen();
            request();incoming(intent);
            return home;
        }
        @Override public void onNewIntent(Intent i){incoming(i);}
        private void incoming(Intent i){
            if(i==null)return;
            AutoPlaces.Place p=AutoPlaces.intent(i);
            if(p!=null)main.post(()->{if(!closed)home.destination(p);});
        }
        void request(){
            if(closed)return;
            main.removeCallbacks(refresh);
            main.postAtTime(refresh,Math.max(SystemClock.uptimeMillis(),next));
        }
        private void stop(boolean host){
            if(guiding&&!host)try{nav.navigationEnded();}catch(RuntimeException ignored){}
            guiding=false;sent=notice="";
            try{CarNotificationManager.from(getCarContext()).cancel(TBT_ID);}catch(RuntimeException ignored){}
        }
        @Override public void onAutoDriveEnabled(){
            if(home==null||closed)return;
            home.simulate=true;
            home.invalidate();
            home.toast("Simulation enabled for the next destination");
        }
        @Override public void onStopNavigation(){
            // The host gives the other navigator the audio and cluster.
            stop(true);
            Drive d=Drive.active;
            if(d!=null&&d.autoSimulation){d.finishTrip();return;}
            if(d!=null&&!d.closed&&!d.reviewing&&!d.external){
                d.passiveNavigation();
            }
            request();
        }
        private void close(){
            closed=true;main.removeCallbacks(refresh);stop(false);
            nav.clearNavigationManagerCallback();
            if(current==this){
                if(Drive.active!=null&&Drive.active.autoSimulation)Drive.active.finishTrip();
                current=null;
                try{getCarContext().getCarService(AppManager.class).setSurfaceCallback(null);}catch(RuntimeException ignored){}
            }
            if(visible==this)visible=null;
            map.close();HeadUnitFeed.leave(this);
        }
        private void sync(){
            if(closed)return;
            long time=SystemClock.uptimeMillis();next=time+800;
            Drive d=Drive.active;
            JSONObject data=AutoHome.live();
            AutoGuidance g=null;
            boolean wanted=d!=null&&!d.closed&&!d.reviewing&&!d.external&&!d.google&&data!=null&&d.tripId.equals(data.optString("tripId"));
            if(wanted)try{g=new AutoGuidance(data,d);}catch(RuntimeException invalid){wanted=false;}
            if(!wanted){
                if(guiding)stop(false);
            }else{
                try{
                    if(!guiding){
                        nav.navigationStarted();guiding=true;
                    }
                    String key=g.turn+"|"+g.nextText+"|"+g.summary+"|"+data.optInt("minutes")+"|"+data.optInt("routeVersion")+"|"+g.usable;
                    if(!key.equals(sent)){nav.updateTrip(g.trip);sent=key;notifyTurn(g);}
                }catch(RuntimeException hostUnavailable){
                    stop(false);
                }
            }
            home.update(data,g);
            ScreenManager manager=getCarContext().getCarService(ScreenManager.class);
            if(manager.getStackSize()>0){
                Screen top=manager.getTop();
                if(top instanceof AutoStops)((AutoStops)top).refresh();
                else if(top instanceof AutoStops.Detail)((AutoStops.Detail)top).refresh();
                else if(top instanceof AutoHome.Options)((AutoHome.Options)top).refresh();
                else if(top instanceof AutoCockpit)((AutoCockpit)top).refresh();
                else if(top instanceof AutoEnergy)((AutoEnergy)top).refresh();
                else if(top instanceof AutoJourney)((AutoJourney)top).refresh();
                else if(top instanceof AutoLearning)((AutoLearning)top).refresh();
                else if(top instanceof AutoDirections)((AutoDirections)top).refresh();
            }
            // GPS and sensor updates can pause independently. Always retire stale estimates.
            main.removeCallbacks(refresh);
            main.postDelayed(refresh,1500);
        }
        private void notifyTurn(AutoGuidance g){
            Context c=getCarContext();
            if(Build.VERSION.SDK_INT>=33&&c.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED)return;
            String title=(g.nextText.isEmpty()?"":g.nextText+"  ·  ")+g.turn;
            String text=g.summary.isEmpty()?g.name:g.summary;
            if((title+text).equals(notice))return;
            try{
                NotificationManager manager=c.getSystemService(NotificationManager.class);
                manager.createNotificationChannel(new NotificationChannel("auto-turn","Wayline directions",NotificationManager.IMPORTANCE_LOW));
                int flags=PendingIntent.FLAG_IMMUTABLE|PendingIntent.FLAG_UPDATE_CURRENT;
                PendingIntent car=CarPendingIntent.getCarApp(c,TBT_ID,new Intent(c,AutoService.class),flags);
                PendingIntent phone=PendingIntent.getActivity(c,TBT_ID,new Intent(c,Main.class),flags);
                NotificationCompat.Builder n=new NotificationCompat.Builder(c,"auto-turn")
                    .setSmallIcon(R.drawable.aa_forward).setContentTitle(title).setContentText(text)
                    .setOnlyAlertOnce(true).setShowWhen(false).setOngoing(true)
                    .setContentIntent(phone).setCategory(NotificationCompat.CATEGORY_NAVIGATION)
                    .extend(new CarAppExtender.Builder().setContentIntent(car).setContentTitle(title)
                        .setContentText(text).setSmallIcon(R.drawable.aa_forward).build());
                CarNotificationManager.from(c).notify(TBT_ID,n);
                notice=title+text;
            }catch(RuntimeException unavailable){/* A host without notification access may still draw a map. */}
        }
    }
}
