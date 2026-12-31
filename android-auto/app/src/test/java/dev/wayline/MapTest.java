package dev.wayline;

import static org.junit.Assert.*;
import android.content.*;
import android.graphics.*;
import android.view.View;
import android.widget.*;
import androidx.car.app.navigation.model.*;
import java.io.*;
import java.nio.*;
import java.util.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.json.*;
import org.robolectric.*;
import org.robolectric.annotation.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class MapTest {
    final File out=new File("build/auto-checks");
    @Before public void appSpace(){
        // Robolectric returns zero free blocks for unknown mount points.
        org.robolectric.shadows.ShadowStatFs.registerStats(RuntimeEnvironment.getApplication().getFilesDir().getAbsolutePath(),
                1600000,900000,900000);
    }
    static Road oxford()throws Exception{
        try(InputStream in=MapTest.class.getResourceAsStream("/oxford.wlr")){
            ByteArrayOutputStream all=new ByteArrayOutputStream();
            byte[] b=new byte[65536];int n;
            while((n=in.read(b))>0)all.write(b,0,n);
            ByteBuffer buf=ByteBuffer.wrap(all.toByteArray()).order(ByteOrder.LITTLE_ENDIAN);
            int points=buf.getInt(20);
            Road.Point[] line=new Road.Point[points];
            buf.position(43+(buf.get(42)&255));
            for(int i=0;i<points;i++){
                line[i]=new Road.Point(buf.getInt()/1e6,buf.getInt()/1e6);buf.getInt();
            }
            return new Road(line,buf.getInt(28)/Road.METRES,buf.getInt(32)/60.);
        }
    }
    private void png(Bitmap bmp,String name)throws Exception{
        assertTrue(out.exists()||out.mkdirs());
        try(OutputStream o=new FileOutputStream(new File(out,name+".png"))){assertTrue(bmp.compress(Bitmap.CompressFormat.PNG,95,o));}
    }
    @Test public void renderRoadAndTraffic()throws Exception{
        Context app=RuntimeEnvironment.getApplication();
        Road road=oxford();
        AutoRenderer renderer=new AutoRenderer();
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"))){
            for(int mode=0;mode<3;mode++){
                int w=mode==0?1440:mode==1?960:800,h=mode==2?480:540;
                double position=road.at[mode==0?148:mode==1?482:1145];
                JSONObject state=CarSessionTest.road();
                if(mode==1)state.put("traffic",new JSONObject().put("items",new JSONArray().put(
                    new JSONObject().put("start",position+.12).put("end",position+.29).put("matched",true))));
                Bitmap bitmap=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                AutoRenderer.Frame f=new AutoRenderer.Frame(road,AutoRenderer.point(road,position),position,state,new Rect(mode==0?300:0,0,w,h),1.3f,0,0,mode!=2);
                renderer.setCarMarker(app,false);
                renderer.draw(new Canvas(bitmap),f,tiles);
                png(bitmap,"oxford-"+w);
                renderer.setCarMarker(app,true);
                Bitmap car=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                renderer.draw(new Canvas(car),f,tiles);
                assertFalse(car.sameAs(bitmap));
                png(car,"oxford-i3-"+w);car.recycle();
                renderer.setCarMarker(app,false);
                assertTrue("No UK map tiles loaded",renderer.tiles>0);
                assertTrue(renderer.features>30);
                int blue=0,amber=0;
                for(int y=0;y<h;y+=2)for(int x=0;x<w;x+=2){
                    int colour=bitmap.getPixel(x,y);
                    if(Color.blue(colour)>210&&Color.green(colour)>125&&Color.red(colour)<190)blue++;
                    if(Color.red(colour)>232&&Color.blue(colour)<132)amber++;
                }
                assertTrue("Missing route",blue>90);
                if(mode==1)assertTrue("Traffic segment hidden",amber>5);
            }
        }
    }
    @Test public void offlineStreetsChargersAndPostcode()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        AutoPlaces.Place p=AutoPack.postcode(c,"OX1 1AB");
        assertNotNull("Missing GB postcode",p);
        assertEquals(51.75,p.lat,.03);assertEquals(-1.25,p.lon,.03);
        assertNull(AutoPack.postcode(c,"XX99 9ZZ"));
        List<Road.Stop> sites=AutoStops.closest(c,new Road.Point(p.lon,p.lat));
        assertTrue("No chargers",sites.size()>=4);
        assertTrue(sites.get(0).distance<10);
        for(int i=1;i<sites.size();i++)assertTrue(sites.get(i-1).distance<=sites.get(i).distance);
        try(AutoPack.Reader file=new AutoPack.Reader(c,"uk.wlc")){
            List<Road.Stop> extra=AutoPack.publicCcs(file);
            assertTrue(extra.size()>300);
            for(Road.Stop s:extra)assertFalse(s.name.toLowerCase(Locale.ROOT).contains("supercharger"));
        }
    }
    @Test public void localPackReplacementAndChangedInput()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        try(InputStream in=c.getAssets().open("offline/uk.wlc")){
            byte[] buf=new byte[32768];int n;
            while((n=in.read(buf))>0)out.write(buf,0,n);
        }
        byte[] bytes=out.toByteArray();
        NbtPack original=new NbtPack(()->new ByteArrayInputStream(bytes),(a,b,d)->{});
        AutoPack.install(c,original);
        String key=AutoPack.revision(c,"uk.wlc");
        assertFalse(key.isEmpty());
        org.robolectric.shadows.ShadowStatFs.registerStats(c.getFilesDir().getAbsolutePath(),1000,1,1);
        assertThrows(IOException.class,()->AutoPack.install(c,original));
        assertEquals(key,AutoPack.revision(c,"uk.wlc"));appSpace();
        bytes[bytes.length-1]^=1;
        assertThrows(IOException.class,()->AutoPack.install(c,original));
        assertEquals(key,AutoPack.revision(c,"uk.wlc"));
        assertThrows(IOException.class,()->new NbtPack(()->new ByteArrayInputStream(bytes),(a,b,d)->{}));
    }
    private static HuReading powerAt(int index,long now,int amps){
        return HuReading.parse(HuReadingTest.page().replace("1113 0 358194989",amps+" 0 "+(index+1)),1798477750L,now);
    }
    private static void verifyTile(View v,View root,Bitmap image){
        if(v.getVisibility()!=View.VISIBLE)return;
        if(v instanceof android.view.ViewGroup){
            android.view.ViewGroup branch=(android.view.ViewGroup)v;
            for(int i=0;i<branch.getChildCount();i++)verifyTile(branch.getChildAt(i),root,image);
        }
        if(!(v instanceof TextView))return;
        TextView label=(TextView)v;
        String value=label.getText().toString();
        if(value.isEmpty())return;
        assertFalse(value,value.contains("Wayline")||value.matches(".*[0-9]{1,2}:[0-9]{2}.*"));
        Rect box=new Rect(0,0,v.getWidth(),v.getHeight());
        ((android.view.ViewGroup)root).offsetDescendantRectToMyCoords(v,box);
        String info=value+" @"+image.getWidth()+" "+box+" size "+label.getTextSize();
        assertTrue(info,box.top>=0&&box.left>=0&&box.right<=image.getWidth()&&box.bottom<=image.getHeight());
        assertEquals(info,0,label.getLayout().getEllipsisCount(0));
        assertTrue(info,label.getLayout().getLineWidth(0)<=v.getWidth()+1);
        int pixels=0;
        for(int y=box.top;y<box.bottom;y++)for(int x=box.left;x<box.right;x++){
            int color=image.getPixel(x,y);
            if(Color.green(color)>111&&Math.max(Color.blue(color),Color.red(color))>140)pixels++;
        }
        assertTrue(info+" visible pixels "+pixels,pixels>Math.min(15,value.length()*4));
    }
    private static String label(View root,int id){return ((TextView)root.findViewById(id)).getText().toString();}
    @Test public void widgetHistoryLeavesHolesAndDropsOldOrReplayedSamples(){
        PackPlot.History history=new PackPlot.History();
        HuReading early=powerAt(1,20000,220),first=powerAt(2,35000,-600),last=powerAt(3,90000,200);
        history.accept(early,20000);history.accept(first,35000);history.accept(first,35000);history.accept(last,90000);
        WidgetTrace graph=new WidgetTrace(history,90000,last,false,null);
        assertEquals(2,graph.count);assertEquals(22.154,graph.out,.01);assertEquals(7.385,graph.in,.01);
        Bitmap gap=graph.plot();
        // The middle of a 55 s dropout contains only the translucent grid.
        for(int x=180;x<320;x++)for(int y=0;y<gap.getHeight();y++)assertTrue(Color.alpha(gap.getPixel(x,y))<180);
        history.clear();assertEquals(0,history.recent(0,120000).length);
        assertFalse(new WidgetTrace(history,90000,last,false,null).visible());
    }
    @Test public void widgetHidesAllTelemetryOnDisconnectAndRecoversOnReapply()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        HuReading h=HuReadingTest.example(90000);
        JSONObject trip=CarSessionTest.road().put("legShared",true).put("external",true);
        RemoteViews active=EnergyWidget.card(c,h,90000,trip,true);
        View view=active.apply(c,new FrameLayout(c));
        assertEquals("~34%",label(view,R.id.energy_sub));
        EnergyWidget.card(c,h,99000,trip,true).reapply(c,view);
        assertTrue(view.findViewById(R.id.energy_dial).getContentDescription().toString().startsWith("Waiting for battery"));
        assertEquals(View.GONE,view.findViewById(R.id.energy_stats).getVisibility());
        assertEquals(View.GONE,view.findViewById(R.id.energy_trace).getVisibility());
        assertEquals(View.GONE,view.findViewById(R.id.energy_conditions).getVisibility());
        assertEquals("",label(view,R.id.energy_air));
        active.reapply(c,view);
        assertEquals(View.VISIBLE,view.findViewById(R.id.energy_stats).getVisibility());
        assertEquals(View.VISIBLE,view.findViewById(R.id.energy_trace).getVisibility());
        assertEquals(View.GONE,view.findViewById(R.id.energy_hint).getVisibility());
        assertTrue(view.findViewById(R.id.energy_dial).getContentDescription().toString().startsWith("67.3%, BMW 97 mi"));
        trip.put("simulation",true);
        EnergyWidget.card(c,h,90000,trip,true).reapply(c,view);
        assertTrue(view.findViewById(R.id.energy_dial).getContentDescription().toString().startsWith("Waiting for battery"));
        assertEquals(View.GONE,view.findViewById(R.id.energy_readings).getVisibility());
    }
    @Test public void chargingWithoutTargetKeepsDistinctReadings()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        JSONObject trip=CarSessionTest.road().put("speed",0).put("powerLive",true).put("kw",41.1)
                .put("chargeStats",new JSONObject().put("receiving",true));
        HuReading h=HuReadingTest.example(90000);
        View shortCard=WidgetPanel.wide(c,h,90000,trip).apply(c,new FrameLayout(c));
        assertEquals("Pack voltage",label(shortCard,R.id.left_label));
        assertEquals("Cell avg",label(shortCard,R.id.centre_label));
        View tall=EnergyWidget.card(c,h,90000,trip,true).apply(c,new FrameLayout(c));
        assertEquals("Pack voltage",label(tall,R.id.rate_label));
        assertEquals("Coldest",label(tall,R.id.left_label));
        assertEquals("Warmest",label(tall,R.id.right_label));
    }
    @Test public void batteryGaugeChoicesKeepReachableTextAndRespectExpiry()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        HuReading h=HuReadingTest.example(90000);
        JSONObject trip=CarSessionTest.road();
        try{
            for(int i=0;i<BatteryFace.NAMES.length;i++){
                BatteryFace.select(c,i);
                assertEquals(i,BatteryFace.selected(c));
                RemoteViews rv=WidgetPanel.wide(c,h,90000,trip);
                View v=rv.apply(c,new FrameLayout(c));
                ImageView image=v.findViewById(R.id.energy_dial);
                assertTrue(image.getContentDescription().toString().startsWith("67.3%, BMW 97 mi"));
                WidgetPanel.wide(c,h,99000,trip).reapply(c,v);
                assertTrue(image.getContentDescription().toString().startsWith("Waiting for battery"));
                for(double value:new double[]{0,.1,9.9,99.9,100,Double.NaN}){
                    Bitmap b=BatteryFace.meter(c,value,"BMW 999 km",15,80,false);
                    assertTrue(b.getWidth()>0);
                    assertSame(b,BatteryFace.meter(c,value,"BMW 999 km",15,80,false));
                }
            }
        }finally{BatteryFace.select(c,BatteryFace.HORIZONTAL);}
    }
    @Test public void responsiveWidgetSurvivesHostTransport()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        RemoteViews rv=EnergyWidget.responsive(c,HuReadingTest.example(90000),90000,CarSessionTest.road());
        android.os.Parcel p=android.os.Parcel.obtain();
        try{
            rv.writeToParcel(p,0);
            p.setDataPosition(0);
            RemoteViews restored=RemoteViews.CREATOR.createFromParcel(p);
            assertNotNull(restored.apply(c,new FrameLayout(c)));
        }finally{p.recycle();}
    }
    @Test public void projectedWidgetSizesAndPower()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        JSONObject trip=CarSessionTest.road().put("external",true).put("legShared",true)
                .put("speedFresh",true).put("speed",62).put("powerLive",true).put("kw",41.1)
                .put("rollingWhKm",164).put("capacity",34.11).put("efficiency",3.7)
                .put("arrival",41.4).put("miles",33.2).put("use",8.85);
        JSONArray points=new JSONArray();
        for(int i=0;i<=36;i++){
            double power=i==0?.5:i==1?26:i<23?47.5+Math.sin(i*.7)*.6:47.5-(i-23)*6.4/13.;
            points.put(new JSONArray().put(1798476500000L+30000L*i).put(power));
        }
        trip.put("chargeStats",new JSONObject().put("receiving",true).put("minutes",13).put("target",80)
                .put("sampleMs",30000).put("points",points));
        List<String> issues=new ArrayList<>();
        for(String name:new String[]{"drive","coast","disconnected","charge","solo","unknown-speed","low","metric","gps","max","max-km"}){
            boolean charge=name.equals("charge"),lost=name.equals("disconnected"),solo=name.equals("solo");
            boolean max=name.startsWith("max"),km=name.equals("max-km");
            boolean drive=max||name.equals("drive")||solo||name.equals("low")||name.equals("metric")||name.equals("gps");
            if(max){
                trip.remove("chargeStats");
                trip.put("limitUnit",km?"km/h":"mph").put("speedLimit",km?130:70).put("roadCeiling",km?110:60)
                    .put("speedUntil",System.currentTimeMillis()+4000).put("gpsTime",89000);
            }
            trip.put("speed",charge?0:62).put("speedFresh",!name.equals("unknown-speed"))
                .put("metric",name.equals("metric")||km).put("positionFresh",!name.equals("gps"))
                .put("arrival",name.equals("low")?10:41.4).put("kw",drive?-15.1:41.1);
            HeadUnitFeed.history.clear();
            HuReading car=null;
            for(int i=0;i<=30;i++){
                long stamp=30000+i*2000;
                int amps=i==30?(drive?-409:1113):(int)(-332-420*Math.sin(i*.51)-310*Math.sin(i*.82));
                car=powerAt(i,stamp,amps);
                HeadUnitFeed.history.accept(car,stamp);
            }
            long now=lost?99000:90000;
            assertNotNull(EnergyWidget.responsive(c,car,now,trip));
            RemoteViews widget=EnergyWidget.card(c,car,now,solo?null:trip,true);
            View v=widget.apply(c,new FrameLayout(c));
            assertTrue(v.findViewById(R.id.energy_dial).getContentDescription().toString().startsWith(lost?"Waiting for battery":"67.3%, BMW "));
            if(lost){
                assertEquals("Enable Read from iDrive",label(v,R.id.energy_hint));
                assertEquals(View.GONE,v.findViewById(R.id.energy_trace).getVisibility());
                assertEquals(View.GONE,v.findViewById(R.id.energy_stats).getVisibility());
            }else{
                assertEquals(drive?"15.1 kW":"41.1 kW",label(v,R.id.energy_power));
                assertEquals(drive?"Power out":charge?"Charging":name.equals("unknown-speed")?"Power in":"Regen",label(v,R.id.power_label));
                if(charge){
                    assertEquals("15 mV",label(v,R.id.energy_sub));
                    assertEquals("20.2 °C",label(v,R.id.energy_cell));
                    assertEquals("~13 min",label(v,R.id.energy_rate));
                    assertEquals("18 min charging",label(v,R.id.trace_label));
                }else if(name.equals("gps"))assertEquals("Waiting for GPS",label(v,R.id.energy_hint));
                else if(!solo)assertEquals(name.equals("low")?"~10%":"~41%",label(v,R.id.energy_sub));
                if(name.equals("drive"))assertEquals("70 mi",label(v,R.id.right_value));
            }
            for(int[] size:new int[][]{{188,224},{288,360},{432,510},{264,140},{396,192},{140,96}}){
                int w=size[0],h=size[1];
                if(h<224){
                    RemoteViews shorter=h<140?EnergyWidget.views(c,car,now,solo?null:trip):
                            WidgetPanel.wide(c,car,now,solo?null:trip);
                    v=shorter.apply(c,new FrameLayout(c));
                    if(h>=140&&charge)assertEquals("~13 min",label(v,R.id.left_value));
                }
                v.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),
                        View.MeasureSpec.makeMeasureSpec(h,View.MeasureSpec.EXACTLY));
                v.layout(0,0,w,h);
                if(!lost)assertEquals("8.0 °C",label(v,R.id.energy_air));
                if(max){
                    String shown=km?"110 km/h":"60 mph";
                    if(h<140)assertEquals("Range MAX "+shown,label(v,R.id.energy_range));
                    else{
                        assertEquals("MAX",label(v,R.id.right_label));
                        assertEquals(shown,label(v,R.id.right_value));
                    }
                }
                if(h>=140)assertTrue(((ImageView)v.findViewById(R.id.energy_dial)).getDrawable()!=null);
                if(h>=140&&(name.equals("drive")||charge)){
                    for(int face=0;face<BatteryFace.NAMES.length;face++){
                        BatteryFace.select(c,face);
                        RemoteViews option=h<224?WidgetPanel.wide(c,car,now,trip):EnergyWidget.card(c,car,now,trip,true);
                        View layout=option.apply(c,new FrameLayout(c));
                        layout.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),
                                View.MeasureSpec.makeMeasureSpec(h,View.MeasureSpec.EXACTLY));
                        layout.layout(0,0,w,h);
                        Bitmap example=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                        layout.draw(new Canvas(example));png(example,"gauge-"+face+"-"+name+"-"+w);
                        verifyTile(layout,layout,example);
                    }
                    BatteryFace.select(c,BatteryFace.HORIZONTAL);
                }
                Bitmap image=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
                Canvas canvas=new Canvas(image);v.draw(canvas);png(image,"panel-"+name+"-"+w);
                try{verifyTile(v,v,image);}catch(AssertionError e){issues.add(name+" "+w+" "+e.getMessage());}
            }
        }
        HeadUnitFeed.history.clear();
        assertTrue(issues.toString(),issues.isEmpty());
    }

    // Export the exact AndroidX pane and artwork for the optional host layout proof.
    @Test public void projectedCockpitContent()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        HuReading car=HuReadingTest.example(90000);
        assertEquals("2.49 bar  ·  16 °C   /   2.61 bar  ·  17 °C",AutoJourney.axle(car,2));
        png(AutoEnergyArt.wheels(c,car,90000).getIcon().getBitmap(),"tyres-pane");
        png(AutoEnergyArt.thermal(car,90000).getIcon().getBitmap(),"thermal-pane");
        png(AutoEnergyArt.range(67.3,12).getIcon().getBitmap(),"reserve-pane");
        assertNull(AutoEnergyArt.wheels(c,car,98000));
        assertNull(AutoEnergyArt.thermal(car,98000));
        JSONArray curve=new JSONArray();
        for(int i=0;i<=36;i++){
            double power=i==0?.5:i==1?26:i<23?47.5+Math.sin(i*.7)*.6:47.5-(i-23)*6.4/13.;
            curve.put(new JSONArray().put(1798476500000L+30000L*i).put(power));
        }
        AutoEnergyArt.Trace session=new AutoEnergyArt.Trace(new JSONObject().put("points",curve).put("sampleMs",30000));
        png(session.chart().getIcon().getBitmap(),"charging-pane");
        for(AutoInstruments.Art a:AutoInstruments.Art.values()){
            Bitmap tile=AutoInstruments.image(a,67.3,12).getIcon().getBitmap();
            assertEquals(208,tile.getWidth());
            png(tile,"glass-"+a.name().toLowerCase(java.util.Locale.ROOT));
        }
        androidx.car.app.testing.TestCarContext host=androidx.car.app.testing.TestCarContext.createCarContext(c);
        AutoHome home=new AutoHome(host,null);
        android.graphics.drawable.Drawable icon=c.getApplicationInfo().loadIcon(c.getPackageManager());
        Bitmap logo=Bitmap.createBitmap(124,124,Bitmap.Config.ARGB_8888);
        icon.setBounds(0,0,124,124);icon.draw(new Canvas(logo));png(logo,"launcher-icon");
        android.os.SystemClock.sleep(90000);
        NbtLink.prefs(c).edit().putString("bssid","02:01:02:03:04:05").apply();
        HeadUnitFeed.configure(c,true,false);
        HeadUnitFeed.watch(c,home);
        try{
            String page=HuReadingTest.page().replace(" 1113 "," -410 ");
            HuReading h=HuReading.parse(page,1798477750L,android.os.SystemClock.elapsedRealtime());
            assertNotNull(h);
            HeadUnitFeed.history.clear();
            for(int i=0;i<30;i++){
                long stamp=android.os.SystemClock.elapsedRealtime()-60000+i*2000;
                int amps=(int)(-332-420*Math.sin(i*.51)-310*Math.sin(i*.82));
                HeadUnitFeed.history.accept(powerAt(i,stamp,amps),stamp);
            }
            HeadUnitFeed.complete(HeadUnitFeed.generation(),h,null);
            for(String name:new String[]{"live","shared","wait"}){
                JSONObject s=CarSessionTest.road().put("external",true).put("legShared",true).put("powerLive",true)
                    .put("rollingWhKm",163).put("speed",63).put("miles",32.5).put("use",8.7).put("arrival",41.8);
                androidx.car.app.model.PaneTemplate t=name.equals("shared")?
                    AutoCockpit.pane(home,new AutoCockpit.Snapshot(c,h,s,android.os.SystemClock.elapsedRealtime()),true):
                    (androidx.car.app.model.PaneTemplate)home.onGetTemplate();
                androidx.car.app.model.Pane pane=t.getPane();
                JSONArray rows=new JSONArray(),actions=new JSONArray();
                for(androidx.car.app.model.Row row:pane.getRows())rows.put(new JSONArray()
                        .put(row.getTitle().toString()).put(row.getTexts().get(0).toString()));
                for(androidx.car.app.model.Action a:pane.getActions())actions.put(a.getTitle().toString());
                assertEquals(2,actions.length());assertEquals(3,rows.length());
                assertEquals(!name.equals("wait"),rows.toString().contains("15.1 kW out"));
                assertEquals(name.equals("shared"),rows.toString().contains("Oxford"));
                assertNotNull(t.getActionStrip());
                if(name.equals("wait"))assertNull(pane.getImage());
                else png(pane.getImage().getIcon().getBitmap(),name+"-pane");
                if(name.equals("shared")){
                    long now=android.os.SystemClock.elapsedRealtime();
                    for(boolean stopped:new boolean[]{false,true}){
                        JSONObject data=stopped?CarSessionTest.road().put("speed",0):s;
                        AutoCockpit.Snapshot live=new AutoCockpit.Snapshot(c,h,data,now);
                        WidgetTrace graph=live.trace();
                        assertTrue(graph.visible());assertEquals(31,graph.count);
                        assertEquals(stopped,live.flow.contains(" V"));
                        assertEquals(stopped,live.readings.contains("mV"));
                        assertTrue(live.leg.contains("Oxford"));
                        androidx.car.app.model.Pane drive=AutoCockpit.pane(home,live,false).getPane();
                        assertEquals(3,drive.getRows().size());assertEquals(2,drive.getActions().size());
                        assertTrue(drive.getRows().get(1).getTexts().toString().contains("15.1 kW"));
                        assertNotNull(drive.getImage());
                    }
                    AutoCockpit.Snapshot expired=new AutoCockpit.Snapshot(c,h,s,now+HuReading.LINK_MS);
                    assertNull(expired.trace());assertTrue(expired.leg.isEmpty());assertTrue(expired.power.isEmpty());
                    AutoCockpit.Snapshot sim=new AutoCockpit.Snapshot(c,h,new JSONObject().put("simulation",true),now);
                    assertNull(sim.trace());assertTrue(sim.flow.isEmpty());assertTrue(sim.readings.isEmpty());
                    JSONObject plug=new JSONObject().put("speed",0).put("speedFresh",true).put("positionFresh",true)
                            .put("gpsAccuracy",5).put("live",true).put("batteryKnown",true).put("soc",67.3)
                            .put("kw",41.1).put("powerLive",true).put("chargeStats",new JSONObject()
                                .put("points",curve).put("sampleMs",30000).put("receiving",true)
                                .put("target",80).put("minutes",13));
                    AutoCockpit.Snapshot charging=new AutoCockpit.Snapshot(c,HuReadingTest.example(now),plug,now);
                    assertTrue(charging.charging);
                    assertTrue(charging.trace().charge);
                    assertEquals(37,charging.trace().count);
                    assertTrue(charging.detail,charging.detail.contains("13 min to 80%"));
                    assertTrue(charging.conditions.contains("15 mV"));
                    androidx.car.app.model.Pane parked=AutoCockpit.pane(home,charging,true).getPane();
                    png(parked.getImage().getIcon().getBitmap(),"charge-pane");
                    JSONArray chargeRows=new JSONArray();
                    for(androidx.car.app.model.Row r:parked.getRows())
                        chargeRows.put(new JSONArray().put(r.getTitle().toString()).put(r.getTexts().get(0).toString()));
                    try(Writer w=new OutputStreamWriter(new FileOutputStream(new File(out,"charge-pane.json")),"UTF-8")){
                        w.write(new JSONObject().put("title",t.getTitle().toString()).put("rows",chargeRows).put("actions",actions).toString());
                    }
                }
                try(Writer w=new OutputStreamWriter(new FileOutputStream(new File(out,name+"-pane.json")),"UTF-8")){
                    w.write(new JSONObject().put("title",t.getTitle().toString())
                            .put("nav",t.getActionStrip().getActions().get(0).getTitle().toString()).put("rows",rows).put("actions",actions).toString());
                }
                if(name.equals("shared"))android.os.SystemClock.sleep(HuReading.LINK_MS);
            }
        }finally{HeadUnitFeed.leave(home);}
    }

    @Test public void widgetAndLanes()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        Step.Builder step=new Step.Builder("Keep right");
        AutoGuidance.lanes(step,"011",new int[]{2,1,5},true);
        Step rendered=step.build();
        assertEquals(3,rendered.getLanes().size());assertNotNull(rendered.getLanesImage());
        assertFalse(rendered.getLanes().get(0).getDirections().get(0).isRecommended());
        assertTrue(rendered.getLanes().get(1).getDirections().get(0).isRecommended());
        for(boolean connected:new boolean[]{true,false}){
            RemoteViews view=EnergyWidget.views(c,HuReadingTest.example(90000),connected?90000:99000,CarSessionTest.road());
            View v=view.apply(c,new FrameLayout(c));
            assertEquals(connected?"67%":"— %",((TextView)v.findViewById(R.id.energy_value)).getText().toString());
            assertEquals(connected?"34% at arrival":"Waiting for iDrive",((TextView)v.findViewById(R.id.energy_sub)).getText().toString());
            assertEquals(connected?"97 mi BMW range":"",((TextView)v.findViewById(R.id.energy_range)).getText().toString());
            int w=400,h=204;
            v.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(h,View.MeasureSpec.EXACTLY));
            v.layout(0,0,w,h);Bitmap b=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);v.draw(new Canvas(b));
            png(b,connected?"widget":"offline");
            assertTrue(v.findViewById(R.id.energy_indicator).getWidth()>=w-24);
            w=158;h=100;
            v.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(h,View.MeasureSpec.EXACTLY));
            v.layout(0,0,w,h);
            assertTrue(v.findViewById(R.id.energy_sub).getWidth()<=w-24);
            Bitmap compact=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);
            v.draw(new Canvas(compact));png(compact,connected?"small":"wait");
        }
    }

    @Test public void widgetShowsOnlyTheSharedWaylineLegAndRejectsRegen()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        HuReading car=HuReadingTest.example(90000);
        JSONObject s=CarSessionTest.road().put("external",true).put("powerLive",true).put("kw",41)
            .put("chargeStats",new JSONObject().put("receiving",true).put("minutes",13).put("target",80)).put("speed",55);
        assertEquals("No shared stop",subtitle(c,car,s));
        s.put("legSelected",true).put("positionFresh",false);
        assertEquals("Waiting for GPS",subtitle(c,car,s));
        s.put("positionFresh",true).put("valid",false);
        assertEquals("Matching route",subtitle(c,car,s));
        s.put("status","Route unavailable · retry");
        assertEquals("Route unavailable",subtitle(c,car,s));
        s.put("valid",true).remove("status");
        s.put("legShared",true);assertEquals("~34% at arrival",subtitle(c,car,s));
        s.put("plan",new JSONObject().put("active",true).put("possible",true).put("finalPct",29)
            .put("rows",new JSONArray().put(new JSONObject().put("arrival",17.4))));
        assertEquals("~17% at stop",subtitle(c,car,s));
        s.put("mapsPending",true);assertEquals("Route changed",subtitle(c,car,s));
        s.put("speed",0);assertEquals("41.1 kW charging",subtitle(c,car,s));
        View root=EnergyWidget.views(c,car,90000,s).apply(c,new FrameLayout(c));
        assertEquals("~13 min to 80%",((TextView)root.findViewById(R.id.energy_range)).getText().toString());
        s.put("speedFresh",false);assertFalse(subtitle(c,car,s).contains("charging"));
    }
    private String subtitle(Context c,HuReading h,JSONObject s){
        View root=EnergyWidget.views(c,h,90000,s).apply(c,new FrameLayout(c));
        return ((TextView)root.findViewById(R.id.energy_sub)).getText().toString();
    }

    @Test public void importNationalUKPack()throws Exception{
        String path=System.getProperty("wayline.uk.zip");
        Assume.assumeTrue("Supply -PwaylineUk=/absolute/path/to/Wayline-UK-20261227-r2.zip",path!=null);
        Context app=RuntimeEnvironment.getApplication();
        NbtPack pack=new NbtPack(()->new FileInputStream(path),(file,sent,total)->{});
        assertEquals(4,pack.files.size());
        assertNotNull(pack.find("uk.wlh"));
        AutoPack.install(app,pack);
        try(AutoPack.Reader heights=new AutoPack.Reader(app,"uk.wlh")){
            assertEquals(pack.find("uk.wlh").size,heights.size);
            assertTrue(new String(heights.read(24,1024),java.nio.charset.StandardCharsets.UTF_8)
                .contains("Copernicus WorldDEM"));
        }
        assertEquals(20261227,AutoPack.date(app));
        assertTrue(AutoPack.status(app).contains("27 Dec 2026"));
        assertTrue(AutoPack.status(app).contains("Left-hand traffic"));
        for(String file:new String[]{"uk.wlc","uk.wlv","gb.wlx"})assertFalse(AutoPack.revision(app,file).isEmpty());
        AutoPlaces.Place edinburgh=AutoPack.postcode(app,"EH1 1YZ");
        assertNotNull(edinburgh);assertEquals(55.95,edinburgh.lat,.02);assertEquals(-3.19,edinburgh.lon,.03);
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"))){
            String[] towns={"Edinburgh","Cardiff","Belfast","Penzance"};
            double[][] centres={{-3.191,55.951},{-3.177,51.481},{-5.93,54.60},{-5.533,50.119}};
            for(int i=0;i<towns.length;i++){
                double x=centres[i][0],y=centres[i][1];
                Road.Point a=new Road.Point(x,y),b=new Road.Point(x+.003,y+.005);
                Road r=new Road(new Road.Point[]{a,b},a.distance(b),2);
                AutoRenderer.Frame frame=new AutoRenderer.Frame(r,a,0,CarSessionTest.road(),new Rect(0,0,960,540),1.8f,0,0,true);
                AutoRenderer painter=new AutoRenderer();
                Bitmap bmp=Bitmap.createBitmap(960,540,Bitmap.Config.ARGB_8888);
                painter.draw(new Canvas(bmp),frame,tiles);
                assertTrue(towns[i]+" has no usable roads",painter.tiles>0&&painter.features>40);
                assertFalse(towns[i]+" has no nearby chargers",AutoStops.closest(app,a).isEmpty());
            }
        }
    }

    @Test public void liveHistoryIgnoresDuplicateOrExpiredPowerAndShowsGaps()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        PackPlot.History trace=new PackPlot.History();
        long tick=100000;
        String page=HuReadingTest.page();
        for(int i=0;i<38;i++){
            int amps=(int)(1100-100*Math.sin(i*.23)-Math.max(0,i-18)*11);
            HuReading r=HuReading.parse(page.replace(" 1113 "," "+amps+" ").replace("358194989",String.valueOf(i+1)),1798477750L,tick);
            assertNotNull(r);trace.accept(r,tick);trace.accept(r,tick);
            tick+=i==14?13000:2300;
        }
        assertEquals(38,trace.size());
        trace.accept(HuReadingTest.example(tick),tick+8000);assertEquals(38,trace.size());
        PackPlot graph=new PackPlot(c,trace);
        int w=380,h=182;
        graph.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(h,View.MeasureSpec.EXACTLY));
        graph.layout(0,0,w,h);Bitmap b=Bitmap.createBitmap(w,h,Bitmap.Config.ARGB_8888);graph.draw(new Canvas(b));
        png(b,"connection");trace.clear();assertEquals(0,trace.size());
    }
    @Test public void differentHostAreasContainTheHudAndKeepMarkerClear()throws Exception{
        JSONObject s=new JSONObject().put("batteryKnown",true).put("live",true).put("valid",true).put("positionFresh",true)
            .put("soc",67.3).put("bmwRangeKm",141).put("arrival",62.6).put("efficiency",3.7).put("capacity",34.11)
            .put("reserve",12).put("speed",68.4).put("speedFresh",true).put("gpsTime",1000).put("gpsAccuracy",5).put("road","A40");
        for(Rect a:new Rect[]{new Rect(436,12,1324,504),new Rect(818,12,1324,504),new Rect(818,88,1248,504),
                new Rect(12,128,450,428),new Rect(10,4,290,197)}){
            float x=a.exactCenterX(),y=a.top+.69f*a.height();
            List<RectF> occupied=new ArrayList<>();
            occupied.add(new RectF(x-38,y-49,x+38,y+49));
            occupied.add(new RectF(a.right-290,a.bottom-30,a.right,a.bottom));
            AutoDriveHud hud=new AutoDriveHud();
            hud.layout(a,516f/480,s,occupied,2400);
            if(a.width()>=438)assertTrue(a.toString(),occupied.size()>=4);
            for(int i=2;i<occupied.size();i++){
                assertTrue(new RectF(a).contains(occupied.get(i)));
                for(int k=0;k<i;k++)assertFalse(RectF.intersects(occupied.get(i),occupied.get(k)));
            }
            Canvas c=new Canvas(Bitmap.createBitmap(1336,516,Bitmap.Config.ARGB_8888));
            hud.paint(c);
            occupied.clear();
            hud.layout(a,1,s.put("positionFresh",false),occupied,2400);
            assertTrue(occupied.isEmpty());s.put("positionFresh",true);
        }
    }
    @Test public void staticGraphsRejectUnknownAndOutOfOrderSamples()throws Exception{
        assertNull(AutoEnergyArt.range(Double.NaN,12));assertNotNull(AutoEnergyArt.range(67.3,12));
        assertNull(new AutoEnergyArt.Trace(null).chart());
        JSONArray samples=new JSONArray();
        for(long[] pair:new long[][]{{1000,5},{500,20},{6000,-3},{7000,26},{9000,35},{12000,41},{55000,30}})
            samples.put(new JSONArray().put(pair[0]).put(pair[1]));
        AutoEnergyArt.Trace trace=new AutoEnergyArt.Trace(new JSONObject().put("points",samples));
        assertEquals(5,trace.size);assertEquals(41,trace.peak,.01);assertEquals("54 s",trace.elapsed());
        assertTrue(trace.time[4]-trace.time[3]>trace.gap);assertNotNull(trace.chart());
    }
    @Test public void roadLimitsMatchRoadCountryAndDirectionOnly()throws Exception{
        Road r=oxford();
        int k=0;
        while(r.at[k+1]-r.at[k]<.028)k++;
        Road.Point a=r.line[k],b=r.line[k+1];
        double progress=(r.at[k]+r.at[k+1])/2;
        Road.Point here=AutoRenderer.point(r,progress);
        double bearing=Math.toDegrees(Math.atan2((b.lon-a.lon)*Math.cos(Math.toRadians(here.lat)),b.lat-a.lat));
        JSONObject admin=new JSONObject().put("country_code","GB");
        JSONObject edge=new JSONObject().put("begin_shape_index",0).put("end_shape_index",1).put("use","road")
            .put("speed_limit",80).put("end_node",new JSONObject().put("admin_index",0));
        JSONObject response=new JSONObject().put("shape",SpeedLimits.encode(r.line,k,k+1)).put("units","kilometers")
            .put("admins",new JSONArray().put(admin)).put("edges",new JSONArray().put(edge));
        SpeedLimits gb=new SpeedLimits(response,r.at[k+1]);
        assertEquals(50,gb.at(r,progress,here,4,bearing).value);
        assertNull(gb.at(r,progress,here,21,bearing));
        assertNull(gb.at(r,progress,here,4,bearing+180));
        assertNull(gb.at(r,progress,new Road.Point(here.lon,here.lat+.0003),3,bearing));
        assertNull(gb.at(r,r.at[k+1],b,5,bearing));
        admin.put("country_code","FR");
        assertEquals(80,new SpeedLimits(response,r.at[k+1]).at(r,progress,here,4,bearing).value);
        edge.put("conditional_speed_limits",new JSONArray().put("school hours"));
        assertNull(new SpeedLimits(response,r.at[k+1]).at(r,progress,here,4,bearing));
        edge.remove("conditional_speed_limits");edge.remove("speed_limit");edge.put("speed",70);
        assertNull(new SpeedLimits(response,r.at[k+1]).at(r,progress,here,4,bearing));
    }
    @Test public void batteryPanelFollowsTheConfirmedLegAndYieldsToWarnings()throws Exception{
        JSONObject s=CarSessionTest.road().put("capacity",34.11).put("efficiency",3.7)
                .put("bmwRangeKm",156).put("powerLive",true).put("kw",-15.1)
                .put("speed",68).put("rollingWhKm",164);
        MapBattery a=MapBattery.read(s,MapBattery.Mode.TRIP);
        assertEquals("~34%",a.amount);assertEquals("70 mi",a.detail);
        assertEquals("97 mi",a.range);assertFalse(a.warning);
        a=MapBattery.read(s,MapBattery.Mode.POWER);
        assertEquals("Power out",a.first);assertEquals("15.1 kW",a.amount);assertEquals("3.8 mi/kWh",a.detail);
        s.put("kw",16.4).put("metric",true);
        a=MapBattery.read(s,MapBattery.Mode.POWER);
        assertEquals("Regen",a.first);assertEquals("16.4 kWh/100 km",a.detail);
        assertEquals("Power in",MapBattery.read(s.put("speedFresh",false),MapBattery.Mode.POWER).first);
        assertEquals("Arrival",MapBattery.read(s.put("powerLive",false),MapBattery.Mode.POWER).first);
        s.put("speedFresh",true).put("powerLive",true).put("destinationReserve",40);
        a=MapBattery.read(s,MapBattery.Mode.POWER);
        assertEquals("Below goal",a.second);assertTrue(a.warning);
        JSONObject stop=new JSONObject().put("distance",7).put("arrival",18.4);
        JSONObject plan=new JSONObject().put("possible",true).put("active",true).put("finalPct",70)
                .put("rows",new JSONArray().put(stop));
        s.put("plan",plan);
        a=MapBattery.read(s,MapBattery.Mode.TRIP);
        assertEquals("~18%",a.amount);assertEquals(12,a.minimum,0);assertFalse(a.warning);
        assertEquals("At charger",a.first);
        stop.put("arrival",9.7);
        a=MapBattery.read(s,MapBattery.Mode.POWER);
        assertTrue(a.warning);assertEquals("Below reserve",a.second);
        plan.put("possible",false);
        a=MapBattery.read(s,MapBattery.Mode.COMPACT);
        assertTrue(a.warning);assertTrue(Double.isNaN(a.arrival));assertEquals("Check charge plan",a.brief);
        s.remove("plan");
        s.put("speed",0).put("chargeStats",new JSONObject().put("receiving",true).put("minutes",19).put("target",80));
        a=MapBattery.read(s,MapBattery.Mode.TRIP);
        assertEquals("Charging",a.first);assertEquals("To 80%",a.second);assertEquals("~19 min",a.detail);
        for(String key:new String[]{"maps","external","mapsPending","review","editing","live","batteryKnown","valid","positionFresh"}){
            JSONObject bad=new JSONObject(s.toString()).put(key,!s.optBoolean(key));
            assertNull(key,MapBattery.read(bad,MapBattery.Mode.TRIP));
        }
    }
    @Test public void mapBatteryModesPersistAndMapPanelFitsInsetRectangles()throws Exception{
        Context c=RuntimeEnvironment.getApplication();
        AutoMap map=new AutoMap(c);
        try{
            for(MapBattery.Mode mode:MapBattery.Mode.values()){
                assertEquals(mode,map.batteryMode());
                map.cycleBattery();
            }
            assertEquals(MapBattery.Mode.TRIP,map.batteryMode());
        }finally{map.close();}
        JSONObject s=CarSessionTest.road().put("speed",68).put("gpsTime",1000).put("powerLive",true)
                .put("kw",-15.1).put("rollingWhKm",164).put("capacity",34.11).put("efficiency",3.7)
                .put("bmwRangeKm",156).put("metric",true);
        for(Rect safe:new Rect[]{new Rect(389,9,1418,524),new Rect(310,0,901,540),
                new Rect(10,118,482,405),new Rect(91,12,335,215)}){
            for(MapBattery.Mode mode:MapBattery.Mode.values()){
                AutoDriveHud hud=new AutoDriveHud();hud.batteryMode=mode;
                List<RectF> boxes=new ArrayList<>();
                hud.layout(safe,1,s,boxes,1500);
                assertTrue(boxes.size()>=2);
                for(int i=0;i<boxes.size();i++){
                    assertTrue(new RectF(safe).contains(boxes.get(i)));
                    for(int j=0;j<i;j++)assertFalse(RectF.intersects(boxes.get(i),boxes.get(j)));
                }
            }
        }
    }
    @Test public void navigationGuideWithoutHostChrome()throws Exception{
        // Android Auto draws the manoeuvre card. Its inset would leave a hole in
        // a standalone capture, so give Wayline the whole visible map here.
        Road route=oxford();
        double at=route.at[487]; // M40 bend at Loudwater
        JSONObject state=motorway(at).put("kind","continue").put("roundExit",0)
                .put("turn","Continue").put("progress",at).put("miles",route.miles-at);
        state.remove("metres");
        state.remove("sign");
        state.put("powerLive",true).put("kw",-15.1).put("rollingWhKm",164);
        state.put("arrival",67.3-100*(route.miles-at)/(3.7*34.11));
        Context app=RuntimeEnvironment.getApplication();
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"))){
            AutoRenderer painter=new AutoRenderer();
            for(int width:new int[]{1440,960,480}){
                Rect area=new Rect(10,10,width-10,530);
                Bitmap b=Bitmap.createBitmap(width,540,Bitmap.Config.ARGB_8888);
                painter.draw(new Canvas(b),new AutoRenderer.Frame(route,AutoRenderer.point(route,at),
                        at,state,area,1.5f,0,0,true),tiles);
                assertTrue(painter.tiles>0);
                assertTrue("Missing arrow at the centre of the unobstructed map",
                        Color.blue(b.getPixel(width/2,370))>215);
                png(b,"guide-navigation-"+width);
                for(String name:new String[]{"power","compact","regen","low","stop","charging","max","drive"}){
                    JSONObject data=new JSONObject(state.toString());
                    painter.batteryMode(name.equals("compact")?MapBattery.Mode.COMPACT:MapBattery.Mode.POWER);
                    if(name.equals("low"))data.put("arrival",9.6);
                    if(name.equals("regen"))data.put("kw",17.3);
                    if(name.equals("max")||name.equals("drive")){
                        painter.batteryMode(name.equals("drive")?MapBattery.Mode.DRIVE:MapBattery.Mode.TRIP);
                        data.put("speedLimit",70).put("speed",93.4).put("speedUntil",System.currentTimeMillis()+4000)
                                .put("ceiling",60).put("soc",40.3).put("bmwRangeKm",89).put("arrival",13.8);
                        data.remove("traffic");
                    }
                    if(name.equals("charging")){
                        data.put("kw",41.1).put("speed",0).put("chargeStats",new JSONObject()
                                .put("target",80).put("minutes",13).put("receiving",true));
                        data.remove("traffic");
                    }
                    if(name.equals("stop")){
                        painter.batteryMode(MapBattery.Mode.TRIP);
                        data.put("plan",new JSONObject().put("possible",true).put("active",true).put("finalPct",42)
                                .put("rows",new JSONArray().put(new JSONObject().put("distance",16).put("arrival",50))));
                    }
                    painter.draw(new Canvas(b),new AutoRenderer.Frame(route,AutoRenderer.point(route,at),
                            at,data,area,1.5f,0,0,true),tiles);
                    png(b,"guide-map-"+name+"-"+width);
                    if(width==1440&&(name.equals("max")||name.equals("drive"))){
                        painter.draw(new Canvas(b),new AutoRenderer.Frame(route,AutoRenderer.point(route,at),
                                at,data,new Rect(386,10,width-10,530),1.5f,0,0,true),tiles);
                        png(b,"host-"+name+"-"+width);
                    }
                }
                painter.batteryMode(MapBattery.Mode.TRIP);
                b.recycle();
            }
        }
    }
    private static JSONObject motorway(double at)throws Exception{
        return CarSessionTest.road().put("speed",68).put("gpsTime",android.os.SystemClock.elapsedRealtime())
                .put("road","M40").put("limitUnit","mph").put("speedLimit",50).put("bmwRangeKm",156)
                .put("capacity",34.11).put("efficiency",3.7).put("sign","Oxford · Birmingham")
                .put("traffic",new JSONObject().put("age",1).put("delay",5).put("items",
                        new JSONArray().put(new JSONObject().put("start",at+.14).put("end",at+.33)
                        .put("matched",true).put("distance",.14).put("text","Roadworks"))));
    }
    @Test public void projectedNavigationSurfaces()throws Exception{
        Context app=RuntimeEnvironment.getApplication();
        Road route=oxford();
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"))){
            AutoRenderer painter=new AutoRenderer();
            for(int width:new int[]{1440,960,680}){
                double at=route.at[482];
                JSONObject s=motorway(at);
                Bitmap b=Bitmap.createBitmap(width,540,Bitmap.Config.ARGB_8888);
                Rect area=new Rect(width==1440?390:width==960?265:10,8,width-8,532);
                AutoRenderer.Frame f=new AutoRenderer.Frame(route,AutoRenderer.point(route,at),at,s,area,1.3f,0,0,true);
                painter.draw(new Canvas(b),f,tiles);
                assertTrue(painter.tiles>0);png(b,"navigation-"+width);
                Bitmap arrow=b.copy(Bitmap.Config.ARGB_8888,false);
                painter.setCarMarker(app,true);
                painter.draw(new Canvas(b),f,tiles);png(b,"navigation-i3-"+width);
                assertFalse("The vehicle option must visibly change the map",b.sameAs(arrow));
                arrow.recycle();
                AutoRenderer.Frame plan=new AutoRenderer.Frame(route,f.here,at,s,area,1.3f,0,0,true,false,AutoMap.NORTH);
                painter.draw(new Canvas(b),plan,tiles);png(b,"navigation-plan-"+width);
                Bitmap overhead=b.copy(Bitmap.Config.ARGB_8888,false);
                painter.setCarMarker(app,false);
                painter.draw(new Canvas(b),plan,tiles);
                assertFalse("The north-up map needs its own vehicle marker",b.sameAs(overhead));
                overhead.recycle();b.recycle();
            }
        }
    }
    @Test public void tallNarrowMapKeepsSpeedLimitAndGreenMaximumAboveCredits()throws Exception{
        Rect area=new Rect(10,10,470,530);
        float unit=540f/480,x=area.exactCenterX(),y=area.top+.69f*area.height();
        for(boolean metric:new boolean[]{false,true}){
            JSONObject s=CarSessionTest.road().put("speed",93.4).put("gpsTime",1000)
                .put("limitUnit",metric?"km/h":"mph").put("speedLimit",metric?130:70)
                .put("speedUntil",System.currentTimeMillis()+4000).put("limitsEnabled",true)
                .put("roadCeiling",metric?110:60).put("ceiling",60);
            List<RectF> reserved=new ArrayList<>();
            reserved.add(new RectF(x-35*unit,y-46*unit,x+35*unit,y+46*unit));
            reserved.add(new RectF(area.right-270*unit,area.bottom-28*unit,area.right,area.bottom));
            AutoDriveHud hud=new AutoDriveHud();hud.layout(area,unit,s,reserved,1500);
            RectF speed=reserved.get(2);
            assertEquals(2.9,speed.width()/speed.height(),.01);
            for(int i=0;i<reserved.size();i++){
                assertTrue(new RectF(area).contains(reserved.get(i)));
                for(int j=0;j<i;j++)assertFalse(RectF.intersects(reserved.get(i),reserved.get(j)));
            }
        }
    }
    @Test public void speedLimitIsPaintedAndExpiresInAllHostSizes()throws Exception{
        JSONObject s=CarSessionTest.road().put("speed",60).put("gpsTime",1000).put("gpsAccuracy",6)
            .put("speedFresh",true).put("limitUnit","mph").put("speedLimit",50).put("speedUntil",5000)
            .put("ceiling",45).put("limitsEnabled",true);
        assertEquals(45,AutoRange.reserveCap(s,2000,2000));
        s.put("speedUntil",System.currentTimeMillis()+4000);
        for(Rect area:new Rect[]{new Rect(432,12,1320,504),new Rect(818,12,1324,504),new Rect(12,128,450,428)}){
            for(int now:new int[]{1500,5500}){
                List<RectF> reserved=new ArrayList<>();
                float x=area.exactCenterX(),y=area.top+.69f*area.height();
                reserved.add(new RectF(x-38,y-49,x+38,y+49));
                reserved.add(new RectF(area.right-290,area.bottom-30,area.right,area.bottom));
                AutoDriveHud hud=new AutoDriveHud();
                hud.layout(area,516f/480,s,reserved,now);
                Bitmap b=Bitmap.createBitmap(1336,516,Bitmap.Config.ARGB_8888);
                hud.paint(new Canvas(b));
                int red=0;
                for(int j=area.top;j<area.bottom;j+=2)for(int i=area.left;i<area.right;i+=2){
                    int color=b.getPixel(i,j);
                    if(Color.red(color)>180&&Color.green(color)<60&&Color.blue(color)<80)red++;
                }
                assertEquals("Expected sign at "+area+" now "+now,now<5000,red>30);
                b.recycle();
            }
        }
    }
    @Test public void cameraFollowsGpsCadenceAcrossRedrawsAndStopsAtTheLastFix()throws Exception{
        Road road=oxford();Rect rect=new Rect(0,0,1280,480);
        JSONObject s=CarSessionTest.road().put("speedFresh",true).put("speed",65).put("gpsTime",1000);
        AutoRenderer.Frame a=new AutoRenderer.Frame(road,road.line[0],1,s,rect,1,0,0,true);
        JSONObject p=new JSONObject(s.toString()).put("gpsTime",2000);
        AutoRenderer.Frame b=new AutoRenderer.Frame(road,road.line[0],1.01,p,rect,1,0,0,true);
        AutoMap.Motion m=new AutoMap.Motion();
        assertSame(a,m.frame(a,0));
        assertEquals(1,m.frame(b,1000).progress,1e-7);
        for(int i=1;i<=8;i++)
            assertEquals(1+i*.001,m.frame(b.withProgress(b.progress),1000+i*100).progress,1e-7);
        JSONObject q=new JSONObject(s.toString()).put("gpsTime",2800);
        AutoRenderer.Frame c=new AutoRenderer.Frame(road,road.line[0],1.018,q,rect,1,0,0,true);
        assertEquals(1.008,m.frame(c,1800).progress,1e-7);
        assertEquals(1.013,m.frame(c,2200).progress,1e-7);
        assertTrue(m.moving());assertSame(c,m.frame(c,2600));assertFalse(m.moving());
        assertSame(c,m.frame(c,3400));
        JSONObject stopped=new JSONObject(q.toString()).put("gpsTime",3800).put("speed",0);
        AutoRenderer.Frame d=new AutoRenderer.Frame(road,road.line[0],1.023,stopped,rect,1,0,0,true);
        assertSame(d,m.frame(d,3800));assertFalse(m.moving());
        for(String k:new String[]{"motionBlocked","speedFresh","valid","positionFresh"}){
            JSONObject f=new JSONObject(p.toString()).put(k,k.equals("motionBlocked"));
            AutoRenderer.Frame stale=new AutoRenderer.Frame(road,road.line[0],b.progress,f,rect,1,0,0,true);
            m.reset();m.frame(a,0);m.frame(b,1000);
            assertSame(stale,m.frame(stale,1200));assertFalse(m.moving());
        }
    }

    @Test public void courseCrossingNorthAndTightBendsRemainSmoothAtDifferentFrameRates()throws Exception{
        FollowCamera.Axis compass=new FollowCamera.Axis();
        compass.follow(Math.toRadians(359),0,true);
        for(int i=0;i<70;i++){
            compass.follow(Math.toRadians(1),.033,true);
            assertTrue(Math.abs(FollowCamera.wrap(compass.angle))<.019);
        }
        assertFalse(compass.settling);
        Rect area=new Rect(290,10,950,530);
        for(int sign:new int[]{-1,1})for(int interval:new int[]{16,33,50,100}){
            Road bend=new Road(new Road.Point[]{new Road.Point(0,51),
                    new Road.Point(0,51.0009),new Road.Point(.00143*sign,51.0009)},200/Road.METRES,1);
            AutoMap.Motion motion=new AutoMap.Motion();
            double lag=0,previous=0;
            AutoRenderer.Frame lastFix=null;
            for(int ms=0;ms<=6500;ms+=interval){
                double at=(55+ms*.015)/Road.METRES;
                JSONObject state=CarSessionTest.road().put("gpsTime",1000+ms).put("speed",54)
                        .put("course",ms<1000?179:ms<2000?359:ms<2500?2:90*sign);
                AutoRenderer.Frame fix=new AutoRenderer.Frame(bend,AutoRenderer.point(bend,at),at,state,area,
                        ms<3000?2:1,0,0,true);
                motion.frame(fix,ms);
                lastFix=fix;
                double yaw=motion.pose.view.angle;
                assertTrue(Math.abs(FollowCamera.wrap(yaw-previous))<=1.35*interval/1000+.0006);
                lag=Math.max(lag,Math.abs(FollowCamera.wrap(motion.pose.marker.angle-yaw)));
                if(ms>=3000&&ms<3070)assertTrue(motion.pose.zoom>1.5&&motion.pose.zoom<=2);
                assertEquals(at,fix.progress,0);
                previous=yaw;
            }
            assertEquals(Math.PI/2,sign*previous,.003);
            assertTrue(lag>.04&&lag<.9);
            // The last GPS interval can still be travelling even on a
            // perfectly straight exit. Finish it without a new packet.
            motion.frame(lastFix,6750);
            assertFalse(motion.animating());
            JSONObject state=CarSessionTest.road().put("gpsTime",8000).put("speed",45);
            AutoRenderer.Frame north=new AutoRenderer.Frame(bend,bend.line[2],bend.miles,state,area,1,0,0,true,false,AutoMap.NORTH);
            motion.frame(north,7000);
            assertEquals(0,motion.pose.view.angle,0);
            assertEquals(Math.PI/2*sign,motion.pose.marker.angle,.005);
            motion.frame(north,7100);
            state.put("positionFresh",false);
            motion.frame(north,7200);
            assertFalse(motion.pose.active);assertFalse(motion.animating());
        }
    }

    @Test public void cityRouteFollowsTwoCornersAtOneGpsFixPerSecond()throws Exception{
        Road r=oxford();
        Context c=RuntimeEnvironment.getApplication();
        Rect safe=new Rect(10,10,1430,530);
        String directory=System.getenv("WAYLINE_CAMERA_FRAMES");
        File frames=directory==null||directory.isEmpty()?null:new File(directory);
        if(frames!=null)assertTrue(frames.isDirectory()||frames.mkdirs());
        Bitmap b=Bitmap.createBitmap(1440,540,Bitmap.Config.ARGB_8888);
        Canvas canvas=new Canvas(b);
        AutoMap.Motion motion=new AutoMap.Motion();
        AutoRenderer painter=new AutoRenderer();
        long start=android.os.SystemClock.elapsedRealtime();
        double maxStep=0,maxLag=0,last=0;
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(c,"uk.wlv"))){
            AutoRenderer.Frame target=null;
            for(int i=0;i<540;i++){
                long ms=i*1000/30;
                if(i%30==0){
                    double progress=r.at[55]+(i/30*10-44)/Road.METRES;
                    double course=Math.toDegrees(FollowCamera.direction(r,progress,10));
                    JSONObject s=CarSessionTest.road().put("road","").put("kind","continue").put("roundExit",0)
                            .put("gpsTime",start+ms).put("course",(course+360)%360).put("speed",36)
                            .put("progress",progress).put("miles",r.miles-progress).put("arrival",24.6)
                            .put("capacity",34.11).put("efficiency",3.7).put("bmwRangeKm",156);
                    s.remove("metres");
                    target=new AutoRenderer.Frame(r,AutoRenderer.point(r,progress),progress,s,safe,3.7f,0,0,true);
                }
                AutoRenderer.Frame pose=motion.frame(target,ms);
                double yaw=motion.pose.view.angle;
                if(i>0)maxStep=Math.max(maxStep,Math.abs(FollowCamera.wrap(yaw-last)));
                maxLag=Math.max(maxLag,Math.abs(FollowCamera.wrap(motion.pose.marker.angle-yaw)));
                last=yaw;
                assertTrue(pose.progress<=target.progress);
                if(frames!=null||i==160||i==415){
                    painter.draw(canvas,pose,tiles,motion.pose);
                    assertTrue(painter.tiles>0);
                    if(frames!=null)try(OutputStream stream=new FileOutputStream(new File(frames,String.format(Locale.ROOT,"%04d.png",i)))){
                        assertTrue(b.compress(Bitmap.CompressFormat.PNG,95,stream));
                    }
                }
            }
        }finally{b.recycle();}
        System.out.printf(Locale.ROOT,"London bend pair: peak step %.2f degrees at 30 fps, peak offset %.2f degrees%n",
                Math.toDegrees(maxStep),Math.toDegrees(maxLag));
        assertTrue(maxStep>0&&maxStep<Math.toRadians(2.7));
        assertTrue(maxLag>.05&&maxLag<1);
    }

    @Test public void cameraAndInterpolationRespectTurnsAndSplitChanges()throws Exception{
        Road r=oxford();Rect rect=new Rect(420,0,1300,500);
        JSONObject state=CarSessionTest.road().put("speedFresh",true).put("speed",100).put("gpsTime",1200).put("metres",2000);
        float fast=AutoMap.scaleFor(state,true,1);
        assertTrue(AutoMap.scaleFor(state.put("metres",50),true,1)>fast);
        assertEquals(1,AutoMap.scaleFor(state,false,1),0);
        AutoRenderer.Frame a=new AutoRenderer.Frame(r,r.line[0],1,state,rect,1,0,0,true);
        JSONObject later=new JSONObject(state.toString()).put("gpsTime",2200);
        AutoRenderer.Frame matched=new AutoRenderer.Frame(r,r.line[0],1.01,later,rect,1,0,0,true);
        assertTrue(AutoMap.canBlend(a,matched));
        assertFalse(AutoMap.canBlend(a,a.withProgress(1.01)));
        assertFalse(AutoMap.canBlend(a,matched.withProgress(1.16)));
        assertFalse(AutoMap.canBlend(a,new AutoRenderer.Frame(r,r.line[0],1.01,later,new Rect(0,0,458,300),1,0,0,true)));
        assertFalse(AutoMap.canBlend(a,new AutoRenderer.Frame(r,r.line[0],1.01,later,rect,1,0,0,true,false,AutoMap.NORTH)));
        assertTrue(AutoDriveHud.eventText(state.put("traffic",new JSONObject().put("age",0).put("delay",8).put("items",
            new JSONArray().put(new JSONObject().put("matched",true).put("distance",.3).put("text","Roadworks"))))).contains("+8 min"));
        state.getJSONObject("traffic").put("age",Traffic.EXPIRE/1000);
        assertEquals("",AutoDriveHud.eventText(state));
    }
    @Test public void colourIndicatesDistanceAndChartsAreUsableInMetricAndImperial()throws Exception{
        assertNotEquals(AutoEnergyArt.coverage(0),AutoEnergyArt.coverage(.1));
        assertNotEquals(AutoEnergyArt.coverage(25),AutoEnergyArt.coverage(100));
        assertEquals(AutoEnergyArt.coverage(200),AutoEnergyArt.coverage(224));
        Trim t=new Trim(3.7,1,300);
        for(int n=0;n<Trim.COUNT;n++)t.sampled[n]=n*20;
        for(boolean metric:new boolean[]{true,false}){
            assertNotNull(AutoEnergyArt.speed(new JSONObject().put("speedBands",t.bands()).put("metric",metric),5));
            assertNotNull(AutoEnergyArt.outside(AirProfileTest.trained().view(8,90,null)
                .getJSONArray("groups").getJSONObject(2),2,metric));
        }
        assertNull(AutoEnergyArt.speed(null,0));
        assertNull(AutoEnergyArt.outside(null,0,false));
    }
}
