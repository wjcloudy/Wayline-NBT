package dev.wayline;

// Elapsed time only. A GPS callback, redraw or timer must never count as a power sample.
final class ChargeDetection {
    private long stationarySince=-1,stoppedAt=-1,first=-1,last=-1,session;
    private int samples;
    static final long CONFIRM_MS=10000,POWER_MS=6000,UPDATE_MS=12000,FIX_MS=8000,PAUSE_MS=30000;
    void reset(){stationarySince=stoppedAt=first=last=-1;session=0;samples=0;}
    void motion(long stamp,double metresPerSecond){
        if(!(metresPerSecond>=0 && metresPerSecond<1)){reset();return;}
        if(stamp<0){reset();return;}
        if(stoppedAt<0||stamp<stoppedAt||stamp-stoppedAt>=FIX_MS){
            interrupted();stationarySince=stamp;
        }
        stoppedAt=stamp;
    }
    // The head unit timestamps power at acquisition. Its reading can arrive
    // after a newer stationary fix. Never accept a sample from before stopping.
    boolean stopped(long when){
        return stationarySince>=0 && when>=stationarySince && when-stoppedAt<FIX_MS
            && stoppedAt-when<POWER_MS;
    }
    void interrupted(){first=-1;}
    void sample(long now,double kw){
        if(!stopped(now) || !Double.isFinite(kw) || kw<.3){interrupted();return;}
        if(now<=last)return;
        if(last<0 || now-last>=PAUSE_MS)session=0;
        // Slow adapters may leave gaps between valid readings. Only a new sample confirms input.
        if(first<0 || now-last>=UPDATE_MS){first=now;samples=0;}
        samples++;
        last=now;
        if(session==0 && samples>=3 && now-first>=CONFIRM_MS)session=now;
    }
    long session(long now){return last>=0 && now>=last && now-last<PAUSE_MS?session:0;}
    boolean confirmed(long now){
        return stopped(now) && session(now)>0 && first>=0 && now-last<POWER_MS;
    }
}
