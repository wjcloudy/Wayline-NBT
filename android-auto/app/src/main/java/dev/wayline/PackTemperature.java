package dev.wayline;

import java.util.Locale;
import org.json.JSONException;
import org.json.JSONObject;

final class PackTemperature {
    final double min,max,avg;
    final long sampled;

    PackTemperature(double min,double max,double avg,long now){
        this.min=min;this.max=max;this.avg=avg;sampled=now;
    }
    boolean fresh(long now){return now>=sampled && now-sampled<30000;}
    JSONObject json()throws JSONException{
        return new JSONObject().put("min",min).put("max",max).put("avg",avg);
    }
    private static double degrees(String word){
        return (short)Integer.parseInt(word,16)/100.0;
    }
    // SME DDC0, signed hundredths of a degree Celsius, in min/max/average order.
    static PackTemperature decode(String text,long now){
        String first=null;
        for(String line:text.toUpperCase(Locale.ROOT).split("[\r\n>]+")){
            String s=line.replaceAll("\\s+","");
            if(s.isEmpty())continue;
            if(s.matches("607F1100962DDC0[0-9A-F]{4}"))first=s.substring(15);
            else if(first!=null && s.matches("607F121[0-9A-F]{8}([0-9A-F]{2}){0,2}")){
                if(first.equals("FFFF") && s.startsWith("FFFFFFFF",7))return null;
                double min=degrees(first),max=degrees(s.substring(7,11)),avg=degrees(s.substring(11,15));
                if(min < -60 || max>120 || avg<min || avg>max)return null;
                return new PackTemperature(min,max,avg,now);
            }else first=null;
        }
        return null;
    }
}
