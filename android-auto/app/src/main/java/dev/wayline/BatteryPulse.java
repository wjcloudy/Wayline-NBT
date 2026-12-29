package dev.wayline;

// A sample can repeat the same percentage. GPS, power and redraws never advance this clock.
final class BatteryPulse {
    private long seen=-1;
    boolean take(long stamp,long now){
        if(stamp<0 || stamp<=seen || stamp>now || now-stamp>=HuReading.LINK_MS)return false;
        seen=stamp;
        return now-stamp<1200;
    }
    static String age(long millis){
        long seconds=Math.max(0,millis/1000);
        return seconds<60?seconds+"s":seconds<3600?seconds/60+"m":seconds/3600+"h";
    }
}
