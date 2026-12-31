package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import org.json.*;

/** Operator snapshots stay on the requesting phone. A listing is never evidence of a free stall. */
final class TeslaAccess {
    static final String URL="https://raw.githubusercontent.com/Niek/tesla-superchargers/main/superchargers.json";
    static final String SITES="https://supercharge.info/service/supercharge/allSites";
    static final long DAY=86400000L;
    private static final TeslaAccess EMPTY=new TeslaAccess("",0);
    private final String lines;
    final long checked;

    private TeslaAccess(String data,long stamp){lines=data;checked=stamp;}
    InputStream rows(){return new ByteArrayInputStream(lines.getBytes(StandardCharsets.UTF_8));}
    boolean current(long now){return checked>0 && checked<=now && now-checked<7*DAY;}
    static TeslaAccess cached(SharedPreferences cache){
        long time=cache.getLong("matchedAt",0);
        String data=cache.getString("matched","");
        TeslaAccess known=new TeslaAccess(data,time);
        return known.current(System.currentTimeMillis())?known:EMPTY;
    }
    static synchronized TeslaAccess load(Context context){
        SharedPreferences cache=context.getSharedPreferences("tesla-access",Context.MODE_PRIVATE);
        long now=System.currentTimeMillis();
        TeslaAccess previous=cached(cache);
        if(!OperatorDirectory.due(now,previous.checked,cache.getLong("attempt",0)))return previous;
        cache.edit().putLong("attempt",now).apply();
        try{
            JSONObject ports=new JSONObject();
            try(InputStream src=context.getAssets().open("irve-ports.json");
                Scanner reader=new Scanner(src,StandardCharsets.UTF_8.name())){
                ports=new JSONObject(reader.useDelimiter("\\A").next());
            }catch(Exception missing){ /* Availability IDs are optional. */ }
            JSONObject permits=Network.request(URL,null);
            if(permits.length()==0)throw new IOException();
            TeslaAccess result=match(permits,Network.read(SITES,null),ports,now);
            cache.edit().remove("allowed").remove("checked")
                .putString("matched",result.lines).putLong("matchedAt",now).apply();
            return result;
        }catch(Exception unavailable){return previous;}
    }

    private static final class Site {
        final Road.Point point;
        final JSONObject row;
        Site(Road.Point p,JSONObject r){point=p;row=r;}
    }
    private static Road.Point point(JSONObject position){
        if(position==null)return null;
        double lon=position.optDouble("longitude"),lat=position.optDouble("latitude");
        return lon>-10&&lon<11&&lat>40&&lat<62?new Road.Point(lon,lat):null;
    }
    // Parse one object at a time. Keep only relevant records, including closed
    // and Tesla-only banks, so a nearby open bank cannot stand in for one.
    private static Map<String,List<Site>> directory(String text)throws Exception{
        Map<String,List<Site>> out=new HashMap<>();
        JSONTokener parsed=new JSONTokener(text);
        if(parsed.nextClean()!='[')throw new IOException();
        for(;;){
            Object item=parsed.nextValue();
            if(!(item instanceof JSONObject))throw new IOException();
            JSONObject row=(JSONObject)item,address=row.optJSONObject("address");
            String country=address==null?"":address.optString("country");
            String cc="United Kingdom".equals(country)?"GB":"France".equals(country)?"FR":"";
            Road.Point p=point(row.optJSONObject("gps"));
            if(!cc.isEmpty()&&p!=null)out.computeIfAbsent(cc,k->new ArrayList<>()).add(new Site(p,row));
            char separator=parsed.nextClean();
            if(separator==']')break;
            if(separator!=',')throw new IOException();
        }
        if(out.isEmpty()||parsed.nextClean()!=0)throw new IOException();
        return out;
    }
    private static JSONArray ports(JSONArray group,Road.Point p,int count){
        Set<String> ids=new TreeSet<>();
        if(group==null||group.length()!=count)return new JSONArray();
        for(int i=0;i<count;i++){
            JSONArray row=group.optJSONArray(i);
            if(row==null||!row.optString(0).matches("FRTSLE[A-Z0-9]+"))return new JSONArray();
            Road.Point port=new Road.Point(row.optDouble(1),row.optDouble(2));
            if(!(p.distance(port)*Road.METRES<=150))return new JSONArray();
            ids.add(row.optString(0));
        }
        return ids.size()==count?new JSONArray(ids):new JSONArray();
    }
    static TeslaAccess match(JSONObject permits,String text,JSONObject ports,long stamp)throws Exception{
        Map<String,List<Site>> sites=directory(text);
        Map<String,JSONArray> selected=new TreeMap<>();
        Set<String> ambiguous=new HashSet<>();
        for(Iterator<String> it=permits.keys();it.hasNext();){
            String id=it.next();
            JSONObject r=permits.optJSONObject(id);
            if(r==null||!id.equals(r.optString("locationGUID"))||!id.matches("[0-9a-f-]{36}")||
                !"ACCESS_TYPE_PUBLIC".equals(r.optString("access"))||
                !"SITE_TYPE_SUPERCHARGER".equals(r.optString("type")))continue;
            String cc=r.optString("countryCode"),name=r.optString("name").replaceFirst(", (UK|France)$","").trim();
            Road.Point p=point(r.optJSONObject("location"));
            int code=r.optInt("trtId");
            if(p==null||code<1||name.isEmpty()||name.length()>180||name.matches("(?s).*[<>\\p{Cntrl}].*"))continue;
            double nearest=Double.POSITIVE_INFINITY,next=nearest;
            JSONObject row=null;
            for(Site candidate:sites.getOrDefault(cc,Collections.emptyList())){
                double metres=p.distance(candidate.point)*Road.METRES;
                if(metres<nearest){next=nearest;nearest=metres;row=candidate.row;}
                else next=Math.min(next,metres);
            }
            if(row==null||nearest>300||!"OPEN".equals(row.optString("status"))||
               !Boolean.TRUE.equals(row.opt("otherEVs")))continue;
            String slug=row.optString("locationId","");
            if(!slug.matches("[A-Za-z0-9-]+")||row.isNull("locationId")||
                ((nearest>120||next<nearest+20)&&!slug.equals(String.valueOf(code))))continue;
            JSONObject plugs=row.optJSONObject("plugs");
            int count=Math.min(Math.min(r.optInt("stalls"),row.optInt("stallCount")),plugs==null?0:plugs.optInt("ccs2"));
            int kw=Math.min(r.optInt("power"),row.optInt("powerKilowatt"));
            if(count<1||count>300||kw<1||kw>1000)continue;
            JSONArray ids="FR".equals(cc)?ports(ports.optJSONArray("FRTSLP"+code),p,count):new JSONArray();
            String site=cc+":"+slug;
            JSONArray record=new JSONArray().put(Math.round(p.lon*1e6)/1e6).put(Math.round(p.lat*1e6)/1e6)
                .put(name).put(kw+" kW").put("Tesla").put(count).put(ids).put(site).put(cc+":"+code+":"+id);
            if(selected.put(site,record)!=null)ambiguous.add(site);
        }
        StringBuilder rows=new StringBuilder();
        for(Map.Entry<String,JSONArray> site:selected.entrySet())
            if(!ambiguous.contains(site.getKey()))rows.append(site.getValue()).append('\n');
        return new TeslaAccess(rows.toString(),stamp);
    }
    boolean allows(JSONArray row){
        String site=row.optString(7),key=row.optString(8);
        return checked>0&&"Tesla".equals(row.optString(4))&&row.optInt(5)>0&&
            site.matches("(GB|FR):[A-Za-z0-9-]+")&&key.startsWith(site.substring(0,3))&&
            key.matches("(GB|FR):[0-9]+:[0-9a-f-]{36}");
    }
    static String link(String site){
        if(site==null||!site.matches("(GB|FR):[A-Za-z0-9-]+"))return "";
        return "https://www.tesla.com/"+(site.startsWith("FR:")?"fr_FR":"en_GB")+
            "/findus/location/supercharger/"+site.substring(3);
    }
}
