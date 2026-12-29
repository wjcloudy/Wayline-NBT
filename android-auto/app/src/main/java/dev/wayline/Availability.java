package dev.wayline;

import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.time.*;
import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

final class Availability {
    static final long FRESH=15*60_000L;
    static final class Reading {
        final int free,total,occupied,reserved,down,unknown;
        final long time;
        final String source;
        final boolean partial;
        Reading(int n,int count,long stamp,String origin){this(n,count,count-n,0,0,0,stamp,origin);}
        Reading(int n,int count,int used,int held,int offline,int missing,long stamp,String origin){
            // The planner treats zero as a confirmed unusable site.
            partial=missing>0;free=partial && n==0?-1:n;
            total=count;occupied=used;reserved=held;down=offline;unknown=missing;time=stamp;source=origin;
        }
        boolean valid(long now){
            return now>=time-60000 && now-time<=FRESH && total>0 && unknown>=0 && unknown<total &&
                (free>=0 || partial && free==-1) && occupied>=0 && reserved>=0 && down>=0 &&
                (long)Math.max(0,free)+occupied+reserved+down+unknown==total;
        }
    }
    static JSONObject describe(Stop s,long now)throws JSONException{
        Reading r=s.status;
        if(r==null || !r.valid(now))return new JSONObject().put("free",-1).put("count",s.count).put("partial",false);
        return new JSONObject().put("count",r.total).put("free",r.free).put("partial",r.partial)
            .put("occupied",r.occupied).put("reserved",r.reserved).put("outOfService",r.down).put("unknownPorts",r.unknown)
            .put("report",r.source).put("age",Math.max(0,(now-r.time)/60000));
    }
    static String normalId(String id){return id.trim().replace("*","").toUpperCase(Locale.ROOT);}
    static Map<Stop,Reading> french(List<Stop> sites,InputStream stream,long now)throws Exception {
        Set<String> points=new HashSet<>();
        for(Stop s:sites)for(String id:s.ids)points.add(normalId(id));
        Map<String,Reading> ports=new HashMap<>();
        try(BufferedReader reader=new BufferedReader(new InputStreamReader(stream,StandardCharsets.UTF_8))){
            String header=reader.readLine();
            if(header==null || !header.contains("id_pdc_itinerance,etat_pdc,occupation_pdc,horodatage,etat_prise_type_2,etat_prise_type_combo_ccs"))throw new IOException();
            String line;
            while((line=reader.readLine())!=null){
                int split=line.indexOf(',');
                if(split<1)continue;
                String id=normalId(line.substring(0,split));
                if(!points.contains(id))continue;
                String[] fields=line.split(",",-1);
                if(fields.length<6)continue;
                try{
                    long at=OffsetDateTime.parse(fields[3].replace(' ','T')).toInstant().toEpochMilli();
                    if(ports.containsKey(id) && ports.get(id).time>=at)continue;
                    boolean working="en_service".equals(fields[1]) && ("fonctionnel".equals(fields[5]) || fields[5].isEmpty());
                    boolean down="hors_service".equals(fields[1]) || "hors_service".equals(fields[5]);
                    int free=!down && working && "libre".equals(fields[2])?1:0;
                    int occupied=!down && working && "occupe".equals(fields[2])?1:0;
                    int reserved=!down && working && "reserve".equals(fields[2])?1:0;
                    int missing=down?0:1-free-occupied-reserved;
                    ports.put(id,new Reading(free,1,occupied,reserved,down?1:0,missing,at,"IRVE"));
                }catch(DateTimeException ignored){}
            }
        }
        Map<Stop,Reading> out=new HashMap<>();
        for(Stop s:sites){
            long oldest=now;
            int n=0,occupied=0,reserved=0,down=0;
            Set<String> seen=new HashSet<>();
            for(String raw:s.ids){
                String id=normalId(raw);
                if(!seen.add(id))continue;
                Reading r=ports.get(id);
                if(r!=null && r.valid(now)){
                    n+=r.free;occupied+=r.occupied;reserved+=r.reserved;down+=r.down;
                    oldest=Math.min(oldest,r.time);
                }
            }
            int missing=s.count-n-occupied-reserved-down;
            Reading reading=new Reading(n,s.count,occupied,reserved,down,missing,oldest,"IRVE");
            if(reading.valid(now))out.put(s,reading);
        }
        return out;
    }
    static Map<Stop,Reading> france(List<Stop> sites)throws Exception{
        HttpURLConnection c=(HttpURLConnection)new URL("https://proxy.transport.data.gouv.fr/resource/consolidation-nationale-irve-dynamique").openConnection();
        c.setConnectTimeout(8000);c.setReadTimeout(25000);
        c.setRequestProperty("User-Agent","WaylineEV/0.2");
        c.setRequestProperty("Accept-Encoding","gzip");
        try(InputStream in=c.getInputStream()){return french(sites,"gzip".equalsIgnoreCase(c.getContentEncoding())?new java.util.zip.GZIPInputStream(in):in,System.currentTimeMillis());}
        finally{c.disconnect();}
    }
    static final String CCS="IEC62196Type2CCS";
    static Reading parseTom(JSONObject data,long now)throws Exception{
        JSONArray ports=data.getJSONArray("connectors");
        for(int i=0;i<ports.length();i++){
            JSONObject group=ports.getJSONObject(i);
            if(!CCS.equals(group.getString("type")))continue;
            JSONObject status=group.getJSONObject("availability").getJSONObject("current");
            int total=group.getInt("total"),free=status.getInt("available");
            int occupied=status.optInt("occupied",0),held=status.optInt("reserved",0),down=status.optInt("outOfService",0);
            int missing=status.optInt("unknown",total-free-occupied-held-down);
            if(free<0)return null;
            Reading r=new Reading(free,total,occupied,held,down,missing,now,"TomTom");
            if(r.valid(now))return r;
        }
        return null;
    }
    interface Lookup { Reading read(Stop site)throws Exception; }
    // Keep one coherent snapshot. Adding counts from two feeds can count
    // the same connector twice. The planned stops are first in the list.
    static void supplement(List<Stop> sites,Map<Stop,Reading> found,Lookup lookup,long now){
        supplement(sites,found,lookup,now,-1);
    }
    static void supplement(List<Stop> sites,Map<Stop,Reading> found,Lookup lookup,long now,int round){
        List<Stop> eligible=new ArrayList<>();
        for(Stop s:sites){
            Reading prior=found.get(s);
            if(prior!=null && !prior.partial && prior.valid(now))continue;
            if(round>=0 && Brands.normalize(s.network()).length()<3)continue;
            eligible.add(s);
        }
        // The next stop and closest alternative stay at the front. A third
        // lookup advances even when a provider never returns a match.
        if(round>=0 && eligible.size()>3)Collections.swap(eligible,2,2+round%(eligible.size()-2));
        for(int i=0;i<Math.min(3,eligible.size());i++){
            Stop s=eligible.get(i);
            Reading prior=found.get(s);
            try{
                Reading candidate=lookup.read(s);
                if(candidate==null || !candidate.valid(now) || (prior!=null && prior.total!=candidate.total))continue;
                if(prior==null || !prior.valid(now) || (candidate.unknown<prior.unknown &&
                    (!candidate.partial || prior.free<1 || candidate.free>0)))found.put(s,candidate);
            }catch(Exception ignored){} // A failed check must not erase the French report.
        }
    }
    static final class TomSite {
        final String id;
        final boolean closeUK;
        TomSite(String id,boolean closeUK){this.id=id;this.closeUK=closeUK;}
        Reading reconcile(Stop s,Reading r){
            if(r==null || s.count==r.total)return r;
            if(!s.teslaSite.isEmpty() || s.brand.toLowerCase(Locale.ROOT).contains("tesla"))return null;
            if(s.count==0)return r;
            // A UK directory marker can cover just one post. Only use a
            // different site total for a unique nearby UK operator match.
            if(!closeUK || s.frenchSite || s.ids.length!=0)return null;
            if(r.total>s.count)return r;
            // A smaller live bank cannot prove that every port is busy.
            return new Reading(Math.max(0,r.free),s.count,r.occupied,r.reserved,r.down,
                    r.unknown+s.count-r.total,r.time,r.source);
        }
    }
    static boolean identifies(Stop site,String label){
        // Match complete words, allowing spaces and punctuation inside a
        // brand (e.g. bp pulse / bpPulse). Never match a URL or category.
        String[] words=java.text.Normalizer.normalize(label,java.text.Normalizer.Form.NFD)
                .replaceAll("\\p{M}","").toLowerCase(Locale.ROOT).split("[^a-z0-9]+");
        for(String name:new String[]{site.brand,site.network()}){
            String brand=Brands.normalize(name);
            if(brand.length()<3)continue;
            for(int start=0;start<words.length;start++){
                StringBuilder text=new StringBuilder();
                for(int i=start;i<words.length && text.length()<brand.length();i++)text.append(words[i]);
                if(brand.contentEquals(text))return true;
            }
        }
        return false;
    }
    static boolean oppositeSide(Stop s,String name){
        String directory=Brands.normalize(s.name+" "+s.service),poi=Brands.normalize(name);
        return directory.contains("northbound") && poi.contains("southbound") ||
            directory.contains("southbound") && poi.contains("northbound") ||
            directory.contains("eastbound") && poi.contains("westbound") ||
            directory.contains("westbound") && poi.contains("eastbound");
    }
    static TomSite match(Stop s,JSONArray results)throws JSONException{
        TomSite match=null;
        for(int i=0;i<results.length();i++){
            JSONObject p=results.optJSONObject(i);
            if(p==null)continue;
            JSONObject poi=p.optJSONObject("poi");
            if(poi==null)continue;
            JSONArray brands=poi.optJSONArray("brands");
            boolean named=identifies(s,poi.optString("name",""));
            boolean branded=false;
            if(brands!=null)for(int b=0;b<brands.length();b++){
                JSONObject brand=brands.optJSONObject(b);
                if(brand!=null && identifies(s,brand.optString("name","")))branded=true;
            }
            if((!branded && !named) || oppositeSide(s,poi.optString("name","")))continue;
            JSONObject sources=p.optJSONObject("dataSources");
            JSONObject availability=sources==null?null:sources.optJSONObject("chargingAvailability");
            String id=availability==null || availability.isNull("id")?"":availability.optString("id","").trim();
            // Multiple entries for the same feed are safe. Different banks
            // at one service area, or another matching site without an ID,
            // cannot be disambiguated from this response.
            if(id.isEmpty() || match!=null && !match.id.equals(id))return null;
            JSONObject address=p.optJSONObject("address"),position=p.optJSONObject("position");
            boolean uk=address!=null && ("GB".equals(address.optString("countryCode")) ||
                "GBR".equals(address.optString("countryCodeISO3")));
            boolean close=position!=null && s.distance(new Point(position.optDouble("lon"),position.optDouble("lat")))*METRES<=45;
            boolean explicit=branded || (named && (brands==null || brands.length()==0));
            boolean allow=uk && close && explicit;
            match=new TomSite(id,allow && (match==null || match.closeUK));
        }
        return match;
    }
    static Reading tom(Stop s,String key)throws Exception{
        String root="https://api.tomtom.com/search/2/";
        String params="&connectorSet="+CCS+"&key="+URLEncoder.encode(key,"UTF-8");
        JSONObject data=Network.request(root+"nearbySearch/.json?lat="+s.lat+"&lon="+s.lon+"&radius=90&limit=5"+params,null);
        TomSite match=match(s,data.getJSONArray("results"));
        if(match==null)return null;
        JSONObject report=Network.request(root+"chargingAvailability.json?chargingAvailability="+URLEncoder.encode(match.id,"UTF-8")+params,null);
        return match.reconcile(s,parseTom(report,System.currentTimeMillis()));
    }
}
