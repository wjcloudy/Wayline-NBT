package dev.wayline;

import android.content.Context;
import android.graphics.*;
import android.view.View;
import java.util.ArrayDeque;
import java.util.Locale;

/** In-memory, net pack power only. Positive values can also be regeneration.
 * No simulated points, interpolation across dropouts or trip requirement. */
final class PackPlot extends View {
    static final class Sample {
        final long time;final float kw;
        Sample(long t,float k){time=t;kw=k;}
    }
    static final class History {
        private final ArrayDeque<Sample> line=new ArrayDeque<>();
        private long id=-1;
        void clear(){line.clear();id=-1;}
        int size(){return line.size();}
        // Main-thread copy of an intersecting suffix only. Do not hand the
        // widget host a reference to the live buffer or retain older trips.
        Sample[] recent(long since,long until){
            ArrayDeque<Sample> window=new ArrayDeque<>();
            java.util.Iterator<Sample> it=line.descendingIterator();
            while(it.hasNext()){
                Sample sample=it.next();
                if(sample.time<since)break;
                if(sample.time<=until)window.addFirst(sample);
            }
            return window.toArray(new Sample[0]);
        }
        void accept(HuReading h,long now){
            if(h==null||!h.power(now)||id==h.powerId)return;
            if(!line.isEmpty()&&h.powerAt<=line.getLast().time)return;
            id=h.powerId;
            while(!line.isEmpty()&&(line.size()>=3600||h.powerAt-line.getFirst().time>7200000))line.removeFirst();
            line.addLast(new Sample(h.powerAt,(float)(h.volts*h.amps/1000)));
        }
    }
    private final Paint ink=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path curve=new Path();
    private final float u;
    private final History samples;
    public PackPlot(Context c){this(c,HeadUnitFeed.history);}
    PackPlot(Context c,History history){
        super(c);samples=history;u=c.getResources().getDisplayMetrics().density;
        setContentDescription("Net battery power in kilowatts over the current iDrive connection");
        ink.setTypeface(c.getResources().getFont(R.font.lato_regular));
        setBackground(new PhoneGlass(c,PhoneGlass.Kind.PANEL));
        ink.setStrokeCap(Paint.Cap.ROUND);ink.setStrokeJoin(Paint.Join.ROUND);
    }
    private void text(Canvas c,String label,float x,float y,boolean end,int colour,float size){
        ink.setColor(colour);ink.setStyle(Paint.Style.FILL);
        ink.setTextSize(u*size);ink.setTextAlign(end?Paint.Align.RIGHT:Paint.Align.LEFT);
        c.drawText(label,x,y,ink);
    }
    @Override protected void onDraw(Canvas c){
        super.onDraw(c);
        if(samples.line.isEmpty())return;
        float w=getWidth(),h=getHeight(),left=45*u,right=w-15*u,top=46*u,bottom=h-29*u;
        if(left>=right||top>=bottom)return;
        ink.setStyle(Paint.Style.FILL);
        long start=samples.line.getFirst().time,until=samples.line.getLast().time;
        float low=0,high=5;
        for(Sample v:samples.line){low=Math.min(low,v.kw);high=Math.max(high,v.kw);}
        low=(float)(Math.floor(low/5)*5);high=(float)(Math.ceil(high/5)*5);
        text(c,"Battery power",14*u,25*u,false,PhonePage.WHITE,14);
        text(c,String.format(Locale.UK,"%+.1f kW",samples.line.getLast().kw),right,25*u,true,PhonePage.BLUE,16);
        for(int i=0;i<3;i++){
            float y=top+(bottom-top)*i/2f,value=high-(high-low)*i/2;
            ink.setColor(0x4f71c2f5);ink.setStrokeWidth(u);c.drawLine(left,y,right,y,ink);
            text(c,HuReading.fmt(value,value%1!=0?"%.1f":"%.0f"),left-7*u,y+4*u,true,PhonePage.DIM,11);
        }
        if(low<0){
            float zero=top+(bottom-top)*high/(high-low);
            ink.setColor(0x987dc6ff);ink.setStrokeWidth(u);c.drawLine(left,zero,right,zero,ink);
        }
        curve.rewind();long last=-1;float x=0,y=0;
        for(Sample v:samples.line){
            x=left+(v.time-start)*(right-left)/Math.max(1,until-start);
            y=top+(high-v.kw)/(high-low)*(bottom-top);
            if(last<0||v.time-last>7000)curve.moveTo(x,y);else curve.lineTo(x,y);
            last=v.time;
        }
        ink.setColor(PhonePage.BLUE);ink.setStyle(Paint.Style.STROKE);ink.setStrokeWidth(2.5f*u);
        c.drawPath(curve,ink);ink.setStyle(Paint.Style.FILL);
        ink.setColor(0x4575e2ff);c.drawCircle(x,y,7*u,ink);
        ink.setColor(PhonePage.WHITE);c.drawCircle(x,y,3.5f*u,ink);
        text(c,"0 min",left,bottom+19*u,false,PhonePage.DIM,11);
        long sec=(until-start)/1000;
        text(c,sec<60?sec+" s":String.format(Locale.UK,"%d min %02d s",sec/60,sec%60),right,bottom+19*u,true,PhonePage.DIM,11);
    }
}
