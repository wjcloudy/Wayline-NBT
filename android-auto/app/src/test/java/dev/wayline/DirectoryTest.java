package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import org.json.*;
import org.junit.Test;
import static org.junit.Assert.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
public class DirectoryTest {
    private static final String ID="00000000-0000-0000-0000-000000000001";
    private static JSONObject permit()throws Exception{
        return new JSONObject().put(ID,new JSONObject().put("locationGUID",ID)
            .put("access","ACCESS_TYPE_PUBLIC").put("type","SITE_TYPE_SUPERCHARGER")
            .put("stalls",8).put("trtId",42).put("power",250).put("countryCode","GB").put("name","Sample, UK")
            .put("location",position(0)));
    }
    private static JSONObject position(double lon)throws Exception{
        return new JSONObject().put("latitude",52).put("longitude",lon);
    }
    private static JSONObject bank(double lon)throws Exception{
        return new JSONObject().put("locationId","example").put("status","OPEN").put("otherEVs",true)
            .put("plugs",new JSONObject().put("ccs2",4)).put("stallCount",12).put("powerKilowatt",150)
            .put("address",new JSONObject().put("country","United Kingdom")).put("gps",position(lon));
    }
    private static String rows(TeslaAccess access)throws Exception{
        try(InputStream stream=access.rows()){return new String(stream.readAllBytes(),StandardCharsets.UTF_8);}
    }
    private static String match(JSONObject... banks)throws Exception{
        return rows(TeslaAccess.match(permit(),new JSONArray(banks).toString(),new JSONObject(),123));
    }
    @Test public void requireBothPublicEligibilityAndAnUnambiguousOpenCcsBank()throws Exception{
        JSONArray row=new JSONArray(match(bank(0)));
        assertEquals("Sample",row.getString(2));
        assertEquals("150 kW",row.getString(3));assertEquals(4,row.getInt(5));
        assertEquals("GB:example",row.getString(7));
        assertTrue(match(bank(0).put("status","CLOSED"),bank(.001)).isEmpty());
        assertTrue(match(bank(0).put("otherEVs",false)).isEmpty());
        assertTrue(match(bank(0).put("otherEVs","true")).isEmpty());
        assertTrue(match(bank(0).put("locationId",JSONObject.NULL)).isEmpty());
        assertTrue(match(bank(0).put("plugs",new JSONObject())).isEmpty());
        assertTrue(match(bank(0),bank(.0001)).isEmpty());
        assertTrue(match(bank(.004)).isEmpty());
        assertFalse(match(bank(.004).put("locationId","42")).isEmpty());
        assertTrue(match(bank(.005).put("locationId","42")).isEmpty());
        assertTrue(match(bank(0).put("locationId","../other")).isEmpty());
        JSONObject a=permit();
        a.getJSONObject(ID).put("access","PRIVATE");
        assertTrue(rows(TeslaAccess.match(a,new JSONArray().put(bank(0)).toString(),new JSONObject(),123)).isEmpty());
    }
    @Test public void offlineAndChangedAccessFailClosed()throws Exception{
        Context app=RuntimeEnvironment.getApplication();
        SharedPreferences cache=app.getSharedPreferences("tesla-access",Context.MODE_PRIVATE);
        Network.Transport saved=Network.transport;
        try{
            cache.edit().clear().commit();
            final int[] requests={0};
            Network.transport=(url,query)->{
                assertNull(query);requests[0]++;
                if(TeslaAccess.URL.equals(url))return permit().toString();
                assertEquals(TeslaAccess.SITES,url);
                return new JSONArray().put(bank(0)).toString();
            };
            TeslaAccess snapshot=TeslaAccess.load(app);
            assertFalse(rows(snapshot).isEmpty());assertEquals(2,requests[0]);
            assertTrue(snapshot.allows(new JSONArray(rows(snapshot))));
            assertTrue(snapshot.current(snapshot.checked+TeslaAccess.DAY*6));
            assertFalse(snapshot.current(snapshot.checked+TeslaAccess.DAY*7));
            assertFalse(snapshot.current(snapshot.checked-1));
            assertEquals(rows(snapshot),rows(TeslaAccess.load(app)));assertEquals(2,requests[0]);
            cache.edit().putLong("matchedAt",snapshot.checked-2*TeslaAccess.DAY).putLong("attempt",0).commit();
            Network.transport=(url,query)->{throw new IOException();};
            assertEquals(rows(snapshot),rows(TeslaAccess.load(app)));
            cache.edit().putLong("attempt",0).commit();
            Network.transport=(url,query)->TeslaAccess.URL.equals(url)?permit().toString():
                new JSONArray().put(bank(0).put("otherEVs",false)).toString();
            assertTrue(rows(TeslaAccess.load(app)).isEmpty());
            assertTrue(rows(TeslaAccess.cached(cache)).isEmpty());
        }finally{Network.transport=saved;cache.edit().clear().commit();}
    }
    @Test public void pricesRequireOneApprovedPageWithMatchingCoordinates()throws Exception{
        Road.Stop site=new Road.Stop(new Road.Point(0,52),"Sample Services East","150 kW");
        String url=Tariffs.GRID+"eh-sample-east/";
        String xml="<loc>"+url+"</loc>";
        assertEquals(url,Tariffs.location(xml,site));
        assertTrue(Tariffs.location(xml.replace("www.gridserve.com","example.org"),site).isEmpty());
        assertTrue(Tariffs.location(xml+xml.replace("eh-","hu-"),site).isEmpty());
        String quote="data-lat='52.0' data-lng='0.0' class='location__value'>82p/kWh<";
        assertEquals(.82,Tariffs.parse(url,quote,site),.001);
        assertEquals(-1,Tariffs.parse(url,quote.replace("52.0","51.0"),site),0);
        assertEquals(-1,Tariffs.parse(url,quote+quote.replace("82p","75p"),site),0);
    }
    // Optional local verification. Never fetch or publish provider snapshots in CI.
    @Test public void regionalFinderAndRouteSearch()throws Exception{
        Context app=RuntimeEnvironment.getApplication();
        Road.Point[] city={new Road.Point(-.13,51.51),new Road.Point(-74,40.72),new Road.Point(2.35,48.86)};
        for(int index=0;index<city.length;index++){
            Road.Point here=city[index];
            java.util.List<Road.Stop> near=AutoStops.closest(app,here);
            assertFalse(near.isEmpty());
            Road.Stop site=near.get(0);
            assertTrue(site.distance<10);
            assertEquals(index==2,site.frenchSite);
            assertEquals(index==2,Guide.france(here));
            assertEquals(index==1,MapRegion.usa(here.lon,here.lat));
            Road.Point start=new Road.Point(site.lon-.08,site.lat),end=new Road.Point(site.lon+.08,site.lat);
            Road road=new Road(new Road.Point[]{start,end},start.distance(end),15);
            try(InputStream local=app.getAssets().open(index==1?"us.jsonl":"ccs.jsonl");
                InputStream fr=app.getAssets().open("fr.jsonl");
                InputStream empty=new ByteArrayInputStream(new byte[0])){
                java.util.List<Road.Stop> sites=Network.candidates(road,0,start,local,fr,empty,null);
                assertFalse("No stops in the route corridor",sites.isEmpty());
                for(Road.Stop result:sites){
                    assertEquals(index==2,result.frenchSite);
                    assertEquals(index==1,MapRegion.usa(result.lon,result.lat));
                }
            }
        }
    }
    @Test public void localSchemaReplay()throws Exception{
        String folder=System.getenv("WAYLINE_OPERATOR_FIXTURES");
        if(folder==null)return;
        Path root=Paths.get(folder);
        JSONObject permits=new JSONObject(new String(Files.readAllBytes(root.resolve("public-supercharger-schema.json")),StandardCharsets.UTF_8));
        String sites=new String(Files.readAllBytes(root.resolve("public-sci.txt")),StandardCharsets.UTF_8);
        String data;
        try(InputStream ports=RuntimeEnvironment.getApplication().getAssets().open("irve-ports.json")){
            data=rows(TeslaAccess.match(permits,sites,new JSONObject(new String(ports.readAllBytes(),StandardCharsets.UTF_8)),1));
        }
        int gb=0,fr=0,ids=0;
        for(String line:data.split("\n")){
            JSONArray record=new JSONArray(line);
            if(record.getString(7).startsWith("GB:"))gb++;else fr++;
            if(record.getJSONArray(6).length()>0)ids++;
        }
        System.out.println("Matched CCS sites. GB "+gb+", FR "+fr+", IRVE groups "+ids);
        assertTrue(gb>100&&fr>100&&ids>100);
    }
}
