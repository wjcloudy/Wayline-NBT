package dev.wayline;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.widget.*;
import java.text.DateFormat;
import java.util.Date;

/** Device-local setup. Opening this page alone never pairs or sends any data. */
public final class NbtScreen extends PhonePage {
    private static final int EXPORT=761, QR=762;
    private static final int READ_WIFI=117;
    private CarScanner scanner;
    private Button scan;
    private TextView wifiStatus;
    private boolean waitingForWifi;
    private enum Section { HUB, PAIR, CONNECTION, READINGS, PHONE_TRIP, CAR_TRIP, MUSIC }
    private Section section;
    private boolean paired,fromMaps,fromTrip,binding;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final int directId=View.generateViewId(),hotspotId=View.generateViewId();
    private RadioGroup network;
    private TextView networkHelp;
    private boolean manualNetwork;
    private LinearLayout step,choices,widget;
    private TextView state,details,code,reading,readHint,tripHint,navHint,songHint,musicInfo,controlsInfo,dashboardInfo;
    private PhoneReadings data;
    private boolean metric;
    private Button relay,identify,cds,connect,check,forget,controls,previews,dashboard,face,music,access,send,save;
    private Switch sync;
    private final Runnable tick=new Runnable(){
        public void run(){refresh();NbtControls.poll(NbtScreen.this);ui.postDelayed(this,700);}
    };
    static Intent pairing(Context c){
        return new Intent(c,NbtScreen.class).putExtra("fromMaps",true);
    }
    static Intent phoneTrip(Context c){
        return new Intent(c,NbtScreen.class).putExtra("page",Section.PHONE_TRIP.name()).putExtra("direct",true);
    }
    private void open(Section target){startActivity(new Intent(this,NbtScreen.class).putExtra("page",target.name()));}
    private void openMaps(){startActivity(new Intent(this,OfflineMaps.class).putExtra("fromCar",true));}
    private void requestNetwork(int id){
        requestPermissions(new String[]{Manifest.permission.ACCESS_FINE_LOCATION,Manifest.permission.ACCESS_COARSE_LOCATION},id);
    }
    @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results){
        super.onRequestPermissionsResult(request,permissions,results);
        boolean precise=checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED;
        if(request==QR){
            if(results.length>0&&canScan())openScanner();
            else explain("Scan unavailable","To scan the QR code, allow Camera, Nearby devices if requested and precise location for Wi-Fi identification. You can also join in Wi-Fi settings.",
                "Settings",()->startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                    Uri.parse("package:"+getPackageName()))));
            return;
        }
        boolean notifications=Build.VERSION.SDK_INT<33||
            checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)==PackageManager.PERMISSION_GRANTED;
        boolean location=request==111||request==113||request==115||request==READ_WIFI;
        if(results.length==0||!(location?precise:notifications)){
            explain(location?"Car network unavailable":"Notifications are off",location?
                "Allow precise location while using Wayline so Android can identify your car’s Wi-Fi.":
                "Allow notifications so you can stop the link without opening the app.",
                "App settings",()->startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                    Uri.parse("package:"+getPackageName()))));
            return;
        }
        // Re-open the consent dialog. Permission alone never starts a session.
        if(request==111&&section==Section.PAIR&&!NbtLink.pending())pair();
        if(request==READ_WIFI&&section==Section.READINGS&&!HeadUnitFeed.enabled(this))readLink();
        if((request==113||request==114)&&section==Section.READINGS&&!NbtDashboard.running())widgetLink();
        if((request==115||request==116)&&section==Section.CAR_TRIP&&!NbtNavigation.running())navigationLink();
        if(request==112&&section==Section.MUSIC&&!NbtMusic.running())musicLink();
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
    private void navigationLink(){
        if(NbtNavigation.running()){NbtNavigation.stop();refresh();return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestNetwork(115);
            return;
        }
        if(Build.VERSION.SDK_INT>=33&&checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)!=PackageManager.PERMISSION_GRANTED){
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},116);
            return;
        }
        if(!NbtNavigation.allowed(this)){
            explain("Enable the Stop notification","Enable Wayline notifications and the iDrive navigation channel.",
                    "Notification settings",()->startActivity(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                            .putExtra(Settings.EXTRA_APP_PACKAGE,getPackageName())));
            return;
        }
        boolean traffic=TrafficKey.saved(this);
        String info="The car provides GPS and displays directions. This phone uses mobile data for searches and sends the start and destination to the public OSRM route service. The car keeps the last route preview and up to five matches.\n\nUse your own car Wi-Fi. The local connection is unencrypted and other paired Manager phones can read requests. Android needs precise location to recognise the network. You can lock this phone and stop from the notification.";
        if(traffic)info+="\n\nWith traffic, iDrive shares progress rounded to 100 m. This phone checks TomTom about every four minutes using your saved key and request allowance. Requires Wayline NBT 0.5.7 or later.";
        else info+="\n\nFor optional incident updates, first save a TomTom key in Traffic & data.";
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle("Navigate from iDrive?")
            .setMessage(info).setNegativeButton("Cancel",null)
            .setPositiveButton(traffic?"Route only":"Start link",(box,which)->{NbtNavigation.start(this);refresh();});
        if(traffic)dialog.setNeutralButton("With traffic",(box,which)->{NbtNavigation.start(this,true);refresh();});
        dialog.show();
    }
    private void widgetLink(){
        if(NbtDashboard.running()){NbtDashboard.stop();refresh();return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestNetwork(113);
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
            "While parked, start the read-only link to keep iDrive readings available when Maps takes over. Android requires precise location to identify your paired Wi-Fi. This link never requests GPS. There’s no session timer. Stop here or from the notification. The link ends if sharing stops or the car stays disconnected.",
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
            "On trusted car Wi-Fi only. Share the track, artist, playback state and time with paired Wayline over the unencrypted local link. Manager retains a small recent event queue. The dial can control YouTube Music only. Play audio through BMW Bluetooth. The link stays active while connected. Tap Stop here or in the notification to disconnect.",
            "Link for this session",()->{NbtMusic.start(this);refresh();});
    }
    private boolean canScan(){
        return checkSelfPermission(Manifest.permission.CAMERA)==PackageManager.PERMISSION_GRANTED&&
            checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)==PackageManager.PERMISSION_GRANTED&&
            (Build.VERSION.SDK_INT<33||checkSelfPermission(Manifest.permission.NEARBY_WIFI_DEVICES)==PackageManager.PERMISSION_GRANTED);
    }
    private void wifiAction(){
        if(CarWifiRequest.held()){
            if(CarWifiRequest.joining()){waitingForWifi=false;CarWifiRequest.stop();refresh();return;}
            explain("Release this Wi-Fi connection?","This can interrupt Wayline readings and file transfers. Your pairing stays saved.",
                    "Release",()->{waitingForWifi=false;CarWifiRequest.stop();refresh();});
            return;
        }
        if(Build.VERSION.SDK_INT<29)return;
        if(canScan()){openScanner();return;}
        java.util.List<String> permissions=new java.util.ArrayList<>();
        permissions.add(Manifest.permission.CAMERA);
        permissions.add(Manifest.permission.ACCESS_COARSE_LOCATION);
        permissions.add(Manifest.permission.ACCESS_FINE_LOCATION);
        if(Build.VERSION.SDK_INT>=33)permissions.add(Manifest.permission.NEARBY_WIFI_DEVICES);
        requestPermissions(permissions.toArray(new String[0]),QR);
    }
    private void openScanner(){
        if(isFinishing()||isDestroyed()||Build.VERSION.SDK_INT<29||NbtLink.pending()||scanner!=null)return;
        scanner=new CarScanner(this,invitation->{
            if(Build.VERSION.SDK_INT<29||isFinishing()||isDestroyed())return;
            manualNetwork=false;
            CarWifiRequest.start(getApplicationContext(),invitation);
            waitingForWifi=true;
        });
        scanner.setOnDismissListener(ignored->scanner=null);
        scanner.show();
    }
    private void qrControls(LinearLayout parent){
        if(Build.VERSION.SDK_INT<29)return;
        scan=action(parent,"Scan car QR code",!paired,this::wifiAction);
        wifiStatus=updates(parent);
    }
    private void wifiState(boolean busy){
        if(scan==null)return;
        boolean joining=CarWifiRequest.joining();
        text(scan,joining?"Cancel connection":CarWifiRequest.held()?"Release car Wi-Fi":"Scan car QR code");
        enabled(scan,!busy);
        text(wifiStatus,CarWifiRequest.status());
        visible(wifiStatus,wifiStatus.length()>0);
        if(waitingForWifi&&!joining&&!busy&&hasWindowFocus()){
            waitingForWifi=false;
            if(!paired&&!NbtWifi.suggestion(this).isEmpty()&&!NbtLink.pending()){
                updateNetworkHint();
                pair();
            }
        }
    }
    private void pair(){
        if(NbtLink.pending()){NbtLink.confirm(getApplicationContext());return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestNetwork(111);
            return;
        }
        String host=network.getCheckedRadioButtonId()==hotspotId?NbtLink.HOTSPOT:NbtLink.DIRECT;
        explain("Request a pairing code?",
            "This uses one phone slot in NBT Manager. Compare the six digits on both screens before confirming on iDrive. Pair only on your own car Wi-Fi.",
            "Request code",()->{NbtLink.pair(getApplicationContext(),host);refresh();});
    }
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        fromMaps=getIntent().getBooleanExtra("fromMaps",false);
        fromTrip=getIntent().getBooleanExtra("fromTrip",false);
        paired=NbtLink.paired(this);
        waitingForWifi=saved!=null&&saved.getBoolean("waitingForWifi",false);
        String target=getIntent().getStringExtra("page");
        section=target==null?Section.HUB:Section.valueOf(target);
        if(!paired&&section!=Section.PHONE_TRIP)section=Section.PAIR;
        else if((fromMaps||fromTrip)&&paired){finish();return;}
        String back=section==Section.HUB?"Trip planner":getIntent().getBooleanExtra("direct",false)?"Trip":"Car link";
        switch(section){
            case PAIR: connection(saved);break;
            case CONNECTION: manage();break;
            case HUB: home();break;
            case READINGS: readings(back);break;
            case PHONE_TRIP: trip(back);break;
            case CAR_TRIP: navigation(back);break;
            case MUSIC: music(back);break;
        }
    }
    @Override protected void onSaveInstanceState(Bundle b){
        b.putBoolean("waitingForWifi",waitingForWifi);
        if(network!=null&&manualNetwork)b.putBoolean("hotspot",network.getCheckedRadioButtonId()==hotspotId);
        super.onSaveInstanceState(b);
    }
    private void connection(Bundle saved){
        page("Pair Wayline",fromMaps?"Offline maps":fromTrip?"Send trip":"Wayline");
        note(root,"Wayline needs its own pairing, even if you already use the NBT Manager app. Keep that pairing too.");
        step=card(CAR,"1   On iDrive");
        note(step,"Park, then open NBT Manager → Settings → Pair a phone. Leave that screen open.");
        choices=card(LINK,"2   Join the car’s Wi-Fi");
        qrControls(choices);
        networkHelp=note(choices,"");
        network=new RadioGroup(this);add(choices,network,5);
        for(int i=0;i<2;i++){
            RadioButton b=new RadioButton(this);b.setId(i==0?directId:hotspotId);b.setTextColor(WHITE);b.setTextSize(16);
            b.setTypeface(getResources().getFont(R.font.lato_regular));
            b.setButtonTintList(android.content.res.ColorStateList.valueOf(BLUE));
            b.setText(i==0?"Wi-Fi Direct":"Car hotspot (wireless Android Auto)");
            b.setMinHeight(dp(48));network.addView(b);
        }
        manualNetwork=saved!=null&&saved.containsKey("hotspot");
        network.check(manualNetwork&&saved.getBoolean("hotspot")?hotspotId:directId);
        network.setOnCheckedChangeListener((group,id)->{
            if(!binding){manualNetwork=true;updateNetworkHint();}
        });
        action(choices,"Wi-Fi settings",false,()->startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS)));
        LinearLayout panel=card(LINK,"3   Match the codes");
        code=label(panel,"",34,WHITE,4);code.setLetterSpacing(.12f);code.setGravity(Gravity.CENTER_HORIZONTAL);
        state=updates(panel);
        connect=action(panel,"Request code",true,this::pair);
        forget=action(panel,"Cancel pairing",false,this::forget);
        note(root,"Android needs precise location to identify the Wi-Fi. Use your own car network. The local connection is unencrypted.");
        if(!fromMaps&&!fromTrip){
            link(MAP,"Offline maps","Download to the phone or save for USB",this::openMaps);
            link(TRIP,"Save a trip","Export an active phone route as a ZIP",()->open(Section.PHONE_TRIP));
        }
    }
    private void updateNetworkHint(){
        String suggestion=NbtWifi.suggestion(this);
        if(suggestion.isEmpty()){
            text(networkHelp,Build.VERSION.SDK_INT>=29?
                "Scan the code on iDrive and tap Connect. Already on car Wi-Fi? Select it below and request a code.":
                "Join the car’s Wi-Fi in Settings. Select it here, then request a code.");
            return;
        }
        boolean direct=NbtLink.DIRECT.equals(suggestion);
        if(!manualNetwork){
            binding=true;network.check(direct?directId:hotspotId);binding=false;
        }
        String name=direct?"Wi-Fi Direct":"the car hotspot";
        text(networkHelp,"This Wi-Fi looks like "+name+". Check that it’s your car.");
    }
    private void forget(){
        boolean cancel=NbtLink.pending();
        explain(cancel?"Cancel pairing?":"Forget this car?",cancel?"Cancel the request on iDrive too.":
            "This stops sharing and removes the phone’s key. Remove Wayline Auto and any saved routes separately in NBT Manager.",
            cancel?"Cancel pairing":"Forget",()->{NbtLink.forget(getApplicationContext());refresh();});
    }
    private void manage(){
        page("Car connection","Car link");
        LinearLayout box=card(LINK,"Paired with iDrive");
        note(box,networkTitle()+". Pairing is saved even when you leave the car.");
        note(box,"Join the car’s network before checking file access. This sends a request to NBT Manager.");
        check=action(box,"Check file access",true,()->{NbtLink.test(getApplicationContext());refresh();});
        state=updates(box);
        qrControls(box);
        action(box,"Wi-Fi settings",false,()->startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS)));
        details=note(root,"");
        forget=action(root,"Forget this car",false,this::forget);forget.setTextColor(AMBER);
    }
    private String networkTitle(){
        return NbtLink.DIRECT.equals(NbtLink.prefs(this).getString("host",""))?"Wi-Fi Direct":"Car hotspot";
    }
    private void home(){
        page("Car link","Wayline");metric=PhoneReadings.metric(this);
        LinearLayout summary=card(CAR,"BMW iDrive");
        reading=label(summary,"",20,WHITE);strong(reading);
        note(summary,"Paired via "+networkTitle()+". Turn on each feature separately.");
        readHint=link(WAVE,"Car readings","",()->open(Section.READINGS));
        tripHint=link(TRIP,"Send trip","",()->open(Section.PHONE_TRIP));
        navHint=link(NAV,"Navigate from iDrive","",()->open(Section.CAR_TRIP));
        link(MAP,"Offline maps","Update this phone or send files to the car",this::openMaps);
        songHint=link(AUDIO,"YouTube Music","",()->open(Section.MUSIC));
        link(LINK,"Car connection","Check file access or forget this car",()->open(Section.CONNECTION));
    }
    private void readLink(){
        if(HeadUnitFeed.enabled(this)){HeadUnitFeed.configure(this,false,false);refresh();return;}
        if(checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED){
            requestNetwork(READ_WIFI);
            return;
        }
        explain("Show car data on this phone?",
            "Use your own car Wi-Fi. The connection is unencrypted. Read charge, power, temperatures, range and tyres while Wayline or Android Auto is open, or during a trip. There’s no time limit. The car’s location stays private. Turn this off here or stop sharing on iDrive.",
            "Read from iDrive",()->{HeadUnitFeed.configure(this,true,false);refresh();});
    }
    private void readings(String back){
        page("Car readings",back);
        LinearLayout box=card(CAR,"Battery and tyres");
        reading=label(box,"",18,BLUE);
        readHint=note(box,"");
        data=new PhoneReadings(this);box.addView(data.content);
        identify=action(box,"Allow Wi-Fi identification",false,()->requestNetwork(READ_WIFI));
        relay=action(box,"Read from iDrive",true,this::readLink);
        cds=action(box,"Check dashboard percentage",false,()->{
            if(HeadUnitFeed.verified(this)){HeadUnitFeed.configure(this,true,false);refresh();return;}
            explain("Does it match the dashboard?",
                "Some cars report battery charge on a different scale. Compare several readings with the dashboard before using this backup value (CDS). Wayline always uses the battery controller when available.",
                "Values match",()->{HeadUnitFeed.configure(this,true,true);refresh();});
        });
        widget=card(WAVE,"Battery widget");
        dashboardInfo=note(widget,"");
        dashboard=action(widget,"Keep widget live",false,this::widgetLink);
        face=action(widget,faceLabel(),false,this::chooseFace);
        note(root,"Android Auto decides whether a widget can sit beside navigation. Changing the widget here leaves the native iDrive display unchanged.");
    }
    private void trip(String back){
        page(paired?"Send trip":"Save a trip",back);
        LinearLayout box=card(PHONE,"Route from this phone");
        tripHint=note(box,"");
        if(paired){
            send=action(box,"Send trip to iDrive",true,()->explain("Send the active route?",
                "This shares your destination, route, energy settings and current reports with Wayline on iDrive. Use your own car Wi-Fi.",
                "Send trip",()->{NbtLink.send(Drive.active);refresh();}));
        }else if(getIntent().getBooleanExtra("direct",false)){
            note(box,"Pair Wayline separately from the NBT Manager app to send trips directly. You can still save a ZIP without pairing.");
            action(box,"Pair Wayline with iDrive",true,()->startActivity(new Intent(this,NbtScreen.class).putExtra("fromTrip",true)));
        }
        save=action(box,"Save route ZIP",!paired,()->startActivityForResult(
            new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType("application/zip").putExtra(Intent.EXTRA_TITLE,"Wayline-route.zip"),EXPORT));
        state=updates(box);
        note(box,"The ZIP includes the destination, route, energy settings and reports. Import it in NBT Manager → Wayline → Files.");
        if(!paired)return;
        LinearLayout auto=card(TRIP,"Future trips");
        sync=toggle(auto,"Send trips automatically");
        note(auto,"Send each route when phone guidance starts and keep progress updated while connected. A preview stays on this phone.");
        sync.setOnCheckedChangeListener((b,value)->{
            if(binding)return;
            if(!value){NbtLink.enable(this,false);refresh();return;}
            binding=true;sync.setChecked(false);binding=false;
            explain("Send active trips automatically?",
                "Share your destination, route, progress, energy settings, traffic and charger reports over car Wi-Fi. The last three routes stay in Wayline Files. Your VIN, traffic key and trip log stay private.",
                "Enable transfer",()->{NbtLink.enable(this,true);refresh();});
        });
    }
    private void navigation(String back){
        page("Navigate from iDrive",back);
        LinearLayout box=card(NAV,"Use the iDrive controller");
        note(box,"Start the link here. In Wayline on iDrive, select a charger for directions or choose a place to preview the route.");
        note(box,"The car supplies GPS and shows the route. Keep mobile data on for searches, directions and optional traffic. You can lock this phone.");
        previews=action(box,"Start iDrive navigation",true,this::navigationLink);
        controlsInfo=updates(box);
        choices=card(PHONE,"Review on the phone");
        note(choices,"To check a place here first, allow phone review and leave this page open. Select the place on iDrive to send it here.");
        controls=action(choices,"Allow phone review",false,()->{
            if(NbtControls.enabled()){NbtControls.stop();refresh();return;}
            explain("Review a place here?",
                "On your own car Wi-Fi, iDrive can search through Android and send a place here. The connection is unencrypted. Wayline Files keeps up to five results. The dial can also play, pause or skip tracks during this session and an active phone trip. A separate YouTube Music link takes priority.",
                "Allow this session",()->{NbtControls.start(this);refresh();});
        });
    }
    private void music(String back){
        page("YouTube Music",back);
        LinearLayout car=card(AUDIO,"Audio through Bluetooth");
        note(car,"Choose Bluetooth audio in BMW iDrive and start YouTube Music on your phone. The music plays through the car as usual.");
        LinearLayout audio=card(PHONE,"Track details on iDrive");
        note(audio,"To see titles and use the dial in Wayline, allow media access and start a link. Turn on Music in Wayline on iDrive.");
        musicInfo=updates(audio);
        music=action(audio,"Set up track details",true,this::musicLink);
        access=action(audio,"Manage notification access",false,()->NbtMusic.settings(this));
    }
    private static String unit(double value,String pattern){
        return HuReading.fmt(value,pattern);
    }
    private String charge(HuReading h,long now){
        return unit(h.soc,"%.1f%%")+"  ·  "+PhoneReadings.range(h,metric)+"  ·  "+unit(h.outside,"%.1f °C");
    }
    private void refreshReadings(){
        long now=SystemClock.elapsedRealtime();
        boolean on=HeadUnitFeed.enabled(this),verified=HeadUnitFeed.verified(this);
        HuReading h=on?HeadUnitFeed.current():null;
        boolean live=h!=null&&h.level(now),backup=live&&h.source=='C';
        text(reading,!on?"Readings are off":!live?HeadUnitFeed.status(this):
            backup&&!verified?"Check the dashboard percentage":backup?"Live · Dashboard":"Live · Battery controller");
        text(readHint,!live?"On iDrive, open Wayline → Settings. Turn on Car readings and Send car data. Connect this phone to the car’s Wi-Fi.":
            backup&&!verified?"Compare this percentage with the dashboard before using it for trips.":"");
        visible(readHint,readHint.length()>0);
        data.show(h,now);
        visible(identify,on&&checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION)!=PackageManager.PERMISSION_GRANTED);
        text(relay,on?"Stop reading iDrive":"Read from iDrive");
        visible(cds,on&&(verified||backup));text(cds,verified?"Stop using backup percentage":"Check dashboard percentage");
        boolean background=NbtDashboard.running();
        visible(dashboard,on||background);enabled(dashboard,background||h!=null);
        text(dashboard,background?"Stop background updates":"Keep widget live");
        String message=NbtDashboard.label();
        text(dashboardInfo,!on?"Enable car readings to keep the widget up to date.":!message.isEmpty()?message:
            h==null?"Waiting for readings from iDrive.":"Keep readings available when another app, such as Google Maps, is open.");
    }
    private void refresh(){
        boolean busy=NbtLink.busy(),pending=NbtLink.pending();
        if(busy)getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if(paired!=NbtLink.paired(this)){
            if(fromMaps||fromTrip||section==Section.CONNECTION||
                    section==Section.PHONE_TRIP&&!getIntent().getBooleanExtra("direct",false)){finish();return;}
            recreate();return;
        }
        wifiState(busy);
        switch(section){
        case PAIR:
            visible(step,!pending);visible(choices,!pending);
            visible(code,pending);text(code,NbtLink.pairingCode());
            String next=NbtLink.status();
            text(state,next.equals("Ready to connect")?"Request a code and compare all six digits on both screens.":next);
            text(connect,pending?"Check confirmation":"Request code");
            visible(forget,pending);enabled(forget,!busy);enabled(connect,!busy&&!CarWifiRequest.joining());
            break;
        case CONNECTION:
            text(state,"Ready to connect".equals(NbtLink.status())?"":NbtLink.status());
            visible(state,state.length()>0);enabled(check,!busy&&!CarWifiRequest.joining());enabled(forget,!busy);
            long time=NbtLink.lastSent();
            text(details,time>0?"Last file transfer  "+DateFormat.getTimeInstance().format(new Date(time)):"");
            visible(details,time>0);break;
        case HUB:
            HuReading h=HeadUnitFeed.enabled(this)?HeadUnitFeed.current():null;
            long now=SystemClock.elapsedRealtime();
            boolean live=HeadUnitFeed.usable(this,h,now);
            text(reading,live?charge(h,now):HeadUnitFeed.enabled(this)?"Waiting for car readings":"Car readings are off");
            reading.setTextColor(live?MINT:WHITE);
            text(readHint,live?"Live · Battery, tyres and widget":HeadUnitFeed.enabled(this)?HeadUnitFeed.status(this):
                "Show the battery and tyre pressures here");
            text(tripHint,NbtLink.enabled(this)?"Automatic transfer on":"Send a phone route to the car or save a ZIP");
            text(navHint,NbtNavigation.running()?"Link active · Use the dial in the car":NbtControls.enabled()?"Phone review on":"Use the car’s GPS and this phone’s internet");
            text(songHint,NbtMusic.running()?"Track details linked":"Bluetooth audio and optional track details");
            break;
        case READINGS:refreshReadings();break;
        case PHONE_TRIP:
            boolean ready=NbtLink.routeReady(Drive.active);
            text(tripHint,ready?"Active phone route ready.":Drive.active==null||Drive.active.reviewing?
                "Start directions on this phone first. Then open Trip → Send to iDrive.":"Waiting for an active route and an accurate phone GPS fix.");
            if(paired){enabled(send,!busy&&ready);binding=true;sync.setChecked(NbtLink.enabled(this));binding=false;}
            enabled(save,!busy&&ready);
            text(state,NbtLink.status());visible(state,!"Ready to connect".contentEquals(state.getText()));
            break;
        case CAR_TRIP:
            boolean active=NbtNavigation.running();
            text(previews,active?"Stop iDrive navigation":"Start iDrive navigation");
            enabled(previews,active||(!busy&&Drive.active==null));
            visible(choices,!active);enabled(controls,NbtControls.enabled()||!busy);
            text(controls,NbtControls.enabled()?"Stop phone review":"Allow phone review");
            text(controlsInfo,!active&&Drive.active!=null?"End the phone trip before starting iDrive navigation.":NbtControls.state());
            break;
        case MUSIC:
            boolean allowed=NbtMusic.granted(this),playing=NbtMusic.running();
            visible(access,allowed);enabled(music,!busy||playing);
            text(music,playing?"Stop YouTube Music link":!allowed?"Set up track details":
                NbtMusic.canShowStop(this)?"Link YouTube Music":"Enable Stop notification");
            String hint=NbtMusic.label();
            text(musicInfo,!hint.isEmpty()?hint:allowed?"Permission granted. Start the link to share track details.":"No track details shared.");
            break;
        }
    }
    @Override protected void onStart(){
        super.onStart();if(!isFinishing())HeadUnitFeed.watch(this,this);
    }
    @Override protected void onStop(){
        HeadUnitFeed.leave(this);super.onStop();
    }
    @Override protected void onResume(){
        super.onResume();if(isFinishing())return;
        if(network!=null&&!NbtLink.pending())updateNetworkHint();
        NbtControls.attach(this);tick.run();
    }
    @Override protected void onDestroy(){
        if(isFinishing()&&waitingForWifi&&CarWifiRequest.joining())CarWifiRequest.stop();
        super.onDestroy();
    }
    @Override protected void onPause(){
        if(scanner!=null)scanner.dismiss();
        NbtControls.detach(this);ui.removeCallbacks(tick);super.onPause();
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(result!=RESULT_OK||data==null||request!=EXPORT)return;
        Uri uri=data.getData();
        if(uri!=null&&"content".equals(uri.getScheme()))NbtLink.export(Drive.active,uri);
    }
}
