package dev.wayline;

import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.Locale;
import org.json.*;

final class Crossing {
    private static final DateTimeFormatter TIME=DateTimeFormatter.ofPattern("HH:mm",Locale.UK);
    private static final DateTimeFormatter DAY=DateTimeFormatter.ofPattern("d MMM HH:mm",Locale.UK);

    static int target(JSONObject booking){
        int pct=booking==null?0:booking.optInt("target");
        return pct>0 && pct<=100?pct:0;
    }
    // Once the last pre-terminal stop is behind us, report the actual
    // forecast even if consumption drifts above the requested level.
    // A new charger search still enforces the original check-in target.
    static Energy currentStops(Energy energy,double port,Road.Stop next){
        if(energy.checkInTarget==0 || port<0 || next==null || next.plannedAt<port)return energy;
        Energy live=Diversion.copy(energy);
        live.checkInTarget=0;
        return live;
    }
    static JSONObject prediction(JSONObject booking,boolean ukBound,Itinerary trip,JSONObject plan,Traffic traffic)throws JSONException{
        JSONObject result=forecast(booking,ukBound,trip.stamp,minutes(trip,plan,traffic));
        if(result.has("eta") && plan.has("checkInPct"))result.put("arrivalPct",plan.getInt("checkInPct"));
        return result;
    }
    // Stop the clock at passenger check-in, before boarding the train.
    static double minutes(Itinerary trip,JSONObject plan,Traffic traffic)throws JSONException{
        double terminal=trip.guide.road.checkInAt;
        if(terminal<0 || trip.progress>terminal || !plan.optBoolean("possible"))return Double.NaN;
        double time=trip.guide.eta(trip.progress,trip.pace)-trip.guide.eta(terminal,trip.pace);
        if(traffic!=null)time+=traffic.delayMinutes(trip.progress,terminal);
        JSONArray rows=plan.getJSONArray("rows");
        for(int i=0;i<rows.length();i++){
            JSONObject row=rows.getJSONObject(i);
            if(trip.progress+row.getDouble("along")>=terminal)break;
            time+=row.getDouble("minutes");
            if(!plan.optBoolean("active"))time+=row.optDouble("detourMinutes",0);
        }
        return time;
    }
    static String clock(ZonedDateTime time,ZonedDateTime reference){
        return time.format(time.toLocalDate().equals(reference.toLocalDate())?TIME:DAY);
    }
    static String duration(long minutes){
        return minutes<60?minutes+" min":minutes/60+"h"+(minutes%60==0?"":" "+minutes%60+"m");
    }
    static JSONObject forecast(JSONObject booking,boolean ukBound,long now,double minutes)throws JSONException{
        ZoneId zone=ZoneId.of(ukBound?"Europe/Paris":"Europe/London");
        JSONObject result=new JSONObject().put("terminal",ukBound?"Calais":"Folkestone")
            .put("local",ukBound?"French time":"UK time");
        if(booking==null || booking.optString("local").isEmpty())return result;
        String fare=booking.optString("fare","standard");
        ZonedDateTime departure;
        try{
            LocalDateTime date=LocalDateTime.parse(booking.getString("local"));
            if(zone.getRules().getValidOffsets(date).size()!=1)throw new DateTimeException("Clock change");
            departure=date.atZone(zone);
        }catch(DateTimeException ex){
            return result.put("error","Check departure time. It may overlap a clock change.");
        }
        result.put("booked",departure.format(DAY));
        // LeShuttle ticket terms effective 16 March 2026, pages 5–8.
        boolean timed=fare.equals("standard")||fare.equals("plus")||fare.equals("day");
        ZonedDateTime check=departure.minusHours(1);
        ZonedDateTime cutoff=fare.equals("day")?check:departure.plusHours(fare.equals("plus")?4:1);
        if(timed)result.put("check",clock(check,departure)).put("cutoff",clock(cutoff,departure));
        if(!Double.isFinite(minutes)||minutes<0)return result;
        ZonedDateTime arrival=Instant.ofEpochMilli(now+Math.round(minutes*60000)).atZone(zone);
        result.put("eta",clock(arrival,departure));
        if(!timed)return result.put("status","Check your ticket").put("short","Check fare");
        long margin=Math.floorDiv(check.toInstant().toEpochMilli()-arrival.toInstant().toEpochMilli(),60000L);
        long remaining=Math.floorDiv(cutoff.toInstant().toEpochMilli()-arrival.toInstant().toEpochMilli(),60000L);
        boolean late=arrival.isAfter(check),missed=late&&!arrival.isBefore(cutoff);
        boolean early=arrival.isBefore(departure.minusHours(4));
        String text=early?"Too early for check-in":missed?"Past cutoff":late?
            (remaining==0?"<1 min":duration(remaining))+" to cutoff":duration(margin)+" to spare";
        return result.put("late",late).put("missed",missed).put("early",early).put("status",text)
            .put("short",early?"Early":missed?"Past cutoff":late?"Late · "+(remaining==0?"<1":remaining)+"m left":margin+"m spare");
    }
}
