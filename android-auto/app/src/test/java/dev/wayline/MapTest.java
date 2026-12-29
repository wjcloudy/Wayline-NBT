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
            assertTrue(v.findViewById(R.id.energy_car).getWidth()>160);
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
        assertEquals("Wayline route only",subtitle(c,car,s));
        s.put("legShared",true);assertEquals("Wayline est. 34%",subtitle(c,car,s));
        s.put("plan",new JSONObject().put("active",true).put("possible",true).put("finalPct",29)
            .put("rows",new JSONArray().put(new JSONObject().put("arrival",17.4))));
        assertEquals("Wayline stop 17%",subtitle(c,car,s));
        s.put("mapsPending",true);assertEquals("Wayline route only",subtitle(c,car,s));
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
        Assume.assumeTrue("Supply -PwaylineUk=/absolute/path/to/Wayline-UK-20261227.zip",path!=null);
        Context app=RuntimeEnvironment.getApplication();
        NbtPack pack=new NbtPack(()->new FileInputStream(path),(file,sent,total)->{});
        assertEquals(3,pack.files.size());
        AutoPack.install(app,pack);
        assertTrue(AutoPack.status(app).contains("20261227"));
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
    @Test public void projectedNavigationSurfaces()throws Exception{
        Context app=RuntimeEnvironment.getApplication();
        Road route=oxford();
        try(AutoTiles tiles=new AutoTiles(new AutoPack.Reader(app,"uk.wlv"))){
            AutoRenderer painter=new AutoRenderer();
            for(int width:new int[]{1440,960,680}){
                double at=route.at[482];
                long stamp=android.os.SystemClock.elapsedRealtime();
                JSONObject s=CarSessionTest.road().put("speed",68).put("gpsTime",stamp)
                    .put("road","M40").put("limitUnit","mph").put("speedLimit",50).put("bmwRangeKm",156)
                    .put("capacity",34.11).put("efficiency",3.7).put("sign","Oxford · Birmingham")
                    .put("traffic",new JSONObject().put("age",1).put("delay",5).put("items",
                            new JSONArray().put(new JSONObject().put("start",at+.14).put("end",at+.33)
                            .put("matched",true).put("distance",.14).put("text","Roadworks"))));
                Bitmap b=Bitmap.createBitmap(width,540,Bitmap.Config.ARGB_8888);
                Rect area=new Rect(width==1440?390:width==960?265:10,8,width-8,532);
                AutoRenderer.Frame f=new AutoRenderer.Frame(route,AutoRenderer.point(route,at),at,s,area,1.3f,0,0,true);
                painter.draw(new Canvas(b),f,tiles);
                assertTrue(painter.tiles>0);png(b,"navigation-"+width);
                Bitmap arrow=b.copy(Bitmap.Config.ARGB_8888,false);
                painter.setCarMarker(app,true);
                painter.draw(new Canvas(b),f,tiles);png(b,"navigation-i3-"+width);
                assertFalse("The vehicle option must visibly change the map",b.sameAs(arrow));
                arrow.recycle();painter.setCarMarker(app,false);b.recycle();
            }
        }
    }
    @Test public void speedLimitIsPaintedAndExpiresInAllHostSizes()throws Exception{
        JSONObject s=CarSessionTest.road().put("speed",60).put("gpsTime",1000).put("gpsAccuracy",6)
            .put("speedFresh",true).put("limitUnit","mph").put("speedLimit",50).put("speedUntil",5000)
            .put("ceiling",45).put("limitsEnabled",true);
        assertEquals(45,AutoRange.reserveCap(s,2000,2000));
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
    @Test public void cameraAndInterpolationRespectTurnsAndSplitChanges()throws Exception{
        Road r=oxford();Rect rect=new Rect(420,0,1300,500);
        JSONObject state=CarSessionTest.road().put("speedFresh",true).put("speed",100).put("gpsTime",1200).put("metres",2000);
        float fast=AutoMap.scaleFor(state,true,1);
        assertTrue(AutoMap.scaleFor(state.put("metres",50),true,1)>fast);
        assertEquals(1,AutoMap.scaleFor(state,false,1),0);
        AutoRenderer.Frame a=new AutoRenderer.Frame(r,r.line[0],1,state,rect,1,0,0,true);
        assertTrue(AutoMap.canBlend(a,a.withProgress(1.01)));
        assertFalse(AutoMap.canBlend(a,a.withProgress(1.16)));
        assertFalse(AutoMap.canBlend(a,new AutoRenderer.Frame(r,r.line[0],1.01,state,new Rect(0,0,458,300),1,0,0,true)));
        assertFalse(AutoMap.canBlend(a,new AutoRenderer.Frame(r,r.line[0],1.01,state,rect,1,0,0,true,false,AutoMap.NORTH)));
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
