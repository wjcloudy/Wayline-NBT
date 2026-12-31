package dev.wayline;

import android.content.Context;
import android.graphics.*;
import static dev.wayline.HuReading.fmt;

/** The Live i3 instrument. The accompanying
 * native rows carry the readings even if a narrow host hides the picture. */
final class AutoDriveArt {
    private static final int WHITE=0xfff4fcff, ICE=0xffb3d5ec, BLUE=0xff58ccff, MINT=0xff59ebcb;
    private final Bitmap image=Bitmap.createBitmap(384,384,Bitmap.Config.ARGB_8888);
    private final Canvas c=new Canvas(image);
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    private static final float X=192,Y=210,RADIUS=155;
    private final RectF ring=new RectF(X-RADIUS,Y-RADIUS,X+RADIUS,Y+RADIUS);
    private final float gain;
    private final boolean charging;
    // One scale for both directions. Positive pack current flows INTO the
    // battery. With a confirmed charging session the arc is unipolar.
    private float angle(float kW){return charging?198+gain*Math.max(0,kW):270-gain*kW;}
    private void line(float deg,float start,float end,float width,int col){
        double rad=Math.toRadians(deg);
        float dx=(float)Math.cos(rad),dy=(float)Math.sin(rad);
        p.setColor(col);p.setStrokeWidth(width);p.setStyle(Paint.Style.STROKE);
        c.drawLine(X+start*dx,Y+start*dy,X+end*dx,Y+end*dy,p);
    }
    private void peak(float kW,int col){
        if(Math.abs(kW)<.05)return;
        float a=angle(kW);
        line(a,RADIUS+10,RADIUS+21,8,0xff061327);
        line(a,RADIUS+10,RADIUS+21,5,col);
    }
    private void text(String s,float x,float y,int size,int col){
        p.setStyle(Paint.Style.FILL);p.setTextSize(size);p.setColor(col);c.drawText(s,x,y,p);
    }
    private AutoDriveArt(Context app,WidgetTrace history,float kw){
        charging=history.charge;
        float max=Math.max(Math.abs(kw),Math.max(history.in,history.out));
        float limit=Math.max(charging?10:20,(float)Math.ceil(max/10)*10);
        gain=(charging?144:72)/limit;
        boolean into=kw>=.05f,idle=Math.abs(kw)<.05f;
        int signal=into?MINT:BLUE;
        AutoStyle.panel(c,p,new RectF(2,2,382,379),39,1.5f);
        WidgetGlass.pool(c,p,X,185,192,186,0xee0b284c);
        WidgetGlass.pool(c,p,X,95,173,94,0xb2135892);
        p.setTypeface(app.getResources().getFont(R.font.lato_medium));
        p.setTextAlign(Paint.Align.CENTER);p.setStrokeCap(Paint.Cap.ROUND);
        for(int i=0;i<=48;i++){
            boolean major=i%6==0;
            line(198+3*i,RADIUS+11,RADIUS+(major?21:15),major?2.5f:1.6f,major?0xc5bbdfff:0x756eafda);
        }
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(14);p.setColor(Color.WHITE);
        p.setShader(new LinearGradient(0,Y-RADIUS-7,0,Y-40,
            new int[]{0xff5990b1,0xff274e72,0xff0c2847},null,Shader.TileMode.CLAMP));
        c.drawArc(ring,198,144,false,p);p.setShader(null);
        RectF rim=new RectF(ring);rim.inset(-7,-7);
        p.setStrokeWidth(1.6f);p.setColor(0xddbcf1ff);c.drawArc(rim,198,144,false,p);
        rim.inset(14,14);p.setColor(0xff6493b8);c.drawArc(rim,198,144,false,p);
        float zero=angle(0),end=angle(kw);
        if(!idle){
            p.setStrokeWidth(10);
            p.setShader(new LinearGradient(X-RADIUS,0,X+RADIUS,0,into?0xff2fc4b3:0xff1079ef,
                into?0xff99ffe0:0xff65dcff,Shader.TileMode.CLAMP));
            c.drawArc(ring,Math.min(zero,end),Math.abs(end-zero),false,p);p.setShader(null);
        }
        if(!charging)peak(-history.out,BLUE);
        peak(history.in,MINT);
        line(zero,RADIUS-11,RADIUS+9,2,WHITE);
        float x=X+RADIUS*(float)Math.cos(Math.toRadians(end)),y=Y+RADIUS*(float)Math.sin(Math.toRadians(end));
        WidgetGlass.pool(c,p,x,y,20,20,signal);p.setColor(WHITE);c.drawCircle(x,y,5,p);
        text(fmt(Math.abs(kw),"%.1f"),X,146,Math.abs(kw)>=100?61:70,WHITE);
        text(charging?"kW charging":idle?"kW · idle":into?"kW in":"kW out",X,181,28,signal);
        if(history.visible()){
            p.setColor(Color.WHITE);
            c.drawBitmap(history.plot(),null,new RectF(12,193,372,281),p);
            // The values give meaning to the short peak ticks even when
            // the host shrinks the illustration. Charge uses session time.
            if(charging){
                text(history.period(),X,313,24,ICE);
                text(history.peak(),X,351,29,MINT);
            }else{
                text("Peak in",75,310,21,ICE);text("Peak out",309,310,21,ICE);
                text("60 s",X,334,24,ICE);
                text(fmt(history.in,"%.1f"),75,347,31,MINT);
                text(fmt(history.out,"%.1f"),309,347,31,BLUE);
                p.setColor(0x509fd6f8);p.setStrokeWidth(1.4f);
                c.drawLine(142,298,142,350,p);c.drawLine(242,298,242,350,p);
            }
        }else text(charging?"Charging":"Collecting power",X,277,24,ICE);
    }
    static Bitmap picture(Context c,WidgetTrace history,float kw){
        return new AutoDriveArt(c,history,kw).image;
    }
}
