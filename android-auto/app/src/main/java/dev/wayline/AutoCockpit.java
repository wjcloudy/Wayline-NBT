package dev.wayline;

import android.content.Context;
import android.graphics.*;
import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.constraints.ConstraintManager;
import androidx.car.app.model.*;
import androidx.core.graphics.drawable.IconCompat;
import org.json.JSONObject;

/** A driver-selected, read-only screen in the Wayline navigation app.
 * Never claims a trip, audio focus, route or map surface. */
final class AutoCockpit extends Screen {
    private final AutoHome home;
    private String rendered="";
    AutoCockpit(AutoHome home){super(home.getCarContext());this.home=home;}

    static final class Snapshot {
        final String level,range,air,pack,power,detail,source,summary,conditions,leg;
        final boolean charging;
        final double pct;
        Snapshot(Context c,HuReading reading,JSONObject s,long now){
            boolean sim=s!=null&&s.optBoolean("simulation");
            HuReading h=!sim&&reading!=null&&reading.live(now)?reading:null;
            boolean known=h!=null&&HeadUnitFeed.usable(c,h,now);
            pct=known?h.soc:Double.NaN;
            source=sim?"Simulation · no car data":HeadUnitFeed.status(c);
            level=known?HuReading.fmt(pct,"%.1f%%"):"";
            AutoRange units=new AutoRange(s);
            range=h!=null&&Double.isFinite(h.rangeKm)?units.miles(h.rangeKm/Guide.KM):"";
            air=h!=null&&Double.isFinite(h.outside)?HuReading.fmt(h.outside,"%.1f °C outside"):"";
            pack=h!=null&&h.thermal(now)?HuReading.fmt(h.temp,"%.1f °C cells"):"";
            double kw=h!=null&&h.power(now)?h.volts*h.amps/1000:Double.NaN;
            String charge=AutoEnergy.charge(s);
            charging=kw>=.3&&!charge.isEmpty();
            power=!Double.isFinite(kw)?"":Math.abs(kw)<.05?"Idle":
                    HuReading.fmt(Math.abs(kw),kw<0?"%.1f kW out":charging?"%.1f kW charging":"%.1f kW in");
            String line=pack;
            if(charging&&charge.contains(" · "))line=join(pack,charge.substring(charge.indexOf(" · ")+3).trim());
            leg=known?sharedTrip(s):"";
            if(!leg.isEmpty()&&!charging){
                String rolling=AutoJourney.recent(s);
                String use=rolling.isEmpty()?AutoJourney.efficiency(s):rolling;
                if(use.contains("/"))line=use.replace(" estimated"," est.").replace(" recently"," recent");
            }
            detail=join(power,line);
            boolean remote=s!=null&&(s.optBoolean("maps")||s.optBoolean("external"));
            conditions=!leg.isEmpty()?leg:remote&&known?join(air,routeStatus(s)):join(air,known?"iDrive connected":source);
            summary=known?join(join(level,range.isEmpty()?"":range+" BMW"),power):source;
        }
        // Maps doesn't publish its chosen route to this app. Display only our
        // own plan to the position explicitly sent to Maps and still matched.
        static String routeStatus(JSONObject s){
            if(s==null)return "No shared stop";
            if(s.optBoolean("mapsPending")||s.optBoolean("editing"))return "Route changed";
            if(!s.optBoolean("legSelected")&&!s.optBoolean("legShared"))return "No shared stop";
            if(!s.optBoolean("positionFresh"))return "Waiting for GPS";
            if(!s.optBoolean("valid")||!s.optBoolean("legShared"))
                return s.optString("status").toLowerCase(java.util.Locale.ROOT).contains("unavailable")?
                    "Route unavailable":"Matching route";
            if(!s.optBoolean("live")||!s.optBoolean("batteryKnown"))return "Waiting for battery";
            if(s.has("plan"))return "Check charge plan";
            return "Estimate pending";
        }
        static String sharedTrip(JSONObject s){
            if(s==null||!s.optBoolean("external")||!s.optBoolean("legShared")||
                    s.optBoolean("simulation")||s.optBoolean("mapsPending")||s.optBoolean("review")||
                    !AutoJourney.powered(s))return "";
            JSONObject stop=AutoStops.next(s);
            double arrival=EnergyWidget.arrival(s);
            if(!Double.isFinite(arrival))return "";
            if(stop!=null)arrival=stop.optDouble("arrival");
            double miles=stop==null?s.optDouble("miles"):stop.optDouble("distance");
            if(!(arrival>=0&&arrival<=100)||!Double.isFinite(miles)||miles<0)return "";
            String place=stop==null?s.optString("name","Destination"):stop.optString("name","Charge stop");
            String title=AutoGuidance.shortText(place,18);
            return join(join(title,AutoJourney.distance(s,miles)),HuReading.fmt(Math.floor(arrival),"~%.0f%% on arrival"));
        }
        static String join(String a,String b){
            return a.isEmpty()?b:b.isEmpty()?a:a+"  ·  "+b;
        }
        String key(){return summary+"|"+conditions+"|"+detail+"|"+range+"|"+charging;}
    }

    static Snapshot snapshot(AutoHome home){
        return new Snapshot(home.getCarContext(),HeadUnitFeed.current(),home.vehicle(),SystemClock.elapsedRealtime());
    }

    // The host places a still illustration alongside its own text and controls.
    // No hand-painted interaction targets or scrolling in a projected pane.
    static Bitmap picture(Context c,double percent,boolean charging){
        Bitmap b=Bitmap.createBitmap(384,384,Bitmap.Config.ARGB_8888);
        Canvas canvas=new Canvas(b);
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
        int accent=charging?WidgetTrace.MINT:WidgetTrace.BLUE;
        WidgetGlass.pool(canvas,p,192,177,190,157,0xd10b3561);
        WidgetGlass.pool(canvas,p,192,178,189,99,0x9b185aa6);
        p.setStyle(Paint.Style.STROKE);p.setStrokeCap(Paint.Cap.ROUND);
        RectF arc=new RectF(36,40,348,352);
        p.setStrokeWidth(4.5f);p.setColor(0xff305171);canvas.drawArc(arc,202,136,false,p);
        for(int i=0;i<=40;i++){
            canvas.save();canvas.rotate(202+136f*i/40,192,196);
            p.setStrokeWidth(i%5==0?2.6f:1.5f);p.setColor(i%5==0?0xcebbdefe:0x887ab1de);
            canvas.drawLine(356,196,i%5==0?365:360,196,p);
            canvas.restore();
        }
        boolean known=percent>=0&&percent<=100;
        if(known){
            float sweep=(float)(136*percent/100.);
            p.setColor(Color.WHITE);
            p.setShader(new LinearGradient(36,0,348,0,charging?0xff00a795:0xff238bfd,accent,Shader.TileMode.CLAMP));
            p.setStrokeWidth(6.5f);canvas.drawArc(arc,202,sweep,false,p);p.setShader(null);
            double angle=Math.toRadians(202+sweep);
            float x=192+156*(float)Math.cos(angle),y=196+156*(float)Math.sin(angle);
            WidgetGlass.pool(canvas,p,x,y,26,26,accent);
            WidgetGlass.pool(canvas,p,x,y,12,12,accent);
            p.setColor(Color.WHITE);canvas.drawCircle(x,y,4.8f,p);
        }
        p.setColor(Color.WHITE);p.setStyle(Paint.Style.FILL);
        canvas.drawBitmap(WidgetGlass.car(c),8,71,p);
        String label=known?HuReading.fmt(percent,"%.1f"):"—";
        p.setTypeface(c.getResources().getFont(R.font.lato_medium));
        p.setTextSize(59);float w=p.measureText(label);
        p.setTextSize(33);float left=192-(w+p.measureText("%")+3)/2;
        p.setTextSize(59);canvas.drawText(label,left,346,p);
        p.setColor(0xffc3def4);p.setTextSize(33);canvas.drawText("%",left+w+3,346,p);
        return b;
    }
    void refresh(){
        Snapshot h=snapshot(home);
        if(!rendered.equals(h.key()))invalidate();
    }
    @Override public Template onGetTemplate(){
        Snapshot h=snapshot(home);
        rendered=h.key();
        return pane(home,h,false);
    }
    static PaneTemplate pane(AutoHome home,Snapshot h,boolean launcher){
        Pane.Builder pane=new Pane.Builder();
        int count=3;
        try{
            int limit=home.getCarContext().getCarService(ConstraintManager.class).getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_PANE);
            if(limit>0)count=Math.min(count,limit);
        }catch(RuntimeException unavailable){/* Some older hosts omit this constraint. */}
        // Only subtitles and the illustration change between frames. Android
        // Auto treats renamed rows as new steps, eventually exhausting its task limit.
        String battery=Snapshot.join(h.level,h.range.isEmpty()?"":h.range+" BMW range");
        if(!h.leg.isEmpty())battery=Snapshot.join(battery,h.air);
        pane.addRow(AutoHome.row("Battery and range",battery.isEmpty()?(count>=3?"No current reading":h.source):battery,null));
        if(count>=2)pane.addRow(AutoHome.row("Energy",
                count==2&&!h.leg.isEmpty()?h.leg:h.detail.isEmpty()?"Waiting for battery data":h.detail,null));
        if(count>=3)pane.addRow(AutoHome.row("Trip and conditions",h.conditions,null));
        pane.setImage(new CarIcon.Builder(IconCompat.createWithBitmap(picture(home.getCarContext(),h.pct,h.charging))).build());
        pane.addAction(AutoHome.title("Battery details",home::battery));
        pane.addAction(AutoHome.title("Find charger",()->home.stops(true)));
        PaneTemplate.Builder template=new PaneTemplate.Builder(pane.build()).setTitle("Live i3");
        if(!launcher)template.setHeaderAction(Action.BACK);
        if(launcher)template.setActionStrip(new ActionStrip.Builder().addAction(AutoHome.title("Navigate",home::navigate)).build());
        return template.build();
    }
}
