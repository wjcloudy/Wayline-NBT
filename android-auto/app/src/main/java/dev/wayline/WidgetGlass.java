package dev.wayline;

import android.content.Context;
import android.graphics.*;
import static dev.wayline.HuReading.fmt;

/** Studio glass and lighting for the larger Live i3 screen. */
final class WidgetGlass {
    private static Bitmap studio;
    private static final int WHITE=0xfff6fbff;
    private static final Shader.TileMode CLAMP=Shader.TileMode.CLAMP;

    static void pool(Canvas c,Paint p,float x,float y,float rx,float ry,int colour){
        c.save();c.scale(1,ry/rx,x,y);
        p.setStyle(Paint.Style.FILL);p.setColor(WHITE);
        p.setShader(new RadialGradient(x,y,rx,new int[]{colour,colour&0xffffff|((colour>>>24)/3)<<24,colour&0xffffff},
                new float[]{0,.53f,1},CLAMP));
        c.drawCircle(x,y,rx,p);p.setShader(null);c.restore();
    }
    static Bitmap car(Context context){
        if(studio!=null)return studio;
        BitmapFactory.Options opt=new BitmapFactory.Options();opt.inSampleSize=2;
        Bitmap source=BitmapFactory.decodeResource(context.getResources(),R.drawable.i3_studio,opt);
        Bitmap art=Bitmap.createBitmap(368,224,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(art);
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
        pool(c,p,182,108,182,109,0xf91668ac);
        pool(c,p,173,180,172,40,0xca155dcb);
        pool(c,p,197,193,147,21,0x9447cafa);
        // Fine perforated back plate and a low reflection under the tyres.
        for(int y=7;y<216;y+=6)for(int x=4;x<366;x+=6){
            double edge=Math.sin(x*Math.PI/368)*Math.sin(y*Math.PI/224);
            p.setColor(0x92dfff|((int)(edge*52)<<24));c.drawCircle(x,y,.85f,p);
        }
        // Contact points in the 54° view, measured inside its transparent margins.
        c.save();c.rotate(-3.0f,181,183);
        pool(c,p,181,183,177,21,0xff000819);c.restore();
        pool(c,p,45,183,44,7,0xfb000410);
        pool(c,p,184,196,69,10,0xff00020a);
        pool(c,p,332,170,38,8,0xf7000312);
        if(source!=null){
            float ratio=Math.min(444f/source.getWidth(),204f/source.getHeight());
            float w=ratio*source.getWidth(),h=ratio*source.getHeight();
            p.setColor(WHITE);
            c.drawBitmap(source,null,new RectF(184-w/2,204-h,184+w/2,204),p);
        }
        studio=art;
        return art;
    }
    static String description(double pct,String range,int target,double reserve,boolean charging){
        String value=Double.isFinite(pct)?fmt(pct,"%.1f%%"):"Waiting for battery";
        return value+", "+range+(charging&&target>0?", target "+target+"%":
                !charging&&reserve>0?fmt(reserve,", reserve %.0f%%"):"");
    }

}
