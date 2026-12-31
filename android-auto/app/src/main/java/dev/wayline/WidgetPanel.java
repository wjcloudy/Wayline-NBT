package dev.wayline;

import android.content.Context;
import android.graphics.*;
import android.view.View;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.style.RelativeSizeSpan;
import android.widget.RemoteViews;
import org.json.JSONObject;
import static dev.wayline.HuReading.fmt;
import static dev.wayline.WidgetTrace.*;

/** The instrument tile for tall widget slots. It never starts guidance or
 * reads an ECU. No destination name, coordinates or media title leave the app. */
final class WidgetPanel {
    private static final int WHITE=0xfff2f9ff;
    private static final String NA="—";
    private final RemoteViews rv;
    private final Context context;
    private final HuReading h;
    private final JSONObject trip;
    private final long now;
    private final boolean known,charge,metric,wide;
    private final double pct,kw,reserve;
    private final int target;
    private final WidgetTrace graph;
    private final JSONObject stats;

    static Bitmap gauge(double pct,double reserve,int target,boolean charge){
        Bitmap b=Bitmap.createBitmap(512,18,Bitmap.Config.ARGB_8888);
        Canvas g=new Canvas(b);Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setColor(0xff314a64);g.drawRoundRect(4,5,508,13,4,4,p);
        if(!(pct>=0&&pct<=100))return b;
        int accent=charge?MINT:pct<reserve?AMBER:BLUE;
        float x=(float)(4+5.04*pct);
        if(pct>0){
            p.setShader(new LinearGradient(4,0,x,0,charge?0xff009b95:pct<reserve?0xffeb7736:0xff197cff,accent,Shader.TileMode.CLAMP));
            g.drawRoundRect(4,4,x,14,5,5,p);p.setShader(null);
            p.setColor(0x77ffffff);g.drawRoundRect(6,5,x,7,1,1,p);
        }
        double mark=charge?target:reserve;
        if(mark>0&&mark<=100){
            float tick=(float)(4+5.04*mark);
            p.setColor(0xbb071123);g.drawRoundRect(tick-3,1,tick+3,17,1,1,p);
            p.setColor(charge?WHITE:AMBER);g.drawRoundRect(tick-1.5f,1,tick+1.5f,17,1,1,p);
        }
        p.setColor(0x44c3ecff);g.drawCircle(x,9,8,p);p.setColor(WHITE);g.drawCircle(x,9,4,p);
        return b;
    }
    private WidgetPanel(Context c,HuReading reading,long clock,JSONObject s,PackPlot.History history,boolean wide){
        this.wide=wide;
        rv=new RemoteViews(c.getPackageName(),wide?R.layout.energy_widget_wide:R.layout.energy_widget_tall);
        context=c;now=clock;trip=s;
        h=reading!=null&&reading.live(now)&&(s==null||!s.optBoolean("simulation"))?reading:null;
        known=HeadUnitFeed.usable(c,h,now);
        pct=known?h.soc:Double.NaN;
        kw=h!=null&&h.power(now)?h.volts*h.amps/1000.:Double.NaN;
        metric=s!=null&&s.optBoolean("metric");
        reserve=s==null?Double.NaN:s.optDouble("reserve");
        charge=known&&kw>=.3&&!AutoEnergy.charge(s).isEmpty();
        stats=charge?s.optJSONObject("chargeStats"):null;
        int aim=stats==null?0:stats.optInt("target");
        target=aim>0&&aim<=100?aim:0;
        graph=h==null?null:new WidgetTrace(history,now,h,charge,stats);
    }
    private void text(int id,String value){
        // Native labels remain accessible. Lower the visual weight of units
        // without shrinking the number or breaking the narrowest AA tile.
        if(id==R.id.energy_rate||id==R.id.energy_power||id==R.id.energy_air||id==R.id.energy_cell||
                id==R.id.left_value||id==R.id.energy_sub||id==R.id.right_value){
            int start=value.endsWith("%")?value.length()-1:value.indexOf(' ')+1;
            if(start>0&&start<value.length()&&!value.equals("— %")){
                SpannableString s=new SpannableString(value);
                s.setSpan(new RelativeSizeSpan(.77f),start,
                        value.length(),Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
                rv.setTextViewText(id,s);return;
            }
        }
        rv.setTextViewText(id,value);
    }
    private void show(int id,boolean visible){rv.setViewVisibility(id,visible?View.VISIBLE:View.GONE);}
    private void fields(String a,String av,String b,String bv,String d,String dv,int accent){
        text(R.id.left_label,a);text(R.id.left_value,av);
        text(R.id.centre_label,b);text(R.id.energy_sub,bv);rv.setTextColor(R.id.energy_sub,accent);
        text(R.id.right_label,d);text(R.id.right_value,dv);
    }
    private String miles(double value){
        return value>=0&&Double.isFinite(value)?fmt(metric?value*Guide.KM:value,metric?"%.0f km":"%.0f mi"):NA;
    }
    private String cells(){return h.thermal(now)?fmt(h.temp,"%.1f °C"):NA;}
    private String voltage(){return h.power(now)?fmt(h.volts,"%.0f V"):NA;}
    private String spread(){return h.spread(now)?fmt(h.delta,"%.0f mV"):NA;}
    private boolean power(boolean shared){
        boolean moving=trip!=null&&trip.optBoolean("speedFresh")&&trip.optBoolean("positionFresh")&&
                trip.optDouble("gpsAccuracy",100)<=40&&trip.optDouble("speed",0)>3.6;
        text(R.id.power_label,charge?"Charging":!Double.isFinite(kw)||Math.abs(kw)<.05?"Pack power":
                kw<0?"Power out":moving?"Regen":"Power in");
        text(R.id.energy_power,Double.isFinite(kw)?fmt(Math.abs(kw),"%.1f kW"):NA);
        rv.setTextColor(R.id.energy_power,kw>=.05?MINT:WHITE);
        String label="Pack voltage",value=voltage();
        double rolling=trip==null?Double.NaN:trip.optDouble("rollingWhKm");
        if(charge&&target>0){
            int mins=stats.optInt("minutes",-1);
            label="To "+target+"%";
            value=pct>=target?"Reached":mins>=0&&mins<1000?(mins==0?"<1":("~"+mins))+" min":NA;
        }else if(!charge&&moving&&kw<0&&trip.optBoolean("powerLive")&&rolling>0&&Double.isFinite(rolling)){
            label="Recent";
            value=metric?fmt(rolling/10,"%.1f kWh/100 km"):fmt(1000/(Guide.KM*rolling),"%.1f mi/kWh");
        }else if(shared&&!charge){
            double use=trip.optDouble("use"),left=trip.optDouble("miles");
            if(use>0&&left>=.1&&Double.isFinite(use)&&Double.isFinite(left)){
                label="Route estimate";
                value=metric?fmt(use*100/(left*Guide.KM),"%.1f kWh/100 km"):fmt(left/use,"%.1f mi/kWh");
            }
        }
        if(!wide){text(R.id.rate_label,label);text(R.id.energy_rate,value);}
        else if(charge){
            fields(label,value,"Cell avg",cells(),"Cell delta",spread(),MINT);
        }
        return !wide&&label.equals("Pack voltage");
    }
    private void lower(boolean matched,double arrival,JSONObject stop,boolean voltsShown){
        if(wide&&charge)return; // The target, cell average and spread are already in the footer.
        if(!charge&&matched){
            double distance=stop==null?trip.optDouble("miles"):stop.optDouble("distance");
            double safe=new AutoRange(trip).safe();
            boolean available=Double.isFinite(safe);
            SpeedLimits.Sign cap=AutoRange.sharedMax(trip,now,System.currentTimeMillis());
            double goal=stop==null?trip.optDouble("destinationReserve",reserve):reserve;
            fields(stop==null?"To go":"To stop",miles(distance),stop==null?"Arrival":"At stop",
                    fmt(Math.floor(arrival),"~%.0f%%"),cap!=null?"MAX":available?"To reserve":"Reserve",
                    cap!=null?cap.value+" "+cap.unit:available?miles(safe):reserve>=0&&reserve<=100?fmt(reserve,"%.0f%%"):NA,
                    arrival<goal?AMBER:MINT);
            if(cap!=null){
                rv.setContentDescription(R.id.right_label,"Estimated range maximum");
                rv.setTextColor(R.id.right_label,MINT);
                rv.setTextColor(R.id.right_value,MINT);
            }
        }else if(wide){
            fields("Cell avg",cells(),"Cell delta",spread(),"Pack",voltage(),BLUE);
        }else if(voltsShown){
            fields("Coldest",h.thermal(now)?fmt(h.low,"%.1f °C"):NA,"Cell delta",spread(),
                    "Warmest",h.thermal(now)?fmt(h.high,"%.1f °C"):NA,charge?MINT:BLUE);
        }else{
            fields("Pack",voltage(),"Cell delta",spread(),"Current",
                    h.power(now)?fmt(h.amps,"%+.0f A"):NA,charge?MINT:BLUE);
        }
    }
    private RemoteViews bind(){
        rv.setContentDescription(R.id.right_label,null);
        // A host may reapply to the existing view. Reset the previous
        // speed advice colour before drawing range or charging statistics.
        rv.setTextColor(R.id.right_value,WHITE);
        rv.setTextColor(R.id.right_label,AutoStyle.SUB);
        boolean demo=context.getPackageName().equals("dev.wayline.dhu");
        String range=h==null?(HeadUnitFeed.enabled(context)?"Car Wi-Fi":"Link off"):
                Double.isFinite(h.rangeKm)?"BMW "+miles(h.rangeKm/Guide.KM):"BMW —";
        rv.setImageViewBitmap(R.id.energy_dial,BatteryFace.meter(context,pct,range,reserve,target,charge));
        rv.setContentDescription(R.id.energy_dial,WidgetGlass.description(pct,range,target,reserve,charge));
        show(R.id.energy_conditions,h!=null);
        text(R.id.air_label,"Outside");
        text(R.id.energy_air,h==null?"":Double.isFinite(h.outside)?fmt(h.outside,"%.1f °C"):NA);
        if(!wide){
            text(R.id.cell_label,"Cell average");
            text(R.id.energy_cell,h==null?"":cells());
        }
        show(R.id.energy_readings,h!=null);show(R.id.energy_stats,h!=null);
        if(!wide){show(R.id.energy_trace,h!=null);show(R.id.energy_legend,h!=null);}
        String hint="";
        if(h==null){
            hint=HeadUnitFeed.enabled(context)?"Waiting for iDrive":"Enable Read from iDrive";
            if(!wide)rv.setImageViewBitmap(R.id.energy_trace,null);
        }else{
            boolean other=trip!=null&&(trip.optBoolean("external")||trip.optBoolean("maps"));
            double arrival=known&&(!other||trip.optBoolean("external")&&trip.optBoolean("legShared"))?
                    EnergyWidget.arrival(trip):Double.NaN;
            JSONObject stop=AutoStops.next(trip);
            if(stop!=null&&Double.isFinite(arrival))arrival=stop.optDouble("arrival");
            boolean shared=arrival>=0&&arrival<=100&&AutoJourney.powered(trip)&&
                    (stop==null||stop.optDouble("distance")>=0);
            boolean voltsShown=power(shared);
            lower(shared,arrival,stop,voltsShown);
            if(!wide){
                text(R.id.trace_label,graph.period());text(R.id.trace_peak,graph.peak());
                rv.setImageViewBitmap(R.id.energy_trace,graph.plot());
                rv.setContentDescription(R.id.energy_trace,graph.period()+", "+graph.peak());
            }
            if(!known)hint=h.source=='C'?"Verify CDS on phone":"Waiting for battery";
            else if(!charge&&!AutoStops.departure(trip).isEmpty())hint=AutoStops.departure(trip);
            else if(!charge&&other&&!shared)hint=AutoCockpit.Snapshot.routeStatus(trip);
            else if(!charge&&trip!=null&&!trip.optBoolean("vehicleOnly")&&!shared&&trip.has("plan"))hint="Check charge plan";
        }
        if(demo)hint=hint.isEmpty()?"SIM":"SIM · "+hint;
        text(R.id.energy_hint,hint);show(R.id.energy_hint,!hint.isEmpty());
        return rv;
    }
    static RemoteViews render(Context c,HuReading h,long now,JSONObject s,PackPlot.History history){
        return new WidgetPanel(c,h,now,s,history,false).bind();
    }
    static RemoteViews wide(Context c,HuReading h,long now,JSONObject s){
        return new WidgetPanel(c,h,now,s,HeadUnitFeed.history,true).bind();
    }
}
