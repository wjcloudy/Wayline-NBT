package dev.wayline;

import java.util.ArrayDeque;

// Integrate time, distance and signed pack power together. Averaging individual
// mi/kWh readings would give disproportionate weight to coasting.
final class DrivingAverage {
    private static final long WINDOW=10000;
    private static final class Sample {
        final long at;
        final double kw,kph;
        Sample(long at,double kw,double kph){this.at=at;this.kw=kw;this.kph=kph;}
    }
    private final ArrayDeque<Sample> samples=new ArrayDeque<>();
    void reset(){samples.clear();}
    void sample(long now,double kw,double kph){
        if(!(kph>=8) || !Double.isFinite(kph) || !Double.isFinite(kw)){reset();return;}
        Sample last=samples.peekLast();
        if(last!=null){
            if(now<last.at || now-last.at>=ChargeDetection.POWER_MS)reset();
            else if(now==last.at)samples.removeLast();
        }
        samples.addLast(new Sample(now,kw,kph));
        // Keep one sample from before the cut to interpolate the first interval.
        while(samples.size()>1 && samples.peekFirst().at<now-WINDOW){
            Sample old=samples.removeFirst();
            if(samples.peekFirst().at>now-WINDOW){samples.addFirst(old);break;}
        }
    }
    double whPerKm(long now){
        Sample last=samples.peekLast();
        if(last==null || now<last.at || now-last.at>=ChargeDetection.POWER_MS)return Double.NaN;
        double distance=0,energy=0;
        Sample prev=null;
        for(Sample s:samples){
            if(prev!=null){
                long dt=s.at-Math.max(prev.at,now-WINDOW);
                if(dt>0){
                    double half=.5*dt/(s.at-prev.at);
                    distance+=dt*(s.kph+(prev.kph-s.kph)*half);
                    energy-=dt*(s.kw+(prev.kw-s.kw)*half);
                }
            }
            prev=s;
        }
        distance+=(now-last.at)*last.kph;
        energy-=(now-last.at)*last.kw;
        return distance>0?1000*energy/distance:Double.NaN;
    }
}
