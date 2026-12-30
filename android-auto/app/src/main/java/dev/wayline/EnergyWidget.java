package dev.wayline;

import android.appwidget.AppWidgetManager;
import android.appwidget.AppWidgetProvider;
import android.content.ComponentName;
import android.content.Context;
import android.os.SystemClock;
import android.os.Build;
import android.util.SizeF;
import java.util.LinkedHashMap;
import android.widget.RemoteViews;
import android.graphics.*;
import org.json.JSONObject;

/** Read-only snapshot with per-field freshness checks. No location or destination on this card.
 * No overlays or intents. A host decides whether widgets are supported. */
public final class EnergyWidget extends AppWidgetProvider {
    private static long next;
    private static boolean populated;
    private static String shownState="";
    @Override public void onUpdate(Context context,AppWidgetManager manager,int[] ids){
        manager.updateAppWidget(ids,responsive(context,HeadUnitFeed.current(),SystemClock.elapsedRealtime(),trip(context)));
    }
    private static JSONObject trip(Context c){
        try{
            if(Drive.active!=null)return AutoHome.live();
            return HeadUnitFeed.parked.snapshot(c,HeadUnitFeed.current(),SystemClock.elapsedRealtime());
        }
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
    static RemoteViews responsive(Context c,HuReading h,long now,JSONObject s){
        RemoteViews compact=views(c,h,now,s);
        if(Build.VERSION.SDK_INT<31)return compact;
        // The host selects the best fit. No scroll, overlay or hardcoded car dimensions.
        LinkedHashMap<SizeF,RemoteViews> layouts=new LinkedHashMap<>();
        layouts.put(new SizeF(140,96),compact);
        layouts.put(new SizeF(264,140),WidgetPanel.wide(c,h,now,s));
        layouts.put(new SizeF(188,224),card(c,h,now,s,true));
        return new RemoteViews(layouts);
    }
    static RemoteViews views(Context c,HuReading h,long now,JSONObject s){
        return card(c,h,now,s,false);
    }

    static RemoteViews card(Context c,HuReading h,long now,JSONObject s,boolean tall){
        if(tall)return WidgetPanel.render(c,h,now,s,HeadUnitFeed.history);
        RemoteViews rv=new RemoteViews(c.getPackageName(),R.layout.energy_widget);
        if(s!=null&&s.optBoolean("simulation"))h=null;
        boolean demo=c.getPackageName().equals("dev.wayline.dhu");
        String air="",value="— %",range="",sub="Waiting for iDrive";
        int colour=AutoStyle.SUB;
        if(h!=null&&h.live(now)){
            if(Double.isFinite(h.outside))air=HuReading.fmt(h.outside,"%.1f °C");
            boolean known=HeadUnitFeed.usable(c,h,now);
            if(known)value=HuReading.fmt(h.soc,"%.0f%%");
            if(Double.isFinite(h.rangeKm))range=new AutoRange(s).miles(h.rangeKm/Guide.KM)+" BMW range";
            boolean external=s!=null&&(s.optBoolean("external")||s.optBoolean("maps"));
            double pct=known?arrival(s):Double.NaN;
            if(known&&h.power(now)&&h.volts*h.amps>=300&&!AutoEnergy.charge(s).isEmpty()){
                JSONObject stats=s.optJSONObject("chargeStats");
                int mins=stats.optInt("minutes",-1),target=stats.optInt("target",-1);
                sub=HuReading.fmt(h.volts*h.amps/1000,"%.1f kW charging");
                if(target>0&&target<=100&&mins>=0&&mins<1000&&known){
                    range=h.soc>=target?"Target reached":(mins==0?"<1":("~"+mins))+" min to "+target+"%";
                }
                colour=AutoStyle.POSITIVE;
            }else if(h.source=='C'&&!known)sub="Verify CDS on phone";
            else if(known&&external&&(!s.optBoolean("legShared")||!Double.isFinite(pct)))sub=AutoCockpit.Snapshot.routeStatus(s);
            else if(known&&Double.isFinite(pct)){
                JSONObject stop=external?AutoStops.next(s):null;
                if(stop!=null)pct=stop.optDouble("arrival");
                sub=!(pct>=0&&pct<=100)?"Check charge plan":
                    HuReading.fmt(Math.floor(pct),!external?"%.0f%% at arrival":stop!=null?"~%.0f%% at stop":"~%.0f%% at arrival");
                colour=pct<s.optDouble("reserve",0)?AutoStyle.WARNING:AutoStyle.ACCENT;
            }else if(known&&h.power(now))sub=HuReading.fmt(Math.abs(h.volts*h.amps/1000),h.amps<0?"%.1f kW out":"%.1f kW in");
            else if(known)sub="BMW battery";
        }
        rv.setImageViewBitmap(R.id.energy_indicator,WidgetPanel.gauge(
                HeadUnitFeed.usable(c,h,now)?h.soc:Double.NaN,s==null?Double.NaN:s.optDouble("reserve"),
                s!=null&&s.optJSONObject("chargeStats")!=null?s.optJSONObject("chargeStats").optInt("target"):0,colour==AutoStyle.POSITIVE));
        rv.setTextViewText(R.id.energy_air,air);
        rv.setContentDescription(R.id.energy_air,air.isEmpty()?"":"Outside "+air);
        if(demo)sub="SIM · "+sub;
        rv.setTextViewText(R.id.energy_value,value);
        rv.setTextViewText(R.id.energy_range,range);
        rv.setViewVisibility(R.id.energy_range,range.isEmpty()?android.view.View.GONE:android.view.View.VISIBLE);
        rv.setTextViewText(R.id.energy_sub,sub);
        rv.setTextColor(R.id.energy_sub,colour);
        return rv;
    }
    static void refreshStyle(Context c){
        next=0;
        updateAll(c,true);
    }
    static void updateAll(Context c,boolean change){
        try{
            long now=SystemClock.elapsedRealtime();
            HuReading h=HeadUnitFeed.current();
            boolean available=h!=null&&HeadUnitFeed.usable(c,h,now);
            // Metering can wait up to three seconds. Do not hold an arrival
            // figure after Takeover, End, signal loss or a changed trip.
            Drive d=Drive.active;
            String state=d==null?"":d.tripId+"|"+d.generation+"|"+d.external+"|"+d.google+"|"+
                    d.mapsPending+"|"+d.legShared()+"|"+d.editing+"|"+d.closed+"|"+d.stale+"|"+
                    d.routing+"|"+(d.now()-d.lastFix<8000);
            if(now<next&&available==populated&&(!change||h!=null)&&state.equals(shownState))return;
            next=now+3000;populated=available;shownState=state;
            AppWidgetManager manager=AppWidgetManager.getInstance(c);
            int[] ids=manager.getAppWidgetIds(new ComponentName(c,EnergyWidget.class));
            if(ids.length!=0)manager.updateAppWidget(ids,responsive(c,h,now,trip(c)));
        }catch(RuntimeException unsupported){/* Widgets never block navigation. */}
    }
}
