package dev.wayline;

import android.content.SharedPreferences;
import java.time.Instant;
import java.util.*;
import org.json.*;

// The downloaded list can suppress a bundled location, never add an unvetted one.
// Eligibility and current stall occupancy are independent.
final class TeslaAccess {
    static final String URL="https://raw.githubusercontent.com/Niek/tesla-superchargers/main/superchargers.json";
    static final long DAY=86400000L;
    static final long BUNDLED=Instant.parse("2026-12-23T23:30:00Z").toEpochMilli();
    private final Set<String> keys;
    final long checked;
    private TeslaAccess(Set<String> keys,long checked){this.keys=keys;this.checked=checked;}

    static Set<String> parse(JSONObject all){
        Set<String> keys=new HashSet<>();
        for(Iterator<String> it=all.keys();it.hasNext();){
            String id=it.next();
            JSONObject r=all.optJSONObject(id);
            if(r==null || !id.equals(r.optString("locationGUID")) ||
               !"ACCESS_TYPE_PUBLIC".equals(r.optString("access")) ||
               !"SITE_TYPE_SUPERCHARGER".equals(r.optString("type")) ||
               r.optInt("stalls")<1 || r.optInt("trtId")<1)continue;
            String cc=r.optString("countryCode");
            if(cc.equals("GB")||cc.equals("FR"))keys.add(cc+":"+r.optInt("trtId")+":"+id);
        }
        return keys;
    }
    static TeslaAccess cached(Set<String> keys,long stamp,long now){
        if(keys==null)stamp=BUNDLED;
        if((keys!=null && keys.isEmpty()) || stamp>now+DAY || now-stamp>7*DAY)return new TeslaAccess(Collections.emptySet(),0);
        return new TeslaAccess(keys,stamp);
    }
    static TeslaAccess load(SharedPreferences cache){
        long now=System.currentTimeMillis(),stamp=cache.getLong("checked",0);
        Set<String> ids=cache.getStringSet("allowed",null);
        if(ids==null || stamp>now || now-stamp>=DAY){
            try{
                JSONObject list=Network.request(URL,null);
                if(list.length()>0){
                    ids=parse(list);stamp=now;
                    cache.edit().putLong("checked",stamp).putStringSet("allowed",ids).apply();
                }
            }catch(Exception unavailable){ /* Use only a recent previously verified list. */ }
        }
        return cached(ids,stamp,now);
    }
    boolean allows(JSONArray row){
        String site=row.optString(7),key=row.optString(8);
        return "Tesla".equals(row.optString(4)) && row.optInt(5)>0 &&
            site.matches("(GB|FR):[A-Za-z0-9-]+") && key.startsWith(site.substring(0,3)) &&
            key.matches("(GB|FR):[0-9]+:[0-9a-f-]{36}") && (keys==null||keys.contains(key));
    }
    static String link(String site){
        if(site==null||!site.matches("(GB|FR):[A-Za-z0-9-]+"))return "";
        return "https://www.tesla.com/"+(site.startsWith("FR:")?"fr_FR":"en_GB")+
            "/findus/location/supercharger/"+site.substring(3);
    }
}
