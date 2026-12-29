package dev.wayline;

import android.content.Context;
import android.graphics.*;
import androidx.car.app.model.*;
import androidx.core.graphics.drawable.IconCompat;

/** Shared Android Auto night palette. Keep Wayline surfaces close to the
 * host's charcoal panes and blue focus colour. Host draws all controls. */
final class AutoStyle {
    static final int BASE=0xff131416, CONTROL=0xff303236,
        SURFACE=0xff252629, OUTLINE=0xff4b4f55, GRID=0xff43474d,
        TEXT=0xfff1f3f4, SUB=0xffc4c7c5, ACCENT=0xffa8c7fa, BLUE=0xff8ab4f8,
        POSITIVE=0xff81d6ad, WARNING=0xffffcd76, ALERT=0xffff948e,
        MANOEUVRE=0xff164b67, ROUTE=0xff82caff, CASING=0xff2767bc;
    static final CarColor ICON=CarColor.createCustom(0xff185abc,ACCENT);
    static CarIcon icon(Context context,int graphic,CarColor tint){
        return new CarIcon.Builder(IconCompat.createWithResource(context,graphic)).setTint(tint).build();
    }
    /** Map cards are painted on the projection surface. Match the host's
     * night colours and keep the text area opaque against busy streets. */
    static void panel(Canvas c,Paint p,RectF box,float radius,float scale){
        p.setStyle(Paint.Style.FILL);
        p.setColor(0x34000818);
        c.drawRoundRect(box.left,box.top+2*scale,box.right,box.bottom+3*scale,radius,radius,p);
        p.setColor(Color.WHITE);
        p.setShader(new LinearGradient(0,box.top,0,box.bottom,0xff303b49,0xff1a222d,Shader.TileMode.CLAMP));
        c.drawRoundRect(box,radius,radius,p);p.setShader(null);
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.3f*scale);p.setColor(0xff576779);
        c.drawRoundRect(box,radius,radius,p);
        p.setStyle(Paint.Style.FILL);
    }
    static Row item(Context context,int graphic,String label,String detail,Runnable action){
        Row.Builder b=new Row.Builder().setTitle(AutoGuidance.shortText(label,66));
        if(graphic!=0)b.setImage(icon(context,graphic,ICON),Row.IMAGE_TYPE_ICON);
        if(detail!=null&&!detail.isEmpty())b.addText(AutoGuidance.shortText(detail,105));
        if(action!=null)b.setOnClickListener(action::run);
        return b.build();
    }
}
