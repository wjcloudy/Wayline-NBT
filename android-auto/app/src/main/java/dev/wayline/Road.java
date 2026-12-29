package dev.wayline;

import java.util.*;
import org.json.*;

final class Road {
    static final double METRES=1609.344;
    static final double START_RADIUS=.075; // About 120 m, inside the parked stop departure radius.
    static final double SITE_RADIUS=.65, MAX_DETOUR=1.25, FIRST_DETOUR=3.0;
    static final double WIDER_RADIUS=2.5, WIDER_DETOUR=8, WIDER_AHEAD=140;
    static final double OUTER_RADIUS=5, OUTER_DETOUR=14;
    static class Point {
        final double lon,lat;
        Point(double x,double y){lon=x;lat=y;}
        String coords(){return String.format(Locale.US,"%.6f,%.6f",lon,lat);}
        double distance(Point b){
            double dx=(lon-b.lon)*Math.cos(Math.toRadians((lat+b.lat)/2));
            return Math.hypot(dx,lat-b.lat)*69.0934;
        }
    }
    static final class Match {
        double along, away=Double.POSITIVE_INFINITY;
    }
    Guide guide;
    Point shaping;
    double shapeAt;
    boolean alternative;
    String summary="";
    Point aheadShape(double progress){
        return shaping!=null && shapeAt>progress+.12?shaping:null;
    }
    double viaAt=-1,checkInAt=-1;
    final List<Double> checkpoints=new ArrayList<>();
    final Point[] line;
    final double[] at;
    final double miles,minutes;
    Road(Point[] line,double miles,double minutes){
        this.line=line; this.miles=miles; this.minutes=minutes;
        at=new double[line.length];
        for(int i=1;i<line.length;i++)at[i]=at[i-1]+line[i].distance(line[i-1]);
        double length=at[line.length-1];
        if(length<=0 || miles<=0)throw new IllegalArgumentException();
        for(int i=1;i<line.length;i++)at[i]*=miles/length;
    }
    // Keep the nearby geometry intact for the camera. Thin only the distant overview.
    static final double DETAIL_MILES=12;
    JSONArray mapLine(double progress)throws JSONException{
        JSONArray result=new JSONArray();
        int stride=Math.max(1,line.length/2800);
        for(int i=0;i<line.length;i++){
            boolean local=at[i]>=progress-.15 && at[i]<=progress+DETAIL_MILES;
            if(!local && i%stride!=0 && i<line.length-1)continue;
            result.put(new JSONArray().put(line[i].lon).put(line[i].lat).put(at[i]));
        }
        return result;
    }
    Match nearest(Point p){return match(p,0,miles,Double.NaN,Double.NaN);}

    // A router response begins where the request was made. A later leg may
    // pass the same coordinates in the opposite direction.
    Match fromStart(Point p){
        double moved=line[0].distance(p);
        return match(p,0,Math.min(miles,.10+1.8*moved),moved,Double.NaN);
    }
    Match follow(Point p,double progress,long elapsedMs,double mps,double heading){
        // Do not reacquire an arbitrary branch after a tunnel or GPS outage.
        // A fix outside this corridor goes through normal reroute handling.
        double seconds=Math.max(0,Math.min(20,elapsedMs*.001));
        double target=progress+Math.min(50,Math.max(0,mps))*seconds/METRES;
        return match(p,Math.max(0,progress-.125),Math.min(miles,progress+(70+55*seconds)/METRES),target,heading);
    }
    private Match match(Point p,double start,double end,double target,double heading){
        Match m=new Match();
        double scale=Math.cos(Math.toRadians(p.lat)),best=Double.POSITIVE_INFINITY;
        int first=Arrays.binarySearch(at,start);
        first=first<0?-1-first:Math.max(1,first);
        for(int i=Math.max(1,first);i<line.length&&at[i-1]<=end;i++){
            Point a=line[i-1], b=line[i];
            double dx=(b.lon-a.lon)*scale,dy=b.lat-a.lat,len=dx*dx+dy*dy;
            double span=at[i]-at[i-1];
            if(len<=0||span<=0||at[i]<start)continue;
            double x=(p.lon-a.lon)*scale,y=p.lat-a.lat;
            double left=Math.max(0,(start-at[i-1])/span),right=Math.min(1,(end-at[i-1])/span);
            double t=Math.max(left,Math.min(right,(x*dx+y*dy)/len));
            double away=Math.hypot(x-dx*t,y-dy*t)*69.0934,along=at[i-1]+t*span;
            double score=away;
            if(Double.isFinite(target))score+=Math.min(.024,.15*Math.abs(along-target));
            if(Double.isFinite(heading))
                score+=.011*(1-Math.cos(Math.atan2(dx,dy)-Math.toRadians(heading)));
            if(score<best){best=score;m.away=away;m.along=along;}
        }
        return m;
    }
    // Use the full road geometry, not the simplified display polyline.
    // This separation explains eligibility. It isn't a driving detour.
    Map<String,Match> favouriteLocations(Set<String> saved){
        Map<String,Match> result=new HashMap<>();
        for(String id:saved){
            String[] pair=id.split(",");
            if(pair.length!=2)continue;
            try{
                double x=Double.parseDouble(pair[0]),y=Double.parseDouble(pair[1]);
                if(Math.abs(x)<=180&&Math.abs(y)<=90)result.put(id,nearest(new Point(x,y)));
            }catch(NumberFormatException ignored){}
        }
        return result;
    }
    static JSONObject outsideCorridor(Map<String,Match> saved,double progress)throws JSONException{
        JSONObject result=new JSONObject();
        for(Map.Entry<String,Match> entry:saved.entrySet()){
            Match m=entry.getValue();
            if(m.along>progress+.05 && m.away>SITE_RADIUS && Double.isFinite(m.away))
                result.put(entry.getKey(),m.away);
        }
        return result;
    }
    static class Stop extends Point {
        // Immutable coordinates are reused as keys across every live update.
        private volatile String key;
        @Override String coords(){
            if(key==null)key=super.coords();
            return key;
        }
        String name, power,brand="",display="",logo="",teslaSite="";
        String network(){return display.isEmpty()?brand:display;}
        String[] ids=new String[0];
        int count;
        boolean frenchSite,motorwayService,missingDetour,startOnly,wider;
        boolean atStart(Point here){return startOnly && here!=null && distance(here)<=START_RADIUS;}
        String service="",access="unknown";
        Availability.Reading status;
        double along,offset,distance,extra,plannedAt,detourMinutes=Double.NaN;
        // distance is the measured approach. along is the nearest point on
        // the original route. Do not charge the return loop to the inbound leg.
        double extraIn(){return distance>0?Math.max(0,distance-along):extra/2;}
        double extraOut(){return distance>0?Math.max(0,extra-(distance-along)):extra/2;}
        double detourLimit(){return !wider?FIRST_DETOUR:offset>WIDER_RADIUS?OUTER_DETOUR:WIDER_DETOUR;}
        double delay(){return Double.isFinite(detourMinutes)?detourMinutes:3*extra;}
        Stop(Point p,String name,String power){super(p.lon,p.lat);this.name=name;this.power=power;}
    }
    static List<Stop> ahead(List<Stop> all,double progress){
        return ahead(all,progress,MAX_DETOUR);
    }
    static List<Stop> firstChoices(List<Stop> all,double progress){
        return ahead(all,progress,FIRST_DETOUR);
    }
    static List<Stop> firstChoices(List<Stop> all,double progress,Point parked){
        List<Stop> choices=new ArrayList<>();
        for(Stop s:all)if(s.atStart(parked))choices.add(s);
        choices.sort(Comparator.comparingDouble(s->s.distance(parked)));
        choices.addAll(firstChoices(all,progress));
        return choices;
    }
    private static List<Stop> ahead(List<Stop> all,double progress,double limit){
        List<Stop> found=new ArrayList<>();
        for(Stop s:all){
            if(s.startOnly || s.along<=progress+.05 || s.distance<=progress)continue;
            if(s.wider ? limit==FIRST_DETOUR && s.extra<=s.detourLimit() && s.offset<=OUTER_RADIUS :
                    s.extra<=limit && s.offset<=SITE_RADIUS)found.add(s);
        }
        found.sort(Comparator.comparingDouble(s->s.distance));
        return found;
    }
}
