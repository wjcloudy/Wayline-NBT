package dev.wayline;

import android.graphics.*;
import androidx.car.app.model.*;
import androidx.car.app.navigation.model.*;
import androidx.core.graphics.drawable.IconCompat;
import java.time.ZonedDateTime;
import java.util.Locale;
import org.json.*;
import static androidx.car.app.navigation.model.Maneuver.*;
import static androidx.car.app.navigation.model.LaneDirection.*;

/** The projected template, turn notification and instrument-cluster trip all
 * use the same route generation. An absent battery never means 0 percent. */
final class AutoGuidance {
    final String name,turn,road,summary,nextText;
    final boolean usable;
    final TravelEstimate arrival;
    final RoutingInfo info;
    final Trip trip;
    private static double nn(double n){return Double.isFinite(n)?Math.max(0,n):0;}
    static Distance distance(double metres,boolean metric){
        double m=nn(metres);
        if(metric&&m<1000)return Distance.create(Math.round(m),Distance.UNIT_METERS);
        if(!metric&&m<402.336)return Distance.create(Math.round(m/0.9144),Distance.UNIT_YARDS);
        double large=m/(metric?1000:Road.METRES);
        return Distance.create(large<10?Math.round(10*large)/10.0:Math.round(large),
            metric?large<10?Distance.UNIT_KILOMETERS_P1:Distance.UNIT_KILOMETERS:
            large<10?Distance.UNIT_MILES_P1:Distance.UNIT_MILES);
    }
    static String dist(double m,boolean metric){
        if(metric&&m<1000)return Math.round(nn(m))+" m";
        if(!metric&&m<402.336)return Math.round(nn(m)/.9144)+" yd";
        double v=nn(m)/(metric?1000:Road.METRES);
        return String.format(Locale.UK,v<10?"%.1f %s":"%.0f %s",v,metric?"km":"mi");
    }
    static String shortText(String s,int max){
        String t=s==null?"":s.replaceAll("[\\p{Cntrl}]+"," ").trim();
        return t.length()>max?t.substring(0,max-1)+"…":t;
    }
    static String instruction(String text){
        return text.replaceFirst("^Turn slight (left|right)\\b","Bear $1")
            .replaceFirst("^Keep slight (left|right)\\b","Keep $1")
            .replaceFirst("^Merge slight (left|right)\\b","Merge $1");
    }
    static String cue(JSONObject s,String turn){
        String exit=shortText(s.optString("exit"),12);
        if(exit.matches("[0-9]{1,3}[a-zA-Z]?")&&!turn.contains("exit "+exit))
            return shortText(turn+"  ·  Exit "+exit,88);
        return turn;
    }
    static Maneuver maneuver(JSONObject s){
        return maneuver(s.optString("kind"),s.optString("side"),s.optString("drivingSide","left"),s.optInt("roundExit"));
    }
    static Maneuver maneuver(String kind,String side,String drivingSide,int exitNumber){
        boolean right=side.contains("right"),cw=!"right".equals(drivingSide);
        int type=TYPE_STRAIGHT,exit=0;
        switch(kind){
            case "depart":type=TYPE_DEPART;break;
            case "charging stop":case "arrive":type=TYPE_DESTINATION;break;
            case "fork":type=right?TYPE_FORK_RIGHT:TYPE_FORK_LEFT;break;
            case "merge":type=side.isEmpty()?TYPE_MERGE_SIDE_UNSPECIFIED:right?TYPE_MERGE_RIGHT:TYPE_MERGE_LEFT;break;
            case "on ramp":type=right?TYPE_ON_RAMP_SLIGHT_RIGHT:TYPE_ON_RAMP_SLIGHT_LEFT;break;
            case "off ramp":type=right?TYPE_OFF_RAMP_SLIGHT_RIGHT:TYPE_OFF_RAMP_SLIGHT_LEFT;break;
            case "rotary":case "roundabout":
                exit=exitNumber;
                if(exit<1||exit>99){type=cw?TYPE_ROUNDABOUT_ENTER_CW:TYPE_ROUNDABOUT_ENTER_CCW;exit=0;}
                else type=cw?TYPE_ROUNDABOUT_ENTER_AND_EXIT_CW:TYPE_ROUNDABOUT_ENTER_AND_EXIT_CCW;
                break;
            case "exit roundabout":case "exit rotary":type=cw?TYPE_ROUNDABOUT_EXIT_CW:TYPE_ROUNDABOUT_EXIT_CCW;break;
            default:
                if(side.equals("uturn"))type=cw?TYPE_U_TURN_RIGHT:TYPE_U_TURN_LEFT;
                else if(side.contains("slight"))type=right?TYPE_TURN_SLIGHT_RIGHT:TYPE_TURN_SLIGHT_LEFT;
                else if(side.contains("sharp"))type=right?TYPE_TURN_SHARP_RIGHT:TYPE_TURN_SHARP_LEFT;
                else if(right||side.contains("left"))type=right?TYPE_TURN_NORMAL_RIGHT:TYPE_TURN_NORMAL_LEFT;
        }
        Maneuver.Builder builder=new Maneuver.Builder(type).setIcon(TurnIcon.get(type,exit));
        if(exit>0)builder.setRoundaboutExitNumber(exit);
        return builder.build();
    }
    private static void head(Canvas c,Paint p,float x,float y,int degrees){
        c.save();c.translate(x,y);c.rotate(degrees);
        Path arrow=new Path();
        arrow.moveTo(0,-4);arrow.lineTo(10,11);arrow.lineTo(0,7);arrow.lineTo(-10,11);arrow.close();
        p.setStyle(Paint.Style.FILL);c.drawPath(arrow,p);p.setStyle(Paint.Style.STROKE);c.restore();
    }
    static void lanes(Step.Builder step,String mask,int[] directions,boolean clockwise){
        if(directions==null||mask.length()!=directions.length||!mask.matches("[01]{2,8}")||!mask.contains("1"))return;
        int[] shapes={SHAPE_STRAIGHT,SHAPE_NORMAL_LEFT,SHAPE_NORMAL_RIGHT,SHAPE_SHARP_LEFT,SHAPE_SHARP_RIGHT,
            SHAPE_SLIGHT_LEFT,SHAPE_SLIGHT_RIGHT,clockwise?SHAPE_U_TURN_RIGHT:SHAPE_U_TURN_LEFT};
        int[] heading={0,-90,90,-125,125,-42,42,clockwise?180:-180};
        Bitmap bitmap=Bitmap.createBitmap(74*mask.length(),70,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(bitmap);Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setStrokeCap(Paint.Cap.ROUND);paint.setStrokeJoin(Paint.Join.ROUND);
        for(int i=0;i<mask.length();i++){
            boolean selected=mask.charAt(i)=='1';
            float x=i*74+37;
            if(i>0){
                paint.setColor(0x6387a9c3);paint.setStrokeWidth(2);
                for(int y=10;y<=52;y+=14)c.drawLine(x-37,y,x-37,y+7,paint);
            }
            if(selected){
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(0x3653a6ed);c.drawRoundRect(x-33,1,x+33,68,10,10,paint);
                paint.setColor(AutoStyle.ACCENT);c.drawRoundRect(x-25,64,x+25,69,2,2,paint);
            }
            paint.setStyle(Paint.Style.STROKE);
            paint.setColor(selected?0xfff1f8ff:0xff89a0b3);paint.setStrokeWidth(selected?7.8f:5.4f);
            Lane.Builder lane=new Lane.Builder();
            int bits=directions[i]&255;
            if(bits==0){lane.addDirection(LaneDirection.create(SHAPE_UNKNOWN,selected));c.drawLine(x,55,x,26,paint);}
            for(int k=0;k<8;k++)if((bits&(1<<k))!=0){
                lane.addDirection(LaneDirection.create(shapes[k],selected));
                Path stem=new Path();stem.moveTo(x,55);
                float tx=x,ty=8,dir=heading[k]>0?1:-1;
                if(k==0)stem.lineTo(x,ty);
                else if(k==7){
                    tx=x+dir*24;ty=33;
                    stem.lineTo(x,22);stem.cubicTo(x,2,tx,2,tx,22);stem.lineTo(tx,ty);
                }else{
                    tx=x+(k<5?26:21)*dir;ty=k<3?26:k<5?37:10;
                    stem.lineTo(x,38);
                    if(k<3)stem.quadTo(x,ty,x+12*dir,ty);
                    else if(k<5)stem.cubicTo(x,16,x+11*dir,14,x+17*dir,24);
                    else stem.quadTo(x,33,x+6*dir,26);
                    stem.lineTo(tx,ty);
                }
                c.drawPath(stem,paint);head(c,paint,tx,ty,heading[k]);
            }
            step.addLane(lane.build());
        }
        step.setLanesImage(new CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).build());
    }
    private static TravelEstimate estimate(Distance length,double minutes,String extra){
        long seconds=(long)Math.min(31*86400,Math.round(nn(minutes)*60));
        TravelEstimate.Builder b=new TravelEstimate.Builder(length,ZonedDateTime.now().plusSeconds(seconds)).setRemainingTimeSeconds(seconds);
        if(!extra.isEmpty())b.setTripText(CarText.create(extra));
        return b.build();
    }
    AutoGuidance(JSONObject s,Drive d){
        boolean metric=s.optBoolean("metric");
        name=shortText(s.optString("name","Destination"),64);road=shortText(s.optString("road"),55);
        usable=s.optBoolean("valid")&&s.optBoolean("positionFresh")&&!s.optBoolean("editing")&&!s.optBoolean("chargingNow")&&s.has("turn");
        String status=s.optString("status");
        turn=usable?(s.optBoolean("simulation")?"Simulation · ":"")+instruction(shortText(s.optString("turn"),112)):s.optBoolean("chargingNow")?"At charging stop":
            !status.isEmpty()?shortText(status,72):s.optBoolean("editing")?"Checking charging stop":"Waiting for an accurate fix";
        if(!usable){
            summary="";nextText="";arrival=null;
            info=new RoutingInfo.Builder().setLoading(true).build();
            trip=new Trip.Builder().setLoading(true).build();
            return;
        }
        double m=nn(s.optDouble("metres",0)),miles=nn(s.optDouble("miles",0));
        double driveMinutes=nn(s.optDouble("minutes",0)),mins=driveMinutes;
        JSONObject plan=s.optJSONObject("plan");
        double pct=EnergyWidget.arrival(s);
        String extra="";
        if(s.optBoolean("batteryKnown")&&s.optBoolean("live")){
            if(plan!=null&&plan.optBoolean("active")&&plan.optBoolean("possible")){
                mins+=nn(plan.optDouble("minutes",0));
            }
            if(plan!=null&&!plan.optBoolean("possible"))extra="Check charge plan";
            else if(plan!=null&&!plan.optBoolean("active")&&plan.optJSONArray("rows")!=null&&plan.optJSONArray("rows").length()>0)
                extra="Charge stop needed";
            else if(Double.isFinite(pct))extra=(int)Math.floor(pct)+"% at arrival";
            else if(s.optDouble("arrival",0)<0)extra="Charge stop needed";
        }
        // The HUD already owns current charge and reserve. This line on the
        // host's ETA card describes the destination and the next required stop.
        JSONObject stop=AutoStops.next(s);
        int targetPct=stop==null?0:stop.optInt("target");
        if(!extra.isEmpty()&&plan!=null&&plan.optBoolean("possible")&&targetPct>0&&targetPct<=100&&
                Double.isFinite(pct)&&!Itinerary.noTopUp(stop)&&!stop.optBoolean("tooFar")&&stop.optBoolean("safe",true))
            extra=(int)Math.floor(pct)+"% arrival · Charge to "+targetPct+"%";
        summary=extra;
        arrival=estimate(distance(miles*Road.METRES,metric),mins,summary);
        Step.Builder b=new Step.Builder(cue(s,turn)).setManeuver(maneuver(s));
        String target=shortText(s.optString("nextRoad"),55);
        if(!target.isEmpty())b.setRoad(target);
        double nextMinutes=miles>0?driveMinutes*Math.min(1,m/(miles*Road.METRES)):0;
        if(d!=null&&d.road!=null&&d.road.guide!=null){
            Guide g=d.road.guide;
            Guide.LaneGroup lane=g.lanesAhead(d.progress);
            if(lane!=null)lanes(b,s.optString("lanes"),lane.arrows,!lane.rightTraffic);
            nextMinutes=g.eta(d.progress,d.cruise)-g.eta(Math.min(d.road.miles,d.progress+m/Road.METRES),d.cruise);
        }
        Step step=b.build();Distance remaining=distance(m,metric);
        nextText=dist(m,metric);
        RoutingInfo.Builder route=new RoutingInfo.Builder().setCurrentStep(step,remaining);
        String then=shortText(s.optString("following"),80);
        if(!then.isEmpty()&&s.optDouble("nextMetres",9999)<650&&d!=null&&d.road!=null&&d.road.guide!=null){
            Guide guide=d.road.guide;
            int index=guide.next(d.progress)+1;
            if(index<guide.steps.size()){
                Guide.Turn next=guide.steps.get(index);
                if(then.equals(shortText(guide.instruction(index),80))){
                    String cue=instruction(then);
                    if(cue.length()>28&&cue.contains(" onto "))cue=cue.substring(0,cue.indexOf(" onto "));
                    route.setNextStep(new Step.Builder(cue)
                        .setManeuver(maneuver(next.type,next.side,next.drivingSide,next.roundExit)).build());
                }
            }
        }
        info=route.build();
        Trip.Builder tripBuilder=new Trip.Builder().addDestination(new Destination.Builder().setName(name).build(),arrival)
            .addStep(step,estimate(remaining,nextMinutes,""));
        if(!road.isEmpty())tripBuilder.setCurrentRoad(road);
        trip=tripBuilder.build();
    }
}
