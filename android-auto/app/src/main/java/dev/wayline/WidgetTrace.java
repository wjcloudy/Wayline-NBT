package dev.wayline;

import android.graphics.*;
import org.json.JSONObject;
import static dev.wayline.HuReading.fmt;

/** Snapshot of the existing phone power samples. Draw above zero, recovery
 * below. Only a confirmed charge session can replace the one-minute view. */
final class WidgetTrace {
    static final int BLUE=0xff77d8ff, MINT=0xff6ae8c5, AMBER=0xffffc775;
    final long[] time;
    final float[] kw;
    final long from,to,gap;
    final boolean charge;
    final float out,in;
    final int count;
    WidgetTrace(PackPlot.History history,long now,HuReading h,boolean charging,JSONObject stats){
        charge=charging;
        AutoEnergyArt.Trace session=new AutoEnergyArt.Trace(charging?stats:null);
        if(charging&&session.size>1&&session.duration()>=1000){
            time=session.time;kw=session.values;count=session.size;
            gap=session.gap;from=time[0];to=time[count-1];
        }else{
            PackPlot.Sample[] samples=history.recent(now-60000,now);
            time=new long[samples.length+1];kw=new float[time.length];
            int n=0;
            for(PackPlot.Sample point:samples){
                // No drive samples on the charge curve while that session
                // is starting. Do not stitch together two different clocks.
                if(charging&&point.time!=h.powerAt)continue;
                time[n]=point.time;kw[n++]=point.kw;
            }
            if(h.power(now)&&(n==0||h.powerAt>time[n-1])){
                time[n]=h.powerAt;kw[n++]=(float)(h.volts*h.amps/1000.);
            }
            count=n;gap=6000;from=now-60000;to=now;
        }
        float take=0,send=0;
        for(int i=0;i<count;i++){take=Math.max(take,-kw[i]);send=Math.max(send,kw[i]);}
        out=take;in=send;
    }
    boolean visible(){return count>=2&&to>from;}
    String period(){
        if(!visible())return charge?"Charge history":"Pack power";
        if(!charge)return "Last 60 s";
        long seconds=(to-from)/1000;
        return seconds>=60?(seconds/60)+" min charging":seconds+" s charging";
    }
    String peak(){
        if(!visible())return "Sampling…";
        return charge?fmt(in,"Peak %.1f kW"):out>=in?fmt(out,"Peak out %.1f kW"):fmt(in,"Peak in %.1f kW");
    }
    private static Shader fill(float a,float b,int color){
        return new LinearGradient(0,a,0,b,new int[]{color&0xffffff|0x99000000,
                color&0xffffff|0x42000000,color&0xffffff|0x04000000},null,Shader.TileMode.CLAMP);
    }
    private static void section(Canvas c,Paint p,Path path,Path area,int accent,Shader wash){
        p.setStyle(Paint.Style.FILL);p.setColor(Color.WHITE);p.setShader(wash);c.drawPath(area,p);p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        for(int i=0;i<3;i++){
            p.setColor(i==0?accent&0xffffff|0x16000000:i==1?accent&0xffffff|0x33000000:accent);
            p.setStrokeWidth(i==0?14:i==1?8:3.5f);c.drawPath(path,p);
        }
    }
    Bitmap plot(){
        // Bounded, shared artwork. Native RemoteViews TextViews handle all
        // labels, colour contrast, font scaling and screen-reader output.
        Bitmap bitmap=Bitmap.createBitmap(560,124,Bitmap.Config.ARGB_8888);
        Canvas c=new Canvas(bitmap);Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        float left=10,right=550,top=10,bottom=114;
        float limit=Math.max(5,(float)Math.ceil((charge?in:Math.max(out,1.9*in))/5)*5);
        float zero=charge?bottom:top+(bottom-top)*.66f;
        float scale=(zero-top)/limit;
        p.setColor(0x1b96cff9);p.setStrokeWidth(1.3f);
        for(int y=14;y<114;y+=7)for(int x=15;x<550;x+=7)c.drawCircle(x,y,.85f,p);
        for(int i=0;i<=6;i++){
            float x=left+(right-left)*i/6;
            c.drawLine(x,top,x,bottom,p);
        }
        for(float y:new float[]{top,(top+zero)/2,bottom})c.drawLine(left,y,right,y,p);
        p.setColor(0x779ecae9);p.setStrokeWidth(1.8f);
        c.drawLine(left,zero,right,zero,p);
        if(count==0)return bitmap;
        p.setStrokeJoin(Paint.Join.ROUND);p.setStrokeCap(Paint.Cap.ROUND);
        Shader upper=fill(top,zero,charge?MINT:BLUE),lower=charge?null:fill(bottom,zero,MINT);
        int start=0;
        while(start<count){
            int end=start;
            while(end+1<count&&time[end+1]-time[end]<=gap)end++;
            Path line=new Path();
            float x0=0,x=0,y=0;
            for(int i=start;i<=end;i++){
                float xx=left+(right-left)*(time[i]-from)/(to-from);
                float yy=zero+(charge?-kw[i]:kw[i])*scale;
                if(i==start){line.moveTo(xx,yy);x0=xx;}
                else{
                    // Horizontal tangents preserve each sample and cannot
                    // introduce peaks between consecutive readings.
                    float dx=(xx-x)*.35f;
                    line.cubicTo(x+dx,y,xx-dx,yy,xx,yy);
                }
                x=xx;y=yy;
            }
            if(end>start){
                Path area=new Path(line);area.lineTo(x,zero);area.lineTo(x0,zero);area.close();
                c.save();if(!charge)c.clipRect(0,0,560,zero);
                section(c,p,line,area,charge?MINT:BLUE,upper);c.restore();
                if(!charge){
                    c.save();c.clipRect(0,zero,560,124);section(c,p,line,area,MINT,lower);c.restore();
                }
            }
            int accent=charge||kw[end]>.05?MINT:BLUE;
            p.setStyle(Paint.Style.FILL);
            if(end==count-1){
                p.setColor(Color.WHITE);p.setShader(new RadialGradient(x,y,18,accent&0xffffff|0xbe000000,accent&0xffffff,Shader.TileMode.CLAMP));
                c.drawCircle(x,y,18,p);p.setShader(null);
            }
            p.setColor(accent);c.drawCircle(x,y,end==count-1?5.8f:3,p);
            if(end==count-1){p.setColor(0xfff3ffff);c.drawCircle(x,y,3.25f,p);}
            start=end+1;
        }
        return bitmap;
    }
}
