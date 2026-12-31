package dev.wayline;

import android.content.Context;
import android.app.Application;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.util.Collections;
import java.util.Set;
import java.util.IdentityHashMap;

/** A single poller for Drive, the visible setup pages and an active AA session.
 * It only reads the existing Manager Companion page. No ECU access from Android.
 * All mutable state except generation lives on the main thread. */
final class HeadUnitFeed {
    static final ParkedSession parked=new ParkedSession();
    static final PackPlot.History history=new PackPlot.History();
    private static final Handler main=new Handler(Looper.getMainLooper());
    private static final Set<Object> owners=Collections.newSetFromMap(new IdentityHashMap<>());
    private static Application app;
    private static volatile int generation;
    private static boolean busy;
    private static long next,lastStamp;
    private static volatile HuReading reading;
    private static volatile String state="Waiting for Wayline on iDrive";
    private static final String ENABLED="read-head-unit",CDS="verified-cds";

    static boolean enabled(Context c){return NbtLink.paired(c)&&NbtLink.prefs(c).getBoolean(ENABLED,false);}
    static boolean verified(Context c){return NbtLink.prefs(c).getBoolean(CDS,false);}
    static boolean usable(Context c,HuReading h,long now){
        return h!=null&&h.level(now)&&(h.source=='S'||(h.source=='C'&&verified(c)));
    }
    static void configure(Context c,boolean enable,boolean trustCds){
        if(!enable||!NbtLink.paired(c))NbtDashboard.stop();
        app=(Application)c.getApplicationContext();
        generation++;next=lastStamp=0;reading=null;history.clear();parked.clear();
        NbtLink.prefs(app).edit().putBoolean(ENABLED,enable&&NbtLink.paired(app))
            .putBoolean(CDS,enable&&NbtLink.paired(app)&&trustCds).apply();
        state="Waiting for Wayline on iDrive";
        changed();schedule();
    }
    static void watch(Context c,Object owner){
        app=(Application)c.getApplicationContext();owners.add(owner);
        schedule();
    }
    static void leave(Object owner){
        if(!owners.remove(owner))return;
        if(owners.isEmpty()){
            generation++;next=lastStamp=0;reading=null;history.clear();parked.clear();
            main.removeCallbacks(loop);
            state="Waiting for Wayline on iDrive";
            changed();
        }
    }
    private static void schedule(){
        main.removeCallbacks(loop);
        if(!owners.isEmpty()&&enabled(app))main.post(loop);
    }
    private static void changed(){
        Drive d=Drive.active;
        if(d!=null&&!d.closed&&d.energy!=null)d.receiveHeadUnit(current());
        if(app!=null)EnergyWidget.updateAll(app,true);
    }
    static HuReading current(){
        HuReading h=reading;
        return h!=null&&h.live(SystemClock.elapsedRealtime())?h:null;
    }
    static String status(Context c){
        if(!NbtLink.paired(c))return "Pair the car in BMW iDrive";
        if(!enabled(c))return "Readings from iDrive are off";
        HuReading h=current();
        if(h==null)return state;
        if(h.source=='C'&&!verified(c))return "CDS only · compare with the dashboard";
        if(!h.level(SystemClock.elapsedRealtime()))return "Waiting for i3 battery level";
        int mins=h.linkMinutes(SystemClock.elapsedRealtime());
        String label=h.source=='S'?"Live iDrive · SME":"Live iDrive · CDS";
        return label+(mins>=1&&mins<=10?" · "+mins+" min left":"");
    }
    static String details(Context c){
        HuReading h=current();
        return status(c)+(h==null?"":"\n"+h.details(SystemClock.elapsedRealtime()));
    }
    private static final Runnable loop=new Runnable(){
        public void run(){
            if(owners.isEmpty()||!enabled(app))return;
            long now=SystemClock.elapsedRealtime();
            if(reading!=null&&!reading.live(now)){
                reading=null;parked.clear();state="iDrive data expired";changed();
            }
            if(!busy&&!NbtLink.busy()&&now>=next){
                next=now+1550;busy=true;
                final int token=generation;
                final Context c=app;
                NbtLink.worker.execute(()->{
                    try{
                        if(token!=generation||!enabled(c)){main.post(()->busy=false);return;}
                        HuReading h=read(NbtLink.connect(c));
                        main.post(()->complete(token,h,null));
                    }catch(Exception ex){main.post(()->failed(token,ex));}
                });
            }
            main.postDelayed(this,400);
        }
    };
    static HuReading read(NbtProtocol link)throws Exception{
        String body=link.page();
        return HuReading.parse(body,System.currentTimeMillis()/1000L,SystemClock.elapsedRealtime());
    }
    static int generation(){return generation;}
    static void failed(int token,Exception failure){
        // A dropped connection can lose a single poll during Wi-Fi handover.
        // Keep the original timestamps, never replay a measurement. A Manager
        // reply, permission error, wrong network or clock change fails closed.
        long now=SystemClock.elapsedRealtime();
        if((failure instanceof java.net.SocketTimeoutException||failure instanceof java.net.SocketException||
                failure instanceof java.io.EOFException)&&token==generation&&!owners.isEmpty()&&enabled(app)&&
                reading!=null&&reading.live(now)&&HuReading.timely(reading.stamp,System.currentTimeMillis()/1000)){
            busy=false;
            next=now+1000;
            return;
        }
        complete(token,null,NbtLink.explain(failure));
    }
    static void complete(int token,HuReading h,String failure){
        busy=false;
        if(token!=generation||owners.isEmpty()||!enabled(app))return;
        if(failure!=null)next=SystemClock.elapsedRealtime()+3400;
        if(h!=null&&h.stamp==lastStamp&&reading!=null)return; // cannot extend a lease by replay
        if(h!=null&&(h.stamp<=lastStamp||!h.live(SystemClock.elapsedRealtime())))h=null;
        if(h!=null)lastStamp=h.stamp;
        String prev=state;
        state=failure!=null?failure:h==null?"On iDrive, select Settings → Send car data":"Waiting for the next reading";
        boolean notify=h!=null||reading!=null||!state.equals(prev);
        reading=h;
        parked.sample(h,SystemClock.elapsedRealtime(),System.currentTimeMillis());
        if(h==null)history.clear();else history.accept(h,SystemClock.elapsedRealtime());
        if(notify)changed();
    }
}
