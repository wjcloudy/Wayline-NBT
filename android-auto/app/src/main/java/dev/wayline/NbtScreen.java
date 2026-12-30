package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.widget.*;
import java.text.DateFormat;
import java.util.Date;

/** Device-local setup. Opening this page alone never pairs or sends any data. */
public final class NbtScreen extends Activity {
    private static final int EXPORT=761,IMPORT=762,LOCAL=763;
    private static final int WHITE=AutoStyle.TEXT,BLUE=AutoStyle.ACCENT,DIM=AutoStyle.SUB;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private TextView state,heading,details;
    private TextView controlsInfo,relayInfo,packInfo,musicInfo;
    private Button cds,music,access,dashboard,face;
    private TextView dashboardInfo;
    private LinearLayout audio;
    private PackPlot plot;
    private Button relay,controls,previews,connect,check,send,save,upload,forget;
    private Switch sync;
    private RadioGroup network;
    private final int directId=View.generateViewId(),hotspotId=View.generateViewId();
    private boolean binding;
    private final Runnable tick=new Runnable(){
        public void run(){refresh();NbtControls.poll(NbtScreen.this);ui.postDelayed(this,700);}
    };
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private LinearLayout box(){
        LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;
    }
    private TextView label(LinearLayout into,String title,int sp,int color,int top){
        TextView v=new TextView(this);v.setText(title);v.setTextSize(sp);v.setTextColor(color);
        v.setPadding(0,dp(top),0,dp(4));v.setLineSpacing(dp(2),1);into.addView(v);return v;
    }
    private Button action(LinearLayout into,String title,boolean primary,Runnable task){
        Button b=new Button(this);b.setText(title);b.setAllCaps(false);b.setTextSize(16);
        b.setTextColor(primary?0xff001831:WHITE);b.setMinHeight(dp(50));
        GradientDrawable tint=new GradientDrawable();tint.setColor(primary?BLUE:AutoStyle.CONTROL);
        tint.setCornerRadius(dp(26));b.setBackground(new android.graphics.drawable.RippleDrawable(
            android.content.res.ColorStateList.valueOf(0x3544bfff),tint,null));
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(10);
        b.setOnClickListener(v->task.run());into.addView(b,p);return b;
    }
    private void explain(String title,String message,String yes,Runnable run){
        new AlertDialog.Builder(this).setTitle(title).setMessage(message).setNegativeButton("Cancel",null)
            .setPositiveButton(yes,(d,id)->run.run()).show();
    }
    private void chooseFace(){
        new AlertDialog.Builder(this).setTitle("Widget battery display")
            .setSingleChoiceItems(BatteryFace.NAMES,BatteryFace.selected(this),(dialog,index)->{
                BatteryFace.select(this,index);
                face.setText(faceLabel());
                dialog.dismiss();
            }).setNegativeButton("Cancel",null).show();
    }
    private String faceLabel(){
        return "Widget gauge  ·  "+BatteryFace.NAMES[BatteryFace.selected(this)];
    }
    private void widgetLink(){
        if(NbtDashboard.running()){NbtDashboard.stop();refresh();return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION},113);
            return;
        }
        if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},114);
            return;
        }
        if(!NbtDashboard.allowed(this)){
            explain("Show the Stop button","Enable Wayline notifications and the i3 battery widget channel.",
                    "Notification settings",()->startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                            .putExtra(Settings.EXTRA_APP_PACKAGE,getPackageName())));
            return;
        }
        explain("Keep the widget updated?",
            "While parked, start a read-only connection for up to two hours. This keeps iDrive readings available when Maps takes over. Android requires precise location to identify your paired Wi-Fi. This link never requests GPS. Stop here or from the notification. The link ends when sharing expires or the car stays disconnected.",
            "Keep connected",()->{NbtDashboard.start(this);refresh();});
    }
    private void musicLink(){
        if(NbtMusic.running()){NbtMusic.stop();refresh();return;}
        if(!NbtMusic.granted(this)){
            explain("Allow media session access?",
                "Android requires Notification access to read another app’s playback. This is a broad system permission. Wayline disables notification categories where supported and never reads notification messages. It uses only YouTube Music playback, during a link you start separately. You can revoke access in Android Settings.",
                "Open Android Settings",()->NbtMusic.settings(this));
            return;
        }
        if(!NbtMusic.canShowStop(this)){
            if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED){
                requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},112);
                return;
            }
            explain("Show the Stop button",
                "Allow Wayline notifications and its iDrive music channel, then come back to start the link.",
                "Open notification settings",()->startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                    .putExtra(Settings.EXTRA_APP_PACKAGE,getPackageName())));
            return;
        }
        explain("Link YouTube Music to iDrive?",
            "On trusted car Wi-Fi only. Share the track, artist, playback state and time with paired Wayline over the unencrypted local link. Manager retains a small recent event queue. The dial can control YouTube Music only. Play audio through BMW Bluetooth. The link works without a trip for up to two hours. Tap Stop here or in the notification to disconnect.",
            "Link for this session",()->{NbtMusic.start(this);refresh();});
    }
    private void pair(){
        if(NbtLink.pending()){NbtLink.confirm(getApplicationContext());return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION},111);
            return;
        }
        String host=network.getCheckedRadioButtonId()==hotspotId?NbtLink.HOTSPOT:NbtLink.DIRECT;
        explain("Pair Wayline Auto?",
            "While parked, open Pair a phone in NBT Manager. Wayline will create its own signing key and use one phone slot. Compare the six digits before confirming on the car. Only pair on your own car Wi-Fi.",
            "Request code",()->NbtLink.pair(getApplicationContext(),host));
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        ScrollView scroll=new ScrollView(this);
        scroll.setBackgroundColor(AutoStyle.BASE);
        LinearLayout col=box();col.setPadding(dp(22),dp(14),dp(22),dp(26));
        scroll.addView(col,new ScrollView.LayoutParams(-1,-2));
        scroll.setOnApplyWindowInsetsListener((v,ins)->{
            v.setPadding(ins.getSystemWindowInsetLeft(),ins.getSystemWindowInsetTop(),
                ins.getSystemWindowInsetRight(),ins.getSystemWindowInsetBottom());return ins;
        });
        TextView back=label(col,"‹   Wayline settings",16,BLUE,0);
        back.setMinHeight(dp(44));back.setGravity(Gravity.CENTER_VERTICAL);back.setOnClickListener(v->finish());
        label(col,"BMW iDrive",32,WHITE,3);
        label(col,"NBT EVO   /   Wayline 0.5.5   /   Parked setup",14,BLUE,0);
        LinearLayout panel=box();panel.setPadding(dp(16),dp(14),dp(16),dp(14));
        GradientDrawable bg=new GradientDrawable();bg.setColor(AutoStyle.SURFACE);
        bg.setCornerRadius(dp(22));panel.setBackground(bg);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(18);col.addView(panel,p);
        heading=label(panel,"",19,WHITE,0);
        state=label(panel,"",16,BLUE,3);state.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        details=label(panel,"",14,DIM,2);
        LinearLayout instruments=box();col.addView(instruments);
        relayInfo=label(instruments,"",15,BLUE,12);
        plot=new PackPlot(this);
        LinearLayout.LayoutParams plotBounds=new LinearLayout.LayoutParams(-1,dp(182));
        plotBounds.topMargin=dp(10);instruments.addView(plot,plotBounds);
        label(col,"Car connection",21,WHITE,20);
        label(col,"Use the same car Wi-Fi as wireless Android Auto. Open App Manager for pairing. Wayline signs requests. The local HTTP link is unencrypted.",15,DIM,2);
        action(col,"Wi-Fi settings",false,()->startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS)));
        network=new RadioGroup(this);col.addView(network);
        for(int i=0;i<2;i++){
            RadioButton b=new RadioButton(this);b.setId(i==0?directId:hotspotId);b.setTextColor(WHITE);b.setTextSize(16);
            b.setText(i==0?"Wi-Fi Direct":"Car hotspot · wireless Android Auto");b.setMinHeight(dp(48));network.addView(b);
        }
        network.check(directId);
        connect=action(col,"Pair with iDrive",true,this::pair);
        check=action(col,"Check Files access",false,()->NbtLink.test(getApplicationContext()));
        sync=new Switch(this);sync.setText(R.string.nbt_transfer);sync.setTextColor(WHITE);sync.setTextSize(17);
        sync.setMinHeight(dp(60));col.addView(sync);
        sync.setOnCheckedChangeListener((b,value)->{
            if(binding)return;
            if(!value){NbtLink.enable(this,false);return;}
            binding=true;sync.setChecked(false);binding=false;
            explain("Share active trips?",
                "Share the destination, route, progress, energy settings, traffic and charger reports with this car whenever phone guidance is active. Up to three routes remain in Wayline Files until replaced or removed. No VIN, traffic API key or trip log is sent.",
                "Enable transfer",()->{NbtLink.enable(this,true);refresh();});
        });
        controls=action(col,"Allow search and music controls",false,()->{
            if(NbtControls.enabled()){NbtControls.stop();refresh();return;}
            explain("Allow iDrive controls while parked?",
                "Use only on trusted car Wi-Fi. The local link uses cleartext. While this page is open, iDrive can search via Android’s geocoder and send a place here for review. Up to five results remain in Wayline Files. The phone can receive previous, play or pause and next commands. Music controls can continue during an active trip for up to two hours. These buttons target the active phone player and share no titles. A separate YouTube Music link takes priority.",
                "Allow this session",()->{NbtControls.start(this,false);refresh();});
        });
        previews=action(col,"Allow dial route previews",false,()->explain("Allow parked route previews?",
            "Includes search and music for this session. While this page is open with no phone trip, selecting a pin on iDrive sends the car position and destination over the local unencrypted link. Wayline requests directions from the public OSRM service and stores one preview on the car. Use only on your trusted car Wi-Fi. Review the route with the dial. No automatic trip, traffic updates or charging stops.",
            "Allow this session",()->{NbtControls.start(this,true);refresh();}));
        controlsInfo=label(col,"",14,DIM,4);
        audio=box();col.addView(audio);
        label(audio,"YouTube Music",21,WHITE,16);
        label(audio,"Optional track details and dial controls while your phone plays over Bluetooth. Start music on the phone first.",15,DIM,3);
        music=action(audio,"Set up track details",false,this::musicLink);
        musicInfo=label(audio,"",14,DIM,4);
        access=action(audio,"Manage media access",false,()->NbtMusic.settings(this));
        label(col,"i3 readings",21,WHITE,16);
        label(col,"On iDrive, turn on Car readings and Send car data in Wayline settings. The phone reads the battery and tyres through NBT Manager.",15,DIM,3);
        relay=action(col,"Read from iDrive",true,()->{
            if(HeadUnitFeed.enabled(this)){HeadUnitFeed.configure(this,false,false);refresh();return;}
            explain("Use this car’s readings?",
                "Use trusted car Wi-Fi only. Manager responses are unencrypted. Wayline reads charge, power, temperatures, range and tyres while the app or Android Auto session is open, or during a trip. No location is requested from iDrive. Revoke this here or stop sharing on iDrive.",
                "Read from iDrive",()->{HeadUnitFeed.configure(this,true,false);refresh();});
        });
        dashboard=action(col,"Keep battery widget live",false,this::widgetLink);
        dashboardInfo=label(col,"",14,DIM,4);
        face=action(col,faceLabel(),false,this::chooseFace);
        cds=action(col,"Verify BMW CDS percentage",false,()->{
            if(HeadUnitFeed.verified(this)){HeadUnitFeed.configure(this,true,false);refresh();return;}
            explain("Does this match the dashboard?",
                "The BMW hybrid SOC channel may be missing or use a different scale on your firmware. Check several levels against your i3 first. The pack reading always takes priority.",
                "I checked the percentage",()->{HeadUnitFeed.configure(this,true,true);refresh();});
        });
        label(col,"Route and map",21,WHITE,12);
        label(col,"Wait for a recent GPS fix on the phone route. Sending or saving a route shares the destination, route, energy settings and a snapshot of reports. Remove old files in NBT Manager.",15,DIM,2);
        send=action(col,"Send current route",true,()->NbtLink.send(Drive.active));
        save=action(col,"Save route ZIP",false,()->startActivityForResult(
            new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/zip").putExtra(Intent.EXTRA_TITLE,"Wayline-route.zip"),EXPORT));
        packInfo=label(col,"",14,DIM,12);
        action(col,"Update Android Auto offline files",false,()->explain("Store a pack on this phone?",
            "Choose the Wayline UK ZIP for detailed roads and charger updates, or a single uk.wlv, uk.wlc or gb.wlx file. This changes only Android Auto. The separate Send button updates iDrive.",
            "Choose file",()->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),LOCAL)));
        upload=action(col,"Send maps, chargers or postcodes",false,()->explain("Update the car’s offline map?",
            "Choose the Wayline UK ZIP or uk.wlv, uk.wlc or gb.wlx. The optional postcode file covers Great Britain. The phone checks each file before replacing it. Keep this page open and the car powered while parked. For the full pack you can also use USB in NBT Manager.",
            "Choose file",()->startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),IMPORT)));
        label(col,"Without a direct link, import the ZIP using Wayline’s Files page in NBT Manager. Traffic needs a configured provider. Verify any lane or charger information before relying on it.",14,DIM,13);
        label(col,"© OpenStreetMap contributors · ODbL. Contains Ordnance Survey, Royal Mail and National Statistics data © Crown, Royal Mail and database rights 2026. GB postcodes are approximate.",14,DIM,8);
        forget=action(col,"Forget this car",false,()->explain("Forget this car?",
            "Stop transfers and delete this phone’s Wayline key. Remove Wayline Auto and any saved routes separately in NBT Manager.",
            "Forget",()->NbtLink.forget(getApplicationContext())));
        setContentView(scroll);
    }
    private void refresh(){
        packInfo.setText(AutoPack.status(this));
        boolean paired=NbtLink.paired(this),busy=NbtLink.busy(),pending=NbtLink.pending();
        if(busy)getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        heading.setText(paired?"Paired with iDrive":pending?"Pairing code":"No car paired");
        String next=NbtLink.status();
        if(!next.contentEquals(state.getText()))state.setText(next);
        long last=NbtLink.lastSent();
        details.setText(last>0?"Last file transfer  "+DateFormat.getTimeInstance().format(new Date(last)):
            paired?(NbtLink.DIRECT.equals(NbtLink.prefs(this).getString("host",""))?"Wi-Fi Direct":"Car hotspot"):
            "You can still save a route for import.");
        network.setVisibility(paired||pending?View.GONE:View.VISIBLE);
        connect.setVisibility(paired?View.GONE:View.VISIBLE);connect.setText(pending?"Check confirmation":"Pair with iDrive");
        for(View v:new View[]{check,sync,send,upload})v.setVisibility(paired?View.VISIBLE:View.GONE);
        forget.setVisibility(paired||pending?View.VISIBLE:View.GONE);
        for(View v:new View[]{connect,check,send,upload,save,forget}){
            v.setEnabled(!busy);v.setAlpha(busy?.5f:1f);
        }
        relay.setVisibility(paired?View.VISIBLE:View.GONE);
        relay.setText(HeadUnitFeed.enabled(this)?"Stop reading iDrive":"Read from iDrive");
        relayInfo.setVisibility(paired?View.VISIBLE:View.GONE);
        relayInfo.setText(HeadUnitFeed.details(this));
        HuReading h=HeadUnitFeed.current();
        plot.setVisibility(paired&&h!=null&&h.power(SystemClock.elapsedRealtime())&&HeadUnitFeed.history.size()>0?View.VISIBLE:View.GONE);
        plot.invalidate();
        boolean background=NbtDashboard.running();
        dashboard.setVisibility(HeadUnitFeed.enabled(this)||background?View.VISIBLE:View.GONE);
        dashboardInfo.setVisibility(dashboard.getVisibility());
        dashboard.setEnabled(background||h!=null);
        dashboard.setAlpha(dashboard.isEnabled()?1f:.5f);
        dashboard.setText(background?"Stop background widget":"Keep battery widget live");
        String hintWidget=NbtDashboard.label();
        dashboardInfo.setText(!hintWidget.isEmpty()?hintWidget:h==null?"Waiting for iDrive readings.":
                "Optional when using Maps. Android Auto controls whether a widget can appear beside navigation.");
        boolean verified=HeadUnitFeed.verified(this);
        cds.setVisibility(HeadUnitFeed.enabled(this)&&(verified||(h!=null&&h.source=='C'&&h.level(SystemClock.elapsedRealtime())))?View.VISIBLE:View.GONE);
        cds.setText(verified?"Stop using CDS percentage":"Verify BMW CDS percentage");
        controls.setVisibility(paired?View.VISIBLE:View.GONE);
        controlsInfo.setVisibility(paired?View.VISIBLE:View.GONE);
        previews.setVisibility(paired&&!NbtControls.canPreview()&&Drive.active==null?View.VISIBLE:View.GONE);
        previews.setEnabled(!busy);
        controls.setText(NbtControls.enabled()?"Stop iDrive controls":"Allow search and music controls");
        controlsInfo.setText(NbtControls.state());
        boolean allowed=NbtMusic.granted(this),musicActive=NbtMusic.running();
        audio.setVisibility(paired||allowed||musicActive?View.VISIBLE:View.GONE);
        music.setVisibility(paired||musicActive?View.VISIBLE:View.GONE);
        access.setVisibility(allowed?View.VISIBLE:View.GONE);
        music.setEnabled(!busy||musicActive);
        music.setText(musicActive?"Stop YouTube Music link":!allowed?"Set up track details":
            NbtMusic.canShowStop(this)?"Link YouTube Music":"Enable Stop notification");
        String hint=NbtMusic.label();
        musicInfo.setText(!hint.isEmpty()?hint:allowed?"Access granted. Sharing stays off until you start the link.":
            "No track details shared. Basic phone buttons work without media access.");
        binding=true;sync.setChecked(NbtLink.enabled(this));binding=false;
    }
    @Override protected void onResume(){super.onResume();HeadUnitFeed.watch(this,this);NbtControls.attach(this);tick.run();}
    @Override protected void onPause(){HeadUnitFeed.leave(this);NbtControls.detach(this);ui.removeCallbacks(tick);super.onPause();}
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(result!=RESULT_OK||data==null)return;
        Uri uri=data.getData();
        if(uri==null||!"content".equals(uri.getScheme()))return;
        if(request==EXPORT)NbtLink.export(Drive.active,uri);
        if(request==LOCAL)NbtLink.localPack(getApplicationContext(),uri);
        if(request==IMPORT&&NbtLink.paired(this))NbtLink.pack(getApplicationContext(),uri);
    }
}
