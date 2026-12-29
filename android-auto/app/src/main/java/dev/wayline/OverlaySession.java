package dev.wayline;

// User preference, temporary dismissal and window attachment are independent.
final class OverlaySession {
    boolean enabled, dismissed, mapsForeground;
    private long retryAfter;
    private int failures;

    void configure(boolean on){
        enabled=on;
        dismissed=false;
        attached();
    }
    void launchMaps(){
        dismissed=false;
        attached();
    }
    boolean visible(boolean external,boolean waylineVisible){
        return enabled && !dismissed && external && (!waylineVisible || mapsForeground);
    }
    boolean canAttach(long now){return now>=retryAfter;}
    void attached(){failures=0;retryAfter=0;}
    long failed(long now){
        long delay=failures==0?350:failures==1?1200:failures==2?3000:15000;
        failures=Math.min(3,failures+1);
        retryAfter=now+delay;
        return delay;
    }
}
