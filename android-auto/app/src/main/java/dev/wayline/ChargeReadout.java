package dev.wayline;

// Display-only smoothing. Energy integration always uses the actual pack kW.
final class ChargeReadout {
    private double from,to;
    private long start=-1;
    void reset(){start=-1;}
    void sample(long now,double value,boolean animate){
        if(animate && start>=0 && value==to)return;
        double previous=at(now);
        from=animate && start>=0 && Math.abs(previous-value)<=10?previous:value;
        to=value;
        start=now;
    }
    double at(long now){
        if(now>=start+500 || from==to)return to;
        return from+(to-from)*Math.max(0,now-start)/500;
    }
}
