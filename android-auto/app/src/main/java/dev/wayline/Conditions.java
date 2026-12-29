package dev.wayline;

import java.util.*;
import org.json.*;

// Optional forecast sampled near each third of the remaining drive.
final class Conditions {
    static final class Sample {
        final double mile,temp,rain,wind,from;
        Sample(double mile,double temp,double rain,double wind,double from){
            this.mile=mile;this.temp=temp;this.rain=rain;this.wind=wind;this.from=from;
            if(!(temp>=-70 && temp<=65 && rain>=0 && rain<=300 && wind>=0 && wind<300 && from>=0 && from<=360))
                throw new IllegalArgumentException("Invalid forecast");
        }
    }
    final Sample[] samples;
    Conditions(Sample... data){samples=data;}
    Sample near(double mile){
        Sample best=samples[0];
        for(Sample s:samples)if(Math.abs(s.mile-mile)<Math.abs(best.mile-mile))best=s;
        return best;
    }
    // A bounded, provisional correction. The learning window sees the same adjusted prediction.
    double factor(double heading,double mile){return factor(heading,mile,true);}
    double factor(double heading,double mile,boolean temperature){
        Sample w=near(mile);
        double head=w.wind*Math.cos(Math.toRadians(heading-w.from));
        double thermal=Math.max(0,15-w.temp)*.006+Math.max(0,w.temp-25)*.003;
        return Math.max(.95,Math.min(1.30,1+(temperature?thermal:0)+Math.min(.06,w.rain*.018)+head*.003));
    }
    static Conditions fetch(Road road,double at)throws Exception{
        StringJoiner lats=new StringJoiner(","),lons=new StringJoiner(",");
        double[] miles=new double[3];
        int[] hours=new int[3];
        for(int i=0;i<3;i++){
            miles[i]=at+(road.miles-at)*(i+.5)/3;
            Road.Point p=Guide.point(road,miles[i]);
            lats.add(String.format(Locale.US,"%.3f",p.lat));lons.add(String.format(Locale.US,"%.3f",p.lon));
            hours[i]=(int)Math.round((road.guide.eta(at)-road.guide.eta(miles[i]))/60);
        }
        JSONArray all=new JSONArray(Network.read("https://api.open-meteo.com/v1/forecast?latitude="+lats+"&longitude="+lons+
            "&hourly=temperature_2m,precipitation,wind_speed_10m,wind_direction_10m&forecast_hours=48&wind_speed_unit=kmh",null));
        Sample[] data=new Sample[3];
        for(int i=0;i<3;i++){
            JSONObject h=all.getJSONObject(i).getJSONObject("hourly");int k=hours[i];
            data[i]=new Sample(miles[i],h.getJSONArray("temperature_2m").getDouble(k),
                h.getJSONArray("precipitation").getDouble(k),h.getJSONArray("wind_speed_10m").getDouble(k),
                h.getJSONArray("wind_direction_10m").getDouble(k));
        }
        return new Conditions(data);
    }
}
