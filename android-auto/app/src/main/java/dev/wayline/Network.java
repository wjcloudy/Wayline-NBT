package dev.wayline;

import static dev.wayline.Road.*;
import java.io.*;
import java.net.*;
import java.util.*;
import java.nio.charset.StandardCharsets;
import org.json.*;

final class Network {
    static JSONObject request(String url,String query) throws Exception {
        return new JSONObject(read(url,query));
    }
    // One replaceable transport keeps route-edit tests deterministic and offline.
    interface Transport {String fetch(String url,String query)throws Exception;}
    static volatile Transport transport=Network::download;
    static String read(String url,String query)throws Exception{return transport.fetch(url,query);}
    private static String download(String url,String query)throws Exception{
        HttpURLConnection c=(HttpURLConnection)new URL(url).openConnection();
        c.setInstanceFollowRedirects(false);c.setConnectTimeout(10000); c.setReadTimeout(30000);
        boolean incident=url.startsWith(Traffic.ENDPOINT);
        if(incident){c.setUseCaches(false);c.setConnectTimeout(6000);c.setReadTimeout(9000);}
        if(url.equals(TeslaAccess.SITES)){c.setConnectTimeout(4000);c.setReadTimeout(10000);}
        if(url.equals(TeslaAccess.URL)||url.equals(OperatorDirectory.ION)||url.equals(OperatorDirectory.ELECTRA)){c.setConnectTimeout(3000);c.setReadTimeout(4000);}
        if(url.equals(Tariffs.LOCATIONS)||url.startsWith(Tariffs.GRID)||url.equals(Tariffs.EBORN)){c.setConnectTimeout(4000);c.setReadTimeout(6000);}
        if(url.startsWith(SpeedLimits.HOST))c.setRequestProperty("X-Client-Id","dev.wayline");
        c.setRequestProperty("User-Agent","WaylineEV/1.0 (dev.wayline Android personal route planner)");
        try{
            if(incident){
                int code=c.getResponseCode();
                if(code!=200)throw new Traffic.Refused(code);
            }
            if(query!=null){
                c.setDoOutput(true);
                c.setRequestProperty("Content-Type","application/x-www-form-urlencoded");
                try(OutputStream out=c.getOutputStream()){
                    out.write(("data="+URLEncoder.encode(query,"UTF-8")).getBytes(StandardCharsets.UTF_8));
                }
            }
            try(InputStream in=c.getInputStream();ByteArrayOutputStream b=new ByteArrayOutputStream()){
                byte[] buf=new byte[16384]; int n;
                while((n=in.read(buf))!=-1){
                    if(b.size()>12000000)throw new IOException();
                    b.write(buf,0,n);
                }
                return b.toString("UTF-8");
            }
        }finally{c.disconnect();}
    }
    static final String OSRM="https://router.project-osrm.org/";
    static Road route(Point from,Point to)throws Exception{return route(from,to,null);}
    static Road route(Point from,Point to,Point via)throws Exception{
        return routeVia(from,to,via==null?Collections.emptyList():Collections.singletonList(via));
    }
    static final Point FOLKESTONE=new Point(1.119278,51.093389);
    static final Point CALAIS=new Point(1.814964,50.936315);
    // Insert passenger check-in after the last stop on the departure side.
    static Point terminal(Point destination){return Guide.france(destination)?FOLKESTONE:CALAIS;}
    static int checkIn(List<? extends Point> visits,Point destination){
        int i=0;
        while(i<visits.size() && Guide.france(visits.get(i))!=Guide.france(destination))i++;
        return i;
    }
    static Road routeVia(Point from,Point to,List<? extends Point> visits)throws Exception{
        return routeVia(from,to,visits,false);
    }
    static Road routeVia(Point from,Point to,List<? extends Point> chargers,boolean shuttle)throws Exception{
        return routeVia(from,to,chargers,shuttle,null);
    }
    static Road routeVia(Point from,Point to,List<? extends Point> chargers,boolean shuttle,Road chosen)throws Exception{
        Point shape=chosen==null?null:chosen.shaping;
        int index=0;
        if(shape!=null)for(Point p:chargers)if(chosen.nearest(p).along<chosen.shapeAt)index++;
        return routeVia(from,to,chargers,shuttle,shape,index);
    }
    static Road routeVia(Point from,Point to,List<? extends Point> chargers,boolean shuttle,Point shape,int index)throws Exception{
        List<Point> visits=new ArrayList<>(chargers);
        if(shape!=null)visits.add(index,shape);
        int terminal=shuttle?checkIn(visits,to):-1;
        if(shuttle)visits.add(terminal,terminal(to));
        StringJoiner path=new StringJoiner(";");
        path.add(from.coords());
        for(Point p:visits)path.add(p.coords());
        path.add(to.coords());
        JSONObject data=request(OSRM+"route/v1/driving/"+path+"?overview=full&geometries=geojson&steps=true",null);
        return parseRoad(data,0,visits,terminal,shape);
    }
    static Road parseRoad(JSONObject data,int choice,List<Point> visits,int terminal,Point shape)throws Exception{
        JSONArray ends=data.getJSONArray("waypoints");
        if(ends.length()!=visits.size()+2)throw new IOException();
        for(int i=0;i<ends.length();i++)if(ends.getJSONObject(i).getDouble("distance")>(i==0?500:i==ends.length()-1?1000:250))throw new IOException();
        JSONObject r=data.getJSONArray("routes").getJSONObject(choice);
        JSONArray coords=r.getJSONObject("geometry").getJSONArray("coordinates");
        Point[] p=new Point[coords.length()];
        for(int i=0;i<p.length;i++){
            JSONArray pair=coords.getJSONArray(i);
            p[i]=new Point(pair.getDouble(0),pair.getDouble(1));
        }
        Road road=new Road(p,r.getDouble("distance")/METRES,r.getDouble("duration")/60);
        JSONArray legs=r.getJSONArray("legs"),steps=new JSONArray();
        double travelled=0,longest=-1;
        if(legs.length()!=visits.size()+1)throw new IOException();
        for(int leg=0;leg<legs.length();leg++){
            JSONObject section=legs.getJSONObject(leg);
            JSONArray maneuvers=section.getJSONArray("steps");
            travelled+=section.getDouble("distance")/METRES;
            if(leg==terminal)road.checkInAt=travelled;
            if(section.getDouble("distance")>longest){
                longest=section.getDouble("distance");road.summary=section.optString("summary","");
            }
            boolean shaping=leg<visits.size() && visits.get(leg)==shape;
            if(shaping){road.shaping=shape;road.shapeAt=travelled;road.alternative=true;}
            if(leg<visits.size() && leg!=terminal && !shaping){
                road.checkpoints.add(travelled);
                if(road.checkpoints.size()==1)road.viaAt=travelled;
            }
            for(int i=0;i<maneuvers.length();i++){
                JSONObject step=maneuvers.getJSONObject(i);
                if((leg==terminal || shaping) && i==maneuvers.length()-1)continue;
                if(leg<visits.size() && i==maneuvers.length()-1)step.getJSONObject("maneuver").put("type","charging stop");
                steps.put(step);
            }
        }
        road.guide=new Guide(road,steps);
        if(terminal>=0 && !road.guide.shuttle())throw new IOException("LeShuttle crossing not found");
        return road;
    }

    static double[] elevation(Road road)throws Exception{
        int n=Math.min(100,Math.max(3,(int)Math.ceil(road.miles*1.6)+1));
        StringJoiner lat=new StringJoiner(","),lon=new StringJoiner(",");
        int index=1;
        for(int i=0;i<n;i++){
            double d=road.guide.heightAt(i,n);
            while(index<road.at.length-1 && road.at[index]<d)index++;
            Point a=road.line[index-1],b=road.line[index];
            double t=(d-road.at[index-1])/Math.max(.0000001,road.at[index]-road.at[index-1]);
            lat.add(String.format(Locale.US,"%.5f",a.lat+t*(b.lat-a.lat)));
            lon.add(String.format(Locale.US,"%.5f",a.lon+t*(b.lon-a.lon)));
        }
        JSONArray data=request("https://api.open-meteo.com/v1/elevation?latitude="+lat+"&longitude="+lon,null).getJSONArray("elevation");
        if(data.length()!=n)throw new IOException();
        double[] h=new double[n];
        for(int i=0;i<n;i++){
            h[i]=data.getDouble(i);
            if(!Double.isFinite(h[i]) || h[i]<-200 || h[i]>5000)throw new IOException();
        }
        return h;
    }
    static List<Stop> candidates(Road road,double progress,Point here,InputStream bundled,InputStream france,
                                 InputStream tesla,TeslaAccess access)throws Exception{
        return candidates(road,progress,here,bundled,france,tesla,access,null,Collections.emptySet(),null);
    }
    private static List<Stop> candidates(Road road,double progress,Point here,InputStream bundled,InputStream france,
                                 InputStream tesla,TeslaAccess access,List<Stop> remaining,Set<String> stars,List<Stop> wider)throws Exception{
        // Sample the next section of the route, limiting both query size and data sharing.
        double south=here.lat,north=south,west=here.lon,east=west;
        for(int i=0;i<road.line.length;i++){
            if(road.at[i]<progress)continue;
            Point p=road.line[i];
            south=Math.min(south,p.lat);north=Math.max(north,p.lat);
            west=Math.min(west,p.lon);east=Math.max(east,p.lon);
        }

        double latPad=wider==null?.04:.075,lonPad=wider==null?.08:.16;
        List<Stop> candidates=new ArrayList<>(),nearby=new ArrayList<>();
        for(int region=0;region<3;region++){
            if(region==1 && (south>51.35 || west>10 || east< -6))continue;
            // File zero is the local CCS directory selected by the
            // caller. US CCS1 and additional regional sites can be south
            // of the UK. Every record still passes the route bounds check.
            try(BufferedReader reader=new BufferedReader(new InputStreamReader(region==0?bundled:region==1?france:tesla,StandardCharsets.UTF_8))){
                String line;
                while((line=reader.readLine())!=null){
                    int first=line.indexOf(','),second=line.indexOf(',',first+1);
                    double x=Double.parseDouble(line.substring(1,first)),y=Double.parseDouble(line.substring(first+1,second));
                    if(y<south-latPad || y>north+latPad || x<west-lonPad || x>east+lonPad)continue;
                    Point site=new Point(x,y);
                    Match m=road.nearest(site);
                    boolean atStart=here.distance(site)<=START_RADIUS;
                    boolean detour=m.away>SITE_RADIUS;
                    if(!atStart && (m.along<progress+.04 || detour &&
                        (wider==null || m.away>OUTER_RADIUS || m.along>progress+WIDER_AHEAD)))continue;
                    JSONArray row=new JSONArray(line);
                    if(region!=2 && "checkAccess".equals(row.optString(7)))continue;
                    Stop s=new Stop(site,row.getString(2),row.getString(3));
                    s.brand=row.getString(4);s.count=row.getInt(5);s.frenchSite=region==1;
                    if(region==2){
                        if(!access.allows(row))continue;
                        s.teslaSite=row.getString(7);s.frenchSite=s.teslaSite.startsWith("FR:");
                    }else if(s.brand.toLowerCase(Locale.ROOT).contains("tesla"))continue;
                    JSONArray ids=row.getJSONArray(6);
                    s.ids=new String[ids.length()];
                    for(int k=0;k<ids.length();k++)s.ids[k]=ids.getString(k);
                    // A driver already plugged in has no inbound drive to verify.
                    // Keep these out of the road matrix and all automatic suggestions.
                    if(atStart){
                        s.startOnly=true;s.along=s.distance=progress;
                        nearby.add(s);continue;
                    }
                    s.along=m.along;s.offset=m.away;
                    if(detour){s.wider=true;wider.add(s);}
                    else candidates.add(s);
                }
            }
        }
        candidates.sort(Comparator.comparingDouble(s->s.along+4*s.offset-Math.min(10,s.count)*.1));
        List<Stop> selected=new ArrayList<>();
        // Spread a bounded table across the full corridor, including the last leg.
        boolean longTrip=road.miles-progress>300;
        double bandWidth=Math.max(7,(road.miles-progress)/(longTrip?45:22));
        // On long trips the first sites in a band are often in town. Test motorway
        // service areas on both carriageways before spending the quota in town.
        if(longTrip)candidates.sort(Comparator.comparingDouble(s->s.offset-Math.min(s.count,12)*.007));

        // Reserve one place per search band for its largest known CCS site.
        // It must still pass the same access, proximity and detour checks.
        Map<Integer,Stop> hubs=new HashMap<>();
        for(Stop s:candidates){
            int band=(int)((s.along-progress)/bandWidth);
            Stop best=hubs.get(band);
            if(s.count>=8 && (!longTrip || s.offset<=.25) && (best==null || s.count>best.count))hubs.put(band,s);
        }
        Set<Stop> priority=new HashSet<>(hubs.values());
        candidates.sort(Comparator.comparingInt(s->priority.contains(s)?0:1));
        if(!stars.isEmpty()){
            Set<Stop> saved=new HashSet<>();
            for(Stop s:candidates)if(stars.contains(s.coords()))saved.add(s);
            candidates.sort(Comparator.comparingInt(s->saved.contains(s)?0:1));
        }
        Map<Integer,Integer> buckets=new HashMap<>();
        outer: for(Stop s:candidates){
            int band=(int)((s.along-progress)/bandWidth);
            if(buckets.getOrDefault(band,0)>=(longTrip?2:4))continue;
            for(Stop old:selected)if(old.distance(s)<.035 && old.brand.equalsIgnoreCase(s.brand))continue outer;
            selected.add(s);buckets.put(band,buckets.getOrDefault(band,0)+1);
            if(selected.size()==92)break;
        }
        if(longTrip)for(Stop s:candidates){
            if(selected.size()>=92)break;
            if(!selected.contains(s) && selected.stream().noneMatch(old->old.distance(s)<.035 && old.brand.equalsIgnoreCase(s.brand)))selected.add(s);
        }
        if(remaining!=null)for(Stop s:candidates)if(!selected.contains(s))remaining.add(s);
        selected.addAll(nearby);
        return selected;
    }
    // A separate local matrix gives off-motorway sites a chance without using up
    // the normal route quota. Spread the first pass across the next driving leg.
    static List<Stop> takeOuter(List<Stop> wider){
        List<Stop> outer=new ArrayList<>();
        for(Stop s:wider)if(s.offset>WIDER_RADIUS && s.offset<=OUTER_RADIUS)outer.add(s);
        wider.removeIf(s->s.offset>WIDER_RADIUS);
        return outer;
    }
    // Give several sites near the usable end of this leg a chance even
    // when small towns close to the starting point fill the directory.
    static void prioritiseLeg(List<Stop> sites,double progress,double end,Set<String> stars){
        if(!(end>progress+1))return;
        double span=end-progress;
        List<Stop> near=new ArrayList<>();
        for(Stop s:sites)if(s.along>=end-span*.25 && s.along<=end)near.add(s);
        near.sort(Comparator.comparingDouble(s->(stars.contains(s.coords())?-100:0)
            +Math.abs(end-span*.07-s.along)+s.offset-Math.min(s.count,20)*.1));
        Set<Stop> focus=new HashSet<>(near.subList(0,Math.min(8,near.size())));
        sites.sort(Comparator.comparingInt(s->stars.contains(s.coords())?0:focus.contains(s)?1:2));
    }
    static List<Stop> widerBatch(List<Stop> sites,double progress,Set<String> stars,double end){
        sites.sort(Comparator.comparingDouble(s->(stars.contains(s.coords())?-100:0)+s.offset-Math.min(20,s.count)*.09));
        prioritiseLeg(sites,progress,end,stars);
        List<Stop> batch=new ArrayList<>();
        Map<Integer,Integer> bands=new HashMap<>();
        for(int quota:new int[]{1,3,32})for(Stop s:sites){
            int band=(int)((s.along-progress)/10);
            if(bands.getOrDefault(band,0)>=quota || batch.contains(s))continue;
            if(batch.stream().anyMatch(old->old.distance(s)<.035 && old.brand.equalsIgnoreCase(s.brand)))continue;
            batch.add(s);bands.put(band,bands.getOrDefault(band,0)+1);
            if(batch.size()==32)return batch;
        }
        return batch;
    }
    // A whole-trip distance matrix can change the Channel crossing or motorway
    // when testing a single site. Measure each detour between nearby route points.
    // Use the same road matrix in reverse. A one-way anchor can force a
    // long loop even on the direct path. Such a result is inconclusive.
    static String reverseAccess(double direct,double via,double section){
        if(!(direct>0 && via>0) || Math.abs(direct-section)>.75 || via<direct-.25)return "unknown";
        return via-direct<=1.25?"both":"detour";
    }
    static String reverseHeading(Road road,double at){
        Point a=Guide.point(road,Math.min(road.miles,at+.03)),b=Guide.point(road,Math.max(0,at-.03));
        double east=(b.lon-a.lon)*Math.cos(Math.toRadians(a.lat));
        long heading=Math.round(Math.toDegrees(Math.atan2(east,b.lat-a.lat)));
        return (heading+360)%360+",40";
    }
    // Endpoints from the forward matrix can be snapped to a one-way lane.
    // Ask for the opposite heading around mapped services before inferring access.
    static Map<Stop,String> opposite(Road road,List<Stop> sites)throws Exception{
        Map<Stop,String> results=new HashMap<>();
        List<Stop> group=new ArrayList<>();
        StringJoiner path=new StringJoiner(";"),angles=new StringJoiner(";");
        for(Stop s:sites){
            if(s.service.isEmpty() || "confirmedBoth".equals(s.access) || s.along<4 || s.along+4>road.miles)continue;
            double after=s.along+4,before=s.along-4;
            path.add(Guide.point(road,after).coords()).add(s.coords()).add(Guide.point(road,before).coords());
            angles.add(reverseHeading(road,after)).add("").add(reverseHeading(road,before));
            group.add(s);
            if(group.size()==32)break;
        }
        if(group.isEmpty())return results;
        JSONObject matrix=request(OSRM+"table/v1/driving/"+path+"?annotations=distance&bearings="+angles,null);
        JSONArray rows=matrix.getJSONArray("distances"),snaps=matrix.getJSONArray("destinations");
        for(int n=0;n<group.size();n++){
            int i=3*n;
            if(snaps.getJSONObject(i).getDouble("distance")>90 || snaps.getJSONObject(i+2).getDouble("distance")>90 ||
                snaps.getJSONObject(i+1).getDouble("distance")>100)continue;
            double direct=rows.getJSONArray(i).optDouble(i+2)/METRES;
            double via=(rows.getJSONArray(i).optDouble(i+1)+rows.getJSONArray(i+1).optDouble(i+2))/METRES;
            String result=reverseAccess(direct,via,8);
            if(result.equals("detour") && via-direct>5)result="oneSide";
            if(!result.equals("unknown"))results.put(group.get(n),result);
        }
        return results;
    }
    static List<Stop> localDetours(Road road,double progress,List<Stop> sites)throws Exception{
        List<Stop> verified=new ArrayList<>();
        for(int base=0;base<sites.size();base+=32){
            List<Stop> batch=sites.subList(base,Math.min(sites.size(),base+32));
            StringJoiner coords=new StringJoiner(";");
            for(Stop s:batch){
                coords.add(Guide.point(road,Math.max(progress,s.along-4)).coords());
                coords.add(s.coords());
                coords.add(Guide.point(road,Math.min(road.miles,s.along+4)).coords());
            }
            JSONObject table=request(OSRM+"table/v1/driving/"+coords+"?annotations=distance,duration",null);
            verifyDetours(road,progress,batch,table,verified);
        }
        return verified;
    }
    static void verifyDetours(Road road,double progress,List<Stop> batch,JSONObject table,List<Stop> verified)throws JSONException{
        JSONArray distances=table.getJSONArray("distances"),snaps=table.getJSONArray("destinations");
        for(int n=0;n<batch.size();n++){
            Stop s=batch.get(n);
            int i=n*3;
            double direct=distances.getJSONArray(i).optDouble(i+2)/METRES;
            double in=distances.getJSONArray(i).optDouble(i+1)/METRES;
            double out=distances.getJSONArray(i+1).optDouble(i+2)/METRES;
            double approach=Math.min(4,s.along-progress),after=Math.min(4,road.miles-s.along);
            if(!(direct>0 && in>0 && out>=0) || snaps.getJSONObject(i+1).getDouble("distance")>250 ||
                Math.abs(direct-approach-after)>.75 || Math.abs(in-approach)>(!s.wider?1.5:s.offset>WIDER_RADIUS?9:5))continue;
            s.distance=s.along-approach+in;
            s.extra=Math.max(0,in+out-direct);
            JSONArray times=table.optJSONArray("durations");
            if(times!=null)s.detourMinutes=Math.max(0,(times.getJSONArray(i).optDouble(i+1)+
                times.getJSONArray(i+1).optDouble(i+2)-times.getJSONArray(i).optDouble(i+2))/60);
            double reverse=distances.getJSONArray(i+2).optDouble(i)/METRES;
            double back=(distances.getJSONArray(i+2).optDouble(i+1)+distances.getJSONArray(i+1).optDouble(i))/METRES;
            s.access=reverseAccess(reverse,back,approach+after);
            if(s.extra<=s.detourLimit())verified.add(s);
        }
    }
    static List<Stop> stations(Road road,double progress,Point here,InputStream bundled,InputStream france,
                               InputStream tesla,TeslaAccess access)throws Exception{
        return stations(road,progress,here,bundled,france,tesla,access,Collections.emptySet());
    }
    static List<Stop> stations(Road road,double progress,Point here,InputStream bundled,InputStream france,
                               InputStream tesla,TeslaAccess access,Set<String> stars)throws Exception{
        return stations(road,progress,here,bundled,france,tesla,access,stars,null,Double.NaN);
    }
    static List<Stop> stations(Road road,double progress,Point here,InputStream bundled,InputStream france,
                               InputStream tesla,TeslaAccess access,Set<String> stars,List<Stop> wider,double endOfLeg)throws Exception{
        List<Stop> remaining=new ArrayList<>();
        List<Stop> selected=candidates(road,progress,here,bundled,france,tesla,access,remaining,stars,wider);
        List<Stop> nearby=new ArrayList<>();
        for(Stop s:selected)if(s.startOnly)nearby.add(s);
        selected.removeAll(nearby);
        prioritiseLeg(remaining,progress,endOfLeg,stars);
        if(!selected.isEmpty())nearby.addAll(verifyStations(road,progress,here,selected,remaining));
        return nearby;
    }
    private static List<Stop> verifyStations(Road road,double progress,Point here,List<Stop> selected,List<Stop> remaining)throws Exception{
        if(road.alternative || road.miles-progress>300 || road.guide!=null && road.guide.crosses){
            List<Stop> verified=localDetours(road,progress,selected);
            // The initial sample is bounded. Recheck omitted stations inside long
            // driving gaps after filtering out the opposite carriageway.
            verified.sort(Comparator.comparingDouble(s->s.along));
            List<Stop> extra=new ArrayList<>();
            double from=progress;
            for(int i=0;i<=verified.size() && extra.size()<32;i++){
                // A manual-only detour must not conceal a gap in the automatic plan.
                if(i<verified.size() && verified.get(i).extra>MAX_DETOUR)continue;
                double to=i==verified.size()?road.miles:verified.get(i).along;
                double carried=road.guide==null?0:road.guide.carriedMiles(from,to);
                if(to-from-carried>90)for(Stop s:remaining){
                    if(s.along<=from || s.along>=to)continue;
                    extra.add(s);
                    if(extra.size()>=32)break;
                }
                from=to;
            }
            // Give large hubs near the start a chance even in a crowded motorway band.
            // Share the existing bounded second lookup with the long-gap search.
            for(Stop s:remaining){
                if(extra.size()>=32)break;
                if(s.count>=8 && s.along-progress<=160 && !extra.contains(s) &&
                   selected.stream().noneMatch(old->old.distance(s)<.035 && old.brand.equalsIgnoreCase(s.brand)))
                    extra.add(s);
            }
            if(!extra.isEmpty())try{verified.addAll(localDetours(road,progress,extra));}
            catch(Exception ignored){ /* Keep the already verified set on a secondary lookup failure. */ }
            return verified;
        }
        StringBuilder coords=new StringBuilder(here.coords());
        for(Stop s:selected)coords.append(";").append(s.coords());
        coords.append(";").append(road.line[road.line.length-1].coords());
        JSONObject table=request(OSRM+"table/v1/driving/"+coords+"?annotations=distance,duration",null);
        JSONArray distances=table.getJSONArray("distances"), snaps=table.getJSONArray("destinations");
        List<Stop> verified=new ArrayList<>();
        for(int i=1;i<=selected.size();i++){
            Stop s=selected.get(i-1);
            double outbound=distances.getJSONArray(0).optDouble(i)/METRES;
            double onward=distances.getJSONArray(i).optDouble(selected.size()+1)/METRES;
            if(!(outbound>0 && onward>=0) || snaps.getJSONObject(i).getDouble("distance")>250)continue;
            s.distance=progress+outbound;
            s.extra=Math.max(0,s.distance+onward-road.miles);
            JSONArray times=table.optJSONArray("durations");
            if(times!=null)s.detourMinutes=Math.max(0,(times.getJSONArray(0).optDouble(i)+times.getJSONArray(i).optDouble(selected.size()+1)-times.getJSONArray(0).optDouble(selected.size()+1))/60);
            int end=selected.size()+1;
            double reverse=distances.getJSONArray(end).optDouble(0)/METRES;
            double back=(distances.getJSONArray(end).optDouble(i)+distances.getJSONArray(i).optDouble(0))/METRES;
            s.access=reverseAccess(reverse,back,road.miles-progress);
            if(s.extra<=FIRST_DETOUR && Math.abs(s.distance-s.along)<1.5)verified.add(s);
        }
        return verified;
    }
}
