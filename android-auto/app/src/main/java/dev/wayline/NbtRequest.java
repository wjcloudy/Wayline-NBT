package dev.wayline;

import java.util.*;
import java.util.regex.*;

/** Commands read from the ordinary Wayline Companion page. Responses to
 * signed requests are cleartext. Parse as untrusted input. No remote intent,
 * URL, arbitrary key event or automatic start of a trip is permitted. */
final class NbtRequest {
    private static final Pattern COMMAND=Pattern.compile(
        "text\\tWayline link ([0-9a-f]{8}) ([0-9a-f]{8}) ([FGBNTRI]) ([A-Z0-9 ,.'-]{1,48})");
    final int id;
    final long at;
    final char kind;
    final String value;
    private NbtRequest(int id,long at,char kind,String value){
        this.id=id;this.at=at;this.kind=kind;this.value=value;
    }
    static NbtRequest read(String packet,long now,long enabledAt){
        if(packet==null||packet.length()>4200||!packet.startsWith("COMPANION\tready\n"))return null;
        NbtRequest found=null;
        for(String line:packet.split("\n")){
            Matcher m=COMMAND.matcher(line);
            if(!m.matches())continue;
            if(found!=null)return null;
            int id=(int)Long.parseLong(m.group(1),16);
            long at=Long.parseLong(m.group(2),16);
            char kind=m.group(3).charAt(0);
            String data=m.group(4).trim();
            if(id==0||at<enabledAt||at>now+2||now-at>12||data.isEmpty())return null;
            if(kind=='F'){
                if(data.length()<2||!data.matches("[A-Z0-9][A-Z0-9 ,.'-]*"))return null;
            }else if(kind=='G'){
                if(!data.matches("-?[0-9]{1,8},-?[0-9]{1,9}"))return null;
                String[] xy=data.split(",");
                long lat=Long.parseLong(xy[0]),lon=Long.parseLong(xy[1]);
                if(Math.abs(lat)>85000000||Math.abs(lon)>180000000||(lat==0&&lon==0))return null;
                data=String.format(Locale.ROOT,"%.6f,%.6f",lat*1e-6,lon*1e-6);
            }else if(kind=='I'){
                if(!data.matches("[0-9A-F]{8},(?:0|[1-9][0-9]{0,6})"))return null;
                int metres=Integer.parseInt(data.substring(9));
                if(Long.parseLong(data.substring(0,8),16)==0||metres>5000000||metres%100!=0)return null;
            }else if(kind=='R'){
                if(!data.matches("-?[0-9]{1,8},-?[0-9]{1,9},-?[0-9]{1,8},-?[0-9]{1,9}"))return null;
                String[] fields=data.split(",");
                for(int i=0;i<4;i+=2){
                    long y=Long.parseLong(fields[i]),x=Long.parseLong(fields[i+1]);
                    if(Math.abs(y)>85000000||Math.abs(x)>180000000||(x==0&&y==0))return null;
                }
            }else if(!data.equals("MEDIA"))return null;
            found=new NbtRequest(id,at,kind,data);
        }
        return found;
    }
    Road.Point endpoint(int index){
        if(kind!='R'||index<0||index>1)throw new IllegalArgumentException();
        String[] fields=value.split(",");
        return new Road.Point(Long.parseLong(fields[index*2+1])/1e6,Long.parseLong(fields[index*2])/1e6);
    }
    // A one-off route on the driver's request. It never starts Drive and is
    // kept separate from the rolling cache for ordinary Android trips.
    byte[] preview(Road route,long now,Energy profile,double cruise){
        if(kind!='R'||now<at-2||now-at>48||route==null||route.line.length<2||
           endpoint(0).distance(route.line[0])>.09||
           endpoint(1).distance(route.line[route.line.length-1])>.30)throw new IllegalArgumentException();
        return NbtTrip.route(route,"iDrive destination",id,now,profile.capacity,profile.efficiency,
            (int)Math.ceil(profile.reserve),profile.preferredTarget,cruise);
    }
    static final class Place {
        final String label;final double lat,lon;
        Place(String name,double y,double x){label=name;lat=y;lon=x;}
    }
    byte[] results(List<Place> places,long now){
        if(places.size()>5||kind!='F')throw new IllegalArgumentException();
        NbtTrip.Bytes data=new NbtTrip.Bytes();data.u8(places.size());
        for(Place p:places){
            data.geo(p.lon,p.lat);
            data.text(p.label,65);
        }
        return data.packet("WLPLACE1",id,now,512);
    }
    static String event(long now,int id,int result,int mode){
        if(result<0||result>5||mode<0||mode>6||now<1700000000L||now>0xffffffffL)throw new IllegalArgumentException();
        return String.format(Locale.ROOT,"%08x%08x%d%d",now,id,result,mode);
    }
}
