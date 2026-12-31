package dev.wayline;

import android.content.SharedPreferences;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import org.json.*;

// Download complete public maps. No trip or vehicle information is sent.
final class OperatorDirectory {
    static final String ION="https://wf-assets.com/ionity/mapdata.json";
    static final String ELECTRA="https://stations.go-electra.com/fr";
    static final long DAY=86400000L;
    static void add(JSONArray out,Set<String> seen,boolean fr,double x,double y,String label,int power,int count)throws Exception{
        label=label.trim();
        if(label.isEmpty() || label.length()>180 || label.matches("(?s).*[<>\\p{Cntrl}].*"))throw new IOException();
        if(!(fr?x>-6&&x<10&&y>41&&y<51.3:x>-9&&x<2&&y>49.8&&y<61)
            || power<1 || power>1000 || count<0 || count>300)throw new IOException();
        if(!seen.add(String.format(Locale.US,"%.6f,%.6f",x,y)))throw new IOException();
        out.put(new JSONArray().put(x).put(y).put(label).put(power+" kW")
            .put(count>0?"IONITY":"Electra").put(count).put(new JSONArray()).put(fr?"fr":"ccs"));
    }
    static JSONArray parse(String text,boolean ion)throws Exception{
        JSONArray out=new JSONArray();
        Set<String> seen=new HashSet<>();
        if(ion){
            JSONArray data=new JSONObject(text).getJSONArray("LocationDetails");
            int france=0,uk=0;
            for(int i=0;i<data.length();i++){
                JSONObject p=data.getJSONObject(i);
                String country=p.getString("country");
                boolean fr=country.equals("france");
                if(!(fr||country.equals("united-kingdom")) || !p.getString("state").equals("active"))continue;
                int count=0,power=0;
                for(int k:new int[]{600,500,400,350,200}){
                    int plugs=p.getInt("connectors"+k+"kw");
                    if(plugs<0||plugs>300)throw new IOException();
                    if(plugs>0 && power==0)power=k;
                    count+=plugs;
                }
                if(count==0)continue;
                if(count>p.getInt("connectorsTotal"))throw new IOException();
                add(out,seen,fr,p.getDouble("longitude"),p.getDouble("latitude"),p.getString("name"),power,count);
                if(fr)france++;else uk++;
            }
            if(france<155 || uk<80)throw new IOException();
        }else{
            String tag="id=\"stations-data\">";
            int begin=text.indexOf(tag),end=text.indexOf("</script>",begin);
            if(begin<0 || end<=begin)throw new IOException();
            JSONArray data=new JSONArray(text.substring(begin+tag.length(),end));
            for(int i=0;i<data.length();i++){
                JSONObject feature=data.getJSONObject(i),p=feature.getJSONObject("properties");
                if(!p.getString("country").equals("FR"))continue;
                JSONArray xy=feature.getJSONObject("geometry").getJSONArray("coordinates");
                add(out,seen,true,xy.getDouble(0),xy.getDouble(1),"Electra "+p.getString("name"),p.getInt("maxPower")/1000,0);
            }
            if(out.length()<370)throw new IOException();
        }
        if(out.length()>4000)throw new IOException();
        return out;
    }
    static boolean due(long now,long success,long attempt){
        return (now<success||now-success>=DAY) && (now<attempt||now-attempt>=3600000);
    }
    static synchronized boolean refresh(SharedPreferences cache){
        boolean changed=false;
        for(String key:new String[]{"ion","electra"}){
            long now=System.currentTimeMillis();
            if(!due(now,cache.getLong(key+"At",0),cache.getLong(key+"Try",0)))continue;
            cache.edit().putLong(key+"Try",now).apply();
            try{
                boolean ion=key.equals("ion");
                JSONArray rows=parse(Network.read(ion?ION:ELECTRA,null),ion);
                if(rows.length()<cache.getInt(key+"Count",0)*.9)continue;
                cache.edit().putString(key,rows.toString()).putLong(key+"At",now)
                    .putInt(key+"Count",rows.length()).apply();
                changed=true;
            }catch(Exception ignored){ /* Keep the previous complete operator snapshot. */ }
        }
        return changed;
    }
    static JSONArray cached(SharedPreferences c,String key){
        try{
            JSONArray rows=new JSONArray(c.getString(key,"[]"));
            if(rows.length()>0 && rows.length()==c.getInt(key+"Count",0))return rows;
        }catch(Exception ignored){}
        return null;
    }
    final JSONArray ion,electra;
    OperatorDirectory(SharedPreferences c){this(cached(c,"ion"),cached(c,"electra"));}
    OperatorDirectory(JSONArray i,JSONArray e){ion=i;electra=e;}
    // Keep the bundled coordinate for favourites and service areas. Do not
    // transfer point IDs to new sites or across carriageways.
    InputStream merge(String file,InputStream original)throws Exception{
        boolean fr=file.equals("fr");
        if(file.equals("tesla") || file.equals("us") || ion==null && (!fr||electra==null))return original;
        Map<String,List<JSONArray>> lookup=new HashMap<>();
        List<JSONArray> all=new ArrayList<>();
        for(JSONArray feed:new JSONArray[]{ion,electra})if(feed!=null){
            for(int i=0;i<feed.length();i++){
                JSONArray r=feed.getJSONArray(i);
                if(!file.equals(r.getString(7)))continue;
                all.add(r);
                lookup.computeIfAbsent(r.getString(2).toLowerCase(Locale.ROOT),k->new ArrayList<>()).add(r);
            }
        }
        Set<JSONArray> matched=new HashSet<>();
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();
        try(BufferedReader in=new BufferedReader(new InputStreamReader(original,StandardCharsets.UTF_8));
            BufferedWriter writer=new BufferedWriter(new OutputStreamWriter(bytes,StandardCharsets.UTF_8))){
            for(String line;(line=in.readLine())!=null;){
                if(line.contains("\"IONITY\"")||line.contains("\"Electra\"")||line.contains("\"ELECTRA\"")){
                    JSONArray row=new JSONArray(line);
                    boolean isIon="IONITY".equals(row.optString(4));
                    boolean isElectra="Electra".equals(row.optString(4));
                    boolean publicRecord="ELECTRA".equals(row.optString(4));
                    if(isIon&&ion!=null || (isElectra||publicRecord)&&electra!=null){
                        String label=(publicRecord?"Electra ":"")+row.getString(2);
                        JSONArray found=null;
                        for(JSONArray r:lookup.getOrDefault(label.toLowerCase(Locale.ROOT),Collections.emptyList())){
                            if(!row.getString(4).equalsIgnoreCase(r.getString(4)))continue;
                            double lat=row.getDouble(1);
                            double metres=111320*Math.hypot((r.getDouble(0)-row.getDouble(0))*Math.cos(Math.toRadians(lat)),r.getDouble(1)-lat);
                            if(metres<=(fr?10:100)){found=r;break;}
                        }
                        if(found==null && !publicRecord)continue;
                        if(found!=null){
                            matched.add(found);
                            if(isIon){
                                int hpc=found.getInt(5),count=row.getInt(5);
                                if(!fr || count<hpc || count>hpc+1 || row.getJSONArray(6).length()==0)
                                    row.put(5,hpc).put(6,new JSONArray());
                            }
                            row.put(3,found.getString(3));
                            line=row.toString();
                        }
                    }
                }
                writer.write(line);writer.newLine();
            }
            for(JSONArray r:all)if(!matched.contains(r)){
                JSONArray site=new JSONArray();
                for(int k=0;k<7;k++)site.put(r.get(k));
                // Electra lacks hours, connector counts and access restrictions.
                if(site.getInt(5)==0)site.put("checkAccess");
                writer.write(site.toString());writer.newLine();
            }
        }
        return new ByteArrayInputStream(bytes.toByteArray());
    }
}
