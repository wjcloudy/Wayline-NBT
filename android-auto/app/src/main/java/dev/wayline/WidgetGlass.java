package dev.wayline;

import android.graphics.*;
import static dev.wayline.HuReading.fmt;

/** Shared instrument lighting and accessible battery descriptions. */
final class WidgetGlass {
    private static final int WHITE=0xfff6fbff;
    private static final Shader.TileMode CLAMP=Shader.TileMode.CLAMP;

    static void pool(Canvas c,Paint p,float x,float y,float rx,float ry,int colour){
        c.save();c.scale(1,ry/rx,x,y);
        p.setStyle(Paint.Style.FILL);p.setColor(WHITE);
        p.setShader(new RadialGradient(x,y,rx,new int[]{colour,colour&0xffffff|((colour>>>24)/3)<<24,colour&0xffffff},
                new float[]{0,.53f,1},CLAMP));
        c.drawCircle(x,y,rx,p);p.setShader(null);c.restore();
    }
    static String description(double pct,String range,int target,double reserve,boolean charging){
        String value=Double.isFinite(pct)?fmt(pct,"%.1f%%"):"Waiting for battery";
        return value+", "+range+(charging&&target>0?", target "+target+"%":
                !charging&&reserve>0?fmt(reserve,", reserve %.0f%%"):"");
    }

}
