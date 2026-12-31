package dev.wayline;

import android.graphics.*;
import android.os.SystemClock;
import org.json.JSONObject;
import java.util.*;

/** Drive information on Wayline's own navigation surface. The host supplies
 * the routing card, ETA and controls. Never target a fixed screen fraction. */
final class AutoDriveHud {
    private static final int WHITE=0xfff8fcff,BLUE=0xff6acaff,ICE=0xffc3dcf1,
        MINT=0xff62efd0,AMBER=AutoStyle.WARNING;
    private static final Typeface MEDIUM=Typeface.create("sans-serif-medium",Typeface.NORMAL);
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF energy=new RectF(),speed=new RectF(),street=new RectF(),signpost=new RectF(),
        incident=new RectF(),compass=new RectF();
    private final Rect safe=new Rect();
    private float u,topSize,bearing;
    private boolean small,compact,excess,warning,details;
    private String main="",value="",units="",road="",sign="",cap="",destination="",event="";
    private MapBattery battery;
    MapBattery.Mode batteryMode=MapBattery.Mode.TRIP;
    private int accent;
    private float width(String text,float size){
        p.setTypeface(MEDIUM);p.setTextSize(size*u);return p.measureText(text);
    }
    private boolean add(RectF box,List<RectF> reserved){
        if(box.left<safe.left||box.top<safe.top||box.right>safe.right||box.bottom>safe.bottom){box.setEmpty();return false;}
        for(RectF item:reserved)if(RectF.intersects(box,item)){box.setEmpty();return false;}
        reserved.add(new RectF(box));return true;
    }
    static boolean shortPane(Rect area,float unit){return area.height()<365*unit;}
    private void speedLayout(JSONObject s,long now,float gap,List<RectF> reserved){
        int v=AutoRange.speed(s,now);
        if(v<0)return;
        units=AutoRange.localMetric(s,now)?"km/h":"mph";
        value=Integer.toString(v);
        int posted=AutoRange.limit(s,now),rangeMax=AutoRange.reserveCap(s,now,System.currentTimeMillis());
        sign=posted>0?Integer.toString(posted):"";
        cap=rangeMax>0?Integer.toString(rangeMax):"";
        excess=posted>0&&v>posted;
        float h=(small?62:compact?69:80)*u;
        float x=safe.left+gap,y=safe.bottom-gap;
        float w=h*(1+(sign.isEmpty()?0:.96f)+(cap.isEmpty()?0:.94f));
        speed.set(x,y-h,x+w,y);
        if(add(speed,reserved))return;
        if(!cap.isEmpty()){
            // A narrow host often puts its map credit on the last line.
            // Try moving the complete group up before sacrificing MAX.
            speed.set(x,y-h-27*u,x+w,y-27*u);
            if(add(speed,reserved))return;
            // In a tall, narrow map the arrow sits just above the credits.
            // Fit the same three dials used in a short panel between them.
            if(compact&&!small){
                float bottom=safe.bottom-31*u,tight=62*u;
                speed.set(x,bottom-tight,x+tight*2.9f,bottom);
                if(add(speed,reserved))return;
            }
            cap="";w=h*1.96f;speed.set(x,y-h,x+w,y);
            if(add(speed,reserved))return;
        }
        // In a shallow dashboard the map credits can take the bottom corner.
        y-=27*u;speed.set(x,y-h,x+w,y);add(speed,reserved);
    }
    private void batteryLayout(JSONObject s,float gap,List<RectF> reserved){
        battery=MapBattery.read(s,batteryMode);
        if(battery==null)return;
        accent=battery.warning?AMBER:MINT;
        String level=battery.level;
        main=level+(battery.range.isEmpty()?"":"   "+battery.range);
        topSize=compact?23:25;
        float avail=safe.width()-2*gap;
        float right=safe.right-gap,top=safe.top+gap;
        // Keep the map visible in dashboard slots. Reserve the same space
        // across changes of power sign so labels do not shuffle every fix.
        if(!small&&batteryMode!=MapBattery.Mode.COMPACT&&!battery.first.isEmpty()){
            float w=Math.max(width(main,topSize)+76*u,
                    (batteryMode==MapBattery.Mode.POWER||batteryMode==MapBattery.Mode.DRIVE?222:194)*u);
            w=Math.max(w,width(battery.first,18)+width(battery.amount,20)+46*u);
            w=Math.max(w,width(battery.second,18)+width(battery.detail,19)+46*u);
            w=Math.max(w,width(battery.third,18)+width(battery.extra,19)+46*u);
            float h=(!battery.third.isEmpty()?133:battery.second.isEmpty()?82:108)*u;
            if(w<=avail*.55f){
                energy.set(right-w,top,right,top+h);
                if(add(energy,reserved)){details=true;return;}
            }
        }
        details=false;
        if(!battery.brief.isEmpty()){
            String shortLine=level+"   ·   "+battery.brief;
            if(width(shortLine,22)+76*u<=avail*.83f){
                main=shortLine;topSize=22;
            }else if(battery.warning)main=level;
        }
        if(width(main,topSize)+76*u>avail)main=level;
        energy.set(right-width(main,topSize)-76*u,top,right,top+49*u);
        if(!add(energy,reserved)&&!main.equals(level)){
            main=level;energy.set(right-width(main,topSize)-76*u,top,right,top+49*u);add(energy,reserved);
        }
    }
    static String board(JSONObject s){
        double metres=s.optDouble("metres");
        if(!(metres>0&&metres<=2500))return "";
        String text=AutoGuidance.shortText(s.optString("sign"),72);
        if(text.isEmpty())return "";
        return text.replace(" · ",", ").replaceAll(": +","  ·  ");
    }
    static String eventText(JSONObject s){
        JSONObject alt=AutoJourney.powered(s)?s.optJSONObject("faster"):null;
        if(alt!=null&&alt.optDouble("gain")>=1)return AutoJourney.duration(alt.optDouble("gain"))+" faster route";
        int left=s.optInt("linkMinutes");
        String expiry=left>=1&&left<=10?"iDrive link · "+left+" min left":"";
        JSONObject t=s.optJSONObject("traffic");
        if(t==null||t.optInt("age",-1)<0||t.optLong("age")>=Traffic.EXPIRE/1000)return expiry;
        org.json.JSONArray items=t.optJSONArray("items");
        for(int i=0;items!=null&&i<Math.min(100,items.length());i++){
            JSONObject e=items.optJSONObject(i);
            if(e==null||!e.optBoolean("matched"))continue;
            double ahead=e.optDouble("distance");
            if(!(ahead>=0&&ahead<=6))continue;
            String first=AutoGuidance.shortText(e.optString("text","Traffic"),18);
            if(e.optBoolean("severe"))first="Major incident";
            int mins=Math.max(0,t.optInt("delay"));
            return first+(ahead>.025?"  ·  "+AutoJourney.distance(s,ahead):"")+(mins>0?"  +"+mins+" min":"");
        }
        return expiry;
    }
    void heading(double radians){bearing=(float)Math.toDegrees(radians);}
    void layout(Rect area,float unit,JSONObject s,List<RectF> reserved,long time){
        energy.setEmpty();speed.setEmpty();street.setEmpty();incident.setEmpty();compass.setEmpty();signpost.setEmpty();
        safe.set(area);u=unit;
        if(!AutoJourney.fresh(s)||s.optBoolean("external")||s.optBoolean("review")||s.optBoolean("maps")||
           area.width()<200*u||area.height()<155*u)return;
        small=shortPane(area,u);compact=small||area.width()<580*u;
        float gap=(small?6:11)*u;
        speedLayout(s,time,gap,reserved);batteryLayout(s,gap,reserved);
        if(small)return;
        road=AutoGuidance.shortText(s.optString("road"),36);
        if(!road.isEmpty()&&area.height()>375*u){
            float w=width(road,22)+34*u;
            float centre=area.exactCenterX(),y=area.bottom-31*u;
            if(w<area.width()*.72f){
                street.set(centre-w/2,y-39*u,centre+w/2,y);add(street,reserved);
            }
        }
        float x=area.left+gap,y=area.top+gap;
        destination=board(s);
        float space=energy.isEmpty()?area.width()-2*gap:energy.left-x-gap;
        if(!destination.isEmpty()&&space>=148*u){
            if(width(destination,21)>space-32*u){
                p.setTextSize(21*u);int count=p.breakText(destination,true,space-55*u,null);
                if(count>=6)destination=destination.substring(0,count).trim()+"…";
                else destination="";
            }
            if(!destination.isEmpty()){
                signpost.set(x,y,x+width(destination,21)+30*u,y+44*u);
                if(add(signpost,reserved))y=signpost.bottom+gap;
            }
        }
        event=eventText(s);
        if(!event.isEmpty()){
            warning=s.optJSONObject("traffic")!=null&&s.optJSONObject("traffic").optBoolean("severe");
            float w=width(event,18)+58*u;
            if(w>space&&compact&&!energy.isEmpty())y=Math.max(y,energy.bottom+gap);
            incident.set(x,y,x+w,y+43*u);add(incident,reserved);
        }
        if(signpost.isEmpty()&&incident.isEmpty()&&!compact){
            compass.set(x,y,x+51*u,y+51*u);add(compass,reserved);
        }
    }
    void layout(Rect area,float unit,JSONObject s,List<RectF> reserved){
        layout(area,unit,s,reserved,SystemClock.elapsedRealtime());
    }
    private void panel(Canvas c,RectF b,float radius){
        AutoStyle.panel(c,p,b,radius,u);
    }
    private void label(Canvas c,String text,float x,float y,float size,int color){
        p.setStyle(Paint.Style.FILL);p.setTextSize(size*u);p.setTextAlign(Paint.Align.CENTER);
        p.setColor(color);p.setTypeface(MEDIUM);
        c.drawText(text,x,y-(p.ascent()+p.descent())*.5f,p);
    }
    private void drawEnergy(Canvas c){
        panel(c,energy,15*u);
        double fraction=battery.pct/100,reserve=battery.minimum/100;
        float y=energy.top+24*u,x=energy.left+15*u;
        p.setColor(accent);p.setStrokeWidth(2.4f*u);p.setStyle(Paint.Style.STROKE);
        c.drawRoundRect(x,y-9*u,x+30*u,y+9*u,3*u,3*u,p);
        p.setStyle(Paint.Style.FILL);
        c.drawRoundRect(x+32*u,y-4*u,x+35*u,y+4*u,u,u,p);
        if(fraction>0)c.drawRoundRect(x+3*u,y-6*u,x+(float)(3+24*fraction)*u,y+6*u,1.5f*u,1.5f*u,p);
        if(!details){
            label(c,main,(x+40*u+energy.right-10*u)/2,y,topSize,battery.warning?AMBER:WHITE);
            return;
        }
        float a=energy.left+15*u,b=energy.right-15*u,cy=energy.top+45*u;
        label(c,battery.level,x+45*u+width(battery.level,topSize)/2,y,topSize,WHITE);
        label(c,battery.range,b-width(battery.range,topSize-2)/2,y,topSize-2,WHITE);
        p.setColor(0xff395779);c.drawRoundRect(a,cy-2*u,b,cy+2*u,2*u,2*u,p);
        float end=a+(b-a)*(float)fraction;
        p.setColor(Double.isFinite(battery.arrival)?BLUE:accent);
        c.drawRoundRect(a,cy-2*u,end,cy+2*u,2*u,2*u,p);
        if(fraction>0){
            p.setColor(0x9cddfbff);c.drawRect(a,cy-2*u,end,cy-u,p);
            p.setColor(WHITE);c.drawCircle(end,cy,2.8f*u,p);
        }
        if(Double.isFinite(battery.arrival)){
            float at=a+(b-a)*(float)battery.arrival/100;
            p.setColor(accent);c.drawRoundRect(a,cy-2*u,Math.min(at,end),cy+2*u,2*u,2*u,p);
            p.setColor(0xff112031);c.drawCircle(at,cy,5.6f*u,p);
            p.setColor(accent);c.drawCircle(at,cy,3.9f*u,p);
        }
        if(reserve>0&&reserve<1){
            float cut=a+(b-a)*(float)reserve;
            p.setColor(0xff142031);c.drawRect(cut-2*u,cy-5*u,cut+2*u,cy+5*u,p);
            p.setColor(WHITE);c.drawRect(cut-u,cy-5*u,cut+u,cy+5*u,p);
        }
        float line=energy.top+64*u;
        label(c,battery.first,a+width(battery.first,18)/2,line,18,battery.warning?AMBER:ICE);
        label(c,battery.amount,b-width(battery.amount,20)/2,line,20,
                battery.warning||battery.recovery||Double.isFinite(battery.arrival)?accent:WHITE);
        if(!battery.second.isEmpty()){
            line+=25*u;
            label(c,battery.second,a+width(battery.second,18)/2,line,18,ICE);
            label(c,battery.detail,b-width(battery.detail,19)/2,line,19,
                    battery.recovery&&Double.isFinite(battery.arrival)?MINT:WHITE);
        }
        if(!battery.third.isEmpty()){
            line+=25*u;
            label(c,battery.third,a+width(battery.third,18)/2,line,18,ICE);
            label(c,battery.extra,b-width(battery.extra,19)/2,line,19,WHITE);
        }
    }
    private void drawSpeed(Canvas c){
        float h=speed.height(),x=speed.left+h*.49f,y=speed.centerY();
        panel(c,speed,h*.28f);
        label(c,value,x,speed.top+h*.385f,Math.min(value.length()>2?29:38,h*.49f/u),excess?AMBER:WHITE);
        label(c,units,x,speed.top+h*.765f,16,ICE);
        if(sign.isEmpty())return;
        float sx=speed.left+h*1.42f,r=h*.405f;
        p.setColor(WHITE);c.drawCircle(sx,y,r,p);p.setColor(0xffd51a2c);c.drawCircle(sx,y,r-1.5f*u,p);
        p.setColor(Color.WHITE);c.drawCircle(sx,y,r*.768f,p);
        label(c,sign,sx,y,(sign.length()>2?.66f:.89f)*r/u,0xff06111d);
        if(cap.isEmpty())return;
        float cx=speed.right-h*.51f;
        p.setColor(0xff083433);c.drawCircle(cx,y,r,p);
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2.8f*u);p.setColor(MINT);
        c.drawCircle(cx,y,r-1.5f*u,p);
        label(c,"MAX",cx,y-r*.435f,.38f*r/u,MINT);
        label(c,cap,cx,y+r*.225f,(cap.length()>2?.68f:.85f)*r/u,WHITE);
    }
    void paint(Canvas c){
        if(!energy.isEmpty())drawEnergy(c);
        if(!speed.isEmpty())drawSpeed(c);
        if(!street.isEmpty()){
            int kind=road.matches("(?i)M ?[0-9]{1,3}|A ?[0-9]{1,4}\\(M\\)")?1:road.matches("(?i)A ?[0-9]{1,4}")?2:0;
            if(kind!=0){
                p.setStyle(Paint.Style.FILL);p.setColor(kind==1?0xff075298:0xff075247);
                c.drawRoundRect(street,7*u,7*u,p);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.6f*u);
                p.setColor(kind==1?0xffcce6ff:0xffafdcd3);c.drawRoundRect(street,7*u,7*u,p);
            }else panel(c,street,19*u);
            label(c,road,street.centerX(),street.centerY(),22,kind==2?0xffffdf6c:WHITE);
        }
        if(!signpost.isEmpty()){
            p.setStyle(Paint.Style.FILL);p.setColor(AutoStyle.MANOEUVRE);c.drawRoundRect(signpost,15*u,15*u,p);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.5f*u);p.setColor(0xff55728a);c.drawRoundRect(signpost,15*u,15*u,p);
            label(c,destination,signpost.centerX(),signpost.centerY(),21,WHITE);
        }
        if(!incident.isEmpty()){
            panel(c,incident,19*u);
            float x=incident.left+20*u,y=incident.centerY();
            int col=warning?0xffff847c:AMBER;
            c.save();c.translate(x,y);c.scale(u,u);
            Path triangle=new Path();triangle.moveTo(0,-11);triangle.lineTo(11,9);triangle.lineTo(-11,9);triangle.close();
            p.setColor(col);p.setStyle(Paint.Style.FILL);c.drawPath(triangle,p);c.restore();
            label(c,"!",x,y+2*u,14,0xff101b29);
            label(c,event,incident.centerX()+14*u,y,18,WHITE);
        }
        if(!compass.isEmpty()){
            float x=compass.centerX(),y=compass.centerY();
            panel(c,compass,compass.width()/2);
            c.save();c.translate(x,y);c.rotate(-bearing);c.scale(u,u);
            Path n=new Path();n.moveTo(0,-22);n.lineTo(-5,-12);n.lineTo(5,-12);n.close();
            p.setColor(BLUE);c.drawPath(n,p);p.setColor(AutoStyle.SUB);c.rotate(180);c.drawPath(n,p);
            c.restore();label(c,"N",x,y,17,WHITE);
        }
    }
}
