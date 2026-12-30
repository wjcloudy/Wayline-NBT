package dev.wayline;

import android.content.Context;
import android.graphics.*;
import static dev.wayline.WidgetTrace.*;
import static dev.wayline.HuReading.fmt;
import static dev.wayline.WidgetGlass.pool;

/** A widget instrument, independent of the larger Live i3 illustration.
 * The host scales it uniformly. Keep the range outside every progress track. */
final class BatteryFace {
    static final int HORIZONTAL=0, ARC=1, VERTICAL=2;
    static final String[] NAMES={"Horizontal bar","Open arc","Vertical bar"};
    private static final int WHITE=0xfff6fbff,LIGHT=0xffbdd7eb,TRACK=0xff254863;
    private static final String PREF="battery-face";
    private static final Shader.TileMode CLAMP=Shader.TileMode.CLAMP;
    private static String cachedKey="";
    private static Bitmap cached;
    private final Canvas c;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.SUBPIXEL_TEXT_FLAG);
    private final Typeface normal,medium;
    private final float fill,mark;
    private final int start,accent,marker;
    private final String level,range;
    private final boolean known;

    static int selected(Context context){
        int face=context.getSharedPreferences("widget",Context.MODE_PRIVATE).getInt(PREF,HORIZONTAL);
        return face>=0&&face<NAMES.length?face:HORIZONTAL;
    }
    static void select(Context context,int face){
        if(face<0||face>=NAMES.length)throw new IllegalArgumentException("Unknown battery display");
        context.getSharedPreferences("widget",Context.MODE_PRIVATE).edit().putInt(PREF,face).apply();
        EnergyWidget.refreshStyle(context);
    }
    static synchronized Bitmap meter(Context context,double pct,String range,double reserve,int target,boolean charging){
        int face=selected(context);
        String key=face+"|"+pct+"|"+range+"|"+reserve+"|"+target+"|"+charging;
        if(cached!=null&&key.equals(cachedKey))return cached;
        Bitmap b=Bitmap.createBitmap(288,222,Bitmap.Config.ARGB_8888);
        BatteryFace a=new BatteryFace(context,b,pct,range,reserve,target,charging);
        if(face==ARC)a.arc();
        else if(face==VERTICAL)a.vertical();
        else a.horizontal();
        cached=b;cachedKey=key;
        return b;
    }
    private BatteryFace(Context context,Bitmap b,double pct,String range,double reserve,int target,boolean charging){
        c=new Canvas(b);
        normal=context.getResources().getFont(R.font.lato_regular);
        medium=context.getResources().getFont(R.font.lato_semibold);
        known=pct>=0&&pct<=100;
        fill=known?(float)(pct*.01):0;
        double threshold=charging?target:reserve;
        mark=known&&threshold>0&&threshold<=100?(float)(threshold*.01):-1;
        boolean low=!charging&&pct<reserve;
        accent=!known?0xff88a2ba:charging?MINT:low?AMBER:0xff68e4ff;
        start=charging?0xff008a89:low?0xffea6e32:0xff137cff;
        marker=charging?WHITE:AMBER;
        level=known?fmt(pct,pct>=99.95?"%.0f":"%.1f"):"—";
        this.range=range.startsWith("BMW ")?range.substring(4):range;
    }
    private void type(float size,int colour,Typeface face){
        p.setStyle(Paint.Style.FILL);p.setTypeface(face);p.setTextSize(size);p.setColor(colour);
    }
    // Layout the number and unit as one centred object with a common baseline.
    private void reading(String n,String unit,float size,float x,float base,float limit,int colour){
        type(size,colour,medium);
        float w=p.measureText(n);
        boolean percent=unit.equals("%");
        float factor=percent?.56f:.68f;
        float gap=unit.isEmpty()?0:(percent?.045f:.17f)*size;
        type(size*factor,LIGHT,normal);
        float width=w+gap+p.measureText(unit);
        float scale=width>limit?limit/width:1;
        float left=x-width*scale/2;
        type(size*scale,colour,medium);c.drawText(n,left,base,p);
        type(size*scale*factor,LIGHT,normal);c.drawText(unit,left+(w+gap)*scale,base,p);
    }
    private void distance(float x,float base,float size,float limit){
        int i=range.indexOf(' ');
        if(i>0&&(range.endsWith(" mi")||range.endsWith(" km")))
            reading(range.substring(0,i),range.substring(i+1),size,x,base,limit,0xffdbedfd);
        else reading(range,"",size*.77f,x,base,limit,LIGHT);
    }
    private void dot(float x,float y){
        pool(c,p,x,y,21,21,accent&0xffffff|0xa4000000);
        pool(c,p,x,y,11,11,accent);
        p.setColor(WHITE);c.drawCircle(x,y,4.5f,p);
    }
    private void line(float x,float y,float length,boolean vertical){
        c.save();c.translate(x,y);if(vertical)c.rotate(-90);
        p.setStyle(Paint.Style.FILL);p.setColor(TRACK);c.drawRoundRect(0,-6,length,6,6,6,p);
        p.setColor(0x456fc1f7);c.drawRoundRect(3,-6,length-3,-4,1,1,p);
        float end=length*fill;
        if(end>0){
            p.setColor(WHITE);p.setShader(new LinearGradient(0,0,end,0,start,accent,CLAMP));
            c.drawRoundRect(0,-6,end,6,6,6,p);p.setShader(null);
            if(end>7){p.setColor(0x71d6f7ff);c.drawRoundRect(3,-5,end-3,-2,1.5f,1.5f,p);}
            pool(c,p,end*.58f,0,Math.max(2,end*.58f),21,accent&0xffffff|0x40000000);
            dot(end,0);
        }
        if(mark>0){
            float at=length*mark;
            p.setColor(0xbb041a2b);c.drawRoundRect(at-3,-11,at+3,11,2,2,p);
            p.setColor(marker);c.drawRoundRect(at-1.7f,-10,at+1.7f,10,1.5f,1.5f,p);
        }
        c.restore();
    }
    private void horizontal(){
        reading(level,"%",85,141,86,257,WHITE);
        line(15,124,252,false);
        distance(141,197,61,248);
    }
    private void vertical(){
        line(20,199,176,true);
        reading(level,"%",80,159,87,224,WHITE);
        distance(159,182,63,220);
    }
    private void arc(){
        final float x=143,y=136,r=123;
        RectF rim=new RectF(x-r,y-r,x+r,y+r);
        // The upper half frames only the percentage. No tick train or inner badge.
        pool(c,p,x,y-42,r,82,0x34277ad7);
        p.setStyle(Paint.Style.STROKE);p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeWidth(8);
        p.setColor(TRACK);c.drawArc(rim,180,180,false,p);
        if(fill>0){
            float sweep=180*fill;
            SweepGradient gradient=new SweepGradient(x,y,new int[]{start,accent,accent},
                    new float[]{0,Math.max(.0001f,fill*.5f),1});
            Matrix m=new Matrix();m.setRotate(180,x,y);gradient.setLocalMatrix(m);
            p.setColor(WHITE);p.setShader(gradient);c.drawArc(rim,180,sweep,false,p);p.setShader(null);
            double rad=Math.toRadians(180+sweep);
            dot(x+r*(float)Math.cos(rad),y+r*(float)Math.sin(rad));
        }
        if(mark>0){
            c.save();c.rotate(180+180*mark,x,y);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(3.3f);p.setColor(marker);
            c.drawLine(x+r-9,y,x+r+9,y,p);c.restore();
        }
        reading(level,"%",66,x,127,199,WHITE);
        distance(x,205,57,249);
    }
}
