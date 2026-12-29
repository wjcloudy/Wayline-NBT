package dev.wayline;

import org.json.*;

// One local line at each speed knot. Store only exponentially weighted
// moments, never individual readings or locations.
final class SpeedFit {
    private final double[] prior;
    private final double[] mass=new double[Trim.COUNT], x=new double[Trim.COUNT],
        y=new double[Trim.COUNT], variance=new double[Trim.COUNT], covariance=new double[Trim.COUNT];

    // Retain the last supported gradient when a long cruise leaves almost
    // no speed variation. A missing slope is distinct from a measured zero.
    private final double[] lastSlope=new double[Trim.COUNT], slopeSpeed=new double[Trim.COUNT],
        low=new double[Trim.COUNT], high=new double[Trim.COUNT];
    private static final double UNKNOWN=1;
    SpeedFit(double[] curve){
        prior=curve.clone();
        java.util.Arrays.fill(lastSlope,UNKNOWN);
    }

    private double at(double speed){
        double bin=Math.max(0,Math.min(Trim.COUNT-1,(speed-Trim.FIRST)/10));
        int k=Math.min(Trim.COUNT-2,(int)bin);
        return prior[k]+(prior[k+1]-prior[k])*(bin-k);
    }

    double update(int i,double speed,double factor,double weight,double horizon){
        // Normalise over real observations only. The saved curve supplies a
        // starting prediction but is not evidence of a measured speed spread.
        if(mass[i]==0)low[i]=high[i]=speed;
        low[i]=Math.min(low[i],speed);
        high[i]=Math.max(high[i],speed);
        double gain=-Math.expm1(-weight/horizon);
        mass[i]+=gain*(1-mass[i]);
        double share=gain/mass[i],dx=speed-x[i],dy=factor-y[i];
        x[i]+=share*dx;
        y[i]+=share*dy;
        variance[i]=(1-share)*(variance[i]+share*dx*dx);
        covariance[i]=(1-share)*(covariance[i]+share*dx*dy);

        // The speed spread can shrink to zero during a long cruise. Keep
        // the supported slope over the observed span, even as the level
        // adapts. Near-identical readings do not constitute a new speed.
        double knot=Trim.FIRST+10*i,change=prior[i]-at(x[i]);
        if(variance[i]>=16 && (lastSlope[i]==UNKNOWN || Math.abs(speed-slopeSpeed[i])>=2)){
            lastSlope[i]=Math.max(-.01,Math.min(.01,covariance[i]/variance[i]));
            slopeSpeed[i]=speed;
        }
        if(lastSlope[i]!=UNKNOWN){
            // Outside observed speeds retain the original curve's shape.
            double edge=Math.max(low[i],Math.min(high[i],knot));
            change=(edge-x[i])*lastSlope[i]+prior[i]-at(edge);
        }
        double target=Math.max(.7,Math.min(1.75,y[i]+change));
        return prior[i]+mass[i]*(target-prior[i]);
    }

    JSONArray save()throws JSONException{
        return new JSONArray().put(new JSONArray(prior)).put(new JSONArray(mass))
            .put(new JSONArray(x)).put(new JSONArray(y)).put(new JSONArray(variance)).put(new JSONArray(covariance))
            .put(new JSONArray(lastSlope)).put(new JSONArray(slopeSpeed)).put(new JSONArray(low)).put(new JSONArray(high));
    }

    static SpeedFit load(JSONArray data,double[] curve){
        if(data!=null)try{
            SpeedFit fit=new SpeedFit(curve);
            double[][] rows={fit.prior,fit.mass,fit.x,fit.y,fit.variance,fit.covariance,fit.lastSlope,
                fit.slopeSpeed,fit.low,fit.high};
            if(data.length()!=rows.length)return new SpeedFit(curve);
            for(int r=0;r<rows.length;r++){
                JSONArray row=data.getJSONArray(r);
                if(row.length()!=Trim.COUNT)return new SpeedFit(curve);
                for(int i=0;i<Trim.COUNT;i++){
                    double v=row.getDouble(i);
                    if(!Double.isFinite(v))return new SpeedFit(curve);
                    rows[r][i]=v;
                }
            }
            for(int i=0;i<Trim.COUNT;i++){
                if(fit.prior[i]<=0 || fit.prior[i]>=10 || fit.mass[i]<0 || fit.mass[i]>1 ||
                    fit.x[i]<0 || fit.x[i]>131 || fit.y[i]<0 || fit.y[i]>1.76 ||
                    fit.variance[i]<0 || fit.variance[i]>3100 || Math.abs(fit.covariance[i])>32 ||
                    fit.low[i]<0 || fit.high[i]>131 || fit.low[i]>fit.high[i] ||
                    fit.slopeSpeed[i]<0 || fit.slopeSpeed[i]>131 ||
                    (fit.lastSlope[i]!=UNKNOWN && Math.abs(fit.lastSlope[i])>.01))
                    return new SpeedFit(curve);
            }
            return fit;
        }catch(JSONException ignored){}
        // Older installations and incomplete metadata always retain their curve.
        return new SpeedFit(curve);
    }
}
