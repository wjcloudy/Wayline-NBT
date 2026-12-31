package dev.wayline;

import android.content.Context;
import android.graphics.*;
import androidx.car.app.model.*;
import androidx.core.graphics.drawable.IconCompat;

/** The host draws template chrome. Wayline's map, cards and instrument
 * artwork use the same ink, glacier blue and mint as the iDrive night view. */
final class AutoStyle {
    static final int BASE=0xff131416, CONTROL=0xff303236,
        SURFACE=0xff252629, OUTLINE=0xff4b4f55, GRID=0xff43474d,
        TEXT=0xfff1f3f4, SUB=0xffc4c7c5, ACCENT=0xffa8c7fa, BLUE=0xff8ab4f8,
        POSITIVE=0xff81d6ad, WARNING=0xffffcd76, ALERT=0xffff948e,
        MANOEUVRE=0xff124260, ROUTE=0xff0e90ff, CASING=0xffb0edff;
    static final CarColor ICON=CarColor.createCustom(0xff185abc,ACCENT);
    static CarIcon icon(Context context,int graphic,CarColor tint){
        return new CarIcon.Builder(IconCompat.createWithResource(context,graphic)).setTint(tint).build();
    }
    /** Reuse the two shaders for each card height. A translucent shoulder
     * catches light while the text bed stays dark over roads and traffic. */
    private static final class Glass {
        final Shader body,edge;
        Glass(float h){
            body=new LinearGradient(0,0,0,h,
                new int[]{0xf3336088,0xf21b4168,0xf20b2545,0xf508192f,0xf7071528},
                new float[]{0,.08f,.39f,.80f,1},Shader.TileMode.CLAMP);
            edge=new LinearGradient(0,0,0,h,
                new int[]{0xc6b8e9ff,0x6252a7dc,0x24427aba,0x585693bc},
                new float[]{0,.17f,.55f,1},Shader.TileMode.CLAMP);
        }
    }
    private static final android.util.LruCache<Integer,Glass> GLASS=new android.util.LruCache<>(16);
    static void panel(Canvas c,Paint p,RectF box,float radius,float scale){
        float w=box.width(),h=box.height();
        if(w<=0||h<=0)return;
        int key=Math.round(h*4);
        Glass g=GLASS.get(key);
        if(g==null){g=new Glass(h);GLASS.put(key,g);}
        c.save();c.translate(box.left,box.top);
        p.setStyle(Paint.Style.FILL);
        p.setColor(0x5000030d);
        c.drawRoundRect(0,2*scale,w,h+3*scale,radius,radius,p);
        p.setColor(Color.WHITE);p.setShader(g.body);
        c.drawRoundRect(0,0,w,h,radius,radius,p);
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.25f*scale);p.setShader(g.edge);
        c.drawRoundRect(0,0,w,h,radius,radius,p);
        p.setShader(null);p.setStyle(Paint.Style.FILL);c.restore();
    }
    static Row item(Context context,int graphic,String label,String detail,Runnable action){
        Row.Builder b=new Row.Builder().setTitle(AutoGuidance.shortText(label,66));
        if(graphic!=0)b.setImage(icon(context,graphic,ICON),Row.IMAGE_TYPE_ICON);
        if(detail!=null&&!detail.isEmpty())b.addText(AutoGuidance.shortText(detail,105));
        if(action!=null)b.setOnClickListener(action::run);
        return b.build();
    }
}
