package dev.wayline;

import android.content.Context;
import android.view.Gravity;
import android.widget.LinearLayout;
import android.widget.TextView;
import org.json.JSONException;
import static dev.wayline.PhonePage.*;
import static dev.wayline.HuReading.fmt;

/** Only displays the read-only feed held by HeadUnitFeed. Never initiates a connection. */
final class PhoneReadings {
    final LinearLayout content;
    private final PhonePage page;
    private final TextView soc,range,air,spread,mean,low,high,volts,amps;
    private final TextView[] pressures=new TextView[4],temperatures=new TextView[4];
    private final PackPlot plot;
    private final boolean km;

    static boolean metric(Context c){
        try{return "km".equals(AutoProfile.saved(c).optString("unit"));}
        catch(JSONException invalid){return false;}
    }
    static String range(HuReading h,boolean km){
        return km?fmt(h.rangeKm,"%.0f km"):fmt(h.rangeKm/Guide.KM,"%.0f mi");
    }
    PhoneReadings(PhonePage context){
        page=context;km=metric(page);content=page.column();
        LinearLayout row=line();
        soc=tile(row,"Charge",MINT);
        range=tile(row,"Range",WHITE);
        air=tile(row,"Outside",WHITE);
        plot=new PackPlot(page);
        LinearLayout.LayoutParams graph=new LinearLayout.LayoutParams(-1,page.dp(174));graph.topMargin=page.dp(14);
        content.addView(plot,graph);
        row=line();volts=tile(row,"Pack voltage",WHITE);amps=tile(row,"Current",WHITE);
        row=line();mean=tile(row,"Battery average",WHITE);spread=tile(row,"Cell spread",WHITE);
        row=line();low=tile(row,"Coolest",WHITE);high=tile(row,"Warmest",WHITE);
        LinearLayout wheels=page.column();wheels.setPadding(page.dp(11),page.dp(8),page.dp(11),page.dp(8));
        wheels.setBackground(new PhoneGlass(page,PhoneGlass.Kind.PANEL));
        page.add(content,wheels,16);
        String[] names={"Front left","Front right","Rear left","Rear right"};
        for(int i=0;i<4;i++){
            LinearLayout axle=new LinearLayout(page);
            axle.setGravity(Gravity.CENTER_VERTICAL);
            axle.setMinimumHeight(page.dp(36));
            wheels.addView(axle);
            cell(axle,names[i],DIM,1.15f,Gravity.START);
            pressures[i]=cell(axle,"—",WHITE,1,Gravity.END);
            temperatures[i]=cell(axle,"—",BLUE,.8f,Gravity.END);
        }
        visible(content,false);
    }
    private LinearLayout line(){
        LinearLayout row=new LinearLayout(page);page.add(content,row,12);return row;
    }
    private TextView tile(LinearLayout row,String title,int colour){
        LinearLayout group=page.column();
        row.addView(group,new LinearLayout.LayoutParams(0,-2,1));
        page.label(group,title,14,DIM,0);
        TextView v=page.label(group,"—",20,colour,2);
        if(page.getResources().getConfiguration().screenWidthDp<360)v.setTextSize(17);
        v.setLetterSpacing(-.02f);
        return v;
    }
    private TextView cell(LinearLayout row,String value,int colour,float weight,int gravity){
        TextView field=page.label(row,value,15,colour,0);
        field.setLayoutParams(new LinearLayout.LayoutParams(0,-2,weight));field.setGravity(gravity);
        return field;
    }
    void show(HuReading h,long now){
        boolean current=h!=null&&h.live(now);
        visible(content,current);
        if(!current)return;
        text(soc,h.level(now)?fmt(h.soc,"%.1f%%"):"—");
        soc.setTextColor(!h.level(now)?DIM:h.soc<=10?0xffff7374:h.soc<=30?AMBER:MINT);
        text(range,range(h,km));text(air,fmt(h.outside,"%.1f °C"));
        text(volts,h.power(now)?fmt(h.volts,"%.1f V"):"—");
        text(amps,h.power(now)?fmt(h.amps,"%+.1f A"):"—");
        text(mean,h.thermal(now)?fmt(h.temp,"%.1f °C"):"—");
        text(low,h.thermal(now)?fmt(h.low,"%.1f °C"):"—");
        text(high,h.thermal(now)?fmt(h.high,"%.1f °C"):"—");
        text(spread,h.spread(now)?fmt(h.delta,"%.0f mV"):"—");
        for(int i=0;i<pressures.length;i++){
            text(pressures[i],fmt(h.bar[i],"%.2f bar"));
            text(temperatures[i],fmt(h.tyre[i],"%.0f °C"));
        }
        visible(plot,h.power(now)&&HeadUnitFeed.history.size()>0);
        plot.invalidate();
    }
}
