package dev.wayline;

import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.Drawable;
import java.io.IOException;
import java.io.InputStream;
import java.lang.ref.WeakReference;

/** The handset palette. The backdrop is sampled once, then composed under translucent controls. */
final class PhoneGlass extends Drawable {
    enum Kind { NIGHT, NAVY, PANEL, LINK, ACTION, PRIMARY }
    private static WeakReference<Bitmap> cached=new WeakReference<>(null);
    private final Kind kind;
    private final float d;
    private final Bitmap art;
    private final RectF rect=new RectF(),scene=new RectF();
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    private Shader base,tint,rim;
    private float radius;

    PhoneGlass(Context c,Kind kind){
        this.kind=kind;d=c.getResources().getDisplayMetrics().density;
        art=kind==Kind.NIGHT?background(c):null;
    }
    private static synchronized Bitmap background(Context c){
        Bitmap b=cached.get();
        if(b!=null)return b;
        try(InputStream in=c.getAssets().open("wayline-night.png")){
            BitmapFactory.Options options=new BitmapFactory.Options();
            options.inSampleSize=2;
            b=BitmapFactory.decodeStream(in,null,options);
            cached=new WeakReference<>(b);
        }catch(IOException ignored){/* The solid gradient works on its own. */}
        return b;
    }
    private static Shader linear(float x,float y,int[] colours,float[] stops){
        return new LinearGradient(0,0,x,y,colours,stops,Shader.TileMode.CLAMP);
    }
    @Override protected void onBoundsChange(Rect b){
        int w=b.width(),h=b.height();
        if(w<1||h<1)return;
        rect.set(0,0,w,h);
        if(kind==Kind.NAVY){
            base=linear(w*.14f,740*d,new int[]{0xff020a18,0xff071931,0xff051326,0xff020b19},
                new float[]{0,.26f,.61f,1});
            tint=new RadialGradient(w*.94f,112*d,325*d,0x692264a0,0x00134d86,Shader.TileMode.CLAMP);
            return;
        }
        if(kind==Kind.NIGHT){
            float height=276*d;
            if(art!=null){
                float width=height*art.getWidth()/art.getHeight(),offset=(w-width)*.36f;
                scene.set(offset,0,offset+width,height);
            }
            base=linear(0,805*d,new int[]{0xff031022,0xff08213c,0xff020b19},new float[]{0,.39f,1});
            tint=linear(0,height,new int[]{0x99031226,0x6500112b,0xab042141,0xff08203b},
                new float[]{0,.43f,.68f,1});
            return;
        }
        boolean primary=kind==Kind.PRIMARY,button=primary||kind==Kind.ACTION;
        radius=d*(button?13:kind==Kind.LINK?14:18);
        rect.inset(d*.45f,d*.45f);
        if(primary){
            base=linear(w*.08f,h,new int[]{0xffa5f5ff,0xff59caff,0xff3198ec},null);
        }else if(kind==Kind.ACTION){
            base=linear(0,h,new int[]{0xb83d79ae,0x8021588c,0x74104677,0x88246aa3},new float[]{0,.34f,.74f,1});
        }else if(kind==Kind.LINK){
            base=linear(0,h,new int[]{0x96225582,0x7a0e2c4e,0x78052342,0x84103c66},new float[]{0,.34f,.78f,1});
        }else{
            base=linear(0,h,new int[]{0xba193e64,0xaa0b2748,0xcd081a31,0xbc082541},new float[]{0,.24f,.85f,1});
        }
        tint=new RadialGradient(.24f*w,-.17f*w,.57f*w,primary?0x52ffffff:0x3d98ddff,
            0x0098ddff,Shader.TileMode.CLAMP);
        rim=linear(w,0,new int[]{0x505c9dd5,0xcaa3ecff,0x4269addc,0x35508fb4,0x8c8edcff},
            new float[]{0,.18f,.48f,.84f,1});
    }
    @Override public void draw(Canvas c){
        if(getBounds().isEmpty())return;
        int save=c.save();c.translate(getBounds().left,getBounds().top);
        p.setStyle(Paint.Style.FILL);p.setShader(base);
        c.drawRoundRect(rect,radius,radius,p);
        if(kind==Kind.NAVY){
            p.setShader(tint);c.drawRect(rect,p);
        }else if(kind==Kind.NIGHT){
            p.setShader(null);
            if(art!=null)c.drawBitmap(art,null,scene,p);
            p.setShader(tint);c.drawRect(0,0,rect.width(),276*d,p);
        }else{
            p.setShader(tint);c.drawRoundRect(rect,radius,radius,p);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(Math.max(1,d*.75f));
            p.setShader(rim);int a=p.getAlpha();
            p.setAlpha(a*2/5);c.drawRoundRect(rect,radius,radius,p);
            p.setAlpha(a);c.drawLine(rect.left+radius,rect.top,rect.right-radius,rect.top,p);
        }
        c.restoreToCount(save);
    }
    @Override public void setAlpha(int a){p.setAlpha(a);invalidateSelf();}
    @Override public void setColorFilter(ColorFilter f){p.setColorFilter(f);invalidateSelf();}
    @Override public int getOpacity(){return PixelFormat.TRANSLUCENT;}
}
