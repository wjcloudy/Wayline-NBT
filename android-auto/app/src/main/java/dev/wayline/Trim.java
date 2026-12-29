package dev.wayline;

import org.json.*;
import java.util.Arrays;

// Factors multiply reference energy consumption. Only accepted, contiguous
// battery windows update the car baseline. A resumed trip restores its own recent trim.
final class Trim {
    static String profileKey(String name){
        String profile=name==null?"":name.trim();
        return "display-soc:"+(profile.isEmpty()?"My i3":profile).toLowerCase(java.util.Locale.ROOT);
    }
    // Knots every 10 km/h. Keep the old scalar as a trip summary and a
    // fallback for range estimates without road speeds. Never apply it twice.
    static final int FIRST=20,COUNT=12;
    static final double SIGMA=12;
    static final class Curve {
        private final double[] relative=new double[COUNT],car=new double[COUNT],recentShare=new double[COUNT];
        private final double[] target=new double[AirProfile.SPEEDS], weight=new double[AirProfile.SPEEDS];
        private final double origin;
        Curve(Trim trim){this(trim,null,Double.NaN,0);}
        Curve(Trim trim,AirProfile history,double air,double position){
            origin=position;
            double base=trim.factor();
            for(int i=0;i<COUNT;i++){
                relative[i]=trim.applied(i)/base;
                car[i]=trim.car[i]/base;
                recentShare[i]=Math.min(.7,trim.exposure[i]/12);
            }
            int t=AirProfile.bucket(air);
            if(history!=null&&t>=0)for(int g=0;g<weight.length;g++){
                weight[g]=history.weight(g,t);
                if(weight[g]>0)target[g]=history.target(g,t)/base;
            }
        }
        private double interpolate(double[] values,double speed){
            double bin=Math.max(0,Math.min(COUNT-1,(speed-FIRST)/10));
            int i=Math.min(COUNT-2,(int)bin);
            return values[i]+(bin-i)*(values[i+1]-values[i]);
        }
        double scale(double kph){return interpolate(relative,kph);}
        private double conditional(double kph,int g){
            double saved=interpolate(car,kph),fraction=weight[g]*(1-interpolate(recentShare,kph));
            double observed=Math.max(saved*.86,Math.min(saved*1.22,target[g]));
            return scale(kph)+(observed-saved)*fraction;
        }
        double change(int g){
            double kph=new double[]{20,40,57,70}[g]*Guide.KM;
            return conditional(kph,g)/scale(kph)-1;
        }
        // Replace the forecast's temperature term near the car, keeping wind
        // and rain. Further along the route transition to local forecast data.
        double environment(double kph,Conditions forecast,double heading,double mile){
            return environmentOver(kph,forecast,heading,mile,mile);
        }
        // Integral of local weight. Full for 10 miles, linear fade to zero
        // at mile 25. Long motorway steps must not sample just their midpoint.
        private double localMiles(double at){
            double d=at-origin;
            if(d<=10)return d;
            if(d>=25)return 17.5;
            return d-(d-10)*(d-10)/30;
        }
        double environmentOver(double kph,Conditions forecast,double heading,double from,double to){
            int g=AirProfile.group(kph);
            double baseline=scale(kph);
            boolean trained=g>=0&&weight[g]>0;
            double local=trained?conditional(kph,g):baseline;
            if(forecast==null)return local;
            if(!(to>from)){
                double normal=baseline*forecast.factor(heading,from);
                if(!trained)return normal;
                double blend=Math.max(0,Math.min(1,(25-(from-origin))/15));
                return normal+blend*(local*forecast.factor(heading,from,false)-normal);
            }
            // Conditions.near switches at forecast midpoints. Integrate both
            // effects so splitting the same road never changes its estimate.
            double sum=0,at=from;
            for(int i=0;i<forecast.samples.length&&at<to;i++){
                double end=i+1==forecast.samples.length?to:
                    Math.min(to,(forecast.samples[i].mile+forecast.samples[i+1].mile)*.5);
                if(end<=at)continue;
                double mid=(at+end)*.5;
                double normal=baseline*forecast.factor(heading,mid);
                sum+=normal*(end-at);
                if(trained)sum+=(localMiles(end)-localMiles(at))*
                    (local*forecast.factor(heading,mid,false)-normal);
                at=end;
            }
            return sum/(to-from);
        }
    }
    final double[] car=new double[COUNT],trip=new double[COUNT],exposure=new double[COUNT];
    SpeedFit carFit,tripFit;
    // Weighted distance used by each long-term knot. Unlike exposure,
    // this does not reset when a new journey starts.
    final double[] sampled=new double[COUNT];
    long learnedAt;
    boolean partialCoverage,resumed;
    double windowSpeed,speedSum,flatEnergy,weightedSpeed;
    Curve curve;
    private double applied(int i){
        return car[i]+(trip[i]-car[i])*Math.min(.7,exposure[i]/12);
    }
    // Older scalar histories seed every knot.
    void restore(String json){
        Arrays.fill(car,baseline);
        if(json!=null)try{
            JSONArray data=new JSONArray(json);
            if(data.length()==COUNT){
                double[] saved=new double[COUNT];
                for(int i=0;i<COUNT;i++){
                    saved[i]=data.getDouble(i);
                    if(!(saved[i]>0 && saved[i]<10))throw new JSONException("Bad trim");
                }
                System.arraycopy(saved,0,car,0,COUNT);
            }
        }catch(JSONException ignored){}
        System.arraycopy(car,0,trip,0,COUNT);
        Arrays.fill(exposure,0);
        carFit=new SpeedFit(car);tripFit=new SpeedFit(trip);
        curve=new Curve(this);
    }
    void resume(double recent,double miles,double[] knots,double[] distances){
        this.recent=recent;shortMiles=miles;
        System.arraycopy(knots,0,trip,0,COUNT);
        System.arraycopy(distances,0,exposure,0,COUNT);
        tripFit=new SpeedFit(trip);
        resetWindow(); // Never measure a battery drop across a restart.
        curve=new Curve(this);
        resumed=true;
    }
    String save(){
        JSONArray data=new JSONArray();
        for(double value:car)data.put((Object)value);
        return data.toString();
    }
    JSONArray bands(){
        JSONArray data=new JSONArray();
        for(int i=0;i<COUNT;i++)data.put(new JSONArray().put(FIRST+10*i)
            .put((Object)car[i]).put((Object)trip[i]).put((Object)applied(i)).put((Object)Guide.consumption(FIRST+10*i)).put((Object)sampled[i]));
        return data;
    }
    final double seed;
    double windowMiles,windowRatio;
    double baseline, recent, learnedMiles, shortMiles;
    private double startSoc,lastSoc,startAt,lastAt,modelled;
    private long lastTime=-1;
    Trim(double efficiency,double saved,double miles){
        seed=3.7/efficiency;
        baseline=saved>0 && Double.isFinite(saved)?saved:seed;
        learnedMiles=Math.max(0,miles);
        recent=baseline;
        restore(null);
    }
    double factor(){
        return baseline+(recent-baseline)*Math.min(.7,shortMiles/12);
    }
    void resetWindow(){lastTime=-1;modelled=0;}
    private void start(double at,double soc,long ms){
        flatEnergy=weightedSpeed=speedSum=0;
        startSoc=lastSoc=soc;startAt=lastAt=at;lastTime=ms;modelled=0;
    }
    boolean observe(double soc,double at,long ms,double kwh,Guide guide,double pace){
        if(!(pace>=10 && pace<=150) || !Double.isFinite(soc) || soc<0 || soc>100 || guide==null || !Double.isFinite(at)){
            resetWindow();return false;
        }
        if(lastTime<0 || ms<=lastTime || ms-lastTime>16000 || at<lastAt ||
            at-lastAt>.04+(ms-lastTime)*.000032 || soc>lastSoc+.35 || lastSoc-soc>2.5){
            start(at,soc,ms);return false;
        }
        if(guide.carriedMiles(lastAt,at)>0){resetWindow();return false;}
        // Compare against the untrimmed reference at measured GPS speed,
        // retaining terrain and weather. A learned curve must not train on itself.
        Guide.Leg leg=guide.leg(lastAt,at,pace,1,null,null,true);
        if(leg.net<0){resetWindow();return false;}
        modelled+=leg.net;
        flatEnergy+=leg.measuredFlat;
        speedSum+=(at-lastAt)*pace;
        weightedSpeed+=leg.measuredFlat*Math.min(130,Math.max(FIRST,pace));
        lastAt=at;lastTime=ms;lastSoc=soc;
        double distance=at-startAt,drop=startSoc-soc;
        if(distance<2 || drop<2 || modelled<.4 || !(flatEnergy>0))return false;
        // Gravity is additive in Guide. Only the level-road component is
        // scaled by the learned curve. Use one observation per battery drop.
        double ratio=1+(kwh*drop/100-modelled)/flatEnergy;
        if(!Double.isFinite(ratio) || ratio<.5 || ratio>2.1){start(at,soc,ms);return false;}
        // Route energy reports the actual total energy difference and speed.
        windowMiles=distance;windowRatio=kwh*drop/100/modelled;windowSpeed=speedSum/distance;
        double sample=Math.min(1.75,Math.max(.7,ratio));
        // About 6 miles of recent conditions versus 200 miles for the car.
        recent+=(sample-recent)*(1-Math.exp(-distance/6));
        baseline+=(sample-baseline)*(1-Math.exp(-distance/200));
        learnedMiles+=distance;shortMiles+=distance;
        double fitSpeed=weightedSpeed/flatEnergy;
        for(int i=0;i<COUNT;i++){
            double z=(fitSpeed-FIRST-10*i)/SIGMA;
            if(Math.abs(z)>3)continue;
            double weight=distance*Math.exp(-.5*z*z);
            // Retain the usual response at the observed speed. Established
            // knots resist indirect corrections from more distant speeds.
            double confidence=Math.min(1,sampled[i]/200);
            double influence=weight/(1+confidence*z*z);
            trip[i]=tripFit.update(i,fitSpeed,sample,influence,6);
            car[i]=carFit.update(i,fitSpeed,sample,influence,200);
            exposure[i]+=weight;sampled[i]+=weight;
        }
        curve=new Curve(this);
        start(at,soc,ms);
        return true;
    }
}
