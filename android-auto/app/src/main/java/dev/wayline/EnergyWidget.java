package dev.wayline;

import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.os.SystemClock;
import android.widget.RemoteViews;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import org.json.JSONObject;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/** Read-only, time-stamped snapshot. No location or destination on this card.
 * No overlays or intents. A host decides whether widgets are supported. */
public final class EnergyWidget extends AppWidgetProvider {
    private static Bitmap side;
    private static long next;
    private static boolean populated;
    @Override public void onUpdate(Context context,AppWidgetManager manager,int[] ids){
        manager.updateAppWidget(ids,views(context,HeadUnitFeed.current(),SystemClock.elapsedRealtime(),trip()));
    }
    private static JSONObject trip(){
        try{return AutoHome.live();}
        catch(Exception noTrip){return null;}
    }
    static double arrival(JSONObject s){
        if(s==null||!s.optBoolean("batteryKnown")||!s.optBoolean("valid")||!s.optBoolean("positionFresh")||!s.optBoolean("live")||
           s.optBoolean("review")||s.optBoolean("editing")||s.optBoolean("mapsPending"))return Double.NaN;
        JSONObject plan=s.optJSONObject("plan");
        double v=s.optDouble("arrival",Double.NaN);
        if(plan!=null){
            if(!plan.optBoolean("possible"))return Double.NaN;
            if(plan.optBoolean("active"))v=plan.optDouble("finalPct",Double.NaN);
            else if(plan.optJSONArray("rows")!=null&&plan.optJSONArray("rows").length()>0)return Double.NaN;
        }
        return v>=0&&v<=100?v:Double.NaN;
    }
    static RemoteViews views(Context c,HuReading h,long now,JSONObject s){
        RemoteViews rv=new RemoteViews(c.getPackageName(),R.layout.energy_widget);
        if(side==null){
            BitmapFactory.Options opt=new BitmapFactory.Options();
            opt.inSampleSize=4;
            side=BitmapFactory.decodeResource(c.getResources(),R.drawable.i3_side,opt);
        }
        if(side!=null)rv.setImageViewBitmap(R.id.energy_car,side);
        boolean demo=c.getPackageName().equals("dev.wayline.dhu");
        String brand=demo?"SIM":"Wayline";
        String header=brand+"   ·   i3",value="— %",range="",sub="Waiting for iDrive";
        int colour=AutoStyle.SUB;
        if(h!=null&&h.live(now)){
            long measured=h.level(now)?h.levelAt:h.base;
            header=brand+"  ·  "+new SimpleDateFormat("HH:mm:ss",Locale.UK).format(new Date(System.currentTimeMillis()-(now-measured)));
            boolean known=HeadUnitFeed.usable(c,h,now);
            if(known)value=HuReading.fmt(h.soc,"%.0f%%");
            if(Double.isFinite(h.rangeKm))range=new AutoRange(s).miles(h.rangeKm/Guide.KM)+" BMW range";
            else if(Double.isFinite(h.outside))range=HuReading.fmt(h.outside,"%.1f °C outside");
            boolean external=s!=null&&s.optBoolean("external");
            double pct=known?arrival(s):Double.NaN;
            if(h.power(now)&&h.volts*h.amps>300&&!AutoEnergy.charge(s).isEmpty()){
                JSONObject stats=s.optJSONObject("chargeStats");
                int mins=stats.optInt("minutes",-1),target=stats.optInt("target",-1);
                sub=HuReading.fmt(h.volts*h.amps/1000,"%.1f kW charging");
                if(target>0&&target<=100&&mins>=0&&mins<1000&&known){
                    range=h.soc>=target?"Target reached":(mins==0?"<1":("~"+mins))+" min to "+target+"%";
                }
                colour=AutoStyle.POSITIVE;
            }else if(h.source=='C'&&!known)sub="Verify CDS on phone";
            else if(known&&external&&(!s.optBoolean("legShared")||!Double.isFinite(pct)))sub="Wayline route only";
            else if(known&&Double.isFinite(pct)){
                JSONObject stop=external?AutoStops.next(s):null;
                if(stop!=null)pct=stop.optDouble("arrival");
                sub=!(pct>=0&&pct<=100)?"Check charge plan":
                    HuReading.fmt(Math.floor(pct),!external?"%.0f%% at arrival":stop!=null?"Wayline stop %.0f%%":"Wayline est. %.0f%%");
                colour=pct<s.optDouble("reserve",0)?AutoStyle.WARNING:AutoStyle.ACCENT;
            }else if(known&&Double.isFinite(h.outside)&&Double.isFinite(h.rangeKm))sub=HuReading.fmt(h.outside,"%.1f °C outside");
            else if(known)sub="BMW battery";
        }
        rv.setTextViewText(R.id.energy_title,header);
        rv.setTextViewText(R.id.energy_value,value);
        rv.setTextViewText(R.id.energy_range,range);
        rv.setViewVisibility(R.id.energy_range,range.isEmpty()?android.view.View.GONE:android.view.View.VISIBLE);
        rv.setTextViewText(R.id.energy_sub,sub);
        rv.setTextColor(R.id.energy_sub,colour);
        return rv;
    }
    static void updateAll(Context c,boolean change){
        try{
            long now=SystemClock.elapsedRealtime();
            HuReading h=HeadUnitFeed.current();
            boolean available=h!=null&&HeadUnitFeed.usable(c,h,now);
            if(now<next&&available==populated&&(!change||h!=null))return;
            next=now+3000;populated=available;
            AppWidgetManager manager=AppWidgetManager.getInstance(c);
            int[] ids=manager.getAppWidgetIds(new ComponentName(c,EnergyWidget.class));
            if(ids.length!=0)manager.updateAppWidget(ids,views(c,h,now,trip()));
        }catch(RuntimeException unsupported){/* Widgets never block navigation. */}
    }
}
