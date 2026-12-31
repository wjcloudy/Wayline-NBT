package dev.wayline;

import java.util.*;
import org.json.*;
import static dev.wayline.Road.*;

final class Guide {
    static final double KM=1.609344;
    static class Turn {
        double at,length,speed,minutes;
        String type,side,road,direction,ref;
        boolean motorway,carried;
        double heading;
        String exit="",lanes="",sign="",drivingSide="";
        int roundExit;
        double bend;
        void laneGuide(JSONObject s){
            JSONArray intersections=s.optJSONArray("intersections");
            if(intersections==null)return;
            for(int i=intersections.length()-1;i>=0;i--){
                JSONObject cross=intersections.optJSONObject(i);
                JSONArray choices=cross==null?null:cross.optJSONArray("lanes");
                if(choices==null || choices.length()<2 || choices.length()>8)continue;
                StringBuilder row=new StringBuilder();
                for(int k=0;k<choices.length();k++){
                    JSONObject l=choices.optJSONObject(k);
                    if(l==null || !l.has("valid"))return;
                    row.append(l.optBoolean("valid")?'1':'0');
                }
                if(row.indexOf("1")>=0)lanes=row.toString();
                return;
            }
        }
        Turn(JSONObject step,double at)throws Exception{
            this.at=at;
            length=step.getDouble("distance")/METRES;
            minutes=step.getDouble("duration")/60;
            JSONObject m=step.getJSONObject("maneuver");
            type=m.getString("type");side=m.optString("modifier","");
            ref=step.optString("ref","").split(";")[0];
            String name=step.optString("name","");
            road=!ref.isEmpty()?ref:name;
            if(road.isEmpty())road=step.optString("destinations","").split(";")[0];
            double kph=minutes>0?length*KM*60/minutes:0;
            String mode=step.optString("mode","");
            boolean shuttle=length>2 && name.toLowerCase(Locale.ROOT).matches(".*(eurotunnel|leshuttle|le shuttle|channel tunnel shuttle).*");
            carried=mode.equals("ferry") || mode.equals("train") || mode.equals("shuttle_train") || shuttle;
            drivingSide=step.optString("driving_side","");
            if(type.equals("roundabout")||type.equals("rotary"))roundExit=m.optInt("exit",0);
            else exit=step.optString("exits","").split(";")[0];
            sign=step.optString("destinations","").replace(";", " · ");
            heading=m.optDouble("bearing_after",0);
            bend=(heading-m.optDouble("bearing_before",heading)+540)%360-180;
            laneGuide(step);
            motorway=!carried && (ref.matches("(?i)(M|A) ?[0-9]+.*") && kph>75 || kph>90);
            speed=motorway?kph:Math.min(90,kph);
            String action;
            switch(type){
                case "charging stop":action="Arrive at charger";road="";break;
                case "arrive":action="Arrive at destination";break;
                case "depart":action="Head out";break;
                case "rotary":case "roundabout":
                    action=m.has("exit")?"Roundabout, exit "+m.getInt("exit"):"Enter roundabout";break;
                case "exit rotary":case "exit roundabout":action="Leave roundabout";break;
                case "off ramp":action="Exit "+side.replace("slight ","");break;
                case "on ramp":action="Take ramp "+side;break;
                case "merge":action="Merge "+side;break;
                case "fork":action="Keep "+side;break;
                case "new name":action="Continue";break;
                default:action=side.equals("uturn")?"Make a U-turn":side.equals("straight")||side.isEmpty()?"Continue":"Turn "+side;
            }
            direction=carried?(shuttle?"Board LeShuttle":mode.equals("ferry")?"Board ferry":"Board train"):action.trim()+(road.isEmpty()||type.equals("arrive")?"":" onto "+road);
        }
    }
    final List<Turn> steps=new ArrayList<>();
    // A slip road can be unnamed for several steps. Name only a nearby
    // numbered road reached along this route, never a guessed junction ID.
    String instruction(int index){
        Turn turn=steps.get(index);
        if((!"off ramp".equals(turn.type)&&!"on ramp".equals(turn.type))||
            turn.carried||!turn.road.isEmpty()||!turn.sign.isEmpty())return turn.direction;
        for(int i=index+1;i<steps.size()&&i<=index+2;i++){
            Turn link=steps.get(i);
            double metres=(link.at-turn.at)*METRES;
            if(link.carried||!(metres>=0&&metres<=300))break;
            switch(link.type){
                case "fork": case "merge": case "new name": case "continue": break;
                default: return turn.direction;
            }
            String ref=link.ref.trim();
            if(ref.matches("(?i)[AMB] ?[0-9]{1,4}(?:[A-Z]|\\(M\\))?"))
                return turn.direction+" for "+ref;
            if(!link.road.isEmpty()||!link.sign.isEmpty())break;
        }
        return turn.direction;
    }
    final List<LaneGroup> junctions=new ArrayList<>();
    static final class LaneGroup {
        final double at;
        final String valid;
        final int[] arrows;
        final boolean rightTraffic;
        LaneGroup(double miles,String mask,int[] directions,boolean right){
            at=miles;valid=mask;arrows=directions;rightTraffic=right;
        }
    }
    private static int arrow(String s){
        switch(s){
            case "straight":return 1;
            case "left":return 2;
            case "right":return 4;
            case "sharp left":return 8;
            case "sharp right":return 16;
            case "slight left":return 32;
            case "slight right":return 64;
            case "uturn":return 128;
            default:return 0;
        }
    }
    // A single motorway step can contain many junctions miles apart. Bind
    // lane validity to its actual intersection on the full route geometry.
    private void locateLanes(JSONObject s,Turn t){
        JSONArray items=s.optJSONArray("intersections");
        if(items==null)return;
        int index=Arrays.binarySearch(road.at,Math.max(0,t.at-.04));
        int start=Math.max(0,index<0?-index-2:index);
        for(int i=0;i<items.length()&&junctions.size()<2048;i++){
            JSONObject x=items.optJSONObject(i);
            if(x==null)continue;
            JSONArray choices=x.optJSONArray("lanes"),location=x.optJSONArray("location");
            if(location==null||location.length()!=2||choices==null||choices.length()<2||choices.length()>8)continue;
            Road.Point point=new Road.Point(location.optDouble(0),location.optDouble(1));
            if(!Double.isFinite(point.lon)||!Double.isFinite(point.lat))continue;
            double best=.009;
            int match=-1;
            for(int j=start;j<road.line.length&&road.at[j]<=t.at+t.length+.04;j++){
                double distance=point.distance(road.line[j]);
                if(distance<best){best=distance;match=j;}
                if(best<.00002)break;
            }
            if(match<0)continue;
            start=match;
            StringBuilder row=new StringBuilder();
            int[] arrows=new int[choices.length()];
            for(int j=0;j<arrows.length;j++){
                JSONObject lane=choices.optJSONObject(j);
                if(lane==null||!(lane.opt("valid") instanceof Boolean))break;
                row.append(lane.optBoolean("valid")?'1':'0');
                JSONArray dir=lane.optJSONArray("indications");
                if(dir!=null)for(int k=0;k<dir.length();k++)arrows[j]|=arrow(dir.optString(k));
            }
            if(row.length()!=arrows.length||row.indexOf("1")<0)continue;
            if(!junctions.isEmpty()&&road.at[match]<=junctions.get(junctions.size()-1).at)continue;
            junctions.add(new LaneGroup(road.at[match],row.toString(),arrows,"right".equals(t.drivingSide)));
        }
    }
    LaneGroup lanesAhead(double pos){
        for(LaneGroup lanes:junctions){
            if(lanes.at<=pos)continue;
            return (lanes.at-pos)*METRES<=950?lanes:null;
        }
        return null;
    }
    double[] heights;
    volatile Trim.Curve curve;
    Conditions weather;
    boolean crosses;
    boolean shuttle(){
        for(Turn t:steps)if(t.carried && t.direction.equals("Board LeShuttle"))return true;
        return false;
    }
    boolean onTransport(double position){
        if(crosses)for(Turn t:steps)if(t.carried && t.at<=position && position<t.at+t.length)return true;
        return false;
    }
    double carriedMiles(double from,double to){
        double sum=0;
        if(crosses)for(Turn t:steps)if(t.carried)sum+=Math.max(0,Math.min(to,t.at+t.length)-Math.max(from,t.at));
        return sum;
    }
    final Road road;
    // Route geometry, turns and forecast samples are immutable after construction.
    // Keep the departure terrain and weather even if live forecasts are replaced.
    Guide(Guide source){
        road=source.road;steps.addAll(source.steps);crosses=source.crosses;
        junctions.addAll(source.junctions);
        curve=source.curve;weather=source.weather;heights=source.heights==null?null:source.heights.clone();
    }
    Guide(Road road,JSONArray data)throws Exception{
        this.road=road;
        double at=0;
        // The phone provider can cross borders in a single route. A side
        // applies to the step and its intersections, never to the whole trip.
        String previous=MapRegion.installed.left&&(road.line.length==0||!MapRegion.usa(road.line[0].lon,road.line[0].lat))?"left":"right";
        for(int i=0;i<data.length();i++){
            Turn turn=new Turn(data.getJSONObject(i),at);
            if("right".equals(turn.drivingSide)||"left".equals(turn.drivingSide))previous=turn.drivingSide;
            else turn.drivingSide=previous;
            locateLanes(data.getJSONObject(i),turn);
            crosses|=turn.carried;
            if(turn.length>0 && road.line.length>=2){
                Road.Point a=point(road,at),b=point(road,at+turn.length);
                if(a.distance(b)>.02)turn.heading=Math.toDegrees(Math.atan2((b.lon-a.lon)*Math.cos(Math.toRadians(a.lat)),b.lat-a.lat));
            }
            steps.add(turn);at+=turn.length;
        }
        if(steps.isEmpty())throw new IllegalArgumentException();
    }
    static Road.Point point(Road r,double mile){
        int k=Arrays.binarySearch(r.at,mile);
        if(k<0)k=-k-1;
        return r.line[Math.min(k,r.line.length-1)];
    }
    int next(double pos){
        for(int i=1;i<steps.size();i++){
            Turn t=steps.get(i);
            if(t.at>pos+.004 && (t.carried || (!t.type.equals("new name") && !t.type.equals("notification") && !t.type.equals("depart"))))return i;
        }
        return steps.size()-1;
    }
    // Scenario speeds apply to sustained fast-road sections. Retain the router's
    // time on short connectors, local streets, ferries and shuttle trains.
    double motorwayMiles(double pos){
        double miles=0;
        for(Turn t:steps)if(t.motorway && t.length>=1)
            miles+=Math.max(0,t.at+t.length-Math.max(pos,t.at));
        return miles;
    }
    double eta(double pos,double kph){
        double n=0;
        for(Turn t:steps)if(t.length>0){
            double mins=t.motorway && t.length>=1 && kph>0?t.length*KM*60/kph:t.minutes;
            n+=mins*Math.max(0,Math.min(1,(t.at+t.length-pos)/t.length));
        }
        return n;
    }
    double eta(double pos){
        double n=0;
        for(Turn t:steps)if(t.length>0)n+=t.minutes*Math.max(0,Math.min(1,(t.at+t.length-pos)/t.length));
        return n;
    }
    // Keep one-mile resolution near both ends of a long route within the API budget.
    double heightAt(int i,int n){
        if(n==100 && road.miles>150){
            if(i<=15)return i;
            if(i>=84)return road.miles-(99-i);
            return 15+(road.miles-30)*(i-15)/69;
        }
        return road.miles*i/(n-1);
    }
    static final double GRAVITY=1500*9.81/3600000, DRIVE=.87, RECOVERY=.65;
    double[] terrain(double start,double end){
        double up=0,down=0;
        if(heights!=null)for(int i=1;i<heights.length;i++){
            double a=heightAt(i-1,heights.length),b=heightAt(i,heights.length);
            double l=Math.max(start,a),r=Math.min(end,b);
            if(l>=r)continue;
            double dh=heights[i]-heights[i-1];
            if(Math.abs(dh)<3)continue;
            double delta=dh*(r-l-carriedMiles(l,r))/(b-a);
            if(delta>0)up+=delta;else down-=delta;
        }
        return new double[]{up,down,GRAVITY*(up/DRIVE-down*RECOVERY)};
    }

    // Signed cumulative draw. A trough represents energy which might overflow
    // a full battery. The largest rise from any trough protects reserve at crests.
    static final class Leg {
        double net,low,high,span;
        double measuredFlat; // Weather-adjusted speed component for learning, before gravity.
        // Optional departure requirement for a check-in partway through this leg.
        double checkInNeed;
        void add(double kwh){
            net+=kwh;
            low=Math.min(low,net);
            high=Math.max(high,net);
            span=Math.max(span,net-low);
        }
        Leg then(Leg b){
            Leg r=new Leg();
            r.net=net+b.net;
            r.low=Math.min(low,net+b.low);
            r.high=Math.max(high,net+b.high);
            r.span=Math.max(Math.max(span,b.span),net-low+b.high);
            return r;
        }
        Leg detours(double before,double after){
            if(before==0 && after==0)return this;
            Leg l=new Leg();
            l.add(before);
            l=l.then(this);
            l.add(after);
            return l;
        }
        double arrival(double soc,double capacity){
            return Math.min(soc-net*100/capacity,100-(net-low)*100/capacity);
        }
        double need(double goal,double reserve,double capacity){
            reserve=Math.min(reserve,goal);
            double scale=100/capacity;
            double required=Math.max(goal+net*scale,reserve+high*scale);
            // Even leaving full cannot carry more than one battery past a trough.
            if(reserve+span*scale>100+1e-7 || goal+(net-low)*scale>100+1e-7)
                return Math.max(101,required);
            return Math.max(required,checkInNeed);
        }
    }
    // kWh/100 km. Winter, speed and observed consumption can change this materially.
    private static final double[] CONSUMPTION={13.3,14.8,16.4,18.1,19.9,23.3};
    static double consumption(double kph){
        double[] c=CONSUMPTION;
        if(kph<80)return 13.3+Math.max(0,55-kph)*.05;
        double x=Math.min(5,(kph-80)/10);
        int i=Math.min(4,(int)x);
        return c[i]+(c[i+1]-c[i])*(x-i);
    }
    double flat(double start,double end,double cruise,double factor){
        return flat(start,end,cruise,factor,true);
    }
    double flat(double start,double end,double cruise,double factor,boolean adjust){
        double sum=0;
        for(Turn t:steps){
            double d=Math.min(end,t.at+t.length)-Math.max(start,t.at);
            if(d<=0)continue;
            if(t.carried)continue;
            double kph=t.motorway && t.length>=1?cruise:t.speed;
            double begin=Math.max(start,t.at),mid=begin+d/2;
            double env=curve==null?(!adjust||weather==null?1:weather.factor(t.heading,mid)):
                (adjust?curve.environmentOver(kph,weather,t.heading,begin,begin+d):curve.scale(kph));
            sum+=d*KM*consumption(kph)*factor*env/100;
        }
        return sum;
    }
    // Sample the same energy calculation used for the arrival figure, without
    // traversing the route again. Carried sections consume no driving energy.
    static final class Forecast {
        final double soc,capacity;
        final double[] values=new double[33];
        int index;
        double start,spacing;
        Forecast(double soc,double capacity){this.soc=soc;this.capacity=capacity;}
        void begin(double from,double end){
            start=from;spacing=(end-from)/(values.length-1);
            index=1;values[0]=soc;
        }
        void sample(Leg leg,double from,double to,double draw){
            while(index<values.length && start+spacing*index<=to){
                double net=leg.net+Math.max(0,start+spacing*index-from)*draw;
                values[index++]=Math.min(soc-net*100/capacity,100-Math.max(0,net-leg.low)*100/capacity);
            }
        }
        JSONArray points()throws JSONException{
            JSONArray result=new JSONArray();
            for(double v:values)result.put(Math.round(v*100)/100d);
            return result;
        }
    }
    Leg leg(double start,double end,double cruise,double factor){
        return leg(start,end,cruise,factor,null);
    }
    Leg leg(double start,double end,double cruise,double factor,Forecast forecast){
        return leg(start,end,cruise,factor,forecast,curve,false);
    }
    interface EnergyObserver { void observe(double from,double to,double kwhPerMile,double kph); }
    Leg leg(double start,double end,double cruise,double factor,Forecast forecast,Trim.Curve profile,boolean measured){
        return leg(start,end,cruise,factor,forecast,profile,measured,null);
    }
    Leg leg(double start,double end,double cruise,double factor,Forecast forecast,Trim.Curve profile,
            boolean measured,EnergyObserver sink){
        if(forecast!=null)forecast.begin(start,end);
        Leg result=new Leg();
        int band=1,n=heights==null?0:heights.length;
        for(Turn t:steps){
            if(t.at>=end)break;
            double a=Math.max(start,t.at),b=Math.min(end,t.at+t.length);
            if(t.carried || b<=a)continue;
            double speed=measured || t.motorway && t.length>=1?cruise:t.speed;
            // The untrimmed learning path passes null. Do not let a fitted
            // air correction enter its own training target.
            double mid=(a+b)*.5;
            double env=profile==null?(weather==null?1:weather.factor(t.heading,mid)):
                profile.environmentOver(speed,weather,t.heading,a,b);
            double flat=KM*consumption(speed)*factor*env/100;
            if(measured)result.measuredFlat+=(b-a)*flat;
            while(a<b){
                while(band<n && heightAt(band,n)<=a)band++;
                double to=b,grade=0;
                if(band<n){
                    double edge=heightAt(band,n);
                    to=Math.min(b,edge);
                    double dh=heights[band]-heights[band-1];
                    if(Math.abs(dh)>=3)grade=GRAVITY*dh/(edge-heightAt(band-1,n));
                }
                // Gravity first offsets traction. Only surplus wheel energy
                // can reach the pack, with accessories still drawing power.
                double hours=KM/Math.max(5,speed);
                double aux=Math.min(flat,.7*hours);
                double wheel=(flat-aux)*DRIVE+grade;
                double draw=wheel>=0?flat+grade/DRIVE:aux-Math.min(-wheel*RECOVERY,30*hours);
                if(forecast!=null)forecast.sample(result,a,to,draw);
                if(sink!=null)sink.observe(a,to,draw,speed);
                result.add((to-a)*draw);
                a=to;
            }
        }
        if(forecast!=null)Arrays.fill(forecast.values,forecast.index,forecast.values.length,result.arrival(forecast.soc,forecast.capacity));
        return result;
    }
    double use(double start,double end,double cruise,double factor){
        return leg(start,end,cruise,factor).net;
    }
    int ceiling(double pos,double budget,double factor,boolean metric){
        return ceiling(pos,road.miles,budget,factor,metric);
    }
    // Never suggest a higher speed. Search only for a lower cruise cap that protects the reserve.
    int ceiling(double pos,double end,double budget,double factor,boolean metric){
        return ceiling(pos,end,budget,Double.POSITIVE_INFINITY,factor,metric);
    }
    int ceiling(double pos,double end,double budget,double fullBudget,double factor,boolean metric){
        int upper=metric?130:70, lower=metric?80:50;
        boolean fast=false;
        for(Turn t:steps)if(t.motorway && t.at<end && t.at+t.length>pos+1){fast=true;break;}
        for(int v=upper;v>=lower;v-=5){
            Leg l=leg(pos,end,metric?v:v*KM,factor);
            if(l.high<=budget && l.span<=fullBudget)return fast?v:-1;
        }
        return 0;
    }
    static boolean france(Point p){
        // Unit preference only, never a road speed limit or country determination.
        if(p!=null&&MapRegion.usa(p.lon,p.lat))return false;
        return p.lat<49.95 || (p.lat<51.25 && p.lon>1.48) || (p.lat<50.6 && p.lon>-.95);
    }
}
