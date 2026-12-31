package dev.wayline;

import java.net.URLEncoder;
import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

/** One in-memory slice of Valhalla's matched route. No inferred travel speeds. */
final class SpeedLimits {
    static final String HOST="https://valhalla1.openstreetmap.de/";
    static final class Sign {
        final int value;
        final String unit;
        Sign(int value,String unit){this.value=value;this.unit=unit;}
        boolean same(Sign other){return other!=null && value==other.value && unit.equals(other.unit);}
    }
    // The battery model uses the chosen trip units. The badge always uses
    // the matched road's local units. Null leaves the MAX ring unnumbered.
    static Sign reserveSign(JSONObject state,long now){
        if(state==null||!state.optBoolean("valid")||!state.optBoolean("batteryKnown")||
           !state.optBoolean("positionFresh")||!state.optBoolean("live")||!state.optBoolean("limitsEnabled",true)||
           state.optBoolean("editing")||state.optBoolean("review")||state.optBoolean("mapsPending")||
           state.optBoolean("chargingNow") || state.has("chargeStats") || state.optBoolean("motionBlocked") ||
           state.optBoolean("aboard") || state.optLong("speedUntil")<=now)return null;
        int limit=state.optInt("speedLimit"),estimate=state.optInt("roadCeiling",state.optInt("ceiling"));
        String unit=state.optString("limitUnit");
        boolean metric="km/h".equals(unit);
        if(!metric && !"mph".equals(unit) || !(state.opt("speedLimit") instanceof Number)||
           state.optDouble("speedLimit")!=limit||limit<5||limit>(metric?130:70)||estimate<=0)return null;
        if(!state.has("roadCeiling")&&metric!=state.optBoolean("metric"))
            estimate=(int)Math.floor(estimate*(metric?Guide.KM:1/Guide.KM));
        return estimate>0?new Sign(Math.min(limit,estimate),unit):null;
    }
    final Point[] shape;
    final Sign[] segments;
    final double through;

    static SpeedLimits fetch(Road road,double progress)throws Exception{
        int first=0;
        while(first+2<road.line.length && road.at[first+2]<progress)first++;
        int last=first+1;
        while(last+1<road.line.length && last-first<200 && road.at[last]<progress+8)last++;
        JSONObject filters=new JSONObject().put("action","include").put("attributes",new JSONArray(Arrays.asList(
            "edge.speed_limit","edge.conditional_speed_limits","edge.begin_shape_index","edge.end_shape_index","edge.use",
            "shape","admin.country_code","node.admin_index")));
        JSONObject body=new JSONObject().put("encoded_polyline",encode(road.line,first,last))
            .put("costing","auto").put("shape_match","map_snap").put("units","kilometers").put("filters",filters);
        String url=HOST+"trace_attributes?json="+URLEncoder.encode(body.toString(),"UTF-8");
        return new SpeedLimits(Network.request(url,null),road.at[last]);
    }

    SpeedLimits(JSONObject data,double through)throws JSONException{
        if(!"kilometers".equals(data.optString("units")))throw new IllegalArgumentException();
        this.through=through;
        shape=decode(data.getString("shape"));
        segments=new Sign[shape.length-1];
        JSONArray edges=data.getJSONArray("edges"),admins=data.getJSONArray("admins");
        int previous=0;
        for(int i=0;i<edges.length();i++){
            JSONObject edge=edges.getJSONObject(i);
            int begin=edge.getInt("begin_shape_index"),end=edge.getInt("end_shape_index");
            if(begin<previous || end<begin || end>segments.length)throw new IllegalArgumentException();
            previous=end;
            JSONObject node=edge.optJSONObject("end_node");
            JSONObject admin=node==null?null:admins.optJSONObject(node.optInt("admin_index",-1));
            if(admin==null || !("road".equals(edge.optString("use")) || "ramp".equals(edge.optString("use"))))continue;
            // No time-of-day or vehicle-specific resolver. Suppress ambiguous signs.
            Object conditional=edge.opt("conditional_speed_limits");
            if(conditional!=null&&!(conditional instanceof JSONArray&&((JSONArray)conditional).length()==0)
                &&!(conditional instanceof JSONObject&&((JSONObject)conditional).length()==0))continue;
            Object raw=edge.opt("speed_limit");
            if(!(raw instanceof Number))continue;
            double kph=((Number)raw).doubleValue();
            if(!(kph>=5 && kph<=130 && kph==Math.rint(kph)))continue;
            String country=admin.optString("country_code");
            Sign sign=null;
            if("GB".equals(country)){
                int mph=(int)Math.round(kph/Guide.KM);
                if(mph<=70 && Math.abs(mph*Guide.KM-kph)<=.51)sign=new Sign(mph,"mph");
            }else if("FR".equals(country))sign=new Sign((int)kph,"km/h");
            Arrays.fill(segments,begin,end,sign);
        }
    }

    // Restrict the match to the planned carriageway and reject nearby conflicting edges.
    Sign at(Road road,double progress,Point fix,double accuracy,double bearing){
        if(road==null || fix==null || !Double.isFinite(fix.lon) || !Double.isFinite(fix.lat)
           || !(accuracy>0 && accuracy<=20) || !(progress>=0 && progress<through && progress<road.miles)
           || Double.isInfinite(bearing))return null;
        int i=Arrays.binarySearch(road.at,progress);
        i=i>=0?i:-i-2;
        if(i<0 || i+1>=road.line.length || road.at[i+1]<=road.at[i])return null;
        double t=(progress-road.at[i])/(road.at[i+1]-road.at[i]);
        Point a=road.line[i],b=road.line[i+1];
        double sy=111195,sx=sy*Math.cos(Math.toRadians(fix.lat));
        double dx=(b.lon-a.lon)*sx,dy=(b.lat-a.lat)*sy,len=Math.hypot(dx,dy);
        double rx=(a.lon-fix.lon)*sx+t*dx,ry=(a.lat-fix.lat)*sy+t*dy;
        if(len<=0 || Math.hypot(rx,ry)>14)return null;
        if(!Double.isNaN(bearing) && Math.cos(Math.toRadians(bearing)-Math.atan2(dx,dy))<.82)return null;
        Sign result=null;
        for(int n=0;n<segments.length;n++){
            Point start=shape[n],end=shape[n+1];
            double x=(start.lon-fix.lon)*sx,y=(start.lat-fix.lat)*sy;
            double u=(end.lon-start.lon)*sx,v=(end.lat-start.lat)*sy;
            double length=Math.hypot(u,v);
            if(length==0 || dx*u+dy*v<.82*len*length)continue;
            double f=Math.max(0,Math.min(1,((rx-x)*u+(ry-y)*v)/(length*length)));
            x+=f*u;y+=f*v;
            if(Math.hypot(x-rx,y-ry)>7 || Math.hypot(x,y)>15)continue;
            Sign candidate=segments[n];
            if(candidate==null || (result!=null && !result.same(candidate)))return null;
            result=candidate;
        }
        return result;
    }

    // Valhalla uses six decimal places, with latitude first.
    static String encode(Point[] points,int first,int last){
        StringBuilder s=new StringBuilder();
        int lat=0,lon=0;
        for(int i=first;i<=last;i++){
            int y=(int)Math.round(points[i].lat*1e6),x=(int)Math.round(points[i].lon*1e6);
            append(s,y-lat);append(s,x-lon);lat=y;lon=x;
        }
        return s.toString();
    }
    static void append(StringBuilder s,int delta){
        int value=(delta<<1)^(delta>>31);
        while(value>=32){s.append((char)(95+(value&31)));value>>>=5;}
        s.append((char)(63+value));
    }
    static Point[] decode(String s){
        List<Point> points=new ArrayList<>();
        int[] coords=new int[2];
        int axis=0,value=0,shift=0;
        for(int i=0;i<s.length();i++){
            int digit=s.charAt(i)-63;
            if(digit<0 || digit>63 || shift>25 || points.size()>12000)throw new IllegalArgumentException();
            value|=(digit&31)<<shift;
            if(digit>=32){shift+=5;continue;}
            coords[axis]+=(value>>>1)^-(value&1);
            if(axis==1){
                if(Math.abs(coords[0])>90000000 || Math.abs(coords[1])>180000000)throw new IllegalArgumentException();
                points.add(new Point(coords[1]/1e6,coords[0]/1e6));
            }
            axis=1-axis;value=shift=0;
        }
        if(points.size()<2 || axis!=0 || shift!=0)throw new IllegalArgumentException();
        return points.toArray(new Point[0]);
    }
}
