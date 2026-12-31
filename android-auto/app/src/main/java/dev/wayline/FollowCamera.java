package dev.wayline;

/** Display pose only. Never feed a predicted heading back to the matcher,
 * driving history, speed limits or spoken directions. Angles are radians,
 * clockwise from north. */
final class FollowCamera {
    static double wrap(double value){return Math.atan2(Math.sin(value),Math.cos(value));}
    private static double clamp(double n,double bound){return Math.max(-bound,Math.min(bound,n));}

    // A critically damped second-order response keeps angular velocity across
    // GPS updates. A bounded turn rate handles a nearly reversing road tangent
    // on hairpins. Use short time steps even on a slow software canvas.
    static final class Axis {
        double angle=Double.NaN,rate;
        boolean settling;
        void reset(){angle=Double.NaN;rate=0;settling=false;}
        void follow(double target,double seconds,boolean camera){
            if(!Double.isFinite(angle)||!Double.isFinite(target)){
                reset();angle=target;return;
            }
            double frequency=camera?6.2:15,cap=camera?1.35:2.8;
            int steps=Math.max(1,(int)Math.ceil(seconds*90));
            double dt=seconds/steps,decay=Math.exp(-frequency*dt);
            for(int i=0;i<steps;i++){
                double error=wrap(target-angle);
                double v=(rate+frequency*(frequency*error-rate)*dt)*decay;
                v=clamp(rate+clamp(v-rate,(camera?5:14)*dt),cap);
                angle+=.5*(rate+v)*dt;
                rate=v;
            }
            double error=wrap(target-angle);
            settling=Math.abs(error)>.0005||Math.abs(rate)>.003;
            if(!settling){angle+=error;rate=0;}
        }
    }

    final Axis view=new Axis(),marker=new Axis();
    float zoom;
    boolean active,settling;
    private long last=-1;
    private double direction,aim;
    private static double tangent(Road road,double at,double behind,double ahead){
        Road.Point a=AutoRenderer.point(road,Math.max(0,at-behind/Road.METRES));
        Road.Point b=AutoRenderer.point(road,Math.min(road.miles,at+ahead/Road.METRES));
        double dx=(b.lon-a.lon)*Math.cos(Math.toRadians(a.lat)),dy=b.lat-a.lat;
        // A chord that cuts back onto itself can point across a roundabout.
        if(Math.hypot(dx,dy)*111195<(behind+ahead)*.22&&behind>1)
            return tangent(road,at,1,1);
        return Math.atan2(dx,dy);
    }
    static double direction(Road road,double at,double metresPerSecond){
        double radius=4+Math.min(7,metresPerSecond*.25);
        return tangent(road,at,radius,radius+1);
    }
    static double aim(Road road,double at,double metresPerSecond,double direction){
        double r=9+Math.min(11,metresPerSecond*.38);
        double ahead=tangent(road,at,r,r*2.05);
        return direction+.72*clamp(wrap(ahead-direction),.76);
    }
    void reset(){
        active=settling=false;last=-1;
        view.reset();marker.reset();
    }
    void update(AutoRenderer.Frame f,AutoRenderer.Frame fix,long now,boolean reset){
        if(reset||last<0||last>now||now-last>1200)reset();
        if(f==null||f.road==null||!f.follow||f.overview||f.preview!=null||!AutoJourney.fresh(f.state)||
                f.state.optBoolean("motionBlocked")||f.state.optBoolean("external")||f.state.optBoolean("maps")||
                f.state.optBoolean("review")||f.state.optBoolean("aboard")){
            reset();return;
        }
        double elapsed=last<0?0:Math.min(.12,(now-last)*.001);last=now;
        double kph=f.state.optBoolean("speedFresh")?f.state.optDouble("speed",0):0;
        double speed=kph>=0&&kph<=350?kph/3.6:0;
        // Hold the previous course at a stop. Keep the arrow on the short
        // tangent while the camera starts to look further into the bend.
        if(!active||speed>.5){
            direction=direction(f.road,f.progress,speed);
            aim=aim(f.road,f.progress,speed,direction);
            double gps=f.state.optDouble("course"),accuracy=f.state.optDouble("gpsAccuracy");
            if(speed>=3&&accuracy>0&&accuracy<=25&&gps>=0&&gps<360){
                // Course belongs to the measured fix, not the earlier pose
                // between fixes. Apply only a small, plausible correction.
                double error=wrap(Math.toRadians(gps)-direction(f.road,fix.progress,speed));
                double bias=error*Math.max(0,1-Math.abs(error)/.96);
                direction+=.45*bias;aim+=.24*bias;
            }
        }
        marker.follow(direction,elapsed,false);
        view.follow(f.view==AutoMap.NORTH?0:aim,elapsed,true);
        if(!active)zoom=f.zoom;
        else zoom+=(f.zoom-zoom)*(1-Math.exp(-elapsed/.32));
        if(Math.abs(f.zoom-zoom)<.0006)zoom=f.zoom;
        active=true;settling=view.settling||marker.settling||zoom!=f.zoom;
    }
}
