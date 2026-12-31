package dev.wayline;

import static org.junit.Assert.*;
import java.io.*;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.concurrent.CancellationException;
import java.util.zip.ZipFile;
import android.app.Application;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.*;
import org.robolectric.shadows.ShadowStatFs;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class UpdateTest {
    private static final long M=NbtStorage.MIB;
    private Application app;
    private MapCatalogue catalogue;
    private File root;
    @Before public void setup()throws Exception{
        MapUpdater.disconnected();
        app=RuntimeEnvironment.getApplication();
        catalogue=MapUpdater.load(app);
        root=MapUpdater.dir(app);
        assertTrue(root.isDirectory()||root.mkdirs());
        for(File dir:new File[]{root,app.getFilesDir()})
            ShadowStatFs.registerStats(dir.getAbsolutePath(),1600000,900000,900000);
    }
    private byte[] raw(String s){return s.getBytes(StandardCharsets.US_ASCII);}
    private String page(int count,long used,long free,int more){
        return "FILES\t"+count+"\t"+used+"\t"+(1536*M)+"\t"+(1024*M)+"\t"+free+"\t"+more+
            "\twlr,wlf,wlv,wlg,wlc,wlx,wlh\n";
    }
    @Test public void actualQuotaAndDiskPeak()throws Exception{
        NbtStorage state=NbtStorage.read(after->after.isEmpty()?
            page(2,900*M,650*M,1)+"route0.wlr\t"+M+"\n":page(2,900*M,600*M,0)+"uk.wlg\t"+899*M+"\n");
        assertEquals(600*M,state.room);assertEquals(899*M,state.maps());
        Map<String,Long> swap=new LinkedHashMap<>();
        swap.put("uk.wlv",700*M);swap.put("uk.wlg",250*M);
        NbtStorage.Plan plan=state.plan(swap,1024);
        assertEquals(Arrays.asList("uk.wlg","uk.wlv"),plan.order);
        assertEquals(951*M,plan.after);assertEquals(250*M,plan.staging);
        assertThrows(NbtStorage.Limit.class,()->state.plan(swap,512));
        // A same-size update fits the quota but still needs a whole temporary file.
        assertThrows(NbtStorage.Limit.class,()->state.plan(Collections.singletonMap("uk.wlg",899*M),1536));
        assertThrows(NbtStorage.Limit.class,()->state.plan(Collections.singletonMap("route0.wlr",M),1536));
        assertThrows(NbtStorage.Limit.class,()->state.plan(Collections.singletonMap("uk.wlg",1024*M+1),1536));
        assertThrows(IOException.class,()->NbtStorage.read(k->page(1,2,10,0)+"uk.wlc\t1\n"));
        assertThrows(IOException.class,()->NbtStorage.read(k->page(2,2,10,1)+"uk.wlc\t1\n"));
        assertThrows(IOException.class,()->NbtStorage.read(k->page(1,2,10,1)));
        assertThrows(IOException.class,()->NbtStorage.read(k->page(1,2,10,0)+"../x\t2\n"));
        assertThrows(IOException.class,()->NbtStorage.read(k->"FILES\t0\tbad\n"));
    }
    @Test public void catalogueSignatureDistributionAndCaps()throws Exception{
        assertTrue(catalogue.available.containsKey("UK"));
        assertEquals(5,catalogue.available.size());
        PublicKey key=MapCatalogue.key(app.getResources().openRawResource(R.raw.map_key));
        assertThrows(SignatureException.class,()->new MapCatalogue(catalogue.text.replace("\nUK ","\nDE "),key));
        String earlier=catalogue.text.substring(0,catalogue.text.indexOf("\nSIG"));
        assertThrows(IOException.class,()->new MapCatalogue(earlier,key));
        assertThrows(IOException.class,()->MapCatalogue.small(new ByteArrayInputStream(new byte[MapCatalogue.LIMIT+1])));
        assertThrows(IOException.class,()->MapCatalogue.positive("9999999999999999999",Long.MAX_VALUE));
        assertFalse(MapDownload.permitted(new URL("https://example.com/file")));
        assertFalse(MapDownload.permitted(new URL("https://release-assets.githubusercontent.com.example.org/file")));
        assertFalse(MapDownload.permitted(new URL("http://objects.githubusercontent.com/file")));
        assertFalse(MapDownload.permitted(new URL("https://example.org@raw.githubusercontent.com/file")));
        assertTrue(MapDownload.permitted(new URL("https://release-assets.githubusercontent.com/file")));
        assertThrows(IOException.class,()->new MapDownload.GitHub().open("https://example.com","text/plain"));
        for(MapCatalogue.Edition e:catalogue.available.values()){
            NbtStorage s=NbtStorage.read(k->page(0,0,1600*M,0));
            assertEquals(e.disk(true),s.plan(e.files(true),1536).after);
            assertEquals(e.area==MapRegion.UK||e.area.code.equals("IE"),e.area.left);
            assertTrue(e.version().contains("Dec 2026"));
        }
        MapCatalogue.Edition gb=catalogue.available.get("UK");
        NbtStorage s=NbtStorage.read(k->page(0,0,1600*M,0));
        assertThrows(NbtStorage.Limit.class,()->s.plan(gb.files(true),1024));
        assertTrue(s.plan(gb.files(false),512).after<512*M);
        assertTrue(gb.heights>0);
        NbtStorage previous=NbtStorage.read(k->page(0,0,1600*M,0).replace(",wlh",""));
        assertTrue(assertThrows(NbtStorage.Limit.class,()->previous.plan(gb.files(false),1536))
            .getMessage().contains("0.5.13"));
    }
    @Test public void smallReplacementCanFreeRoomForTheRoadNetwork()throws Exception{
        NbtStorage state=NbtStorage.read(k->page(3,935*M,270*M,0)+
            "uk.wlg\t"+700*M+"\nuk.wlh\t"+160*M+"\nuk.wlv\t"+75*M+"\n");
        Map<String,Long> next=new LinkedHashMap<>();
        next.put("uk.wlv",85*M);next.put("uk.wlh",16*M);next.put("uk.wlg",400*M);
        // Trying the biggest saving first would need 400 MiB. Staging the
        // terrain first releases 144 MiB, so this update fits on the car.
        NbtStorage.Plan plan=state.plan(next,1024);
        assertEquals(Arrays.asList("uk.wlh","uk.wlg","uk.wlv"),plan.order);
        assertEquals(256*M,plan.staging);assertEquals(501*M,plan.after);
        NbtStorage empty=NbtStorage.read(k->page(0,0,600*M,0));
        assertEquals("uk.wlv",empty.plan(next,1024).order.get(2));
        // Keep a valid alternate order available if the vector replacement
        // itself must free the space for the other files.
        NbtStorage tight=NbtStorage.read(k->page(1,440*M,120*M,0)+"uk.wlv\t"+440*M+"\n");
        assertEquals("uk.wlv",tight.plan(next,1024).order.get(0));
    }
    @Test public void interruptedTamperedAndCached()throws Exception{
        byte[] data=new byte[135233];new Random(91).nextBytes(data);
        String sha=MapDownload.hex(MessageDigest.getInstance("SHA-256").digest(data));
        MapCatalogue.Asset item=new MapCatalogue.Asset(new String[]{"7",""+data.length,sha},0,M);
        MapDownload.Fetch source=(path,accept)->new ByteArrayInputStream(data);
        NbtPack.Progress progress=(s,n,all)->assertTrue(n>0&&n<=all);
        assertThrows(CancellationException.class,()->MapDownload.fetch(source,root,item,"test",
            (s,n,all)->{throw new CancellationException();}));
        assertFalse(MapDownload.present(root,item));
        assertFalse(new File(root,sha+".part").exists());
        assertThrows(MapDownload.Integrity.class,()->MapDownload.fetch(
            (path,accept)->new ByteArrayInputStream(Arrays.copyOf(data,data.length-1)),root,item,"test",progress));
        assertThrows(MapDownload.Integrity.class,()->MapDownload.fetch(
            (path,accept)->new ByteArrayInputStream(Arrays.copyOf(data,data.length+1)),root,item,"test",progress));
        File ok=MapDownload.fetch(source,root,item,"test",progress);
        MapDownload.Fetch none=(path,accept)->{throw new AssertionError("unnecessary network access");};
        assertEquals(ok,MapDownload.fetch(none,root,item,"test",progress));
        data[0]^=127;Files.write(ok.toPath(),data);
        assertThrows(MapDownload.Integrity.class,()->MapDownload.fetch(none,root,item,"test",progress));
        assertFalse(ok.exists());
    }
    private File packs(){
        String path=System.getProperty("wayline.regions");
        Assume.assumeTrue("supply -PwaylineRegions to test large packs",path!=null);
        return new File(path);
    }
    private MapDownload.Fetch fake(File folder,MapCatalogue.Edition item){
        return (path,accept)->{
            if(path.equals("contents/maps/catalogue-v2.txt?ref=main"))return new ByteArrayInputStream(raw(catalogue.text));
            if(path.equals("releases/assets/"+item.zip.id))return new FileInputStream(new File(folder,item.stem()+".zip"));
            if(path.equals("releases/assets/"+item.roads.id))return new FileInputStream(new File(folder,item.stem()+".wlg"));
            throw new AssertionError(path);
        };
    }
    @Test public void allPublishedBytesAndHeaders()throws Exception{
        File folder=packs();
        NbtPack.Progress progress=(f,n,t)->assertTrue(n>0&&n<=t);
        for(MapCatalogue.Edition item:catalogue.available.values()){
            MapDownload.Fetch source=fake(folder,item);
            File zip=MapDownload.fetch(source,root,item.zip,"regional map",progress);
            File graph=MapDownload.fetch(source,root,item.roads,"roads",progress);
            try{
                NbtPack map=new NbtPack(()->new FileInputStream(zip),progress);
                NbtPack network=new NbtPack(()->new FileInputStream(graph),progress);
                item.validate(map,network);
                assertEquals(item.area,network.region());
                System.out.println("PASS "+item.label()+" · signed "+item.size(true)+" bytes, disk "+item.disk(true));
            }finally{assertTrue(zip.delete());assertTrue(graph.delete());}
        }
    }
    @Test public void updateStagedResendAndRebuildZip()throws Exception{
        File folder=packs();
        MapCatalogue.Edition lu=catalogue.available.get("LU"),be=catalogue.available.get("BE");
        MapDownload.Fetch source=fake(folder,lu);
        ShadowStatFs.registerStats(root.getAbsolutePath(),60000,2,2);
        assertThrows(NbtStorage.Limit.class,()->MapUpdater.install(app,lu,true,false,false,256,source));
        assertEquals(0,MapUpdater.retained(app));assertEquals(0,AutoPack.date(app));
        ShadowStatFs.registerStats(root.getAbsolutePath(),1600000,900000,900000);
        String ok=MapUpdater.install(app,lu,true,false,false,256,source);
        assertTrue(ok,ok.contains(lu.label()));assertTrue(AutoPack.matches(app,lu));
        assertTrue(AutoPack.status(app).contains("Right-hand"));
        assertTrue(MapUpdater.downloaded(app,lu,true));
        String old=AutoPack.revision(app,"uk.wlv");
        String same=MapUpdater.install(app,lu,true,false,true,256,(path,mime)->{throw new IOException();});
        assertTrue(same,same.contains("up to date"));
        assertEquals(old,AutoPack.revision(app,"uk.wlv"));
        NbtPack pack=new NbtPack(()->new FileInputStream(MapDownload.target(root,lu.zip)),MapUpdater::progress);
        File output=new File("build/auto-checks/"+MapArchive.name(app));output.getParentFile().mkdirs();
        try(OutputStream out=new FileOutputStream(output)){MapArchive.write(pack.files,out,MapArchive.name(app));}
        try(ZipFile zip=new ZipFile(output)){assertTrue(zip.getComment().contains("openstreetmap.org/copyright"));}
        NbtPack copy=new NbtPack(()->new FileInputStream(output),MapUpdater::progress);
        lu.validate(copy,null);
        for(NbtPack.Part part:pack.files)assertArrayEquals(part.digest(),copy.find(part.name).digest());
        // A mismatched road network fails even though both files are valid.
        NbtPack other=new NbtPack(()->new FileInputStream(new File(folder,be.stem()+".wlg")),MapUpdater::progress);
        assertThrows(IOException.class,()->lu.validate(copy,other));
        assertThrows(IOException.class,()->MapUpdater.install(app,be,false,false,false,256,
            (path,accept)->path.startsWith("contents/")?source.open(path,accept):new ByteArrayInputStream(new byte[500])));
        assertTrue(AutoPack.matches(app,lu));assertTrue(MapUpdater.downloaded(app,lu,true));
        MapUpdater.install(app,be,false,false,false,256,fake(folder,be));
        assertTrue(AutoPack.matches(app,be));assertFalse(new File(app.getFilesDir(),old).exists());
        assertEquals(be.zip.size,MapUpdater.retained(app));
    }
    @Test public void phoneRejectsIncompleteSelections()throws Exception{
        byte[] shortFile=raw("not a map");
        NbtPack.Source source=()->new ByteArrayInputStream(shortFile);
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,source,source,source));
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,source));
        assertThrows(IOException.class,()->MapPickup.stage(app,()->null));
        ShadowStatFs.registerStats(root.getAbsolutePath(),60000,2,2);
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,source));
        assertEquals(0,MapUpdater.retained(app));
        assertFalse(NbtLink.busy());assertEquals(0,AutoPack.date(app));
    }
    @Test public void phoneAcceptsSignedFilesInEitherOrderAndKeepsOldCopyOnError()throws Exception{
        File folder=packs();
        MapCatalogue.Edition e=catalogue.available.get("LU");
        NbtPack.Source zip=()->new FileInputStream(new File(folder,e.stem()+".zip"));
        NbtPack.Source route=()->new FileInputStream(new File(folder,e.stem()+".wlg"));
        NbtPack.Source other=()->new FileInputStream(new File(folder,catalogue.available.get("FN").stem()+".wlg"));
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,route));
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,zip,zip));
        assertTrue(MapPickup.stage(app,route,zip).contains(e.label()));
        assertTrue(MapUpdater.downloaded(app,e,true));
        assertThrows(NbtStorage.Limit.class,()->MapPickup.stage(app,zip,other));
        assertEquals(e.size(true),MapUpdater.retained(app));
        assertTrue(MapUpdater.downloaded(app,e,true));
        assertTrue(MapPickup.stage(app,zip,route).contains(e.label()));
        MapPickup.stage(app,zip);
        assertFalse(MapUpdater.prefs(app).getBoolean("graph",true));
        MapPickup.stage(app,route);
        assertTrue(MapUpdater.prefs(app).getBoolean("graph",false));
        assertEquals("LU",MapUpdater.prefs(app).getString("area",""));
        assertEquals(0,AutoPack.date(app));
        assertFalse(NbtLink.busy());
        String done=MapUpdater.install(app,e,true,false,true,256,(p,m)->{throw new AssertionError("No Internet");});
        assertTrue(done.contains("Installed on phone"));assertTrue(AutoPack.matches(app,e));
    }
    @Test @Config(qualifiers="w412dp-h915dp-xxhdpi")
    public void phoneCarTransferRequiresConsentAndChecksCap()throws Exception{
        MapCatalogue.Edition item=catalogue.available.get("UK");
        MapUpdater.prefs(app).edit().putString("area","UK").putBoolean("graph",true).putInt("max-mib",256).commit();
        NbtLink.prefs(app).edit().putString("bssid","02:11:22:33:44:55").commit();
        // Sparse placeholders exercise only the preflight layout. Transfer
        // requires a fresh digest, so a forged file of the right size fails.
        for(MapCatalogue.Asset file:new MapCatalogue.Asset[]{item.zip,item.roads}){
            try(RandomAccessFile stub=new RandomAccessFile(MapDownload.target(root,file),"rw")){stub.setLength(file.size);}
        }
        try(org.robolectric.android.controller.ActivityController<OfflineMaps> activity=Robolectric.buildActivity(OfflineMaps.class).setup()){
            OfflineMaps screen=activity.get();
            TextView send=PhoneFlowTest.item(screen,"Send to iDrive");
            assertFalse(send.isEnabled());
            PhoneFlowTest.item(screen,"Over the 256 MiB limit");
            MapUpdater.prefs(app).edit().putInt("max-mib",1536).commit();
            activity.pause().resume();assertTrue(send.isEnabled());
            picture(screen.root,"phone-upload",1236);
            assertTrue(send.performClick());
            android.app.AlertDialog ask=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(ask.isShowing());assertFalse(NbtLink.busy());ask.cancel();
            PhoneFlowTest.click(screen,"Download a map instead");
            PhoneFlowTest.item(screen,"Update phone and iDrive");
            assertFalse(NbtLink.busy());assertEquals(0,AutoPack.date(app));
        }finally{
            for(MapCatalogue.Asset file:new MapCatalogue.Asset[]{item.zip,item.roads})assertTrue(MapDownload.target(root,file).delete());
        }
    }
    static void picture(View v,String name,int width)throws Exception{
        v.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),
            View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
        v.layout(0,0,width,v.getMeasuredHeight());
        Bitmap page=Bitmap.createBitmap(width,v.getHeight(),Bitmap.Config.ARGB_8888);
        Canvas canvas=new Canvas(page);canvas.drawColor(PhonePage.BASE);v.draw(canvas);
        File file=new File("build/auto-checks/"+name+".png");file.getParentFile().mkdirs();
        try(FileOutputStream out=new FileOutputStream(file)){assertTrue(page.compress(Bitmap.CompressFormat.PNG,100,out));}
        page.recycle();
    }
    @Test @Config(qualifiers="w412dp-h915dp-xxhdpi")
    public void phonePageUsesNoNetworkUntilPressed()throws Exception{
        MapUpdater.prefs(app).edit().putString("area","UK").putBoolean("graph",true).commit();
        try(org.robolectric.android.controller.ActivityController<OfflineMaps> activity=Robolectric.buildActivity(OfflineMaps.class).setup()){
            OfflineMaps screen=activity.get();
            ViewGroup root=screen.findViewById(android.R.id.content);
            ScrollView scroll=(ScrollView)root.getChildAt(0);
            LinearLayout panel=(LinearLayout)scroll.getChildAt(0);
            assertFalse(NbtLink.busy());
            assertFalse(MapAccess.configured(app));
            PhoneFlowTest.item(screen,"On this phone");
            PhoneFlowTest.item(screen,"Choose map files");
            PhoneFlowTest.item(screen,"Maps download from GitHub. No account or sign-in needed.");
            picture(panel,"offline-phone",1236);
            PhoneFlowTest.click(screen,"Data sources and licences");
            android.app.AlertDialog notice=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(notice.isShowing());
            String body=org.robolectric.Shadows.shadowOf(notice).getView() instanceof ScrollView?
                ((TextView)((ScrollView)org.robolectric.Shadows.shadowOf(notice).getView()).getChildAt(0)).getText().toString():"";
            assertTrue(body.contains("OpenStreetMap")&&body.contains("Royal Mail"));
            assertTrue(body.contains("OFL-1.1")&&body.contains("Apache License"));
            notice.dismiss();assertFalse(NbtLink.busy());
        }
    }
}
