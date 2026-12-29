package dev.wayline;

// A second, independent estimate for cars that return SOC but no power.
// Use only parked, uninterrupted live readings. Reject steps and old samples.
final class ChargeRate {
    double kw,firstSoc,previous;
    long start=-1,last;
    void reset(){start=-1;kw=0;}
    void observe(long now,double soc,double capacity){
        if(start<0 || now<=last || now-last>16000 || soc<previous-.15 || soc-previous>1.5){
            reset();start=now;firstSoc=soc;
        }
        last=now;previous=soc;
        long elapsed=now-start;
        if(elapsed<45000)return;
        double rate=(soc-firstSoc)*capacity*36000/elapsed;
        kw=soc-firstSoc>=.2 && rate<=60?rate:0;
        if(elapsed>=120000){start=now;firstSoc=soc;}
    }
}
