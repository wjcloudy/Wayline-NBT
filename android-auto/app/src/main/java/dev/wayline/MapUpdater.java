package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.StatFs;
import java.io.*;
import java.security.*;
import java.util.*;
import java.util.concurrent.CancellationException;

/** Local, explicit map jobs share the link's single transfer gate. The
 * Internet source is never routed through the car's Manager connection. */
final class MapUpdater {
    private static volatile NbtStorage snapshot;
    private static volatile long checkedAt;
    private static volatile boolean active,stopping;
    private static volatile String message="";
    private static volatile int percent=-1;
    private static volatile int completed;
    private static String stage="";
    private static boolean phoneDone;
    private static volatile boolean failed;
    static boolean failed(){return failed;}

    static SharedPreferences prefs(Context c){return c.getSharedPreferences("offline-maps",Context.MODE_PRIVATE);}
    static int cap(Context c){
        int n=prefs(c).getInt("max-mib",1536);
        for(int v:NbtStorage.CAPS)if(n==v)return v;
        return 1536;
    }
    static File dir(Context c){return new File(c.getNoBackupFilesDir(),"map-staging");}
    static boolean active(){return active;}
    static int percent(){return percent;}
    static String status(){return message;}
    static void cancel(){if(active){stopping=true;message="Stopping safely…";}}
    static void check(){if(stopping)throw new CancellationException();}
    static void disconnected(){snapshot=null;checkedAt=0;message="";failed=false;}
    static NbtStorage last(){return snapshot;}
    static long checked(){return checkedAt;}
    static NbtStorage remember(NbtStorage state){
        checkedAt=System.currentTimeMillis();snapshot=state;return state;
    }
    static NbtStorage inspect(Context c)throws Exception{
        snapshot=null;
        return remember(NbtLink.connect(c).storage());
    }
    private static PublicKey key(Context c)throws Exception{
        return MapCatalogue.key(c.getResources().openRawResource(R.raw.map_key));
    }
    static MapCatalogue load(Context c)throws Exception{
        PublicKey key=key(c);
        MapCatalogue pinned=new MapCatalogue(MapCatalogue.small(
            c.getResources().openRawResource(R.raw.map_catalogue)),key);
        String saved=prefs(c).getString("catalogue","");
        if(saved.isEmpty())return pinned;
        MapCatalogue cached=new MapCatalogue(saved,key);
        if(cached.serial<pinned.serial)return pinned;
        cached.checkUpgrade(pinned);
        return cached;
    }
    static MapCatalogue refresh(Context c,MapDownload.Fetch source)throws Exception{
        MapCatalogue current=load(c);
        MapCatalogue remote=new MapCatalogue(MapDownload.catalogue(source),key(c));
        remote.checkUpgrade(current);
        if(remote.serial>current.serial&&!prefs(c).edit().putString("catalogue",remote.text).commit())
            throw new IOException("Catalogue storage unavailable");
        return remote;
    }
    interface Job {String run()throws Exception;}
    static void task(String heading,Job work){
        if(NbtLink.busy())return;
        NbtLink.task(null,()->{
            stopping=false;completed=0;phoneDone=false;failed=false;progress(heading);active=true;
            try{message=work.run();}
            catch(Exception failure){
                failed=true;
                String explain;
                if(failure instanceof CancellationException)explain="Stopped.";
                else if(failure instanceof NbtStorage.Limit)explain=failure.getMessage();
                else if(failure instanceof NbtProtocol.Problem)explain=NbtLink.explain(failure);
                else if(failure instanceof MapDownload.Access)
                    explain="GitHub can’t supply this map right now. Try later or choose saved files from Drive.";
                else if(failure instanceof MapDownload.Integrity||failure instanceof SignatureException||
                        failure instanceof NbtPack.Invalid)
                    explain="Map verification failed. Get a fresh copy before retrying.";
                else if(stage.startsWith("iDrive"))explain=NbtLink.explain(failure);
                else if(stage.equals("Catalogue")||stage.equals("Download"))
                    explain="Unable to check the signed download. Check Internet access or use a saved pack.";
                else explain="Check the selected files and available phone storage.";
                message=(phoneDone?"Phone map ready. ":"")+explain+
                    (completed>0?" "+completed+(completed==1?" file saved on iDrive.":" files saved on iDrive.")+" Retry the same area to finish.":
                    phoneDone?" Reconnect to the car and tap Send to iDrive.":"");
            }finally{active=false;percent=-1;stopping=false;}
        });
    }
    static void progress(String text){stage=text;message=text;percent=-1;}
    static void progress(String file,long n,long total){
        check();percent=(int)Math.min(100,n*100/Math.max(1,total));
        message=file+" · "+percent+"%";
    }
    static void disk(Context app){
        task("iDrive storage",()->inspect(app).summary());
    }
    static void removeRoads(Context app,long expected){
        task("iDrive storage",()->{
            NbtProtocol client=NbtLink.connect(app);
            if(expected<=0||client.storage().bytes("uk.wlg")!=expected)
                throw new NbtStorage.Limit("Files changed. Check iDrive storage and try again.");
            check();snapshot=null;
            client.removeMap("uk.wlg");
            NbtStorage now=remember(client.storage());
            if(now.files.containsKey("uk.wlg"))throw new NbtStorage.Limit("Check the routing file in Manager.");
            return "Offline routing file removed. "+now.summary();
        });
    }
    static NbtStorage transfer(Context app,int cap,Runnable guard,NbtPack... packs)throws Exception{
        guard.run();snapshot=null;
        NbtProtocol client=NbtLink.connect(app);
        return NbtStorage.send(new NbtStorage.Target(){
            public NbtStorage inspect()throws Exception{guard.run();return remember(client.storage());}
            public void write(NbtPack.Part part)throws Exception{
                guard.run();snapshot=null;
                client.put(part.name,part);
                if(active)++completed;
            }
        },cap,packs);
    }
    // Only private, generated files are eligible. Never remove the installed
    // Android map, manually imported files or an iDrive file on a cache trim.
    static long retained(Context c){
        File[] contents=dir(c).listFiles();long n=0;
        if(contents!=null)for(File f:contents)if(staged(f))n+=f.length();
        return n;
    }
    private static boolean staged(File f){return f.isFile()&&f.getName().matches("(?:[0-9a-f]{64}\\.(verified|part)|pick-[01]\\.part)");}
    static void trim(Context c,MapCatalogue.Edition keep,boolean roads)throws IOException{
        File[] contents=dir(c).listFiles();
        if(contents==null)return;
        for(File f:contents)if(staged(f)){
            if(keep!=null&&(f.equals(MapDownload.target(dir(c),keep.zip))||
                roads&&f.equals(MapDownload.target(dir(c),keep.roads))))continue;
            if(!f.delete())throw new IOException("Cannot trim downloads");
        }
    }
    static void clearDownloads(Context app){
        task("Downloads",()->{trim(app,null,false);return "Phone downloads cleared. Installed maps kept.";});
    }
    static boolean downloaded(Context c,MapCatalogue.Edition e,boolean roads){
        return e!=null&&MapDownload.present(dir(c),e.zip)&&(!roads||MapDownload.present(dir(c),e.roads));
    }
    static void pickup(Context app,NbtPack.Source... input){
        task("Checking files",()->MapPickup.stage(app,input));
    }
    static void checkList(Context app){
        task("Catalogue",()->{
            MapCatalogue latest=refresh(app,new MapDownload.GitHub());
            return "Map list checked. "+latest.available.size()+" areas available.";
        });
    }
    static void update(Context app,MapCatalogue.Edition shown,boolean graph,boolean car,boolean offline){
        int cap=cap(app);
        task(offline?"Saved files":"Catalogue",()->{
            MapDownload.Fetch source=offline?(path,accept)->{throw new FileNotFoundException();}:new MapDownload.GitHub();
            return install(app,shown,graph,car,offline,cap,source);
        });
    }
    static String install(Context c,MapCatalogue.Edition shown,boolean graph,boolean car,
                          boolean offline,int cap,MapDownload.Fetch source)throws Exception{
        check();
        MapCatalogue catalogue=offline?load(c):refresh(c,source);
        MapCatalogue.Edition e=catalogue.available.get(shown.area.code);
        if(e==null)throw new NbtStorage.Limit("This region is unavailable. Choose a listed region.");
        if(!e.zip.sha.equals(shown.zip.sha)||graph&&!e.roads.sha.equals(shown.roads.sha)){
            // Never silently enlarge the data allowance displayed by the UI.
            if(offline||e.size(graph)>shown.size(graph)+8*NbtStorage.MIB)
                throw new NbtStorage.Limit("New edition. Review the size and tap Update again.");
        }
        if(offline&&!downloaded(c,e,graph))throw new NbtStorage.Limit("Download the selected files first.");
        if(car&&(!NbtLink.paired(c)||e.disk(graph)>cap*NbtStorage.MIB))
            throw new NbtStorage.Limit("Check pairing and the iDrive cap. Try leaving offline roads off.");
        // A saved copy can go straight to the car. Never replace the phone’s
        // active region, or require space for a phone install, on that path.
        boolean phone=!(car&&offline);
        if(phone&&AutoPack.region(c)==e.area&&AutoPack.date(c)>e.date)
            throw new NbtStorage.Limit("A newer map is already installed on this phone.");
        progress("Phone storage");
        File folder=dir(c);
        if(!folder.isDirectory()&&!folder.mkdirs())throw new IOException("Cannot create download folder");
        boolean installed=AutoPack.matches(c,e);
        long required=32*NbtStorage.MIB+(!phone||installed?0:e.disk(false))+
            (MapDownload.present(folder,e.zip)?0:e.zip.size)+
            (!graph||MapDownload.present(folder,e.roads)?0:e.roads.size);
        if(new StatFs(folder.getPath()).getAvailableBytes()<required)
            throw new NbtStorage.Limit("Phone needs "+NbtStorage.format(required)+" free. Clear old downloads or select a smaller pack.");
        progress("Download");
        File map=MapDownload.fetch(source,folder,e.zip,e.area.name,MapUpdater::progress);
        check();
        File roads=graph?MapDownload.fetch(source,folder,e.roads,"offline roads",MapUpdater::progress):null;
        progress("Checking files");
        NbtPack.Progress notice=(file,n,total)->progress(stage+" · "+file,n,total);
        NbtPack tiles=new NbtPack(()->new FileInputStream(map),notice);
        NbtPack network=roads==null?null:new NbtPack(()->new FileInputStream(roads),notice);
        e.validate(tiles,network);check();
        if(phone&&!installed){
            progress("Installing on phone");
            AutoPack.install(c,tiles,e);
        }
        trim(c,e,true);
        if(!car)return e.label()+" · "+(installed?"Phone up to date.":"Installed on phone.")+
            (graph?" Routing file saved for iDrive.":"");
        phoneDone=phone;
        progress("iDrive transfer");
        transfer(c,cap,()->{
            check();
            if(!NbtLink.paired(c))throw new CancellationException();
        },tiles,network);
        completed=0;
        String summary=e.label()+(graph?" with routing":" · map only");
        NbtLink.prefs(c).edit().putString("map-sent",summary).apply();
        return (phone?"Phone updated. ":"")+e.label()+" sent to iDrive. Check Wayline → Settings → Map files after 15 seconds.";
    }
}
