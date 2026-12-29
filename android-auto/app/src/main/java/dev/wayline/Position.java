package dev.wayline;

import android.location.Location;

/** Use the instant the sensor measured a position, even on batched callbacks. */
final class Position {
    private Position(){}
    static boolean speedKnown(Location f){
        return f!=null&&f.hasSpeed()&&Float.isFinite(f.getSpeed())&&f.getSpeed()>=0&&
            (!f.hasSpeedAccuracy()||f.getSpeedAccuracyMetersPerSecond()>=0&&f.getSpeedAccuracyMetersPerSecond()<=3);
    }
    static boolean valid(Location f,long now){
        if(f==null||!f.hasAccuracy()||!(f.getAccuracy()>0&&f.getAccuracy()<=90))return false;
        long at=f.getElapsedRealtimeNanos()/1000000L;
        return at>0&&at<=now&&now-at<8000&&Math.abs(f.getLatitude())<=90&&Math.abs(f.getLongitude())<=180&&
            (!f.hasSpeed()||f.getSpeed()>=0&&Float.isFinite(f.getSpeed()));
    }
}
