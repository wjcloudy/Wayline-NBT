package dev.wayline;

import org.json.*;

/** Local, per-car outside-air observations. Like NBT, retain only distance and
 * energy totals at comparable speeds. The reference energy corrects for speed
 * differences within a bin. No coordinates, timestamps or sensor IDs are saved. */
final class AirProfile {
    static final int SPEEDS=4, BANDS=8, MILD=4;
    static final String[] LABELS={"<0","0–4","5–9","10–14","15–19","20–24","25–29","30+"};
    static final double MIN_DISPLAY=5, MIN_COMPARE=20;
    static int bucket(double air){
        return !(air>=-40&&air<=60)?-1:Math.max(0,Math.min(7,1+(int)Math.floor(air/5)));
    }
    static int group(double kph){
        double mph=kph/Guide.KM;
        return !(mph>=5&&mph<=100)?-1:mph<30?0:mph<50?1:mph<65?2:3;
    }
    static String groupName(int g,boolean metric){
        if(g<0||g>=SPEEDS)return "";
        return (metric?new String[]{"8–48","48–80","80–105","105+"}:
            new String[]{"5–29","30–49","50–64","65+"})[g]+(metric?" km/h":" mph");
    }
    static final class Cell {
        double miles,net,reference;
        void add(double m,double kwh,double model){miles+=m;net+=kwh;reference+=model;}
        double rate(){
            double v=miles/net;
            return miles>=MIN_DISPLAY&&v>=1&&v<=8?v:Double.NaN;
        }
        double factor(){
            double f=net/reference;
            return Double.isFinite(rate())&&f>=.5&&f<=2.1?f:Double.NaN;
        }
    }
    final Cell[][] cells=new Cell[SPEEDS][BANDS];
    private long id,elapsed;
    private double lastSpeed,lastKw,lastAir;
    boolean dirty;
    AirProfile(){
        for(Cell[] row:cells)for(int i=0;i<BANDS;i++)row[i]=new Cell();
    }
    void interrupt(){id=elapsed=0;}
    // The HU power sample ID is its monotonic clock in ms. Check against
    // Android's elapsed time too. A re-sent page must never extend a sample.
    void observe(long stamp,long at,double speed,double kw,double air){
        if(stamp<=0||at<=0||bucket(air)<0||group(speed)<0||!(Math.abs(kw)<=180)){
            interrupt();return;
        }
        if(stamp==id)return;
        long dt=stamp-id;
        if(id>0&&dt>0&&dt<=5500&&at>=elapsed&&at-elapsed<=6500&&Math.abs(at-elapsed-dt)<=2100&&
                Math.abs(air-lastAir)<=3&&Math.abs(speed-lastSpeed)<32){
            double kph=(speed+lastSpeed)*.5, hours=dt/3600000.;
            double km=kph*hours;
            // Positive HU current goes into the pack. Include regenerative braking.
            cells[group(kph)][bucket((air+lastAir)*.5)].add(km/Guide.KM,-(kw+lastKw)*.5*hours,
                    Guide.consumption(kph)*km/100);
            dirty=true;
        }
        id=stamp;elapsed=at;lastSpeed=speed;lastKw=kw;lastAir=air;
    }
    // Report a measured efficiency difference, normalised for speed. Terrain,
    // HVAC, wind and driving style remain part of these net pack observations.
    double delta(int g,int t){
        if(t<0||t>=BANDS||g<0||g>=SPEEDS)return Double.NaN;
        Cell air=cells[g][t],mild=cells[g][MILD];
        if(Math.min(air.miles,mild.miles)<MIN_COMPARE)return Double.NaN;
        return mild.factor()/air.factor()-1;
    }
    double target(int g,int t){
        double ratio=1+delta(g,t);
        if(t==MILD||!Double.isFinite(ratio))return Double.NaN;
        return cells[g][MILD].factor()/Math.max(.65,Math.min(1.15,ratio));
    }
    // Blend a conditional estimate into the long-term component. Never
    // multiply the already trained car or recent driving by the full penalty.
    double weight(int g,int t){
        if(!Double.isFinite(target(g,t)))return 0;
        return Math.min(.6,Math.min(cells[g][t].miles,cells[g][MILD].miles)*.006);
    }
    double total(){
        double v=0;
        for(Cell[] row:cells)for(Cell b:row)v+=b.miles;
        return v;
    }
    JSONObject view(double air,double speed,Trim.Curve curve)throws JSONException{
        int t=bucket(air);
        JSONObject data=new JSONObject().put("current",t).put("group",group(speed)).put("total",total());
        JSONArray groups=new JSONArray();
        for(int g=0;g<SPEEDS;g++){
            JSONArray row=new JSONArray();
            for(int i=0;i<BANDS;i++){
                Cell b=cells[g][i];double v=b.rate();
                JSONArray stats=new JSONArray().put(b.miles);
                if(Double.isFinite(v))stats.put(v);
                row.put(stats);
            }
            JSONObject bin=new JSONObject().put("cells",row);
            double delta=delta(g,t);
            if(Double.isFinite(delta))bin.put("delta",delta);
            if(curve!=null&&t>=0&&weight(g,t)>0)bin.put("shift",curve.change(g));
            groups.put(bin);
        }
        return data.put("groups",groups);
    }
    String encode()throws JSONException{
        JSONArray all=new JSONArray();
        for(Cell[] row:cells)for(Cell b:row)all.put(new JSONArray().put(b.miles).put(b.net).put(b.reference));
        return all.toString();
    }
    static AirProfile load(String raw){
        AirProfile a=new AirProfile();
        if(raw==null||raw.length()>8192)return a;
        try{
            JSONArray arr=new JSONArray(raw);
            if(arr.length()!=SPEEDS*BANDS)return a;
            for(int i=0;i<arr.length();i++){
                JSONArray v=arr.getJSONArray(i);
                double m=v.getDouble(0),e=v.getDouble(1),r=v.getDouble(2);
                if(v.length()!=3||!(m>=0&&m<=1e7&&Math.abs(e)<=40*m&&r>=.19*m&&r<=.42*m))
                    return new AirProfile();
                a.cells[i/BANDS][i%BANDS].add(m,e,r);
            }
            return a;
        }catch(JSONException bad){return new AirProfile();}
    }
}
