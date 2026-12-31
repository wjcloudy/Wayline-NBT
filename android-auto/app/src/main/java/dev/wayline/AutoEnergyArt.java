package dev.wayline;

import android.graphics.*;
import androidx.car.app.model.CarIcon;
import androidx.core.graphics.drawable.IconCompat;
import org.json.*;

/** Static companion graphics for battery panes. No controls or map overlays. */
final class AutoEnergyArt {
    private static final int EDGE=288, INK=0xfff5fbff, FAINT=0xffc2d7e8, CYAN=WidgetTrace.BLUE, MINT=WidgetTrace.MINT;
    private final Bitmap image=Bitmap.createBitmap(EDGE,EDGE,Bitmap.Config.ARGB_8888);
    private final Canvas c=new Canvas(image);
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private AutoEnergyArt(){
        p.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
        p.setTextAlign(Paint.Align.CENTER);p.setStrokeCap(Paint.Cap.ROUND);
        // The host can be in either day or night mode. Keep white labels on
        // our own dark backing with a glass shoulder, inside the illustration.
        AutoStyle.panel(c,p,new RectF(2,2,286,283),30,1.25f);
        WidgetGlass.pool(c,p,144,99,140,92,0x564190dc);
    }
    private void text(String v,float x,float y,float size,int colour){
        p.setStyle(Paint.Style.FILL);p.setColor(colour);p.setTextSize(size);
        if(p.measureText(v)>252)p.setTextSize(size*252/p.measureText(v));
        c.drawText(v,x,y,p);
    }
    private CarIcon icon(){return new CarIcon.Builder(IconCompat.createWithBitmap(image)).build();}
    static CarIcon range(double level,double reserve){
        if(!(level>=0&&level<=100))return null;
        AutoEnergyArt art=new AutoEnergyArt();
        art.gauge(level,reserve);return art.icon();
    }
    static CarIcon stop(double arrival,int target,double reserve){
        if(!(arrival>=0&&arrival<=100))return null;
        AutoEnergyArt a=new AutoEnergyArt();
        a.drawLevel(Math.floor(arrival),reserve,target,"Arrival");
        return a.icon();
    }
    private void gauge(double level,double reserve){drawLevel(level,reserve,-1,"Battery");}
    private void drawLevel(double level,double reserve,int target,String label){
        RectF r=new RectF(34,37,254,257);
        p.setShader(new RadialGradient(144,137,118,0x362f78af,0x00182030,Shader.TileMode.CLAMP));
        c.drawCircle(144,147,115,p);p.setShader(null);
        for(int i=0;i<=50;i++){
            double theta=Math.toRadians(137+i*5.32);
            float dx=(float)Math.cos(theta),dy=(float)Math.sin(theta);
            float inner=i%5==0?122:127;
            p.setColor(i%5==0?FAINT:AutoStyle.OUTLINE);p.setStrokeWidth(i%5==0?2.8f:2);
            c.drawLine(144+dx*inner,147+dy*inner,144+dx*132,147+dy*132,p);
        }
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(14);
        p.setColor(0xff385576);c.drawArc(r,137,266,false,p);
        if(target>level){
            p.setColor(CYAN);c.drawArc(r,137,target*2.66f,false,p);
        }
        if(level>0){
            p.setColor(level<=reserve?0xffffbe6b:MINT);
            if(level>reserve)p.setShader(new LinearGradient(35,186,227,34,0xff0684fc,MINT,Shader.TileMode.CLAMP));
            c.drawArc(r,137,(float)(266*level/100),false,p);p.setShader(null);
            double a=Math.toRadians(137+level*2.66);
            float x=144+(float)Math.cos(a)*110,y=147+(float)Math.sin(a)*110;
            WidgetGlass.pool(c,p,x,y,16,16,level<=reserve?AutoStyle.WARNING:MINT);
            p.setColor(INK);c.drawCircle(x,y,4.5f,p);
        }
        if(reserve>0&&reserve<100){
            double t=Math.toRadians(137+reserve*2.66);
            float dx=(float)Math.cos(t),dy=(float)Math.sin(t);
            p.setStrokeWidth(5);p.setColor(0xffffbd66);
            c.drawLine(144+dx*94,147+dy*94,144+dx*126,147+dy*126,p);
        }
        text(label,144,112,24,FAINT);
        text(HuReading.fmt(level,label.equals("Battery")?"%.1f%%":"%.0f%%"),144,174,52,INK);
        if(target>level)text(target+"% target",144,251,24,CYAN);
        else if(reserve>0&&reserve<100)text(HuReading.fmt(reserve,"%.0f%% reserve"),144,251,24,AutoStyle.WARNING);
    }

    // Show what the car measured, without implying a recommended pressure or
    // a fault threshold. The Tyres pane lists the temperature of each corner.
    private static Bitmap top;
    static CarIcon wheels(android.content.Context context,HuReading h,long now){
        if(h==null||!h.live(now))return null;
        boolean any=false;
        for(double v:h.bar)any|=Double.isFinite(v);
        for(double v:h.tyre)any|=Double.isFinite(v);
        if(!any)return null;
        AutoEnergyArt a=new AutoEnergyArt();
        if(top==null){
            BitmapFactory.Options opt=new BitmapFactory.Options();opt.inSampleSize=4;
            top=BitmapFactory.decodeResource(context.getResources(),R.drawable.i3_top,opt);
        }
        a.wheelDrawing(h);return a.icon();
    }
    private void wheelDrawing(HuReading h){
        text("Tyres  ·  bar / °C",144,32,22,INK);
        WidgetGlass.pool(c,p,144,154,105,126,0xd41965ac);
        if(top!=null){
            RectF dest=new RectF(76,44,212,273);
            Matrix m=new Matrix();
            m.setRectToRect(new RectF(0,0,top.getWidth(),top.getHeight()),dest,Matrix.ScaleToFit.CENTER);
            p.setFilterBitmap(true);p.setColor(Color.WHITE);
            c.drawBitmap(top,m,p);
        }
        for(int i=0;i<4;i++){
            boolean left=i%2==0;
            float x=left?44:244,y=i<2?97:217;
            boolean known=Double.isFinite(h.bar[i]);
            boolean temp=Double.isFinite(h.tyre[i]);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(known||temp?CYAN:AutoStyle.GRID);
            c.drawLine(x,y,left?100:188,y,p);
            p.setStyle(Paint.Style.FILL);c.drawCircle(left?100:188,y,3.4f,p);
            AutoStyle.panel(c,p,new RectF(x-36,y-32,x+36,y+32),11,1.2f);
            text(known?HuReading.fmt(h.bar[i],"%.2f"):"—",x,y-4,24,known?INK:FAINT);
            text(temp?HuReading.fmt(h.tyre[i],"%.0f°"):"—",x,y+21,20,temp?CYAN:FAINT);
        }
    }
    // The line spans the actual extremes. Its centre mark is the measured
    // average, which need not sit halfway between them.
    static CarIcon thermal(HuReading h,long now){
        if(h==null||!h.thermal(now))return null;
        AutoEnergyArt a=new AutoEnergyArt();
        a.thermalDrawing(h);return a.icon();
    }
    private void thermalDrawing(HuReading h){
        double spread=h.high-h.low;
        text("Battery average",144,41,24,INK);
        text(HuReading.fmt(h.temp,"%.1f °C"),144,103,47,INK);
        float x=spread>0?(float)(50+188*(h.temp-h.low)/spread):144;
        for(int i=0;i<=20;i++){
            float xx=50+9.4f*i;
            p.setColor(i%5==0?FAINT:0x77589acc);p.setStrokeWidth(i%5==0?2:1.3f);
            c.drawLine(xx,i%5==0?136:142,xx,149,p);
        }
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(10);
        p.setShader(new LinearGradient(50,165,238,165,0xff288fee,MINT,Shader.TileMode.CLAMP));
        c.drawLine(50,165,238,165,p);p.setShader(null);
        p.setColor(0x90d2f8ff);p.setStrokeWidth(2);c.drawLine(50,162,238,162,p);
        WidgetGlass.pool(c,p,x,165,24,24,CYAN);
        p.setColor(0xff123553);c.drawCircle(x,165,10,p);
        p.setColor(INK);c.drawCircle(x,165,6.5f,p);
        text(HuReading.fmt(h.low,"%.1f°"),50,204,23,INK);
        text(HuReading.fmt(h.high,"%.1f°"),238,204,23,INK);
        text(HuReading.fmt(spread,"%.1f °C spread"),144,252,23,FAINT);
    }

    // The same square-root distance scale as the phone. Colour encodes
    // actual weighted support, never whether an estimate is good or bad.
    private static final int GREY=0xff8b9fb4, AMBER=0xffffbc55;
    static int coverage(double miles){
        if(!(miles>0))return GREY;
        int[] colours={AMBER,0xff76d9ff,0xff448eff,0xff42e9a8};
        double x=Math.sqrt(Math.min(200,miles));
        int i=miles<25?0:miles<100?1:2;
        double[] stops={0,5,10,Math.sqrt(200)};
        float f=(float)((x-stops[i])/(stops[i+1]-stops[i]));
        int a=colours[i],b=colours[i+1];
        return Color.rgb(Math.round(Color.red(a)+(Color.red(b)-Color.red(a))*f),
            Math.round(Color.green(a)+(Color.green(b)-Color.green(a))*f),
            Math.round(Color.blue(a)+(Color.blue(b)-Color.blue(a))*f));
    }
    private void plotGrid(){
        p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.5f);p.setColor(AutoStyle.GRID);
        for(int i=0;i<=3;i++)c.drawLine(43,72+42*i,264,72+42*i,p);
    }
    static CarIcon speed(JSONObject s,int focus){
        JSONArray values=s==null?null:s.optJSONArray("speedBands");
        if(values==null||values.length()!=Trim.COUNT)return null;
        AutoEnergyArt a=new AutoEnergyArt();
        return a.speedGraph(values,s.optBoolean("metric"),focus)?a.icon():null;
    }
    private boolean speedGraph(JSONArray rows,boolean metric,int focus){
        int n=rows.length();
        float[] base=new float[n],applied=new float[n],pos=new float[n];
        int[] colours=new int[n];
        float low=Float.MAX_VALUE,high=0;
        boolean samples=false;
        for(int i=0;i<n;i++){
            JSONArray b=rows.optJSONArray(i);
            if(b==null||!(b.optDouble(4)>0&&b.optDouble(3)>0))return false;
            pos[i]=43+i*221f/(n-1);
            base[i]=(float)AutoLearning.value(b.optDouble(4),metric);
            applied[i]=(float)AutoLearning.value(b.optDouble(4)*b.optDouble(3),metric);
            if(!Float.isFinite(applied[i])||!Float.isFinite(base[i]))return false;
            colours[i]=coverage(b.optDouble(5));
            if(b.optDouble(5)>0)samples=true;
            low=Math.min(low,Math.min(base[i],applied[i]));
            high=Math.max(high,Math.max(base[i],applied[i]));
        }
        float step=metric?25:.5f;
        low=(float)Math.floor(low/step)*step;high=Math.max(low+step,(float)Math.ceil(high/step)*step);
        text(samples?"Learned speed curve":"Starting curve",144,36,23,INK);
        text(metric?"Wh/km":"mi/kWh",144,58,16,FAINT);
        plotGrid();
        String format=metric?"%.0f":"%.1f";
        text(HuReading.fmt(low,format),21,203,17,FAINT);
        text(HuReading.fmt(high,format),21,78,17,FAINT);
        Path ref=new Path(),current=new Path();
        for(int i=0;i<n;i++){
            base[i]=72+(high-base[i])*126/(high-low);
            applied[i]=72+(high-applied[i])*126/(high-low);
            if(i==0){ref.moveTo(pos[i],base[i]);current.moveTo(pos[i],applied[i]);}
            else {ref.lineTo(pos[i],base[i]);current.lineTo(pos[i],applied[i]);}
        }
        Path fill=new Path(current);fill.lineTo(264,199);fill.lineTo(43,199);fill.close();
        p.setStyle(Paint.Style.FILL);p.setColor(Color.WHITE);
        p.setShader(new LinearGradient(0,72,0,199,0x5165c6ff,0x0365c6ff,Shader.TileMode.CLAMP));
        c.drawPath(fill,p);p.setShader(null);
        p.setStyle(Paint.Style.STROKE);p.setColor(FAINT);p.setStrokeWidth(2.7f);
        p.setPathEffect(new DashPathEffect(new float[]{6,6},0));c.drawPath(ref,p);p.setPathEffect(null);
        p.setShader(new LinearGradient(43,0,264,0,colours,null,Shader.TileMode.CLAMP));
        p.setStrokeWidth(5);p.setStrokeJoin(Paint.Join.ROUND);c.drawPath(current,p);p.setShader(null);
        p.setStyle(Paint.Style.FILL);
        for(int i=0;i<n;i++){
            if(i==focus){p.setColor(INK);c.drawCircle(pos[i],applied[i],9,p);}
            p.setColor(colours[i]);c.drawCircle(pos[i],applied[i],i==focus?6:4.5f,p);
            c.drawRoundRect(pos[i]-7.5f,209,pos[i]+7.5f,215,3,3,p);
            if(i==0||i==4||i==8||i==n-1)
                text(""+Math.round((Trim.FIRST+i*10)/(metric?1:Guide.KM)),pos[i],238,17,FAINT);
        }
        text(metric?"Speed  ·  km/h":"Speed  ·  mph",146,268,20,INK);
        return true;
    }
    static CarIcon outside(JSONObject group,int current,boolean metric){
        JSONArray row=group==null?null:group.optJSONArray("cells");
        if(row==null||row.length()!=AirProfile.BANDS)return null;
        AutoEnergyArt a=new AutoEnergyArt();a.airGraph(row,current,metric);return a.icon();
    }
    private void airGraph(JSONArray row,int current,boolean metric){
        float max=metric?200:5;
        float[] rates=new float[AirProfile.BANDS];
        for(int i=0;i<rates.length;i++){
            JSONArray cell=row.optJSONArray(i);
            double rate=cell==null?Double.NaN:cell.optDouble(1);
            if(rate>=1&&rate<=8){
                rates[i]=(float)(metric?1000/(Guide.KM*rate):rate);
                max=Math.max(max,(float)Math.ceil(rates[i]/(metric?50:1))*(metric?50:1));
            }
        }
        text("Outside air",144,35,24,INK);
        text(metric?"Wh/km":"mi/kWh",144,58,17,FAINT);
        plotGrid();text("0",24,204,17,FAINT);text(Integer.toString((int)max),21,78,17,FAINT);
        p.setStyle(Paint.Style.FILL);
        for(int i=0;i<rates.length;i++){
            float x=55+28*i,y=198-126*rates[i]/max;
            int col=i==current?CYAN:i==AirProfile.MILD?MINT:0xff7598c7;
            p.setColor(rates[i]>0?col:0xff65829a);
            if(rates[i]>0)c.drawRoundRect(x-10,y,x+10,198,5,5,p);
            else c.drawRoundRect(x-8,195,x+8,198,2,2,p);
            if(i==current){p.setColor(INK);c.drawRoundRect(x-9,206,x+9,210,2,2,p);}
            if(i==0||i==2||i==4||i==7)text(i==0?"<0":i==7?"30+":Integer.toString((i-1)*5),x,233,18,i==current?INK:FAINT);
        }
        text("5 °C bands",144,266,20,INK);
    }

    static final class Trace {
        final float[] values=new float[120];
        final long[] time=new long[120];
        int size;
        float peak;
        long gap;
        Trace(JSONObject stats){
            JSONArray pairs=stats==null?null:stats.optJSONArray("points");
            long nominal=stats==null?0:stats.optLong("sampleMs",5000);
            gap=Math.max(15000,Math.min(600000,nominal*2+2500));
            for(int i=0;pairs!=null&&i<pairs.length()&&i<120;i++){
                JSONArray pt=pairs.optJSONArray(i);
                if(pt==null)continue;
                long t=pt.optLong(0,0);double kw=pt.optDouble(1);
                if(t<=0||!(kw>=0&&kw<=500)||(size>0&&t<=time[size-1]))continue;
                time[size]=t;values[size]=(float)kw;peak=Math.max(peak,(float)kw);size++;
            }
        }
        long duration(){return size==0?0:time[size-1]-time[0];}
        String elapsed(){
            long secs=duration()/1000;
            return secs>=60?(secs/60)+" min "+secs%60+" s":secs+" s";
        }
        CarIcon chart(){
            if(size<2||duration()<1000)return null;
            AutoEnergyArt art=new AutoEnergyArt();art.draw(this);return art.icon();
        }
    }
    private void draw(Trace tr){
        text("Charge power",144,42,26,INK);
        int max=Math.max(10,10*(int)Math.ceil(tr.peak/10));
        p.setStrokeWidth(1.4f);p.setColor(0x47659cbc);
        for(int i=0;i<=6;++i)c.drawLine(26+i*236f/6,91,26+i*236f/6,219,p);
        for(int i=0;i<=4;++i)c.drawLine(26,91+i*32,262,91+i*32,p);
        text(max+" kW",69,79,21,FAINT);
        text("0",32,252,21,FAINT);text(tr.elapsed(),186,252,22,FAINT);
        // One fill per uninterrupted trace. Drawing a polygon per sample
        // leaves visible hairlines and makes a gap look like measured power.
        Shader fill=new LinearGradient(0,85,0,219,new int[]{0x804987fa,0x465caffa,0x004987fa},null,Shader.TileMode.CLAMP);
        p.setStrokeWidth(4.5f);p.setStrokeJoin(Paint.Join.ROUND);p.setStrokeCap(Paint.Cap.ROUND);
        Path line=new Path();float start=26;
        for(int i=0;i<tr.size;i++){
            float x=26+(tr.time[i]-tr.time[0])*236f/tr.duration();
            float y=219-tr.values[i]*128/max;
            boolean single=i==0||tr.time[i]-tr.time[i-1]>tr.gap;
            if(single){line.rewind();line.moveTo(x,y);start=x;}
            else line.lineTo(x,y);
            boolean last=i==tr.size-1;
            if(last||tr.time[i+1]-tr.time[i]>tr.gap){
                p.setStyle(Paint.Style.FILL);p.setColor(Color.WHITE);
                if(!single){
                    Path under=new Path(line);under.lineTo(x,219);under.lineTo(start,219);under.close();
                    p.setShader(fill);c.drawPath(under,p);p.setShader(null);
                    p.setColor(MINT);p.setStyle(Paint.Style.STROKE);c.drawPath(line,p);
                    p.setStyle(Paint.Style.FILL);
                }
                if(last){
                    p.setShader(new RadialGradient(x,y,15,0x8f76f5da,0x0076f5da,Shader.TileMode.CLAMP));
                    c.drawCircle(x,y,15,p);p.setShader(null);
                }
                p.setColor(last?MINT:CYAN);c.drawCircle(x,y,last?5.8f:2.5f,p);
            }
        }
    }
}
