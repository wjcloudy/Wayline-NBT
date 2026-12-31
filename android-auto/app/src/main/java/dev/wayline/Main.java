package dev.wayline;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.*;
import android.widget.FrameLayout;
import android.provider.Settings;
import android.speech.RecognizerIntent;
import androidx.car.app.connection.CarConnection;
import androidx.lifecycle.LiveData;
import android.content.*;
import android.content.pm.PackageManager;
import android.location.*;
import android.net.Uri;
import android.os.*;
import android.view.*;
import android.webkit.*;
import android.widget.Toast;
import java.util.*;
import java.net.*;
import java.io.*;
import org.json.*;

@SuppressLint({"MissingPermission","SetJavaScriptEnabled"})
public class Main extends Activity {
    WebView web;
    TrafficMeter trafficMeter;
    Handler ui=new Handler(Looper.getMainLooper());
    FrameLayout root;
    private boolean resumed;
    boolean tripDisplay;
    volatile int connection=-1;
    LiveData<Integer> carState;
    final androidx.lifecycle.Observer<Integer> carObserver=value->connection=value==null?-1:value;
    int searchId,areaSearchId;
    String permissionError="error";
    Runnable after;
    String[] required;
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        trafficMeter=TrafficMeter.open(this);
        // Give the WebView exactly the usable rectangle. The root owns system
        // insets on Android 11+, and the older window decor owns them below 11.
        root=new FrameLayout(this);root.setBackgroundColor(AutoStyle.BASE);
        web=new WebView(this);web.setBackgroundColor(AutoStyle.BASE);
        root.addView(web,new FrameLayout.LayoutParams(-1,-1));
        if(Build.VERSION.SDK_INT>=30){
            getWindow().setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v,w)->{
                android.graphics.Insets i=w.getInsets(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout()|WindowInsets.Type.ime());
                v.setPadding(i.left,i.top,i.right,i.bottom);
                return WindowInsets.CONSUMED;
            });
        }
        setContentView(root);
        darkBars();
        try{
            carState=new CarConnection(this).getType();
            carState.observeForever(carObserver);
        }catch(RuntimeException ignored){connection=-1;}
        WebSettings s=web.getSettings();s.setJavaScriptEnabled(true);s.setDomStorageEnabled(true);
        s.setAllowContentAccess(false);s.setAllowFileAccess(false);
        web.setWebViewClient(new WebViewClient(){
            // The map never receives the API credential. Only serve validated tile paths.
            @Override public WebResourceResponse shouldInterceptRequest(WebView v,WebResourceRequest r){
                Uri uri=r.getUrl();
                if(!"flow.wayline.invalid".equals(uri.getHost()))return null;
                Drive d=Drive.active;
                String key=d==null?"":d.key,path=uri.getPath();
                if(!key.isEmpty() && path!=null && path.matches("/[0-9]{1,2}/[0-9]{1,5}/[0-9]{1,5}")){
                    try{
                        URL url=new URL("https://api.tomtom.com/traffic/map/4/tile/flow/relative-delay"+path+
                            ".png?tileSize=256&key="+URLEncoder.encode(key,"UTF-8"));
                        HttpURLConnection c=(HttpURLConnection)url.openConnection();
                        c.setInstanceFollowRedirects(false);c.setConnectTimeout(6000);c.setReadTimeout(8000);c.setUseCaches(false);
                        try(InputStream in=c.getInputStream();ByteArrayOutputStream out=new ByteArrayOutputStream()){
                            byte[] buf=new byte[8192];int n;
                            while((n=in.read(buf))!=-1){
                                if(out.size()+n>1024*1024)throw new IOException();
                                out.write(buf,0,n);
                            }
                            return new WebResourceResponse("image/png",null,200,"OK",Collections.singletonMap("Cache-Control","no-store"),
                                new ByteArrayInputStream(out.toByteArray()));
                        }finally{c.disconnect();}
                    }catch(IOException ignored){}
                }
                return new WebResourceResponse("image/png",null,503,"Unavailable",Collections.emptyMap(),null);
            }
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest r){return true;}
        });
        web.addJavascriptInterface(new Phone(),"Phone");
        acceptShare(getIntent());acceptNavigation(getIntent());
        web.loadUrl("file:///android_asset/index.html");
    }
    void emit(String event,Object data){
        String arg=JSONObject.quote(String.valueOf(data));
        ui.post(()->{if(!isDestroyed())web.evaluateJavascript("receive('"+event+"',"+arg+")",null);});
    }
    void darkBars(){
        int color=AutoStyle.BASE;
        root.setBackgroundColor(color);
        if(Build.VERSION.SDK_INT<35){
            getWindow().setNavigationBarColor(color);getWindow().setStatusBarColor(color);
        }
        if(Build.VERSION.SDK_INT>=30){
            WindowInsetsController ctrl=getWindow().getInsetsController();
            int mask=WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS|WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
            if(ctrl!=null)ctrl.setSystemBarsAppearance(0,mask);
        }else web.setSystemUiVisibility(0);
    }
    void permission(String[] perms,String error,Runnable action){
        if(after!=null){emit(error,"Finish the current permission request first.");return;}
        for(String p:perms)if(checkSelfPermission(p)!=PackageManager.PERMISSION_GRANTED){
            permissionError=error;required=perms;after=action;requestPermissions(perms,10);return;
        }
        action.run();
    }
    @Override public void onRequestPermissionsResult(int code,String[] names,int[] grants){
        super.onRequestPermissionsResult(code,names,grants);
        if(code!=10 || after==null)return;
        Runnable run=after;after=null;
        for(String p:required)if(!p.equals(Manifest.permission.POST_NOTIFICATIONS) && checkSelfPermission(p)!=PackageManager.PERMISSION_GRANTED){
            emit(permissionError,p.contains("LOCATION")?"Allow precise location in app permissions and try again.":"Allow Nearby devices in app permissions and try again.");return;
        }
        try{run.run();}catch(RuntimeException e){emit(permissionError,"Android could not start this action. Please retry.");}
    }
    void find(String text,int id,boolean area){
        try{
            JSONArray result=new JSONArray();
            if(text.matches("-?[0-9.]+\\s*,\\s*-?[0-9.]+")){
                String[] pair=text.split(",");
                double lat=Double.parseDouble(pair[0]),lon=Double.parseDouble(pair[1]);
                if(Math.abs(lat)<=90 && Math.abs(lon)<=180)result.put(new JSONObject().put("lat",lat).put("lon",lon).put("name",text));
            }else{
                List<Address> choices=new Geocoder(this,Locale.getDefault()).getFromLocationName(text,5);
                if(choices!=null)for(Address a:choices)if(a.hasLatitude() && a.hasLongitude()){
                    result.put(new JSONObject().put("lat",a.getLatitude()).put("lon",a.getLongitude()).put("name",a.getAddressLine(0)));
                }
            }
            ui.post(()->{
                if(area){if(id==areaSearchId)emit("mapPlaces",result);}
                else if(id==searchId)emit("places",result);
            });
        }catch(Exception e){ui.post(()->{
            if(area){if(id==areaSearchId)emit("mapSearchError",text);}
            else if(id==searchId)emit("searchError","Address search unavailable. Try latitude, longitude instead.");
        });}
    }
    void loadMapSites(){
        try{
            Brands brands=new Brands(getAssets().open("networks.json"));
            brands.loadServices(getAssets().open("services.json"));
            SharedPreferences cache=getSharedPreferences("tesla-access",MODE_PRIVATE);
            TeslaAccess access=TeslaAccess.cached(cache);
            OperatorDirectory operators=new OperatorDirectory(getSharedPreferences("operators",MODE_PRIVATE));
            for(String file:new String[]{"ccs","fr","us","tesla"}){
                if(isDestroyed())return;
                ChargerDirectory.read(file.equals("tesla")?access.rows():operators.merge(file,getAssets().open(file+".jsonl")),brands,file.equals("tesla")?access:null,rows->emit("mapSites",rows));
            }
            emit("mapReady",access.checked);
        }catch(Exception e){emit("mapFailed","");}
    }
    static volatile boolean inFront;
    // Only a deliberate Maps launch may display the card before onStop.
    // The Maps activity can take focus while Wayline is still visible.
    private Drive launchingMaps;
    final androidx.lifecycle.Observer<Long> onFix=time->{
        if(inFront&&!isDestroyed())web.evaluateJavascript("if(typeof sync==='function')sync()",null);
    };
    @Override protected void onStart(){
        super.onStart();inFront=true;Drive.fixes.observeForever(onFix);
        // The next phone page starts before this one stops. Keep the same
        // reader through the handover without retaining it in the background.
        HeadUnitFeed.watch(this,this);
        new Thread(()->{
            if(OperatorDirectory.refresh(getSharedPreferences("operators",MODE_PRIVATE))){
                emit("operatorsUpdated","");
                ui.post(()->{
                    Drive drive=Drive.active;
                    if(drive!=null)drive.directoryChanged=true;
                });
            }
        },"Wayline directories").start();
        if(Drive.active!=null)Drive.active.waylineVisible();
    }
    @Override protected void onResume(){
        super.onResume();resumed=true;
        launchingMaps=null;
        if(Drive.active!=null)Drive.active.waylineVisible();
    }
    @Override protected void onPause(){
        resumed=false;
        super.onPause();
        Drive drive=launchingMaps;
        launchingMaps=null;
        if(drive!=null && drive==Drive.active && drive.external && !drive.closed){
            drive.overlay.mapsForeground=true;
            drive.publish();
        }
    }
    @Override protected void onStop(){
        HeadUnitFeed.leave(this);
        Drive.fixes.removeObserver(onFix);inFront=false;
        if(Drive.active!=null && Drive.active.external)Drive.active.publish();
        super.onStop();
    }
    void open(String url){
        boolean direct=url.startsWith("google.navigation:");
        boolean maps=direct || url.startsWith("https://www.google.com/maps/");
        boolean navigate=direct || (maps && url.contains("/dir/"));
        try{
            Intent intent=new Intent(Intent.ACTION_VIEW,Uri.parse(url));
            if(maps)intent.setPackage("com.google.android.apps.maps").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(intent);
            if(navigate && Drive.active!=null){
                launchingMaps=Drive.active;
                launchingMaps.handoff(url);
            }
        }catch(RuntimeException e){
            if(navigate && Drive.active!=null)Drive.active.mute(false);
            Toast.makeText(this,navigate?"Google Maps unavailable. Using Wayline guidance.":maps?"Google Maps unavailable":"No browser available",Toast.LENGTH_LONG).show();
        }
    }
    volatile String share="";
    private static final int VOICE_DESTINATION=769;
    private boolean listening;
    private void askForDestination(){
        if(!resumed||isFinishing()||listening)return;
        Intent query=new Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH)
            .putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL,RecognizerIntent.LANGUAGE_MODEL_FREE_FORM)
            .putExtra(RecognizerIntent.EXTRA_PROMPT,"Say an address, UK postcode or place")
            .putExtra(RecognizerIntent.EXTRA_MAX_RESULTS,1);
        listening=true;
        try{startActivityForResult(query,VOICE_DESTINATION);}
        catch(ActivityNotFoundException|SecurityException absent){
            listening=false;
            emit("speechError","Voice search unavailable. Type an address or postcode.");
        }
    }
    @Override protected void onActivityResult(int request,int result,Intent intent){
        super.onActivityResult(request,result,intent);
        if(request!=VOICE_DESTINATION)return;
        listening=false;
        if(result!=RESULT_OK||intent==null)return;
        ArrayList<String> words=intent.getStringArrayListExtra(RecognizerIntent.EXTRA_RESULTS);
        String phrase=words==null||words.isEmpty()||words.get(0)==null?"":words.get(0).trim();
        if(phrase.length()>0&&phrase.length()<=200)emit("speechPlace",phrase);
        else emit("speechError","No address recognised. Try again or type the postcode.");
    }
    synchronized void acceptShare(Intent intent){
        if(intent!=null&&(Intent.ACTION_VIEW.equals(intent.getAction())||androidx.car.app.CarContext.ACTION_NAVIGATE.equals(intent.getAction()))&&"geo".equals(intent.getScheme())){
            String point=intent.getDataString();
            if(point!=null&&point.length()<=6000)share=point;
            intent.setAction(Intent.ACTION_MAIN);intent.setData(null);
            return;
        }
        if(intent==null||!Intent.ACTION_SEND.equals(intent.getAction()))return;
        if(!"text/plain".equals(intent.getType())&&!"text/html".equals(intent.getType()))return;
        CharSequence text=intent.getCharSequenceExtra(Intent.EXTRA_TEXT);
        ClipData clips=intent.getClipData();
        if((text==null||text.length()==0)&&clips!=null&&clips.getItemCount()>0){
            ClipData.Item item=clips.getItemAt(0);
            text=item.getText();
            Uri uri=item.getUri();
            if(text==null&&uri!=null&&("https".equals(uri.getScheme())||"geo".equals(uri.getScheme())))text=uri.toString();
        }
        if(text==null){
            String html=intent.getStringExtra(Intent.EXTRA_HTML_TEXT);
            if(html!=null&&html.length()<=6000)text=android.text.Html.fromHtml(html,android.text.Html.FROM_HTML_MODE_COMPACT);
        }
        if(text!=null&&text.length()<=6000)share=text.toString().trim();
        intent.setAction(Intent.ACTION_MAIN);
    }
    final java.util.concurrent.atomic.AtomicReference<String> cardTrip=new java.util.concurrent.atomic.AtomicReference<>();
    final java.util.concurrent.atomic.AtomicReference<String> checkInTrip=new java.util.concurrent.atomic.AtomicReference<>();
    final java.util.concurrent.atomic.AtomicBoolean mapShortcut=new java.util.concurrent.atomic.AtomicBoolean();
    void acceptNavigation(Intent intent){
        if(intent==null)return;
        if("dev.wayline.CHARGER_MAP".equals(intent.getAction())){
            mapShortcut.set(true);intent.setAction(Intent.ACTION_MAIN);
        }
        if(intent.hasExtra("checkIn")){
            cardTrip.set(null);
            checkInTrip.set(intent.getStringExtra("checkIn"));intent.removeExtra("checkIn");return;
        }
        if(!intent.hasExtra("chargers"))return;
        checkInTrip.set(null);
        cardTrip.set(intent.getStringExtra("chargers"));intent.removeExtra("chargers");
    }
    @Override protected void onNewIntent(Intent intent){
        super.onNewIntent(intent);setIntent(intent);acceptShare(intent);acceptNavigation(intent);
        web.evaluateJavascript("if(typeof sync==='function'){sync();if(typeof openMapShortcut==='function')openMapShortcut();if(typeof checkShared==='function')checkShared()}",null);
    }
    class Phone {
        @JavascriptInterface public void voicePlace(){ui.post(Main.this::askForDestination);}
        @JavascriptInterface public void nbtLink(){
            ui.post(()->{if(resumed&&!isFinishing())startActivity(new Intent(Main.this,NbtScreen.class));});
        }
        @JavascriptInterface public void nbtTrip(){
            ui.post(()->{if(resumed&&!isFinishing())startActivity(NbtScreen.phoneTrip(Main.this));});
        }
        @JavascriptInterface public void nbtMaps(){
            ui.post(()->{if(resumed&&!isFinishing())startActivity(new Intent(Main.this,OfflineMaps.class));});
        }
        @JavascriptInterface public boolean carPaired(){return NbtLink.paired(Main.this);}
        @JavascriptInterface public boolean carReadings(){return HeadUnitFeed.enabled(Main.this);}
        @JavascriptInterface public boolean sendsTrips(){return NbtLink.enabled(Main.this);}
        @JavascriptInterface public String phoneMap(){
            int date=AutoPack.date(Main.this);
            return date>0?AutoPack.region(Main.this).name+" · "+MapRegion.date(date):"UK overview";
        }
        @JavascriptInterface public String nbtStatus(){
            return NbtLink.enabled(Main.this)?"Automatic trip transfer":NbtLink.paired(Main.this)?"Paired · manual transfer":"Pair or export a route";
        }
        @JavascriptInterface public String shared(){return share;}
        @JavascriptInterface public boolean clearShare(String expected){
            synchronized(Main.this){
                if(!share.equals(expected))return false;
                share="";
                return true;
            }
        }
        @JavascriptInterface public void importPlace(String value,int ticket){
            if(!share.equals(value)||value.isEmpty())return;
            new Thread(()->{
                String result="";
                try{result=SharedPlace.parse(value,true);}
                catch(Exception ignored){}
                if(share.equals(value))emit("shared",new JSONArray().put(ticket).put(result));
            }).start();
        }
        @JavascriptInterface public String learnedEfficiency(String profile){
            SharedPreferences history=getSharedPreferences(TrimHistory.FILE,MODE_PRIVATE);
            Trim saved=TrimHistory.load(history,Trim.profileKey(profile),3.7,null);
            JSONArray result=new JSONArray().put((Object)(saved.learnedMiles>0?saved.baseline:0)).put((Object)saved.learnedMiles)
                .put(saved.bands()).put(saved.learnedAt).put(saved.partialCoverage);
            try{
                AirProfile air=AirProfile.load(history.getString("air-v1:"+Trim.profileKey(profile),null));
                result.put(air.view(Double.NaN,Double.NaN,null));
            }catch(JSONException ignored){}
            return result.toString();
        }
        @JavascriptInterface public String chargeHistory(){
            Drive drive=Drive.active;
            return drive==null || drive.log==null?"[]":drive.log.chartHistory;
        }
        @JavascriptInterface public String logs(){return getSharedPreferences("logbook",MODE_PRIVATE).getString("trips","[]");}
        @JavascriptInterface public void clearLogs(){
            ui.post(()->{
                getSharedPreferences("logbook",MODE_PRIVATE).edit().clear().apply();
                if(Drive.active!=null && Drive.active.log!=null){
                    Drive.active.log.enabled=false;Drive.active.lastCheckpoint="";Drive.active.checkpoint();
                }
                emit("cleared","");
            });
        }
        @JavascriptInterface public String stats(double lat,double lon,int minutes){
            try{
                Logbook book=new Logbook(getSharedPreferences("logbook",MODE_PRIVATE),false);
                return book.stats(new Road.Point(lon,lat).coords(),System.currentTimeMillis()+60000L*minutes).toString();
            }catch(Exception ignored){return "{}";}
        }
        @JavascriptInterface public void rateStop(String id,boolean worked){
            ui.post(()->{
                Drive d=Drive.active;
                if(d==null || !d.waitingAtCharger || d.nextStop()==null || !d.nextStop().coords().equals(id)
                   || d.log==null || !d.log.enabled)return;
                d.log.outcome(id,worked);emit("rated",worked?"Charging worked":"Charging failed");
            });
        }
        @JavascriptInterface public void searchAt(double lat,double lon,String category){
            if(!(lat>=-90&&lat<=90&&lon>=-180&&lon<=180)||!category.matches("toilets|food|water"))return;
            ui.post(()->open("https://www.google.com/maps/search/?api=1&query="+category+"+near+"+lat+"%2C"+lon));
        }
        @JavascriptInterface public void amenities(double lat,double lon,int request){
            if(!(lat>=-90&&lat<=90&&lon>=-180&&lon<=180))return;
            new Thread(()->{
                try{
                    String query="[out:json][timeout:12];nwr(around:400,"+lat+","+lon+")[amenity~\"^(toilets|cafe|fast_food|restaurant|drinking_water|pharmacy)$\"];out center 35;";
                    JSONArray items=Network.request("https://overpass-api.de/api/interpreter", "data="+URLEncoder.encode(query,"UTF-8")).getJSONArray("elements");
                    JSONArray nearby=new JSONArray();
                    for(int i=0;i<items.length();i++){
                        JSONObject item=items.getJSONObject(i),tags=item.getJSONObject("tags");
                        if("private".equals(tags.optString("access"))||"no".equals(tags.optString("access")))continue;
                        JSONObject centre=item.has("center")?item.getJSONObject("center"):item;
                        double distance=new Road.Point(lon,lat).distance(new Road.Point(centre.getDouble("lon"),centre.getDouble("lat")));
                        if(distance<=.25)nearby.put(new JSONObject().put("type",tags.optString("amenity")).put("name",tags.optString("name")).put("m",Math.round(distance*Road.METRES)));
                    }
                    emit("facilities",new JSONObject().put("id",request).put("items",nearby));
                }catch(Exception e){emit("facilityError",request);}
            }).start();
        }

        @JavascriptInterface public String state(){return Drive.updates.since(0);}
        @JavascriptInterface public String stateSince(long seen){return Drive.updates.since(seen);}
        @JavascriptInterface public boolean fromCheckIn(String trip){return trip.equals(checkInTrip.getAndSet(null));}
        @JavascriptInterface public boolean fromCard(String trip){return trip.equals(cardTrip.getAndSet(null));}
        @JavascriptInterface public boolean takeMapShortcut(){return mapShortcut.getAndSet(false);}
        @JavascriptInterface public void recalculate(String trip,int version,String token){
            ui.post(()->{if(Drive.active!=null)Drive.active.recalculate(trip,version,token);});
        }
        @JavascriptInterface public void replaceCharger(String trip,int version,String id,String replace,int index,String token){
            ui.post(()->{if(Drive.active!=null)Drive.active.planStop(trip,version,id,false,token,replace,index);});
        }
        @JavascriptInterface public void searchFarther(String trip,int version,boolean enabled){
            ui.post(()->{if(Drive.active!=null)Drive.active.searchFarther(trip,version,enabled);});
        }
        @JavascriptInterface public void nextAtSpeed(String trip,int version,String id,String replace,String token,int mph){
            ui.post(()->{if(Drive.active!=null)Drive.active.planStop(trip,version,id,false,token,replace,-1,mph);});
        }
        @JavascriptInterface public void nextCharger(String trip,int version,String id,String replace,String token){
            ui.post(()->{if(Drive.active!=null)Drive.active.planStop(trip,version,id,false,token,replace,-1);});
        }
        @JavascriptInterface public void planStop(String trip,int version,String id,boolean remove,String token){
            ui.post(()->{if(Drive.active!=null)Drive.active.planStop(trip,version,id,remove,token);});
        }
        @JavascriptInterface public void cancelEdit(String token){
            ui.post(()->{if(Drive.active!=null){Drive.active.cancelEdit(token);Drive.active.publish();}});
        }
        @JavascriptInterface public void updateMaps(String trip,int version){
            ui.post(()->{
                Drive d=Drive.active;
                if(d!=null && d.mapsPending && !d.editing && !d.reviewing && d.canEdit(trip,version)){
                    try{
                        JSONObject s=new JSONObject(Drive.snapshot);
                        JSONObject plan=s.getJSONObject("plan");
                        if(s.getBoolean("valid") && plan.getBoolean("possible") &&
                            (plan.getBoolean("active") || plan.getJSONArray("rows").length()==0)){
                            open(d.mapsUrl());return;
                        }
                    }catch(Exception ignored){}
                }
                Toast.makeText(Main.this,"Check the latest plan before sending it to Maps.",Toast.LENGTH_LONG).show();
            });
        }
        @JavascriptInterface public void search(String q){ui.post(()->{int id=++searchId;new Thread(()->find(q.trim(),id,false)).start();});}
        @JavascriptInterface public void mapSearch(String q){ui.post(()->{
            int id=++areaSearchId;
            if(!q.trim().isEmpty())new Thread(()->find(q.trim(),id,true)).start();
        });}
        @JavascriptInterface public long directoryTime(String network){
            String key="IONITY".equals(network)?"ion":"Electra".equalsIgnoreCase(network)?"electra":"";
            return key.isEmpty()?0:getSharedPreferences("operators",MODE_PRIVATE).getLong(key+"At",0);
        }
        @JavascriptInterface public void mapDirectory(){new Thread(Main.this::loadMapSites).start();}
        @JavascriptInterface public void cardDisplay(String value){
            ui.post(()->{
                Drive d=Drive.active;
                if(d==null)return;
                try{d.configureCard(new JSONObject(value));d.publish();}catch(JSONException ignored){}
            });
        }
        @JavascriptInterface public boolean canFloat(){return Settings.canDrawOverlays(Main.this);}
        @JavascriptInterface public void floating(boolean active){ui.post(()->{if(Drive.active!=null)Drive.active.setFloating(active);});}
        @JavascriptInterface public int projection(){
            return AutoService.visible!=null?3:connection;
        }
        @JavascriptInterface public boolean backgroundRestricted(){
            return Build.VERSION.SDK_INT>=28 && getSystemService(ActivityManager.class).isBackgroundRestricted();
        }
        @JavascriptInterface public void settings(String page){ui.post(()->{
            try{
                if("overlay".equals(page))startActivity(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION,Uri.parse("package:"+getPackageName())));
                else if("bluetooth".equals(page))startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS));
                else if("location".equals(page))startActivity(new Intent(Settings.ACTION_LOCATION_SOURCE_SETTINGS));
                else startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,Uri.parse("package:"+getPackageName())));
            }catch(RuntimeException e){emit("scanError","Open settings on your phone.");}
        });}
        @JavascriptInterface public void projectedProfile(String prefs){AutoProfile.save(Main.this,prefs);}
        @JavascriptInterface public String huStatus(){return HeadUnitFeed.status(Main.this);}
        @JavascriptInterface public String huDashboard(){
            HuReading h=HeadUnitFeed.current();
            long now=android.os.SystemClock.elapsedRealtime();
            if(!HeadUnitFeed.enabled(Main.this)||!HeadUnitFeed.usable(Main.this,h,now))return "";
            try{
                JSONObject reading=new JSONObject().put("soc",h.soc);
                if(Double.isFinite(h.rangeKm))reading.put("rangeKm",h.rangeKm);
                if(Double.isFinite(h.outside))reading.put("outside",h.outside);
                return reading.toString();
            }catch(JSONException e){return "";}
        }
        @JavascriptInterface public boolean hasTrafficKey(){return TrafficKey.saved(Main.this);}
        @JavascriptInterface public String trafficUsage(){
            try{return trafficMeter.status().toString();}catch(JSONException e){return "null";}
        }
        @JavascriptInterface public void trafficKey(String action,String input,String id){
            new Thread(()->{
                String message;
                boolean success=false;
                try{
                    if("test".equals(action)){
                        String token=input.trim().isEmpty()?TrafficKey.read(Main.this):input.trim();
                        try{
                            // Fixed central London area, independent of location permission and GPS.
                            Traffic.incidents("-0.1400,51.5000,-0.1200,51.5100",token,trafficMeter);
                            message="Connected to TomTom. Live traffic incidents are available.";
                            success=true;
                        }catch(Exception e){message=Traffic.problem(e);}
                    }else if("save".equals(action)){
                        TrafficKey.write(Main.this,input);
                        success=true;message="Key saved on this phone.";
                    }else if("remove".equals(action)){
                        TrafficKey.clear(Main.this);
                        success=true;message="Saved key removed.";
                    }else return;
                }catch(Exception e){
                    message="test".equals(action)?"Cannot read the saved key. Remove it and enter it again.":
                        "save".equals(action)?"Could not save the key. Try again or use it for one trip.":"Could not remove the key. Try again.";
                }
                try{
                    emit("trafficKey",new JSONObject().put("id",id).put("ok",success).put("message",message));
                }catch(JSONException ignored){}
            }).start();
        }
        @JavascriptInterface public String resumeTrip(){
            if(Drive.active!=null || !share.isEmpty() || mapShortcut.get())return "";
            try{
                JSONObject data=TripResume.read(TripResume.store(Main.this).getString("trip",null),System.currentTimeMillis());
                if(data==null){TripResume.clear(Main.this);return "";}
                begin(data.toString());
                return data.getString("tripId");
            }catch(Exception invalid){TripResume.clear(Main.this);return "";}
        }
        @JavascriptInterface public void begin(String input){
            final String data;
            try{
                JSONObject trip=new JSONObject(input);
                trip.remove("soc");trip.remove("adapter");trip.remove("transport");
                if(trip.optBoolean("useSavedKey") && trip.optString("key","").trim().isEmpty())
                    trip.put("key",TrafficKey.read(Main.this));
                data=trip.toString();
            }catch(Exception e){
                emit("error","Cannot read the saved TomTom key. Open Settings → Traffic & data to replace or remove it.");
                return;
            }
            ui.post(()->{
                try{
                    JSONObject ob=new JSONObject(data);
                    ArrayList<String> p=new ArrayList<>(Arrays.asList(Manifest.permission.ACCESS_COARSE_LOCATION,Manifest.permission.ACCESS_FINE_LOCATION));
                    if(Build.VERSION.SDK_INT>=33)p.add(Manifest.permission.POST_NOTIFICATIONS);
                    permission(new LinkedHashSet<>(p).toArray(new String[0]),"error",()->{
                        startForegroundService(new Intent(Main.this,Drive.class).putExtra("trip",data));
                        emit("started",ob.optString("tripId",""));
                    });
                }catch(Exception e){emit("error","Could not start trip");}
            });
        }
        @JavascriptInterface public void setChargeTarget(String key,int percent){
            ui.post(()->{if(Drive.active!=null)Drive.active.setChargeTarget(key,percent);});
        }
        @JavascriptInterface public void adjust(double capacity,double eff,double soc,double reserve,String reserveUnit,double reserveAmount,double destinationPct,double maxChargeKw,double soh,int targetMph,int preferredTarget){
            ui.post(()->{if(Drive.active!=null)Drive.active.adjust(capacity,eff,soc,reserve,reserveUnit,reserveAmount,destinationPct,maxChargeKw,soh,targetMph,preferredTarget);});
        }
        @JavascriptInterface public void end(){ui.post(()->{
            if(Drive.active!=null)Drive.active.finishTrip();
            else TripResume.clear(Main.this);
        });}
        @JavascriptInterface public void skip(double lat,double lon){
            ui.post(()->{if(Drive.active!=null)Drive.active.skip(lat,lon);});
        }
        @JavascriptInterface public void restore(){ui.post(()->{if(Drive.active!=null)Drive.active.skip(Double.NaN,0);});}
        @JavascriptInterface public void retry(){ui.post(()->{if(Drive.active!=null)Drive.active.retry();});}
        @JavascriptInterface public void via(double lat,double lon,boolean cancel){
            ui.post(()->{if(Drive.active!=null)Drive.active.via(lat,lon,cancel);});
        }
        @JavascriptInterface public void mute(boolean muted){ui.post(()->{if(Drive.active!=null)Drive.active.mute(muted);});}
        @JavascriptInterface public void display(boolean night,boolean drive){
            ui.post(()->{
                darkBars();
                tripDisplay=drive;web.setKeepScreenOn(drive);
            });
        }
        @JavascriptInterface public void previewCrossing(String trip,int request,String booking){
            ui.post(()->{
                try{
                    JSONObject data=Drive.active==null?new JSONObject():Drive.active.previewCrossing(trip,new JSONObject(booking));
                    emit("crossingPreview",data.put("request",request));
                }catch(Exception e){emit("crossingPreview","{\"request\":"+request+"}");}
            });
        }
        @JavascriptInterface public void editPlan(String action,String site){
            ui.post(()->{if(Drive.active!=null)Drive.active.editPlan(action,site);});
        }
        @JavascriptInterface public void resetTrim(){
            ui.post(()->{if(Drive.active!=null){
                Drive.active.resetTrim();Drive.active.publish();
            }});
        }
        @JavascriptInterface public void returnMaps(String trip){
            ui.post(()->{
                Drive drive=Drive.active;
                if(drive==null || drive.closed || !drive.tripId.equals(trip) || !drive.external || drive.mapsPending || drive.reviewing){
                    Toast.makeText(Main.this,"Check the current trip before returning to Maps.",Toast.LENGTH_SHORT).show();
                    return;
                }
                try{
                    Intent launcher=getPackageManager().getLaunchIntentForPackage("com.google.android.apps.maps");
                    if(launcher==null)throw new ActivityNotFoundException();
                    startActivity(launcher.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                }catch(RuntimeException e){
                    Toast.makeText(Main.this,"Unable to resume Google Maps. Use Trip to resend the route.",Toast.LENGTH_LONG).show();
                    return;
                }
                // Keep the route already running in Maps. Recreate the window
                // independently of the route handoff and any previous dismissal.
                launchingMaps=drive;
                drive.prepareMapsWindow();
                if(!Settings.canDrawOverlays(Main.this))
                    Toast.makeText(Main.this,"Allow Display over other apps for Wayline to show the overlay.",Toast.LENGTH_LONG).show();
                else if(!drive.overlay.enabled)
                    Toast.makeText(Main.this,"Overlay is off. In Wayline, open Trip and tap Show floating card.",Toast.LENGTH_LONG).show();
            });
        }
        @JavascriptInterface public void teslaDetails(String site){
            String url=TeslaAccess.link(site);
            if(!url.isEmpty())ui.post(()->open(url));
        }
        // A place search lets the user inspect photos without starting guidance.
        @JavascriptInterface public void viewCharger(String name,double lat,double lon){
            if(name==null || name.trim().isEmpty() || name.length()>240 ||
                !(Math.abs(lat)<=90 && Math.abs(lon)<=180))return;
            String query=Uri.encode(name.trim()+" near "+lat+","+lon);
            ui.post(()->open("https://www.google.com/maps/search/?api=1&query="+query));
        }
        @JavascriptInterface public void viewSite(double lat,double lon){
            ui.post(()->open("https://www.google.com/maps/search/?api=1&query="+lat+"%2C"+lon));
        }
        @JavascriptInterface public void directions(String trip,int version){
            ui.post(()->{
                Drive d=Drive.active;
                if(d==null||!d.directionsOnly(trip,version)){
                    Toast.makeText(Main.this,"Review the updated trip before starting.",Toast.LENGTH_SHORT).show();return;
                }
                if(d.google)open(d.mapsUrl());
            });
        }
        @JavascriptInterface public void depart(String trip,int version){
            ui.post(()->{
                Drive d=Drive.active;
                if(d==null || !d.depart(trip,version)){
                    Toast.makeText(Main.this,"Route updated. Review the plan again.",Toast.LENGTH_SHORT).show();
                    return;
                }
                if(d.google)open(d.mapsUrl());
            });
        }
        @JavascriptInterface public void viaMaps(){
            ui.post(()->{
                Drive drive=Drive.active;
                if(drive==null || drive.reviewing)return;
                open(drive.mapsUrl());
            });
        }
        @JavascriptInterface public void navigate(double lat,double lon){
            ui.post(()->open(MapsRequest.single(lat,lon)));
        }
        @JavascriptInterface public void nearby(){ui.post(()->open("https://www.google.com/maps/search/?api=1&query=CCS+charging+station"));}
        @JavascriptInterface public void fixMap(){ui.post(()->open("https://www.openstreetmap.org/fixthemap"));}
        @JavascriptInterface public void credits(){ui.post(()->open("https://www.openstreetmap.org/copyright"));}
    }
    @Override public void onBackPressed(){web.evaluateJavascript("back()",s->{if(!"true".equals(s))moveTaskToBack(true);});}
    @Override public void onDestroy(){
        if(carState!=null)carState.removeObserver(carObserver);
        ui.removeCallbacksAndMessages(null);web.destroy();super.onDestroy();}
}
