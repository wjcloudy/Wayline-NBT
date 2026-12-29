package dev.wayline;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.function.Consumer;
import org.json.*;

// Stream small pages to the map. Use the same coordinate keys and Tesla
// eligibility rules as the trip planner. No location permission is needed.
final class ChargerDirectory {
    static void read(InputStream stream,Brands brands,TeslaAccess tesla,Consumer<JSONArray> send)throws Exception{
        JSONArray page=new JSONArray();
        try(BufferedReader input=new BufferedReader(new InputStreamReader(stream,StandardCharsets.UTF_8))){
            String line;
            while((line=input.readLine())!=null){
                JSONArray row=new JSONArray(line);
                Road.Stop site=new Road.Stop(new Road.Point(row.getDouble(0),row.getDouble(1)),row.getString(2),row.getString(3));
                site.brand=row.getString(4);
                if(tesla!=null){
                    if(!tesla.allows(row))continue;
                    site.teslaSite=row.getString(7);
                }else if(site.brand.toLowerCase(Locale.ROOT).contains("tesla"))continue;
                brands.apply(site);
                if("checkAccess".equals(row.optString(7)))site.access="checkAccess";
                page.put(new JSONArray().put(site.coords()).put(site.name).put(site.network()).put(site.power)
                    .put(row.getInt(5)).put(site.logo).put(site.service).put(site.teslaSite).put(site.access));
                if(page.length()==300){send.accept(page);page=new JSONArray();}
            }
        }
        if(page.length()>0)send.accept(page);
    }
}
