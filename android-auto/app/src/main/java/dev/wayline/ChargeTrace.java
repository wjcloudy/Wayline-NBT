package dev.wayline;

import java.util.*;
import org.json.*;

// Absolute sample times allow the chart to show gaps when the adapter stops reporting.
final class ChargeTrace {
    final ArrayList<long[]> points=new ArrayList<>();
    // Pack average in hundredths of a degree. The third field marks a break in the line.
    final ArrayList<long[]> temperatures=new ArrayList<>();
    private long temperatureInterval=10000;
    private long interval=5000;
    private long started;
    // Elapsed time for the display only. Never restore a rate from the saved chart.
    private long inputAt=-1,idleAt=-1;
    private double lastInput;
    void interruptInput(){inputAt=idleAt=-1;lastInput=0;}
    long holdUntil(){
        if(inputAt<0)return 0;
        long end=inputAt+ChargeDetection.UPDATE_MS;
        return idleAt<0?end:Math.min(end,idleAt+ChargeDetection.POWER_MS);
    }
    double heldKw(long now){
        return now>=inputAt && now<holdUntil() && (idleAt>=0 || now-inputAt>=ChargeDetection.POWER_MS)?lastInput:0;
    }
    void reading(long now,long wallTime,double kw){
        // Ignore one zero on the chart while waiting for confirmation. Discharge takes effect immediately.
        if(kw>=0 && kw<.05 && idleAt<0 && inputAt>=0 && now<holdUntil()){
            idleAt=now;return;
        }
        sample(wallTime,kw);
        if(Double.isFinite(kw) && kw>=.3){
            inputAt=now;lastInput=kw;idleAt=-1;
        }else interruptInput();
    }
    void clear(){
        interruptInput();points.clear();interval=5000;started=0;
        temperatures.clear();temperatureInterval=10000;
    }
    void temperature(long time,double average){
        if(points.isEmpty() || time<started || time-points.get(points.size()-1)[0]>300000 ||
           !(average>=-60 && average<=120))return;
        int n=temperatures.size();
        long[] last=n>0?temperatures.get(n-1):null;
        if(last!=null && time<=last[0])return;
        boolean gap=last!=null && time-last[0]>=30000;
        long[] sample={time,Math.round(average*100),gap?1:0};
        if(n>1 && (time-started)/temperatureInterval==(last[0]-started)/temperatureInterval){
            sample[2]|=last[2];temperatures.set(n-1,sample);return;
        }
        if(n>=120){
            for(int i=n-1;i>0;i-=2){
                long[] removed=temperatures.remove(i);
                if(i<temperatures.size())temperatures.get(i)[2]|=removed[2];
                else sample[2]|=removed[2];
            }
            temperatureInterval*=2;
        }
        temperatures.add(sample);
    }
    // Match chargeAxis in charge.js. Round outwards on a coarse grid so
    // tiny changes in steady input do not constantly shift the labels.
    static final class Axis {
        final double low,high;
        Axis(List<long[]> samples,boolean temperature){
            long min=Long.MAX_VALUE,max=Long.MIN_VALUE;
            for(long[] p:samples){min=Math.min(min,p[1]);max=Math.max(max,p[1]);}
            double scale=temperature?100d:1000d;
            double floor=min/scale,peak=max/scale;
            double spread=peak-floor,span=Math.max(spread,temperature?1:peak<10?.6:2);
            double pad=Math.max(span*.08,(span-spread)/2);
            double step=span<=3?.2:span<=12?1:span<=25?2:5;
            double bottom=Math.floor((floor-pad)/step+1e-8)*step;
            if(!temperature)bottom=Math.max(0,bottom);
            double top=Math.ceil(Math.max(peak+pad,bottom+span)/step-1e-8)*step;
            low=Math.round(bottom*10)/10d;high=Math.round(top*10)/10d;
        }
        String tick(int i){
            double n=Math.round((low+(high-low)*i/2)*10)/10d;
            return n==(int)n?String.valueOf((int)n):String.valueOf(n);
        }
        float fraction(double value){return (float)((value-low)/(high-low));}
    }
    Axis temperatureAxis(){return temperatures.isEmpty()?null:new Axis(temperatures,true);}
    Axis powerAxis(){return points.isEmpty()?null:new Axis(points,false);}
    JSONObject thermal()throws JSONException{
        if(temperatures.isEmpty())return null;
        Axis axis=temperatureAxis();
        JSONArray series=new JSONArray();
        for(long[] p:temperatures)series.put(new JSONArray().put(p[0]).put(p[1]/100d).put(p[2]));
        return new JSONObject().put("low",axis.low).put("high",axis.high)
            .put("interval",temperatureInterval).put("points",series);
    }
    boolean expired(long now){
        if(points.isEmpty())return false;
        long last=points.get(points.size()-1)[0];
        return now<last || now-last>300000;
    }
    void sample(long now,double kw){
        if(!Double.isFinite(kw))return;
        if(expired(now))clear();
        if(points.isEmpty())started=now;
        long[] point={now,Math.round(Math.max(0,kw)*1000)};
        if(points.size()>1 && (now-started)/interval==(points.get(points.size()-1)[0]-started)/interval){
            points.set(points.size()-1,point);
        }else{
            if(points.size()>=120){
                for(int i=119;i>0;i-=2)points.remove(i);
                interval*=2;
            }
            points.add(point);
        }
    }
    JSONArray data()throws JSONException{
        JSONArray result=new JSONArray();
        for(long[] point:points)result.put(new JSONArray().put(point[0]).put(point[1]/1000.0));
        return result;
    }
    void restore(JSONArray saved,JSONObject thermal)throws JSONException{
        clear();
        if(saved!=null)for(int i=0;i<saved.length();i++){
            JSONArray p=saved.getJSONArray(i);sample(p.getLong(0),p.getDouble(1));
        }
        if(thermal!=null && !points.isEmpty()){
            JSONArray series=thermal.getJSONArray("points");
            for(int i=0;i<series.length() && i<120;i++){
                JSONArray p=series.getJSONArray(i);
                temperatures.add(new long[]{p.getLong(0),Math.round(p.getDouble(1)*100),p.optInt(2)});
            }
            temperatureInterval=Math.max(10000,thermal.optLong("interval"));
        }
    }
    JSONObject stats(JSONObject state,int target,double limit,long now)throws JSONException{
        double kw=state.optDouble("kw"),soc=state.optDouble("soc");
        double held=state.optBoolean("obdPaused")?0:heldKw(now);
        double rate=held>0?held:Double.isFinite(kw)?kw:state.optDouble("chargeRate",0);
        int minutes=state.optBoolean("live") && target>0 && Double.isFinite(soc)?
            Itinerary.minutes(soc,target,state.optDouble("capacity"),rate>=.3?Math.min(limit,rate):0):-1;
        return new JSONObject().put("lastKw",held).put("sampleMs",interval).put("points",data()).put("thermal",thermal())
            .put("target",target).put("minutes",minutes);
    }
}
