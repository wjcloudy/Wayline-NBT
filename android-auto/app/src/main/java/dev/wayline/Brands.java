package dev.wayline;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.text.Normalizer;
import java.util.*;
import org.json.*;

// Use the same curated operator aliases for display and availability matching.
final class Brands {
    private final Map<String,String[]> marks=new HashMap<>();
    static String normalize(String text){
        return Normalizer.normalize(text,Normalizer.Form.NFD).toLowerCase(Locale.ROOT).replaceAll("[^a-z0-9]","");
    }
    Brands(InputStream source)throws Exception{
        StringBuilder data=new StringBuilder();
        try(BufferedReader in=new BufferedReader(new InputStreamReader(source,StandardCharsets.UTF_8))){
            String line;while((line=in.readLine())!=null)data.append(line);
        }
        JSONArray rows=new JSONArray(data.toString());
        for(int i=0;i<rows.length();i++){
            JSONArray row=rows.getJSONArray(i);
            String[] entry={row.getString(0),row.getString(1)};
            if(!entry[0].matches("[a-z]+\\.(png|jpeg|webp|svg|ico)"))throw new IOException("Invalid logo filename");
            for(int k=1;k<row.length();k++)marks.put(normalize(row.getString(k)),entry);
        }
    }
    private JSONObject services=new JSONObject();
    void loadServices(InputStream source)throws Exception{
        try(Scanner in=new Scanner(source,StandardCharsets.UTF_8.name())){
            services=new JSONObject(in.useDelimiter("\\A").next());
        }
    }
    void apply(Road.Stop site,Guide guide){
        apply(site);
        if(site.service.isEmpty() || guide==null)return;
        boolean france=site.frenchSite || site.teslaSite.startsWith("FR:");
        for(Guide.Turn turn:guide.steps){
            if(turn.at>site.along+1)break;
            if(turn.carried || turn.at+turn.length<site.along-1)continue;
            String road=turn.road.toUpperCase(Locale.ROOT).replace(" ","");
            if(road.matches(france?"A[0-9]+[A-Z]?":"M[0-9]+[A-Z]?|A[0-9]+[(]M[)]")){
                site.motorwayService=true;break;
            }
        }
    }
    void apply(Road.Stop site){
        String id=site.coords();
        JSONObject verified=services.optJSONObject(id);
        if(verified==null)site.service=services.optString(id,"");
        else{
            site.service=verified.optString("name");
            site.access=verified.optString("access","unknown");
            site.motorwayService=true;
        }
        String brand=site.brand.trim();
        String[] match=marks.get(normalize(brand));
        if(match==null){
            String prefix=brand.split("\\s+[-–|]\\s+",2)[0];
            if(brand.toLowerCase(Locale.ROOT).startsWith("fastned "))prefix="Fastned";
            match=marks.get(normalize(prefix));
        }
        if(match!=null){site.logo=match[0];site.display=match[1];}
    }
}
