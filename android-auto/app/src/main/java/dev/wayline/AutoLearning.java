package dev.wayline;

import android.content.*;
import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.model.*;
import org.json.*;
import static dev.wayline.HuReading.fmt;

/** A phone and head-unit history inspector. The host owns the rows, focus
 * order and actions. Keep the selected band fixed while the car changes speed. */
final class AutoLearning extends Screen {
    private final AutoHome home;
    private boolean temperatures;
    private int group,point;
    private String previous="";
    private long refreshAt;
    AutoLearning(AutoHome home,boolean air){
        super(home.getCarContext());this.home=home;temperatures=air;
        JSONObject s=snapshot(home,AutoHome.live());
        JSONObject model=s.optJSONObject("airModel");
        group=model==null?-1:model.optInt("group",-1);
        if(group<0||group>=4)group=2;
        point=Math.max(0,Math.min(Trim.COUNT-1,(int)Math.round((s.optDouble("speed",100)-Trim.FIRST)/10.)));
    }
    // The same profile remains available in the parked menu after guidance ends.
    static JSONObject snapshot(AutoHome home,JSONObject current){
        if(current!=null&&current.has("speedBands"))return current;
        Context c=home.getCarContext();
        JSONObject s=new JSONObject();
        try{
            JSONObject opts=new JSONObject(AutoPlaces.prefs(c).getString("profile","{}"));
            String key=Trim.profileKey(opts.optString("profile","My i3"));
            SharedPreferences prefs=c.getSharedPreferences(TrimHistory.FILE,Context.MODE_PRIVATE);
            Trim saved=TrimHistory.load(prefs,key,opts.optDouble("efficiency",3.7),null);
            AirProfile history=AirProfile.load(prefs.getString("air-v1:"+key,null));
            HuReading h=HeadUnitFeed.current();
            double outside=h==null?Double.NaN:h.outside;
            if(Double.isFinite(outside))s.put("outsideTemp",outside);
            s.put("speedBands",saved.bands()).put("learnedMiles",saved.learnedMiles)
                .put("airModel",history.view(outside,Double.NaN,null)).put("partialCoverage",saved.partialCoverage)
                .put("metric","km".equals(opts.optString("unit")));
        }catch(JSONException ignored){}
        return s;
    }
    static double value(double kwh100,boolean metric){
        return metric?kwh100*10:100/(Guide.KM*kwh100);
    }
    static String rate(double v,boolean metric){
        return fmt(v,metric?"%.0f Wh/km":"%.2f mi/kWh");
    }
    static String distance(double m,boolean metric){
        double v=m*(metric?Guide.KM:1);
        return (v>0&&v<1?"<1":fmt(Math.floor(v),"%.0f"))+(metric?" km":" mi");
    }
    static String speed(int i,boolean metric){
        return Math.round((Trim.FIRST+10*i)/(metric?1:Guide.KM))+(metric?" km/h":" mph");
    }
    private String title(JSONObject s){
        return (temperatures?"Outside temperature":"Efficiency by speed")+
            (s.optBoolean("sampleHistory")?"  ·  SIM":"");
    }
    private String[][] data(JSONObject s){
        boolean metric=s.optBoolean("metric");
        if(!temperatures){
            JSONArray rows=s.optJSONArray("speedBands"),b=rows==null?null:rows.optJSONArray(point);
            if(b==null)return new String[][]{{"Speed curve unavailable","Start a trip or choose an i3 profile"}};
            double reference=b.optDouble(4),miles=b.optDouble(5);
            String support=miles>0?distance(miles,metric)+" weighted at this speed":
                s.optBoolean("partialCoverage")?"Older data has no distance":"No local samples at this speed";
            return new String[][]{
                {speed(point,metric)+"  ·  "+rate(value(reference*b.optDouble(3),metric),metric),
                    "i3 reference  "+rate(value(reference,metric),metric)+"  ·  Level road"},
                {"Driving data",support+"  ·  "+distance(s.optDouble("learnedMiles",0),metric)+" total"},
                {"Colour shows distance","Grey = none  ·  Amber to green = up to "+distance(200,metric)}};
        }
        JSONObject model=s.optJSONObject("airModel");
        JSONArray groups=model==null?null:model.optJSONArray("groups");
        JSONObject g=groups==null?null:groups.optJSONObject(group);
        JSONArray cells=g==null?null:g.optJSONArray("cells");
        if(cells==null)return new String[][]{{"Outside temperature","No saved driving data"}};
        double outside=s.optDouble("outsideTemp");
        int index=AirProfile.bucket(outside);
        JSONArray now=index<0?null:cells.optJSONArray(index),reference=cells.optJSONArray(AirProfile.MILD);
        String heading=AirProfile.groupName(group,metric);
        String measured=index<0?"Waiting for BMW outside sensor":
                fmt(outside,"%.1f °C outside")+"  ·  "+cell(now,metric);
        String label="Learning temperature effect";
        String info=distance(AirProfile.MIN_COMPARE,metric)+" needed in each band";
        if(index<0){
            info="No current temperature adjustment";
        }else if(index==AirProfile.MILD){
            label="Reference temperature";info="Compare other bands with 15–19 °C";
        }else if(g.has("delta")){
            label=fmt(100*g.optDouble("delta"),"%+.1f%% efficiency")+" vs mild";
            info=AutoJourney.powered(s)&&g.has("shift")?
                fmt(g.optDouble("shift")*100,"%+.1f%% local energy estimate"):"No active route adjustment";
        }
        return new String[][]{{heading,measured},{"15–19 °C reference",cell(reference,metric)},{label,info}};
    }
    static String cell(JSONArray bin,boolean metric){
        double v=bin==null?Double.NaN:bin.optDouble(1);
        String measured=Double.isFinite(v)?rate(metric?1000/(v*Guide.KM):v,metric)+"  ·  ":"";
        return measured+distance(bin==null?0:bin.optDouble(0,0),metric)+" sampled";
    }
    void refresh(){
        long now=SystemClock.elapsedRealtime();
        if(now<refreshAt)return;
        refreshAt=now+2500;
        JSONObject s=snapshot(home,AutoHome.live());
        String next=title(s)+java.util.Arrays.deepToString(data(s));
        if(!next.equals(previous)){previous=next;invalidate();}
    }
    @Override public Template onGetTemplate(){
        JSONObject s=snapshot(home,AutoHome.live());
        String[][] rows=data(s);
        previous=title(s)+java.util.Arrays.deepToString(rows);
        Pane.Builder pane=new Pane.Builder();
        for(String[] row:rows)pane.addRow(AutoHome.row(row[0],row[1],null));
        CarIcon art;
        if(temperatures){
            JSONObject model=s.optJSONObject("airModel");
            JSONArray groups=model==null?null:model.optJSONArray("groups");
            art=AutoEnergyArt.outside(groups==null?null:groups.optJSONObject(group),AirProfile.bucket(s.optDouble("outsideTemp")),s.optBoolean("metric"));
        }else art=AutoEnergyArt.speed(s,point);
        if(art!=null)pane.setImage(art);
        pane.addAction(new Action.Builder().setTitle(temperatures?"By speed":"Outside °C")
            .setIcon(AutoStyle.icon(getCarContext(),temperatures?R.drawable.aa_usage:R.drawable.aa_pack,CarColor.DEFAULT))
            .setFlags(Action.FLAG_PRIMARY).setOnClickListener(()->{temperatures=!temperatures;invalidate();}).build());
        pane.addAction(new Action.Builder().setTitle("Next speed")
            .setIcon(AutoStyle.icon(getCarContext(),R.drawable.aa_forward,CarColor.DEFAULT))
            .setOnClickListener(()->{if(temperatures)group=(group+1)%4;else point=(point+1)%Trim.COUNT;invalidate();}).build());
        return new PaneTemplate.Builder(pane.build()).setTitle(title(s)).setHeaderAction(Action.BACK)
            .setActionStrip(new ActionStrip.Builder().addAction(home.mapAction()).build()).build();
    }
}
