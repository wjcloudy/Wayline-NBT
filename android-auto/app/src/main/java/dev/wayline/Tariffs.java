package dev.wayline;

import java.util.*;
import java.util.regex.*;
import org.json.*;
import static dev.wayline.Road.Stop;

// Public web prices are indicative. Only use a single recognised rate for the
// right site or connector class. A failed lookup must never block planning.
final class Tariffs {
    final JSONObject rates;
    final double custom;
    final String currency,brand;
    final boolean refresh;
    private String sitemap;
    private long sitemapAttempt;
    final Map<String,Rate> published=new HashMap<>();
    final Map<String,Long> attempts=new HashMap<>();
    static final long HOUR=3600000L;
    static final String EBORN="https://eborn.fr/tarifs/";
    static final String GRID="https://www.gridserve.com/location/";
    Tariffs(JSONObject trip){
        rates=trip.optJSONObject("rates");
        custom=trip.optDouble("price",-1);
        currency=trip.optString("currency","GBP");
        brand=trip.optString("priceNetwork",trip.optString("preferred","")).trim().toLowerCase(Locale.ROOT);
        refresh=trip.optBoolean("refreshRates",true);
    }
    static final String LOCATIONS="https://www.gridserve.com/location-sitemap.xml";
    private static final Pattern LOCATION=Pattern.compile("<loc>"+Pattern.quote(GRID)+"([a-z0-9-]{1,100})/</loc>");
    private static String place(String text){
        return text.toLowerCase(Locale.ROOT).replaceFirst("^(?:eh-|hu-|gridserve[ -]+)","")
            .replaceAll("\\bservices\\b","").replaceAll("[^a-z0-9]","");
    }
    static String location(String xml,Stop site){
        String name=place(site.name),area=place(site.service);
        String result="";
        Matcher m=LOCATION.matcher(xml);
        while(m.find()){
            String page=place(m.group(1));
            if(page.isEmpty()||!page.equals(name)&&!page.equals(area))continue;
            String found=GRID+m.group(1)+"/";
            if(!result.isEmpty()&&!found.equals(result))return "";
            result=found;
        }
        return result;
    }
    private synchronized String locations()throws Exception{
        long now=System.currentTimeMillis();
        if(sitemap==null&&(sitemapAttempt==0||now-sitemapAttempt>HOUR)){
            sitemapAttempt=now;
            sitemap=Network.read(LOCATIONS,null);
        }
        return sitemap==null?"":sitemap;
    }
    static final class Rate {
        final String unit,source;
        final double value;
        final long checked;
        Rate(String currency,double price,String origin,long stamp){
            unit=currency;value=price;source=origin;checked=stamp;
        }
        double cost(double metered){
            return value*("eborn".equals(source)?Math.ceil(metered):metered);
        }
    }
    static int band(Stop s){
        try{
            double power=Double.parseDouble(s.power.replace(',','.').split("[^0-9.]")[0]);
            return power<=0?-1:power<=25?0:power<=60?1:2;
        }catch(Exception e){return -1;}
    }
    String url(Stop s)throws Exception{
        if(!refresh)return "";
        if(s.frenchSite && "eborn".equalsIgnoreCase(s.network()) && band(s)>=0)return EBORN;
        if(!s.frenchSite && "GRIDSERVE".equalsIgnoreCase(s.network())){
            return location(locations(),s);
        }
        return "";
    }
    static final Pattern POINT=Pattern.compile("data-lat='(-?[0-9.]+)' data-lng='(-?[0-9.]+)'");
    static final Pattern PENCE=Pattern.compile("class='location__value'>([0-9]{1,3}(?:[.][0-9]+)?)p/kWh<");
    static final Pattern EURO=Pattern.compile("Non abonné ([0-9],[0-9]{2,3}) € TTC / kWh");
    static double parse(String url,String html,Stop s){
        if(url.startsWith(GRID)){
            Matcher m=POINT.matcher(html);
            if(!m.find() || Math.abs(Double.parseDouble(m.group(1))-s.lat)>.001 ||
                    Math.abs(Double.parseDouble(m.group(2))-s.lon)>.001)return -1;
            Matcher p=PENCE.matcher(html);
            if(!p.find())return -1;
            double rate=Double.parseDouble(p.group(1))/100;
            while(p.find())if(Double.parseDouble(p.group(1))/100!=rate)return -1;
            return rate;
        }
        if(EBORN.equals(url) && band(s)>=0){
            String text=html.replaceAll("<[^>]+>"," ").replace("&nbsp;"," ").replaceAll("\\s+"," ");
            int start=text.indexOf("Charge accélérée"),mid=text.indexOf("Entre 25 et 60kW",start);
            int end=text.indexOf("Supérieure à 60kW",mid);
            if(start<0 || mid<=start || end<=mid)return -1;
            String[] sections={text.substring(start,mid),text.substring(mid,end),text.substring(end)};
            Matcher prices=EURO.matcher(sections[band(s)]);
            if(!prices.find())return -1;
            double rate=Double.parseDouble(prices.group(1).replace(',','.'));
            if(!prices.find())return rate;
        }
        return -1;
    }
    Rate forSite(Stop s){
        String name=s.network().toLowerCase(Locale.ROOT);
        boolean euro=s.teslaSite.isEmpty()?s.frenchSite:s.teslaSite.startsWith("FR:");
        String unit=euro?"EUR":"GBP";
        if(custom>=0 && custom<=10 && unit.equals(currency) && (brand.isEmpty()||name.contains(brand)))
            return new Rate(unit,custom,"Manual",0);
        Rate quote=published.isEmpty()?null:published.get(s.coords());
        if(quote!=null && System.currentTimeMillis()-quote.checked<HOUR)return quote;
        boolean tesla=!s.teslaSite.isEmpty()||name.equals("tesla");
        String key=tesla?(euro?"teslaFR":"teslaGB"):euro?(name.contains("totalenergies")?"total":name.contains("vadea")?"vadea":"fr"):"gb";
        double fallback=tesla?(euro?.50:.65):!euro?.85:key.equals("total")?.65:key.equals("vadea")?.62:.60;
        double rate=rates==null?fallback:rates.optDouble(key,fallback);
        return new Rate(unit,rate>=0&&rate<=10?rate:fallback,"Estimate",0);
    }
}
