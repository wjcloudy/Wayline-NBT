package dev.wayline;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.os.*;
import android.text.InputType;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.text.DateFormat;
import java.util.*;
import static dev.wayline.NbtStorage.format;

/** Phone-only, parked setup. Opening this screen reads local state only. */
public final class OfflineMaps extends PhonePage {
    private static final int ZIP=831,ROADS=832,PICK=833,LEGACY_PHONE=834,LEGACY_CAR=835;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final ArrayList<View> controls=new ArrayList<>();
    private MapCatalogue list;
    private SharedPreferences options;
    private String selected,export="";
    private Context app;
    private Switch roads,offlineRoads;
    private Button region,limit,primary,combined,saved,stop,remove,saveZip,saveRoads,access,clear;
    private Button pair,local,check,legacySend,downloadButton,capQuick;
    private TextView info,status,space,installed,files,estimate,carState,readyTitle,readyInfo,summary;
    private ProgressBar bar,usage;
    private LinearLayout ready,disk,online,tools,job,source;
    private Button changeFiles;
    private boolean wasBusy,showDownload,expanded,legacy,binding;
    private long stored;
    private final Runnable refresh=new Runnable(){
        public void run(){
            boolean busy=NbtLink.busy();
            if(wasBusy&&!busy)reload();
            else if(MapUpdater.active()||busy||busy!=wasBusy)draw();
            wasBusy=busy;
            ui.postDelayed(this,400);
        }
    };
    private Button button(LinearLayout parent,String text,boolean hot,Runnable work){
        Button b=action(parent,text,hot,work);
        controls.add(b);return b;
    }
    private Switch networkSwitch(LinearLayout parent,String name){
        Switch v=toggle(parent,name);controls.add(v);
        v.setOnCheckedChangeListener((b,value)->{
            if(binding)return;
            options.edit().putBoolean("graph",value).apply();draw();
        });
        return v;
    }
    private ProgressBar meter(LinearLayout parent){
        ProgressBar p=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        p.setMax(100);p.setProgressTintList(android.content.res.ColorStateList.valueOf(BLUE));add(parent,p,8);return p;
    }
    @Override public void onCreate(Bundle savedState){
        super.onCreate(savedState);
        app=getApplicationContext();options=MapUpdater.prefs(app);
        if(savedState!=null){
            export=savedState.getString("export","");
            showDownload=savedState.getBoolean("download");expanded=savedState.getBoolean("tools");
            legacy=savedState.getBoolean("legacy");
        }else showDownload=MapAccess.configured(app);
        page("Offline maps",getIntent().getBooleanExtra("fromCar",false)?"Car link":"Wayline",PhoneGlass.Kind.NAVY);
        installed=statusLine(PHONE,WHITE);
        carState=statusLine(CAR,DIM);
        job=card(root);
        status=updates(job);status.setPadding(0,0,0,0);
        bar=meter(job);
        stop=action(job,"Stop transfer",false,MapUpdater::cancel);
        ready=card(root);
        readyTitle=rowTitle(ready,MAP,"Ready to install");
        readyInfo=label(ready,"",15,BLUE);
        offlineRoads=networkSwitch(ready,"Include offline routing for iDrive");
        summary=note(ready,"");
        saved=button(ready,"Send to iDrive",true,()->update(true,true));
        capQuick=button(ready,"Change transfer limit",false,this::limitDialog);
        local=button(ready,"Install on this phone",false,()->update(true,false));
        changeFiles=button(root,"Choose different map files",false,()->pick(PICK));
        source=card(FILES,"Use files from Drive");
        note(source,"Select the ZIP for your area. For offline directions on iDrive, select the matching WLG too. Leave the ZIP closed.");
        button(source,"Choose map files",true,()->pick(PICK));
        note(source,"Wayline checks the files on this phone. Then choose where to install them.");
        pair=button(root,"Pair Wayline with iDrive",false,()->startActivity(NbtScreen.pairing(this)));
        downloadButton=button(root,"Download a map instead",false,()->{
            showDownload=!showDownload;draw();if(showDownload)reveal(online);
        });
        online=card(MAP,"Download from Wayline");
        region=button(online,"Choose an area",false,this::regionDialog);
        info=label(online,"",15,BLUE);
        roads=networkSwitch(online,"Save offline routing for iDrive");
        estimate=note(online,"");
        primary=button(online,"Update this phone",true,()->update(false,false));
        combined=button(online,"Update phone and iDrive",false,()->update(false,true));
        note(online,"A phone update also changes the map in Wayline on Android Auto. The car keeps its own copy. Only one area is active on each device.");
        button(online,"Check for newer maps",false,()->{MapUpdater.checkList(app);started();});
        note(online,"Downloads use GitHub. Private releases need read access. Files from Drive work without a token.");
        access=button(online,"Set up GitHub access",false,this::credentials);
        disk=card(DRIVE,"iDrive storage");
        space=label(disk,"",15,DIM);usage=meter(disk);
        check=button(disk,"Check iDrive storage",false,()->{MapUpdater.disk(app);started();});
        limit=button(disk,"",false,this::limitDialog);
        remove=button(disk,"Remove offline routing from iDrive",false,this::removeRoads);
        note(disk,"This limit counts all Wayline files on iDrive. Lowering it leaves existing files in place. NBT Manager also reserves space for the car.");
        link(FILES,"Saved files and USB","Save a copy, clear downloads or use a single file",()->{
            expanded=!expanded;visible(tools,expanded);if(expanded)reveal(tools);
        });
        tools=card(root);
        files=note(tools,"");
        saveZip=button(tools,"Save phone map as ZIP",false,()->save(false));
        saveRoads=button(tools,"Save routing file for USB",false,()->save(true));
        clear=button(tools,"Clear saved downloads",false,()->confirm("Clear saved downloads?",
            "Installed maps on both devices stay in place. To send these files again, choose them in Drive or download them again.",
            "Clear",()->MapUpdater.clearDownloads(app)));
        note(tools,"For USB, open NBT Manager → Wayline → Files. Import the ZIP and optional uk.wlg for the same area and date.");
        button(tools,"Import a single file on this phone",false,()->explain("Replace phone data?",
            "For a custom ZIP or an individual WLV, WLC or WLX. Only use files you trust. This checks the file format, without comparing it to the signed map list. The iDrive map stays as it is.",
            "Choose file",()->pick(LEGACY_PHONE)));
        legacySend=button(tools,"Send a single file to iDrive",false,()->explain("Replace files on iDrive?",
            "For a custom ZIP or a single WLV, WLC, WLX or WLG. Choose a trusted file matching the car’s map and date. This checks the format and storage limit, without comparing to the signed map list. Park and keep iDrive awake.",
            "Choose file",()->pick(LEGACY_CAR)));
        label(root,"© OpenStreetMap contributors · ODbL 1.0 · Geofabrik\nGB postcodes · OS Code-Point Open · Open Government Licence v3.0",13,DIM,16);
        action(root,"Data sources and licences",false,this::credits);
        reload();
    }
    private void reveal(View v){v.post(()->scroll.smoothScrollTo(0,Math.max(0,v.getTop()-dp(14))));}
    @Override protected void onSaveInstanceState(Bundle out){
        super.onSaveInstanceState(out);out.putString("export",export);out.putBoolean("download",showDownload);
        out.putBoolean("tools",expanded);out.putBoolean("legacy",legacy);
    }
    @Override protected void onResume(){super.onResume();reload();ui.post(refresh);}
    @Override protected void onPause(){ui.removeCallbacks(refresh);super.onPause();}
    private MapCatalogue.Edition edition(){return list==null?null:list.available.get(selected);}
    private void reload(){
        try{list=MapUpdater.load(this);}catch(Exception bad){list=null;}
        selected=options.getString("area",AutoPack.region(app).code);
        if(list!=null&&edition()==null)selected=list.available.keySet().iterator().next();
        stored=MapUpdater.retained(app);
        draw();
    }
    private void started(){started(false);}
    private void started(boolean single){
        legacy=single;wasBusy=true;draw();reveal(job);
    }
    private void draw(){
        boolean busy=NbtLink.busy(),linked=NbtLink.paired(app);
        MapCatalogue.Edition item=edition();
        boolean graph=options.getBoolean("graph",false),cached=MapUpdater.downloaded(app,item,false);
        boolean haveRoads=item!=null&&MapDownload.present(MapUpdater.dir(app),item.roads);
        boolean include=graph&&haveRoads;
        NbtStorage s=linked?MapUpdater.last():null;
        int cap=MapUpdater.cap(app);
        if(MapUpdater.active()||legacy&&busy)getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        for(View v:controls)enabled(v,!busy);
        binding=true;roads.setChecked(graph);offlineRoads.setChecked(include);binding=false;
        text(installed,getString(R.string.maps_phone,AutoPack.status(app)));
        String recent=NbtLink.prefs(app).getString("map-sent","");
        text(carState,!linked?"To send maps, pair Wayline separately from the NBT Manager app. You can choose files now.":
            recent.isEmpty()?"iDrive paired. Check the car’s map date in Wayline → Settings → Map files.":
            "Last sent to iDrive · "+recent);
        visible(pair,!linked);visible(source,!cached);visible(changeFiles,cached);visible(ready,cached);visible(offlineRoads,haveRoads);
        text(downloadButton,showDownload?"Hide download options":"Download a map instead");
        visible(online,showDownload);visible(disk,linked);visible(tools,expanded);
        enabled(region,!busy&&list!=null);enabled(primary,!busy&&item!=null);
        visible(combined,linked);visible(saved,linked);visible(legacySend,linked);
        text(region,item==null?"Map list unavailable":item.area.name+"   ▾");
        visible(capQuick,false);
        if(item!=null){
            text(info,getString(R.string.maps_revision,item.version(),item.area.traffic()));
            long needed=item.disk(graph);
            String description=format(item.size(graph))+" download · "+format(needed)+" on iDrive";
            if(linked&&needed>cap*NbtStorage.MIB)description+="\nOver the iDrive limit. Change the limit below or leave routing off.";
            text(estimate,description);
            enabled(combined,!busy&&needed<=cap*NbtStorage.MIB);
            if(cached){
                text(readyTitle,item.area.name);
                boolean same=AutoPack.matches(this,item);
                text(readyInfo,item.version()+" · "+(same?"Installed on this phone":"Ready to install"));
                String hint=include?"Map, chargers and offline routing":"Map and chargers";
                boolean over=item.disk(include)>cap*NbtStorage.MIB;
                if(linked){
                    hint+="\n"+format(item.disk(include))+" on iDrive";
                    if(over)hint+="\nOver the "+format(cap*NbtStorage.MIB)+" limit. Increase it or leave routing off.";
                    else if(s!=null)try{
                        NbtStorage.Plan p=s.plan(item.files(include),cap);
                        hint+="\nAfter transfer "+format(p.after)+" · temporary space "+format(p.staging);
                    }catch(NbtStorage.Limit limit){hint+="\n"+limit.getMessage();}
                    else hint+=" · Wayline checks space before sending.";
                }else hint+=". Pair in the car to send these files without downloading again.";
                text(summary,hint);
                visible(capQuick,linked&&over);enabled(saved,!busy&&!over);visible(local,!same);
            }
        }else{
            info.setText(R.string.maps_untrusted);
            text(estimate,"");enabled(combined,false);
        }
        boolean working=MapUpdater.active();
        String msg=legacy?NbtLink.status():MapUpdater.status();
        text(status,msg);status.setTextColor(legacy||working?BLUE:MapUpdater.failed()?AMBER:MINT);
        visible(job,!msg.isEmpty()||working);
        visible(stop,working);visible(bar,working);
        bar.setIndeterminate(MapUpdater.percent()<0);if(MapUpdater.percent()>=0)bar.setProgress(MapUpdater.percent());
        text(limit,getString(R.string.maps_limit,format(cap*NbtStorage.MIB)));
        visible(usage,s!=null);visible(remove,s!=null&&s.bytes("uk.wlg")>0);
        if(s!=null){
            text(space,getString(R.string.maps_checked,s.summary(),
                DateFormat.getTimeInstance(DateFormat.SHORT).format(new Date(MapUpdater.checked()))));
            usage.setProgress((int)Math.min(100,s.used*100/s.quota));
        }else text(space,"Connect to the car’s Wi-Fi to check the space available for maps.");
        text(files,getString(R.string.maps_saved,format(stored)));
        visible(saveZip,MapArchive.available(app));visible(clear,stored>0);visible(saveRoads,haveRoads);
        text(access,MapAccess.configured(app)?"Change or remove GitHub access":"Set up GitHub access");
    }
    private void update(boolean offline,boolean car){
        MapCatalogue.Edition item=edition();
        if(item==null||NbtLink.busy()||car&&!NbtLink.paired(app))return;
        boolean graph=offline?offlineRoads.isChecked():roads.isChecked();
        Runnable run=()->{
            if(!NbtLink.busy()){MapUpdater.update(app,item,graph,car,offline);started();}
        };
        String choice=car?(offline?"Send to iDrive":"Update both"):"Install on phone";
        String contents=car&&graph?"Map, chargers and offline routing":"Map and chargers";
        if(car){
            String phone=offline?"The phone map stays as it is.":"This updates the phone map first.";
            String roadsNote=graph?"":" A previous routing file may be incompatible. Choose its matching WLG for offline guidance.";
            explain(choice+"?",item.label()+"\n"+contents+" · "+format(item.disk(graph))+" on iDrive\n\n"+
                phone+" This replaces map files on the car."+roadsNote+
                "\n\nPark, keep iDrive awake and stay on car Wi-Fi. Leave this screen open. If interrupted, resend the same area.",
                choice,run);
        }else if(AutoPack.region(app)!=item.area||AutoPack.date(app)>item.date)
            explain("Change the phone map?",item.label()+" replaces the active map on this phone and in Wayline on Android Auto. The car’s own map stays as it is.",
                choice,run);
        else run.run();
    }
    private void pick(int code){
        Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
        if(code==PICK)i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);
        startActivityForResult(i,code);
    }
    private void regionDialog(){
        if(list==null)return;
        List<MapCatalogue.Edition> areas=new ArrayList<>(list.available.values());
        String[] names=new String[areas.size()];
        for(int i=0;i<names.length;i++){
            MapCatalogue.Edition e=areas.get(i);
            names[i]=e.area.name+"\n"+e.area.traffic()+" · "+format(e.disk(roads.isChecked()));
        }
        new AlertDialog.Builder(this).setTitle("Choose one area").setSingleChoiceItems(names,areas.indexOf(edition()),
            (d,i)->{options.edit().putString("area",areas.get(i).area.code).apply();d.dismiss();reload();})
            .setNegativeButton("Cancel",null).show();
    }
    private void limitDialog(){
        int[] values=NbtStorage.CAPS;String[] names=new String[values.length];int at=0;
        for(int i=0;i<values.length;i++){
            names[i]=format(values[i]*NbtStorage.MIB);
            if(values[i]==MapUpdater.cap(app))at=i;
        }
        new AlertDialog.Builder(this).setTitle("Limit Wayline file usage")
            .setSingleChoiceItems(names,at,(d,i)->{
                options.edit().putInt("max-mib",values[i]).apply();d.dismiss();draw();
            }).setNegativeButton("Cancel",null).show();
    }
    private void credits(){
        StringBuilder text=new StringBuilder();
        for(String name:new String[]{"offline/credits.txt","credits/lato-ofl.txt","credits/apache-2.0.txt"}){
            try(BufferedReader in=new BufferedReader(new InputStreamReader(getAssets().open(name),StandardCharsets.UTF_8))){
                String line;
                while((line=in.readLine())!=null)text.append(line).append('\n');
                text.append('\n');
            }catch(IOException missing){
                text.append("See the accompanying notices for ").append(name).append(".\n\n");
            }
        }
        TextView body=new TextView(this);body.setTextSize(15);
        body.setPadding(dp(20),dp(12),dp(20),dp(16));
        body.setTextIsSelectable(true);body.setText(text.toString());
        ScrollView sheet=new ScrollView(this);sheet.addView(body);
        new AlertDialog.Builder(this).setTitle("Data sources and licences").setView(sheet)
            .setPositiveButton("Close",null).show();
    }
    private void confirm(String title,String body,String yes,Runnable action){
        new AlertDialog.Builder(this).setTitle(title).setMessage(body).setNegativeButton("Cancel",null)
            .setPositiveButton(yes,(d,i)->{action.run();started();}).show();
    }
    private void removeRoads(){
        NbtStorage s=MapUpdater.last();if(s==null)return;long size=s.bytes("uk.wlg");
        confirm("Remove the road network?","Delete uk.wlg ("+format(size)+") from this paired iDrive. You’ll keep map display, chargers and phone routes. Local routing will stop.",
            "Remove",()->MapUpdater.removeRoads(app,size));
    }
    private void credentials(){
        EditText value=new EditText(this);
        value.setHint("Fine-grained token");
        value.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO_EXCLUDE_DESCENDANTS);
        value.setSaveEnabled(false);
        value.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);
        value.setSingleLine();
        AlertDialog.Builder b=new AlertDialog.Builder(this).setTitle("GitHub access")
            .setMessage("Use a token for wjcloudy/Wayline-NBT only, with Contents set to Read-only. It stays encrypted on this phone and is sent only to api.github.com.")
            .setView(value).setNegativeButton("Cancel",null)
            .setPositiveButton("Save",(d,k)->{
                String text=value.getText().toString().trim();value.getText().clear();
                MapUpdater.task("Private access",()->{
                    try{MapAccess.save(app,text);return "Private access saved on this phone.";}
                    catch(Exception error){throw new NbtStorage.Limit("Could not store access. Check your token and Android Keystore.");}
                });started();
            });
        if(MapAccess.configured(app))b.setNeutralButton("Remove",(d,i)->{
            MapUpdater.task("Private access",()->{MapAccess.clear(app);return "Private access removed.";});started();
        });
        AlertDialog dialog=b.create();dialog.getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);dialog.show();
    }
    private void save(boolean network){
        export=network?edition().stem():MapArchive.name(app);
        startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
            .setType(network?"application/octet-stream":"application/zip")
            .putExtra(Intent.EXTRA_TITLE,network?"uk.wlg":export),network?ROADS:ZIP);
    }
    private void importSelection(Intent data){
        List<Uri> inputs=new ArrayList<>();
        ClipData clip=data.getClipData();
        if(clip!=null){
            for(int i=0;i<Math.min(3,clip.getItemCount());i++)inputs.add(clip.getItemAt(i).getUri());
        }else inputs.add(data.getData());
        if(inputs.size()<1||inputs.size()>2||inputs.stream().anyMatch(uri->uri==null||!"content".equals(uri.getScheme()))){
            Toast.makeText(this,"Select one map ZIP and optionally its WLG.",Toast.LENGTH_LONG).show();return;
        }
        NbtPack.Source[] files=new NbtPack.Source[inputs.size()];
        Context context=app;
        for(int i=0;i<files.length;i++){
            Uri uri=inputs.get(i);
            files[i]=()->context.getContentResolver().openInputStream(uri);
        }
        MapUpdater.pickup(app,files);showDownload=false;started();
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(result!=RESULT_OK||data==null)return;
        if(NbtLink.busy()){
            Toast.makeText(this,"Wait for the current transfer, then choose the files again.",Toast.LENGTH_LONG).show();return;
        }
        if(request==PICK){importSelection(data);return;}
        Uri uri=data.getData();
        if(uri==null||!"content".equals(uri.getScheme()))return;
        if(request==ZIP)MapArchive.save(app,uri,export);
        else if(request==ROADS&&edition()!=null&&edition().stem().equals(export))MapArchive.saveRoads(app,uri,edition());
        else if(request==LEGACY_PHONE)NbtLink.localPack(app,uri);
        else if(request==LEGACY_CAR&&NbtLink.paired(app))NbtLink.pack(app,uri);
        else return;
        started(request==LEGACY_PHONE||request==LEGACY_CAR);
    }
}
