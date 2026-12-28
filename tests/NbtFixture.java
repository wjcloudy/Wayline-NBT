package dev.wayline;

import java.nio.file.*;
import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

/** Runs the actual Android model + encoder and transport on the JVM. */
public final class NbtFixture {
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    static Road parse(Path json)throws Exception{
        JSONObject response=new JSONObject(new String(Files.readAllBytes(json),"UTF-8"));
        JSONObject r=response.getJSONArray("routes").getJSONObject(0);
        JSONArray coords=r.getJSONObject("geometry").getJSONArray("coordinates");
        Point[] path=new Point[coords.length()];
        for(int i=0;i<path.length;i++){
            JSONArray p=coords.getJSONArray(i);path[i]=new Point(p.getDouble(0),p.getDouble(1));
        }
        Road road=new Road(path,r.getDouble("distance")/METRES,r.getDouble("duration")/60);
        road.guide=new Guide(road,r.getJSONArray("legs").getJSONObject(0).getJSONArray("steps"));
        return road;
    }
    static void meter(Path f)throws Exception{
        long now=1800000000L;
        String sample=NbtBattery.record(now,369.24,111.25,67.3,19.2,21.1,20.2,3.836,3.851);
        check(sample.matches("[0-9a-zA-Z_-]{24}"));
        check(NbtBattery.record(now,999,0,0,0,0,0,0,0)==null);
        check(NbtBattery.record(now,369,Double.NaN,0,0,0,0,0,0)==null);
        check(NbtBattery.record(now,369,601,0,0,0,0,0,0)==null);
        String partial=NbtBattery.record(now+1,362.56,-122.8,255,22,11,14,4.2,3.8);
        check(partial!=null);
        I3Session reader=new I3Session();
        reader.volts=362.56;reader.amps=-122.8;
        reader.diagnostics.level("",57.1,3500);
        check(!NbtBattery.snapshot(reader,4000,now+1).equals(partial));
        check(NbtBattery.snapshot(reader,5500,now+1).equals(partial));
        check(NbtBattery.snapshot(reader,3000,now+1).equals(partial));
        Files.write(f.resolve("meter.txt"),Arrays.asList(sample,partial));
        System.out.println("PASS read-only battery transfer, paired power, missing level, implausible and stale readings");
    }
    static void handset(Path f,long time,Road road)throws Exception{
        meter(f);
        String head="COMPANION\tready\n14\ntitle\tWayline\ntext\tWayline link 7ab5def0 ";
        String cmd=head+String.format(Locale.ROOT,"%08x ",time);
        String find=cmd+"F OX1 1AB\n";
        NbtRequest search=NbtRequest.read(find,time,time-1);
        check(search!=null&&search.id==0x7ab5def0&&search.value.equals("OX1 1AB"));
        byte[] reply=search.results(Arrays.asList(
            new NbtRequest.Place("Oxford, OX1 1AB",51.752,-1.257),
            new NbtRequest.Place("Test location",51.759,-1.27)),time);
        Files.write(f.resolve("places.wlp"),reply);
        check(NbtRequest.read(cmd+"G 51752000,-1257000\n",time,time).value.equals("51.752000,-1.257000"));
        NbtRequest preview=NbtRequest.read(cmd+"R 51509122,-261426,51751023,-1258836\n",time,time-1);
        check(preview!=null&&preview.endpoint(0).distance(road.line[0])<.001);
        check(NbtRequest.event(time,preview.id,1,3).endsWith("13"));
        Files.write(f.resolve("preview.wlr"),preview.preview(road,time));
        try{preview.preview(road,time+49);throw new AssertionError();}catch(IllegalArgumentException expected){}
        NbtRequest wrong=NbtRequest.read(cmd+"R 51509122,-261426,52551780,-1258836\n",time,time-1);
        try{wrong.preview(road,time);throw new AssertionError();}catch(IllegalArgumentException expected){}
        for(String button:new String[]{"B","N","T"})
            check(NbtRequest.read(cmd+button+" MEDIA\n",time,time).kind==button.charAt(0));
        for(String bad:new String[]{cmd+"B RADIO",cmd+"G 0,0",cmd+"G 93000000,200000000",
            cmd+"G MAPS",cmd+"R 51509122,-261426,51751023",cmd+"R 51509122,3000001,51751023,0",
            cmd+"R 10000111,0,52000000,2100000",cmd+"F https://example.com",cmd+"K MEDIA",cmd+"F x",
            find+find,cmd+"F ABCD\tN MEDIA",cmd+"T",cmd+"T MEDIA DATA","COMPANION\toff\n"})
            check(NbtRequest.read(bad,time,time)==null);
        check(NbtRequest.read(find,time+13,time)==null&&NbtRequest.read(find,time,time+1)==null);
        check(NbtRequest.event(time,search.id,2,1).endsWith("7ab5def021"));
        check(SharedPlace.parse("geo:51.752,-1.257",false).equals("51.752,-1.257"));
        check(SharedPlace.parse("geo:0,0?q=OX1+1AB",false).equals("OX1 1AB"));
        check(SharedPlace.parse("https://www.google.co.uk/maps/dir/?api=1&destination=Oxford",false).equals("Oxford"));
        check(SharedPlace.parse("https://example.com/maps/place/Oxford",false).isEmpty());
        System.out.println("PASS shared pins, UK postcode, Android controls, dial route preview, 6 permitted requests and invalid or late requests");
    }
    static void write(Path f)throws Exception{
        Road r=parse(Paths.get("tests/data/london-oxford.json"));
        long stamp=System.currentTimeMillis()/1000;
        int id=0x73450411;
        byte[] route=NbtTrip.route(r,"Oxford",id,stamp,34.11,3.7,12,80,110);
        check(!r.guide.junctions.isEmpty());
        for(Guide.LaneGroup g:r.guide.junctions){
            check(r.guide.lanesAhead(g.at-.001)==g&&r.guide.lanesAhead(g.at)!=g);
        }
        check(r.guide.lanesAhead(66_800/METRES)==null); // stale lanes from the previous M40 junction
        Stop a=new Stop(new Point(-1.109,51.739),"Test services","150 kW");
        a.plannedAt=43.1;a.count=8;a.status=new Availability.Reading(3,8,stamp*1000,"test");
        Stop b=new Stop(new Point(-1.185,51.763),"Test hub","50 kW");
        b.along=47;b.count=6;b.status=new Availability.Reading(4,6,(stamp-901)*1000,"test");
        Traffic traffic=new Traffic();
        for(int i=0;i<2;i++){
            Traffic.Report t=new Traffic.Report();t.start=12+6*i;t.end=24+6*i;t.matched=true;
            t.delay=120;t.text="Fixture delay";traffic.reports.add(t);
        }
        Traffic.Report ignored=new Traffic.Report();ignored.matched=false;ignored.start=27;ignored.end=34;
        ignored.delay=1000;traffic.reports.add(ignored);
        JSONObject plan=new JSONObject().put("rows",new JSONArray().put(new JSONObject().put("id",a.coords()).put("minutes",19).put("target",80)));
        byte[] feed=NbtTrip.feed(id,stamp,r,0,traffic,20000,Collections.singletonList(a),Arrays.asList(a,b),new HashSet<>(),plan,110,1);
        NbtTrip.Profile profile=new NbtTrip.Profile(r,Collections.singletonList(a));
        Guide.Leg full=r.guide.leg(0,r.miles,110,1,null,r.guide.curve,false,profile);
        Guide.Leg combined=new Guide.Leg();
        for(Guide.Leg leg:profile.legs)combined=combined.then(leg);
        check(Math.abs(full.net-combined.net)<1e-6 &&Math.abs(full.high-combined.high)<1e-6
             &&Math.abs(full.low-combined.low)<1e-6 &&Math.abs(full.span-combined.span)<1e-6);
        Files.createDirectories(f);Files.write(f.resolve("net.txt"),Double.toString(full.net).getBytes("US-ASCII"));
        Files.write(f.resolve("route0.wlr"),route);Files.write(f.resolve("updates.wlf"),feed);
        Files.write(f.resolve("progress.txt"),NbtTrip.progress(id,stamp,100).getBytes("US-ASCII"));
        handset(f,stamp,r);
        check(NbtTrip.progress(id,stamp,102,74.3,false).endsWith("af"));
        check(NbtTrip.progress(id,stamp,102,Double.NaN,false).endsWith("ff"));
        check(NbtTrip.progress(id,stamp,102,0,true).endsWith("00"));
        Files.write(f.resolve("battery.txt"),NbtTrip.progress(id,stamp+1,101,74.3,true).getBytes("US-ASCII"));
        System.out.println("PASS Android model + transfer encoder, "+r.line.length+" points, "+r.guide.junctions.size()+" intersections with lane data, distant lanes suppressed");
    }
    public static void main(String[] args)throws Exception{
        write(Paths.get("build/link"));
    }
}
