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
        private String sent="",notice="",guidingTrip="";
        private AutoHome home;
        private AutoMap map;
        private final Runnable refresh=this::sync;
        boolean active(){return !closed&&current==this;}
        @Override public Screen onCreateScreen(Intent intent){
            if(home!=null){incoming(intent);return home;}
            CarContext c=getCarContext();
            // A reconnect can create the new session before the host
            // destroys its predecessor. Keep the feed alive across that
            // overlap and retire the old callbacks before replacing them.
            nav=c.getCarService(NavigationManager.class);
            HeadUnitFeed.watch(c,this);
            if(current!=null&&current!=this)current.close(true);
            map=new AutoMap(c);
            home=new AutoHome(c,map,this);
            current=this;
            try{
                nav.setNavigationManagerCallback(this);
                c.getCarService(AppManager.class).setSurfaceCallback(map);
            }catch(RuntimeException unavailable){
                close(false);throw unavailable;
            }
            getLifecycle().addObserver((LifecycleEventObserver)(owner,event)->{
                if(event==Lifecycle.Event.ON_DESTROY){close(false);return;}
                if(!active())return;
                if(event==Lifecycle.Event.ON_START||event==Lifecycle.Event.ON_RESUME){
                    if(visible!=this){visible=this;next=0;}
                    map.show();request();
                }else if(event==Lifecycle.Event.ON_STOP&&visible==this){
                    // A shared pane can still be visible at ON_PAUSE. Release
                    // only this screen's work once the host actually hides it.
                    // Keep the consented EV history until session destruction,
                    // even if the host briefly covers the whole projection.
                    visible=null;map.hide();
                    if(!guiding)main.removeCallbacks(refresh);
                }
            });
            incoming(intent);
            return home;
        }
        @Override public void onNewIntent(Intent i){incoming(i);}
        private void incoming(Intent i){
            if(i==null||!active())return;
            AutoPlaces.Place p=AutoPlaces.intent(i);
            if(p!=null)main.post(()->{if(active())home.destination(p);});
        }
        void request(){
            if(!active()||(visible!=this&&!guiding))return;
            main.removeCallbacks(refresh);
            main.postAtTime(refresh,Math.max(SystemClock.uptimeMillis(),next));
        }
        private void stop(boolean host){
            boolean end=guiding&&!host;
            guiding=false;sent=notice=guidingTrip="";
            if(end)try{nav.navigationEnded();}catch(RuntimeException ignored){}
            try{CarNotificationManager.from(getCarContext()).cancel(TBT_ID);}catch(RuntimeException ignored){}
        }
        @Override public void onAutoDriveEnabled(){
            if(!active())return;
            home.simulate=true;
            home.invalidate();
            home.toast("Simulation enabled for the next destination");
        }
        @Override public void onStopNavigation(){
            // The host gives the other navigator the audio and cluster.
            if(!active()||!guiding)return;
            Drive d=Drive.active;
            boolean same=d!=null&&!d.closed&&guidingTrip.equals(d.tripId);
            stop(true);
            if(same&&d.autoSimulation){d.finishTrip();return;}
            if(same&&!d.reviewing&&!d.external)d.passiveNavigation();
            request();
        }
        private void close(boolean replacing){
            if(closed)return;
            closed=true;main.removeCallbacksAndMessages(null);
            if(current==this){
                current=null;
                stop(false);
                try{nav.clearNavigationManagerCallback();}catch(RuntimeException ignored){}
                try{getCarContext().getCarService(AppManager.class).setSurfaceCallback(null);}catch(RuntimeException ignored){}
                if(!replacing&&Drive.active!=null&&Drive.active.autoSimulation)Drive.active.finishTrip();
            }
            if(visible==this)visible=null;
            try{map.close();}finally{HeadUnitFeed.leave(this);}
        }
        private void sync(){
            if(!active()||(visible!=this&&!guiding))return;
            long time=SystemClock.uptimeMillis();next=time+800;
            Drive d=Drive.active;
            JSONObject data=AutoHome.live();
            AutoGuidance g=null;
            boolean wanted=d!=null&&!d.closed&&!d.reviewing&&!d.external&&!d.google&&data!=null&&d.tripId.equals(data.optString("tripId"))
                &&(visible==this||guidingTrip.equals(d.tripId));
            if(wanted)try{g=new AutoGuidance(data,d);}catch(RuntimeException invalid){wanted=false;}
            if(!wanted){
                if(guiding)stop(false);
            }else{
                try{
                    if(!guiding){
                        nav.navigationStarted();guiding=true;
                    }
                    guidingTrip=d.tripId;
                    String key=AutoHome.guidanceKey(data,g);
                    if(!key.equals(sent)){nav.updateTrip(g.trip);sent=key;notifyTurn(g);}
                }catch(RuntimeException hostUnavailable){
                    stop(false);
                }
            }
            // Existing turn announcements continue without rendering hidden
            // pages. Drive and the opt-in battery widget own their own feeds.
            if(visible!=this){
                main.removeCallbacks(refresh);
                if(guiding)main.postDelayed(refresh,1500);
                return;
            }
            home.update(data,g);
            ScreenManager manager=getCarContext().getCarService(ScreenManager.class);
            if(manager.getStackSize()>0){
                Screen top=manager.getTop();
                if(top instanceof AutoStops)((AutoStops)top).refresh();
                else if(top instanceof AutoStops.Detail)((AutoStops.Detail)top).refresh();
                else if(top instanceof AutoHome.Navigate)((AutoHome.Navigate)top).refresh();
                else if(top instanceof AutoHome.Options)((AutoHome.Options)top).refresh();
                else if(top instanceof AutoCockpit)((AutoCockpit)top).refresh();
                else if(top instanceof AutoEnergy)((AutoEnergy)top).refresh();
                else if(top instanceof AutoJourney)((AutoJourney)top).refresh();
                else if(top instanceof AutoLearning)((AutoLearning)top).refresh();
                else if(top instanceof AutoDirections)((AutoDirections)top).refresh();
            }
            // GPS and sensor updates can pause independently. Always retire stale estimates.
            main.removeCallbacks(refresh);
            if(active())main.postDelayed(refresh,1500);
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
