package dev.wayline;

import android.Manifest;
import android.annotation.SuppressLint;
import android.content.Context;
import android.content.pm.PackageManager;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.location.*;
import android.os.*;
import android.view.Surface;
import androidx.car.app.*;
import java.io.*;
import org.json.JSONObject;

/** Surface rendering and file access are serial on a dedicated worker.
 * Coalesce location and pan frames. No polling on the Android main thread. */
final class AutoMap implements SurfaceCallback,LocationListener {
    private final Context app;
    private final HandlerThread thread=new HandlerThread("Wayline vector map");
    private final Handler render;
    private final AutoRenderer painter=new AutoRenderer();
    private Surface surface;
    private AutoTiles tiles;
    private String revision;
    private Rect area=new Rect(),stable=new Rect();
    private boolean watching,stopped,panning,overview;
    private float zoom=1.1f,x,y;
    private boolean manual;
    private AutoRenderer.Frame previous;
    private long motionStart;
    private double motionFrom;
    private Location last;
    private JSONObject state;
    private AutoPreview.Page panel;
    private AutoPreview context;
    void preview(AutoPreview.Page owner,AutoPreview value){
        if(value==null&&owner!=panel)return;
        panel=value==null?null:owner;context=value;queue();
    }
    private volatile AutoRenderer.Frame pending;
    void followRoot(){if(panel!=null)preview(panel,null);}
    private long lastDraw;
    AutoMap(Context c){
        app=c.getApplicationContext();thread.start();render=new Handler(thread.getLooper());
    }
    @SuppressLint("MissingPermission") void listen(){
        if(watching||stopped||app.checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED)return;
        LocationManager gps=app.getSystemService(LocationManager.class);
        if(gps==null)return;
        for(String provider:new String[]{LocationManager.NETWORK_PROVIDER,LocationManager.GPS_PROVIDER}){
            try{
                Location loc=gps.getLastKnownLocation(provider);if(loc!=null)onLocationChanged(loc);
                // A minimum-distance filter prevents further speed fixes while plugged in.
                boolean precise=LocationManager.GPS_PROVIDER.equals(provider);
                gps.requestLocationUpdates(provider,precise?1000:8000,precise?0:5,this,Looper.getMainLooper());watching=true;
            }catch(IllegalArgumentException|SecurityException ignored){}
        }
    }
    @Override public void onLocationChanged(Location l){
        if(!Position.valid(l,SystemClock.elapsedRealtime()))return;
        HeadUnitFeed.parked.motion(l,SystemClock.elapsedRealtime());
        if(!LocationManager.GPS_PROVIDER.equals(l.getProvider())&&last!=null&&
            LocationManager.GPS_PROVIDER.equals(last.getProvider())&&Position.valid(last,SystemClock.elapsedRealtime()))return;
        if(last==null||last.getElapsedRealtimeNanos()<l.getElapsedRealtimeNanos())last=new Location(l);
    }
    @Override public void onProviderEnabled(String s){}
    @Override public void onProviderDisabled(String s){
        if(LocationManager.GPS_PROVIDER.equals(s)){HeadUnitFeed.parked.clear();last=null;}
    }
    @Override public void onStatusChanged(String s,int code,Bundle b){}
    Road.Point position(){
        Drive d=Drive.active;
        if(d!=null&&d.here!=null&&d.now()-d.lastFix<8000)return d.here;
        if(!Position.valid(last,SystemClock.elapsedRealtime()))return null;
        return new Road.Point(last.getLongitude(),last.getLatitude());
    }
    @Override public void onSurfaceAvailable(SurfaceContainer sc){
        Surface incoming=sc.getSurface();
        if(stopped){if(incoming!=null)incoming.release();return;}
        render.post(()->{
            if(surface!=null&&surface!=incoming)surface.release();
            surface=incoming;draw.run();
        });
    }
    @Override public void onSurfaceDestroyed(SurfaceContainer sc){
        if(stopped)return;
        render.removeCallbacks(draw);
        render.post(()->{if(surface!=null)surface.release();surface=null;});
    }
    @Override public void onVisibleAreaChanged(Rect r){area=new Rect(r);queue();}
    @Override public void onStableAreaChanged(Rect r){stable=new Rect(r);queue();}
    @Override public void onScroll(float dx,float dy){
        if(!panning||!Float.isFinite(dx)||!Float.isFinite(dy))return;
        x=Math.max(-2000,Math.min(2000,x-dx));y=Math.max(-2000,Math.min(2000,y-dy));queue();
    }
    @Override public void onScale(float focusX,float focusY,float factor){zoom(factor);}
    void overview(){panning=false;overview=true;x=y=0;queue();}
    boolean showingRoute(){return overview;}
    void zoom(float factor){if(Float.isFinite(factor)&&factor>0){overview=false;
        if(!manual)zoom=scaleFor(state,autoZoom(),zoom);
        manual=true;zoom=Math.max(.25f,Math.min(5f,zoom*factor));queue();}}
    void centre(){overview=false;panning=false;x=y=0;manual=false;zoom=1.1f;queue();}
    void panMode(boolean value){if(value)overview=false;panning=value;if(!value)x=y=0;queue();}
    static final int PERSPECTIVE=0, HEADING=1, NORTH=2;
    static String viewName(int v){return v==HEADING?"2D · heading up":v==NORTH?"2D · north up":"3D · follow the road";}
    int cameraMode(){return Math.max(0,Math.min(2,AutoPlaces.prefs(app).getInt("camera-mode",PERSPECTIVE)));}
    void cycleCamera(){
        AutoPlaces.prefs(app).edit().putInt("camera-mode",(cameraMode()+1)%3).apply();centre();
    }
    boolean autoZoom(){return AutoPlaces.prefs(app).getBoolean("smart-zoom",true);}
    void toggleZoom(){AutoPlaces.prefs(app).edit().putBoolean("smart-zoom",!autoZoom()).apply();centre();}
    // Smoothly bring the next corner into view. Keep manual zoom until follow is pressed.
    static float scaleFor(JSONObject s,boolean auto,float value){
        if(!auto||!AutoJourney.fresh(s)||s.optBoolean("review")||s.optBoolean("external"))return value;
        double kph=s.optBoolean("speedFresh")?s.optDouble("speed",55):55;
        double distance=s.optDouble("metres",3000);
        if(!Double.isFinite(distance)||!Double.isFinite(kph))return value;
        double fast=Math.max(0,Math.min(1,(kph-30)/78));
        double near=1-Math.max(0,Math.min(1,(distance-85)/680));
        near=near*near*(3-2*near);
        return (float)(1.46-.51*fast+near*(.85+.23*fast));
    }
    boolean carMarker(){return AutoPlaces.prefs(app).getBoolean("vehicle-marker",false);}
    void toggleMarker(){
        AutoPlaces.prefs(app).edit().putBoolean("vehicle-marker",!carMarker()).apply();queue();
    }
    void update(JSONObject frame){
        if(overview&&(frame==null||state==null||!frame.optString("tripId").equals(state.optString("tripId"))||
           !frame.optBoolean("valid")||frame.optBoolean("external")))overview=false;
        state=frame;queue();
    }
    private void queue(){
        if(stopped)return;
        Drive d=Drive.active;
        Road road=d==null?null:d.road;
        float scale=scaleFor(state,!manual&&autoZoom(),zoom);
        AutoPreview preview=context!=null&&context.matches(state)&&d!=null&&d.generation==context.version&&context.trip.equals(d.tripId)?context:null;
        boolean fit=preview==null?overview:preview.fitRoute||!preview.pins.isEmpty();
        pending=new AutoRenderer.Frame(road,d==null?null:d.here,d==null?0:d.progress,state,
            area.isEmpty()?stable:area,scale,preview==null?x:0,preview==null?y:0,(!panning||preview!=null)&&!fit,fit,cameraMode(),preview);
        render.removeCallbacks(draw);
        render.postAtTime(draw,Math.max(SystemClock.uptimeMillis(),lastDraw+70));
    }
    // Tween only two known, matched fixes. Never extrapolate past a reported fix.
    static boolean canBlend(AutoRenderer.Frame old,AutoRenderer.Frame f){
        return old!=null&&old.follow&&f.follow&&old.road!=null&&old.road==f.road&&
            old.view==f.view&&old.visible.equals(f.visible)&&AutoJourney.fresh(old.state)&&AutoJourney.fresh(f.state)&&
            !f.state.optBoolean("motionBlocked")&&f.state.optBoolean("speedFresh")&&
            old.state.optLong("gpsTime")<=f.state.optLong("gpsTime")&&
            f.state.optLong("gpsTime")-old.state.optLong("gpsTime")<2500&&
            f.progress>old.progress+1/Road.METRES&&f.progress-old.progress<65/Road.METRES;
    }
    private final Runnable draw=new Runnable(){
        public void run(){
            AutoRenderer.Frame frame=pending;
            if(surface==null||!surface.isValid()||frame==null)return;
            lastDraw=SystemClock.uptimeMillis();
            if(previous!=frame){
                if(canBlend(previous,frame)){
                    motionStart=lastDraw;motionFrom=previous.progress;
                }else if(previous==null||!frame.follow||frame.road!=previous.road||frame.progress!=previous.progress||
                        !AutoJourney.fresh(frame.state)||!frame.visible.equals(previous.visible)||frame.view!=previous.view)motionStart=0;
                previous=frame;
            }
            boolean moving=motionStart>0&&lastDraw-motionStart<500;
            if(moving){
                double t=Math.min(1,(lastDraw-motionStart+60)/500.0);
                double distance=motionFrom+(frame.progress-motionFrom)*t;
                frame=frame.withProgress(distance);
            }else motionStart=0;
            String v=AutoPack.revision(app,"uk.wlv");
            if(!v.equals(revision)){
                if(tiles!=null)try{tiles.close();}catch(IOException ignored){}
                revision=v;tiles=null;
                try{tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"));}catch(IOException ignored){}
            }
            Canvas c=null;
            try{
                try{c=surface.lockHardwareCanvas();}
                catch(RuntimeException unsupported){c=surface.lockCanvas(null);}
                painter.setCarMarker(app,carMarker());
                painter.draw(c,frame,tiles);
                if(moving&&previous==pending)render.postAtTime(this,lastDraw+70);
            }catch(RuntimeException detached){android.util.Log.w("Wayline","Map surface unavailable");}
            finally{
                if(c!=null)try{surface.unlockCanvasAndPost(c);}catch(RuntimeException ignored){}
            }
        }
    };
    void close(){
        if(stopped)return;
        stopped=true;panel=null;context=null;
        if(watching)try{app.getSystemService(LocationManager.class).removeUpdates(this);}catch(RuntimeException ignored){}
        render.removeCallbacks(draw);
        render.post(()->{
            if(surface!=null)surface.release();
            if(tiles!=null)try{tiles.close();}catch(IOException ignored){}
            tiles=null;pending=null;previous=null;surface=null;
        });
        thread.quitSafely();
    }
}
