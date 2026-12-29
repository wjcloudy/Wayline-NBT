package dev.wayline;

import android.graphics.*;
import android.util.LruCache;
import androidx.car.app.model.CarIcon;
import androidx.core.graphics.drawable.IconCompat;
import static androidx.car.app.navigation.model.Maneuver.*;

/** Android Auto needs a maneuver image even when the semantic type is set.
 * Without it some hosts omit the entire turn card unless there are lanes. */
final class TurnIcon {
    private static final LruCache<Integer,CarIcon> cache=new LruCache<>(24);
    static synchronized CarIcon get(int type,int exit){
        int key=type*100+exit;
        CarIcon hit=cache.get(key);
        if(hit!=null)return hit;
        Bitmap bitmap=Bitmap.createBitmap(128,128,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(bitmap);
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(13);p.setStrokeCap(Paint.Cap.ROUND);
        p.setStrokeJoin(Paint.Join.ROUND);p.setColor(Color.WHITE);
        switch(type){
            case TYPE_ROUNDABOUT_ENTER_AND_EXIT_CW:case TYPE_ROUNDABOUT_ENTER_CW:case TYPE_ROUNDABOUT_EXIT_CW:
            case TYPE_ROUNDABOUT_ENTER_AND_EXIT_CCW:case TYPE_ROUNDABOUT_ENTER_CCW:case TYPE_ROUNDABOUT_EXIT_CCW:{
                boolean cw=type==TYPE_ROUNDABOUT_ENTER_AND_EXIT_CW||type==TYPE_ROUNDABOUT_ENTER_CW||type==TYPE_ROUNDABOUT_EXIT_CW;
                c.save();
                if(!cw)c.scale(-1,1,64,64);
                p.setStrokeWidth(10);
                c.drawLine(64,113,64,94,p);
                c.drawArc(25,16,103,94,56,285,false,p);
                head(c,p,107,56,176,18);
                c.restore();
                if(exit>0){
                    p.setStyle(Paint.Style.FILL);p.setTextAlign(Paint.Align.CENTER);p.setTypeface(Typeface.DEFAULT_BOLD);
                    p.setTextSize(exit>9?32:41);c.drawText(String.valueOf(exit),64,55-(p.ascent()+p.descent())/2,p);
                }
                break;
            }
            case TYPE_DESTINATION:{
                p.setStrokeWidth(10);
                c.drawLine(30,18,30,112,p);
                Path flag=new Path();flag.moveTo(31,18);flag.lineTo(110,42);flag.lineTo(31,69);flag.close();
                p.setStyle(Paint.Style.FILL);c.drawPath(flag,p);break;
            }
            case TYPE_TURN_NORMAL_LEFT:case TYPE_TURN_NORMAL_RIGHT:{
                if(type==TYPE_TURN_NORMAL_RIGHT)c.scale(-1,1,64,64);
                Path path=new Path();path.moveTo(90,110);path.lineTo(90,61);path.quadTo(90,39,68,39);path.lineTo(34,39);
                c.drawPath(path,p);head(c,p,9,39,-90,35);break;
            }
            case TYPE_TURN_SHARP_LEFT:case TYPE_TURN_SHARP_RIGHT:{
                if(type==TYPE_TURN_SHARP_RIGHT)c.scale(-1,1,64,64);
                Path path=new Path();path.moveTo(94,110);path.lineTo(94,25);path.quadTo(94,10,82,20);path.lineTo(39,58);
                c.drawPath(path,p);head(c,p,17,78,-132,36);break;
            }
            case TYPE_U_TURN_LEFT:case TYPE_U_TURN_RIGHT:{
                if(type==TYPE_U_TURN_RIGHT)c.scale(-1,1,64,64);
                c.drawLine(96,110,96,48,p);c.drawArc(32,16,96,80,0,-180,false,p);c.drawLine(32,48,32,72,p);
                head(c,p,32,100,180,33);break;
            }
            case TYPE_MERGE_LEFT:case TYPE_MERGE_RIGHT:case TYPE_MERGE_SIDE_UNSPECIFIED:{
                if(type==TYPE_MERGE_RIGHT)c.scale(-1,1,64,64);
                Path path=new Path();path.moveTo(98,110);path.cubicTo(98,75,51,83,51,35);
                c.drawPath(path,p);head(c,p,51,6,0,35);
                p.setAlpha(150);p.setStrokeWidth(8);c.drawLine(51,110,51,72,p);break;
            }
            case TYPE_ON_RAMP_SLIGHT_LEFT:case TYPE_ON_RAMP_SLIGHT_RIGHT:
            case TYPE_OFF_RAMP_SLIGHT_LEFT:case TYPE_OFF_RAMP_SLIGHT_RIGHT:
            case TYPE_FORK_LEFT:case TYPE_FORK_RIGHT:
            case TYPE_TURN_SLIGHT_LEFT:case TYPE_TURN_SLIGHT_RIGHT:{
                if(type==TYPE_FORK_RIGHT||type==TYPE_TURN_SLIGHT_RIGHT||type==TYPE_OFF_RAMP_SLIGHT_RIGHT||type==TYPE_ON_RAMP_SLIGHT_RIGHT)
                    c.scale(-1,1,64,64);
                if(type!=TYPE_TURN_SLIGHT_LEFT&&type!=TYPE_TURN_SLIGHT_RIGHT){
                    p.setAlpha(145);p.setStrokeWidth(9);c.drawLine(76,73,76,16,p);p.setAlpha(255);p.setStrokeWidth(13);
                }
                Path path=new Path();path.moveTo(76,110);path.lineTo(76,82);path.quadTo(76,67,64,55);path.lineTo(43,34);
                c.drawPath(path,p);head(c,p,21,12,-45,34);break;
            }
            default:c.drawLine(64,110,64,36,p);head(c,p,64,6,0,37);
        }
        CarIcon icon=new CarIcon.Builder(IconCompat.createWithBitmap(bitmap)).build();
        cache.put(key,icon);return icon;
    }
    private static void head(Canvas c,Paint p,float x,float y,float angle,float length){
        c.save();c.rotate(angle,x,y);p.setStyle(Paint.Style.FILL);
        Path tip=new Path();tip.moveTo(x,y);tip.lineTo(x+length*.74f,y+length);tip.lineTo(x-length*.74f,y+length);
        tip.close();c.drawPath(tip,p);p.setStyle(Paint.Style.STROKE);c.restore();
    }
}
