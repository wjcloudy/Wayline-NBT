package dev.wayline;

import android.app.Activity;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.*;
import android.os.*;
import android.view.*;
import android.widget.*;
import java.util.*;
import org.json.JSONObject;

/** The USB bench controller runs on the phone only. Selection always reflects
 * data acknowledged by the replay and never pretends a button is a sensor. */
public final class SimActivity extends Activity {
    private static final int PAPER=AutoStyle.BASE, CARD=AutoStyle.SURFACE, BUTTON=AutoStyle.CONTROL,
        SUB=AutoStyle.SUB, INK=AutoStyle.TEXT, ACCENT=AutoStyle.ACCENT;
    private static final int MATCH=-1,WRAP=-2;
    private static final String[] TABS={"Replay","Chargers","Battery"};
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final Map<String,Button> choices=new HashMap<>();
    LinearLayout box,body;
    private TextView battery,range,outside,status,link,explain;
    private int page;
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private GradientDrawable shape(int colour,int radius){
        GradientDrawable d=new GradientDrawable();
        d.setCornerRadius(dp(radius));d.setColor(colour);return d;
    }
    private LinearLayout block(LinearLayout parent,boolean row,int top){
        LinearLayout group=new LinearLayout(this);
        group.setOrientation(row?LinearLayout.HORIZONTAL:LinearLayout.VERTICAL);
        if(row){group.setGravity(Gravity.CENTER_VERTICAL);group.setBaselineAligned(false);}
        LinearLayout.LayoutParams size=new LinearLayout.LayoutParams(MATCH,WRAP);size.topMargin=dp(top);
        parent.addView(group,size);
        return group;
    }
    private TextView label(LinearLayout parent,String title,int size,int colour,boolean medium){
        TextView t=new TextView(this);
        t.setText(title);t.setTextSize(size);t.setTextColor(colour);t.setIncludeFontPadding(false);
        t.setTypeface(Typeface.create(medium?"sans-serif-medium":"sans-serif",Typeface.NORMAL));
        parent.addView(t,new LinearLayout.LayoutParams(WRAP,WRAP));return t;
    }
    private TextView number(LinearLayout row,String label){
        LinearLayout col=new LinearLayout(this);col.setOrientation(LinearLayout.VERTICAL);
        row.addView(col,new LinearLayout.LayoutParams(0,WRAP,1));
        TextView value=label(col,"—",21,INK,true);value.setFontFeatureSettings("tnum");
        value.setSingleLine();value.setAutoSizeTextTypeUniformWithConfiguration(14,21,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        label(col,label,13,SUB,false).setPadding(0,dp(3),0,0);return value;
    }
    private void style(Button b,boolean selected){
        b.setSelected(selected);
        String key=(String)b.getTag();
        boolean tab=key.startsWith("tab"),primary=key.equals("map");
        int background=tab?PAPER:selected?ACCENT:primary?0xff264970:BUTTON;
        b.setTextColor(tab?(selected?ACCENT:SUB):selected?0xff112f50:key.equals("end")?AutoStyle.ALERT:INK);
        GradientDrawable surface=shape(background,tab?8:24);
        if(tab){
            GradientDrawable line=shape(selected?ACCENT:AutoStyle.GRID,2);
            line.setSize(dp(56),dp(selected?3:1));
            b.setCompoundDrawablesWithIntrinsicBounds(null,null,null,line);
            b.setCompoundDrawablePadding(dp(7));
        }
        if(b.isFocused())surface.setStroke(dp(2),selected?INK:ACCENT);
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40a8c7fa),surface,null));
    }
    private void row(LinearLayout parent,String... entries){
        LinearLayout rack=block(parent,true,8);
        for(int i=0;i<entries.length;i+=2){
            String id=entries[i+1];
            Button b=new Button(this);b.setTag(id);choices.put(id,b);
            b.setAllCaps(false);b.setText(entries[i]);b.setTextSize(14);b.setLetterSpacing(0);
            b.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
            b.setStateListAnimator(null);b.setMinimumWidth(0);b.setMinWidth(0);
            b.setMinHeight(dp(48));b.setMaxLines(entries.length>=8?1:2);b.setGravity(Gravity.CENTER);
            b.setAutoSizeTextTypeUniformWithConfiguration(12,14,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            b.setOnFocusChangeListener((v,f)->style(b,b.isSelected()));
            style(b,false);b.setPadding(dp(6),dp(4),dp(6),dp(4));
            b.setOnClickListener(v->dispatch(id));
            float weight=id.equals("low")?.78f:id.equals("charge")?1.26f:id.equals("lost")?.96f:1;
            LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(0,dp(50),weight);
            if(i>0)params.leftMargin=dp(7);
            rack.addView(b,params);
        }
    }
    private void dispatch(String id){
        if(id.startsWith("tab")){select(Integer.parseInt(id.substring(3)));return;}
        switch(id){
            case "reset":launch();break;
            case "end":stopService(new Intent(this,Drive.class));finish();break;
            case "low":case "high":case "charge":case "lost":
            case "start":case "approach":case "motorway":case "fork":
            case "lanes":case "city":case "drive":case "hold":Sim.command(id);break;
            case "apply":case "remove":
                if(!"Detail".equals(Sim.screen)){
                    Toast.makeText(this,"Open a charging site first",Toast.LENGTH_SHORT).show();return;
                }
                Sim.show(id);break;
            default:Sim.show(id);
        }
    }
    private void heading(String title){
        label(body,title,15,ACCENT,true).setPadding(dp(3),dp(18),0,dp(2));
    }
    private void select(int selected){
        page=Math.max(0,Math.min(TABS.length-1,selected));
        body.removeAllViews();
        choices.values().removeIf(b->b.getRootView()!=box.getRootView());
        if(page==0){
            heading("Route position");
            row(body,"Start","start","A40","approach","M40","motorway");
            row(body,"M40 fork","fork","A40 exit","lanes","Oxford","city");
            row(body,"Drive","drive","Hold","hold");
            heading("Navigation");
            row(body,"Trip","trip","Overview","overview","Turns","directions");
            row(body,"Roadworks","traffic","Clear","clearroad","Traffic","conditions");
            row(body,"Blue i3","car","Arrow","arrow","Switch view","camera");
            row(body,"Map display","display","Options","tools");
        }else if(page==1){
            heading("Find chargers");
            row(body,"On route","finder","More CCS","page2","Nearby","nearby");
            row(body,"Filters","filters","Site details","detail");
            row(body,"Full site","full","No status","unknown");
            heading("Selected site");
            row(body,"Add stop","apply","Remove stop","remove");
            row(body,"Trip overview","trip","Route energy","energy");
            label(body,"Choose 25% and A40 to try a charge stop on the way to Oxford. Prices and availability are simulated.",14,SUB,false)
                .setPadding(dp(4),dp(15),dp(4),0);
        }else{
            heading("Battery and range");
            row(body,"Battery","battery","Range","range","Efficiency","efficiency");
            row(body,"By speed","learning","Outside °C","air");
            row(body,"Route energy","energy","Trip","trip");
            heading("While stopped");
            row(body,"Session","session","Cells","pack","Tyres","wheels");
            label(body,"Choose Charging, then Session. The graph starts when the car is stationary and fresh power samples arrive.",14,SUB,false)
                .setPadding(dp(4),dp(15),dp(4),0);
        }
        heading("Simulation");
        row(body,"Restart trip","reset","End replay","end");
        updateButtons(Sim.profile,Sim.scene);
    }
    private void updateButtons(String profile,String scene){
        for(Map.Entry<String,Button> entry:choices.entrySet()){
            String id=entry.getKey();Button b=entry.getValue();
            boolean selected=id.equals("tab"+page)||id.equals(profile)||id.equals(scene);
            if(b.isSelected()!=selected)style(b,selected);
        }
    }
    void launch(){
        try{
            JSONObject opts=AutoProfile.options(this,new AutoPlaces.Place("Oxford · SIM",51.751980,-1.257621))
                .put("unit","mi").put("limits",true).put("muted",true).put("spokenRange",false).put("fasterRoutes",false);
            startForegroundService(new Intent(this,Drive.class).putExtra("trip",opts.toString()));
        }catch(Exception e){Sim.error(e);}
    }
    void showReadings(JSONObject q){
        boolean ready=q.optBoolean("live")&&q.has("soc");
        String current=q.optString("profile"),scene=q.optString("scene");
        battery.setText(ready?HuReading.fmt(q.optDouble("soc"),"%.1f%%"):"—");
        range.setText(ready&&q.has("bmwMiles")?HuReading.fmt(q.optDouble("bmwMiles"),"%.0f mi"):"—");
        outside.setText(q.has("outside")?HuReading.fmt(q.optDouble("outside"),"%.1f °C"):"—");
        String details;
        if(!ready)details="lost".equals(current)?"Car link switched off":"Waiting for the Linux i3 simulator";
        else if(q.optBoolean("charging")&&q.has("kw")){
            details=HuReading.fmt(q.optDouble("kw"),"%.1f kW into battery");
            if(q.has("delta"))details+=HuReading.fmt(q.optDouble("delta"),"  ·  %.0f mV spread");
        }else if("charge".equals(current))details="Waiting for charging confirmation";
        else if(!q.optString("via").isEmpty())details="Next stop  ·  "+q.optString("via");
        else if(q.optInt("plan")>0)details="Charging stop suggested";
        else details=q.optString("turn","Simulated car connected");
        explain.setText(details);
        int width=q.optInt("width"),height=q.optInt("height");
        boolean open=!q.optString("screen").isEmpty()&&width>0&&height>0;
        link.setText(open?"USB  ·  "+(q.optBoolean("hardware")?"GPU":"CPU"):"USB SIM");
        link.setTextColor(open?AutoStyle.POSITIVE:ACCENT);
        String next=q.optString("error");
        if(next.isEmpty())next=open?"Android Auto  ·  "+width+" × "+height+" map":"Open Wayline SIM in Android Auto";
        status.setText(next);
        updateButtons(current,scene);
    }
    final Runnable update=new Runnable(){public void run(){
        try{showReadings(Sim.report());}
        catch(Exception bad){showReadings(new JSONObject());}
        ui.postDelayed(this,900);
    }};
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        ScrollView sc=new ScrollView(this);sc.setBackgroundColor(PAPER);
        sc.setOnApplyWindowInsetsListener((v,insets)->{
            v.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());
            return insets;
        });
        box=new LinearLayout(this);box.setOrientation(LinearLayout.VERTICAL);
        int inset=Math.max(dp(16),(getResources().getDisplayMetrics().widthPixels-dp(548))/2);
        box.setPadding(inset,dp(18),inset,dp(36));box.setBackgroundColor(PAPER);sc.addView(box);
        LinearLayout top=block(box,true,0);
        ImageView mark=new ImageView(this);mark.setImageResource(R.drawable.mark);
        top.addView(mark,new LinearLayout.LayoutParams(dp(31),dp(31)));
        TextView name=label(top,"Wayline SIM",22,INK,true);
        name.setPadding(dp(10),0,0,0);
        name.setLayoutParams(new LinearLayout.LayoutParams(0,WRAP,1));
        link=label(top,"USB SIM",12,ACCENT,true);link.setBackground(shape(CARD,20));
        link.setPadding(dp(11),dp(6),dp(11),dp(6));
        label(box,"London to Oxford  ·  Simulated data",14,SUB,false).setPadding(0,dp(7),0,0);
        LinearLayout card=block(box,false,16);card.setBackground(shape(CARD,22));
        card.setPadding(dp(16),dp(16),dp(12),dp(14));
        LinearLayout values=block(card,true,0);
        battery=number(values,"Battery");range=number(values,"BMW range");outside=number(values,"Outside");
        explain=label(card,"Waiting for the Linux i3 simulator",14,ACCENT,true);
        explain.setPadding(0,dp(14),0,0);
        row(box,"25%","low","67.3%","high","Charging","charge","No link","lost");
        status=label(box,"Open Wayline SIM in Android Auto",14,SUB,false);
        status.setPadding(dp(3),dp(18),0,0);
        row(box,"Map","map","Menu","options","Back","back");
        View rule=new View(this);rule.setBackgroundColor(AutoStyle.GRID);
        LinearLayout.LayoutParams divider=new LinearLayout.LayoutParams(MATCH,dp(1));
        divider.topMargin=dp(17);divider.bottomMargin=dp(9);box.addView(rule,divider);
        row(box,TABS[0],"tab0",TABS[1],"tab1",TABS[2],"tab2");
        body=block(box,false,0);
        select(state==null?0:state.getInt("page",0));
        setContentView(sc);
        if(Drive.active==null||Drive.active.closed)launch();
    }
    @Override protected void onSaveInstanceState(Bundle state){
        state.putInt("page",page);super.onSaveInstanceState(state);
    }
    @Override public void onNewIntent(Intent intent){
        super.onNewIntent(intent);setIntent(intent);
        if(Drive.active==null||Drive.active.closed)launch();
    }
    @Override public void onStart(){super.onStart();HeadUnitFeed.watch(this,this);update.run();}
    @Override public void onStop(){ui.removeCallbacks(update);HeadUnitFeed.leave(this);super.onStop();}
}
