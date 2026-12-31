package dev.wayline;

import org.json.JSONArray;
import org.json.JSONObject;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.text.Normalizer;
import java.util.*;
import java.util.zip.CRC32;
import static dev.wayline.Road.*;

/** Bounded, versioned interchange shared with Wayline-NBT src/routes.hpp.
 * The optional link is never allowed to send a VIN, phone ID, key or trip log. */
final class NbtTrip {
    private static final int MAX_POINTS=50000, MAX_TURNS=1500, MAX_STOPS=64;
    static final class Bytes extends ByteArrayOutputStream {
        void u8(int n){if(n<0||n>255)throw new IllegalArgumentException();write(n);}
        void u16(int n){if(n<0||n>65535)throw new IllegalArgumentException();write(n);write(n>>>8);}
        void i32(int n){write(n);write(n>>>8);write(n>>>16);write(n>>>24);}
        void ascii(String s){byte[] b=s.getBytes(StandardCharsets.US_ASCII);write(b,0,b.length);}
        void text(String s,int limit){
            String clean=Normalizer.normalize(s==null?"":s,Normalizer.Form.NFD)
                .replaceAll("\\p{M}+","").replaceAll("[^\\x20-\\x7d]"," ").trim().replaceAll(" +"," ");
            if(clean.length()>limit)clean=clean.substring(0,limit-2)+"..";
            u8(clean.length());ascii(clean);
        }
        void geo(double lon,double lat){
            if(!Double.isFinite(lon)||!Double.isFinite(lat)||Math.abs(lon)>180||Math.abs(lat)>85)
                throw new IllegalArgumentException();
            i32((int)Math.round(lon*1e6));i32((int)Math.round(lat*1e6));
        }
        byte[] packet(String magic,int id,long utc,int max){
            if(id==0||utc<1700000000L||utc>0xffffffffL||count>max-20)throw new IllegalArgumentException();
            Bytes body=new Bytes();body.i32(id);body.i32((int)utc);body.write(buf,0,count);
            CRC32 crc=new CRC32();crc.update(body.buf,0,body.count);
            Bytes packet=new Bytes();packet.ascii(magic);packet.i32((int)crc.getValue());
            packet.write(body.buf,0,body.count);return packet.toByteArray();
        }
    }
    static int metres(double miles){
        if(!Double.isFinite(miles)||miles<0||miles*METRES>5000000)throw new IllegalArgumentException();
        return (int)Math.round(miles*METRES);
    }
    static int action(Guide.Turn t){
        if(t.carried)return 11;
        if(t.type.equals("charging stop"))return 10;
        if(t.type.equals("roundabout")||t.type.equals("rotary"))return 8;
        switch(t.side){
            case "slight left":return 1;
            case "left":return 2;
            case "sharp left":return 3;
            case "slight right":return 4;
            case "right":return 5;
            case "sharp right":return 6;
            case "uturn":return 7;
            default:return 0;
        }
    }
    static String roadName(String name){return name==null||name.trim().isEmpty()?"Destination":name;}
    static byte[] route(Road road,String name,int id,long utc,double capacity,double efficiency,
                        int reserve,int target,double cruise){
        if(road==null||road.guide==null||road.line.length<2||capacity<10||capacity>50||
           !Double.isFinite(capacity)||!Double.isFinite(efficiency)||efficiency<1||efficiency>8||
           reserve<0||reserve>100||target<5||target>100)throw new IllegalArgumentException();
        int points=Math.min(MAX_POINTS,road.line.length),length=metres(road.miles);
        Bytes turns=new Bytes();
        List<Guide.Turn> steps=road.guide.steps;
        int n=0,total=(int)Math.ceil(60*road.guide.eta(0,cruise));
        if(total<1||total>604800||length==0)throw new IllegalArgumentException();
        for(int i=1;i<steps.size();i++){
            Guide.Turn t=steps.get(i);
            if(t.type.equals("arrive")||t.type.equals("notification")||t.type.equals("new name")||
                    t.type.equals("depart")||t.at>=road.miles)continue;
            if(++n>=MAX_TURNS)throw new IllegalArgumentException();
            turns.i32(metres(t.at));turns.i32(Math.min(total,(int)Math.ceil(60*road.guide.eta(t.at,cruise))));
            // Keep legacy UK packets byte-compatible. Bit 7 marks right-hand traffic.
            turns.u8(action(t)|("right".equals(t.drivingSide)?128:0));
            turns.u8(Math.max(0,Math.min(255,t.roundExit)));
            String directive=t.direction==null?"Continue":t.direction.split(" onto ",2)[0];
            if(t.exit!=null&&!t.exit.isEmpty()&&!directive.contains(t.exit))directive+="  "+t.exit;
            turns.text(directive,56);turns.text(t.road,28);turns.text(t.sign,44);
        }
        turns.i32(length);turns.i32(0);turns.u8(9|(!steps.isEmpty()&&"right".equals(steps.get(steps.size()-1).drivingSide)?128:0));turns.u8(0);
        turns.text("Arrive at destination",56);turns.text(roadName(name),28);turns.text("",44);
        Bytes b=new Bytes();
        b.i32(points);b.u16(n+1);b.u16(road.guide.junctions.size());b.i32(length);b.i32(total);
        b.u16((int)Math.round(capacity*1000));b.u16((int)Math.round(efficiency*1000));
        b.u8(reserve);b.u8(target);b.text(roadName(name),52);
        for(int j=0;j<points;j++){
            int i=(int)((long)j*(road.line.length-1)/(points-1));
            b.geo(road.line[i].lon,road.line[i].lat);
            b.i32(i==road.line.length-1?length:metres(road.at[i]));
        }
        byte[] stepsBytes=turns.toByteArray();
        b.write(stepsBytes,0,stepsBytes.length);
        for(Guide.LaneGroup group:road.guide.junctions){
            int mask=0;
            for(int j=0;j<group.valid.length();j++)if(group.valid.charAt(j)=='1')mask|=1<<j;
            b.i32(metres(group.at));b.u8(group.arrows.length|(group.rightTraffic?128:0));b.u8(mask);
            for(int indications:group.arrows)b.u8(indications);
        }
        return b.packet("WLROUTE1",id,utc,1024*1024);
    }
    static String progress(int id,long utc,int metres){
        if(id==0||utc<1700000000L||utc>0xffffffffL||metres< -1||metres>5000000)throw new IllegalArgumentException();
        return String.format(Locale.ROOT,"%08x%08x%06x",id,utc,metres<0?0xffffff:metres);
    }
    // Fits Manager's 24-byte event value cap. The final byte is a rounded
    // reading (0..100), an Android estimate (101..201), or unknown (255).
    static String progress(int id,long utc,int metres,double soc,boolean live){
        int code=Double.isFinite(soc)&&soc>=0&&soc<=100?(int)Math.round(soc)+(live?0:101):255;
        return progress(id,utc,metres)+String.format(Locale.ROOT,"%02x",code);
    }
    private static int power(String value){
        try{
            double kw=Double.parseDouble(value.replaceFirst("(?i)\\s*k[wW].*$","").trim());
            return kw>0&&kw<=1000?(int)Math.round(kw):0;
        }catch(Exception ignored){return 0;}
    }
    // A single traversal of Wayline's route model. Include the exact station
    // boundaries, along with local extrema to preserve hills and regeneration.
    // A forecast contains no measurements or coordinates.
    static final class Profile implements Guide.EnergyObserver {
        final int[] edges;
        final Guide.Leg[] legs;
        final double[] time,distance;
        int at;
        Profile(Road road,List<Stop> visits){
            TreeSet<Integer> cuts=new TreeSet<>();
            int length=metres(road.miles);
            int bins=Math.max(1,Math.min(160,(length+399)/400));
            for(int i=1;i<=bins;i++)cuts.add((int)((long)i*length/bins));
            for(Stop s:visits)if(cuts.size()<224&&s.plannedAt>0&&s.plannedAt<road.miles)
                cuts.add(metres(s.plannedAt));
            cuts.remove(0);
            edges=new int[cuts.size()];int n=0;
            for(int edge:cuts)edges[n++]=edge;
            legs=new Guide.Leg[n];time=new double[n];distance=new double[n];
            for(int i=0;i<n;i++)legs[i]=new Guide.Leg();
        }
        public void observe(double from,double to,double rate,double kph){
            while(from<to&&at<edges.length){
                double edge=at==edges.length-1?Double.POSITIVE_INFINITY:edges[at]/METRES;
                if(edge<=from){at++;continue;}
                double next=Math.min(edge,to),miles=next-from;
                legs[at].add(miles*rate);
                distance[at]+=miles;time[at]+=miles/Math.max(kph,5);
                from=next;
                if(next>=edge)at++;
            }
        }
        int centiWh(double kwh){
            if(!Double.isFinite(kwh)||Math.abs(kwh)>1000)throw new IllegalArgumentException();
            return (int)Math.round(kwh*100000);
        }
        void append(Bytes output,Road road,double cruise,double factor){
            if(!Double.isFinite(cruise)||cruise<5||cruise>200||
               !Double.isFinite(factor)||factor<=0||factor>5||edges.length==0)return;
            Guide guide=road.guide;
            Guide.Leg prediction=guide.leg(0,road.miles,cruise,factor,null,guide.curve,false,this);
            if(!Double.isFinite(prediction.net))return;
            Bytes profile=new Bytes();
            profile.ascii("WLE1");profile.u16(edges.length);
            profile.u8((guide.weather==null?0:1)|(guide.heights==null?0:2));
            double sum=0;
            for(int i=0;i<edges.length;i++){
                Guide.Leg leg=legs[i];
                double mph=time[i]==0?0:distance[i]/time[i]/1.609344;
                profile.i32(edges[i]);profile.i32(centiWh(leg.net));
                profile.i32(centiWh(leg.low));profile.i32(centiWh(leg.high));profile.i32(centiWh(leg.span));
                profile.u8(mph<5||mph>100?4:mph<30?0:mph<50?1:mph<65?2:3);
                sum+=leg.net;
            }
            if(Math.abs(sum-prediction.net)<.0001){
                byte[] bytes=profile.toByteArray();
                output.write(bytes,0,bytes.length);
            }
        }
    }
    private static int reports(Bytes reports,Road r,double progress,Traffic traffic,long observed){
        int count=0;
        if(observed!=0)for(Traffic.Report a:traffic.reports){
            if(!a.matched||a.end<=progress||a.end<=a.start||a.start<0||a.start>=progress+Traffic.HORIZON)continue;
            int x=metres(a.start),y=metres(Math.min(r.miles,a.end));
            if(y<=x)continue;
            reports.i32(x);reports.i32(y);reports.u16(Math.max(0,Math.min(a.delay,43200)));
            reports.text(a.text,48);
            if(++count==64)break;
        }
        return count;
    }
    /** No planned stops or energy assumptions for a direct iDrive route. */
    static byte[] incidents(int id,long utc,Road r,double progress,Traffic traffic){
        if(id==0||r==null||traffic==null||!(progress>=0&&progress<=r.miles))throw new IllegalArgumentException();
        Bytes rows=new Bytes(),b=new Bytes();
        int count=reports(rows,r,progress,traffic,utc);
        b.i32((int)utc);b.u8(count);b.u8(0);
        byte[] payload=rows.toByteArray();b.write(payload,0,payload.length);
        return b.packet("WLFEEDS1",id,utc,32768);
    }
    static byte[] feed(int id,long utc,Road r,double progress,Traffic traffic,long ageMs,
                       List<Stop> visits,List<Stop> candidates,Set<String> skipped,JSONObject plan,double cruise,double factor){
        if(r==null||progress<0||progress>r.miles+.01)throw new IllegalArgumentException();
        long observed=traffic!=null&&ageMs>=0&&ageMs<Traffic.EXPIRE?utc-(ageMs+999)/1000:0;
        Bytes reports=new Bytes();int count=reports(reports,r,progress,traffic,observed);
        Set<String> ids=new HashSet<>();
        List<Stop> list=new ArrayList<>();
        for(Stop s:visits)if(list.size()<MAX_STOPS&&ids.add(s.coords()))list.add(s);
        for(Stop s:candidates){
            if(list.size()>=MAX_STOPS)break;
            if(s.along>=progress && s.along<=r.miles && !s.startOnly && !skipped.contains(s.coords())
                    &&ids.add(s.coords()))list.add(s);
        }
        list.sort(Comparator.comparingDouble(s->visits.contains(s)?s.plannedAt:s.along));
        Bytes b=new Bytes();b.i32((int)observed);b.u8(count);b.u8(list.size());
        byte[] data=reports.toByteArray();b.write(data,0,data.length);
        JSONArray rows=plan==null?null:plan.optJSONArray("rows");
        for(Stop s:list){
            boolean planned=visits.contains(s);
            b.geo(s.lon,s.lat);b.i32(metres(Math.min(r.miles,Math.max(0,planned?s.plannedAt:s.along))));
            b.u16(power(s.power));
            Availability.Reading a=s.status;
            boolean fresh=a!=null&&a.valid(utc*1000)&&a.total<=10000;
            b.u16(fresh?a.total:Math.max(0,Math.min(10000,s.count)));
            b.u16(fresh&&a.free>=0?a.free:65535);
            b.i32(fresh?(int)Math.min(utc,a.time/1000):0);
            b.u8((fresh&&a.partial?1:0)+(planned?2:0));
            int minutes=0,target=0;
            if(planned&&rows!=null)for(int i=0;i<rows.length();i++){
                JSONObject item=rows.optJSONObject(i);
                if(item!=null&&s.coords().equals(item.optString("id"))){
                    minutes=Math.max(0,Math.min(item.optInt("minutes"),1440));
                    target=Math.max(0,Math.min(item.optInt("target"),100));break;
                }
            }
            b.u16(minutes);b.u8(target);
            String label=s.network();
            if(label==null||label.isEmpty())label=s.name;
            if(label==null||label.isEmpty())label="Charging station";
            b.text(label,44);
        }
        new Profile(r,visits).append(b,r,cruise,factor);
        return b.packet("WLFEEDS1",id,utc,32768);
    }
}
