package dev.wayline;

import java.util.List;

// Overlay layout in dp. Labels are measured in the selected typeface before drawing.
abstract class ChargeGauge {
    final int ink,accent,heat,track,grid,background;
    final int font;
    ChargeGauge(CardStyle style){
        font=style.width<250?11:style.width>320?14:12;
        ink=style.light?0xff24415d:0xffe2edfc;
        accent=style.light?0xff007452:0xff7de7c3;
        heat=style.light?0xffa14a04:0xffffb266;
        track=style.light?0xffc2d4de:0xff496379;
        grid=style.light?0xffb5cbd5:0xff446078;
        background=style.light?0xffffffff:0xff10263a;
    }
    abstract float measure(String text);
    abstract void label(String text,float x,float baseline,int color);
    void label(String text,float x,float baseline){label(text,x,baseline,ink);}
    abstract void line(float x,float y,float endX,float endY,float thickness,int color);

    // Match the phone bar. The band enters from the left, clears the fill
    // by 90% of the cycle, then pauses off-screen before the next sweep.
    static final float BAND=.4f;
    static float bandLeft(float fraction){
        return Math.min(1f,fraction/.9f)*(1+BAND)-BAND;
    }
    // Paint the same ticks and target on both layers so their contrast stays fixed.
    float fillEnd(float width,Companion card){
        return fillEnd(width,card.chargePercent);
    }
    float fillEnd(float width,double percent){
        return 3+(width-6)*(float)percent/100;
    }
    void bar(float width,float fill){
        line(3,12,width-3,12,9,track);
        if(fill>3)line(3,12,fill,12,9,accent);
    }
    void divisions(float width,Companion card){
        float left=3,span=width-6;
        for(int n=10;n<100;n+=10){
            float x=left+span*n/100;
            line(x,7.5f,x,16.5f,1.4f,background);
        }
        if(card.chargeTarget>0){
            float x=left+span*card.chargeTarget/100;
            line(x,3,x,21,5,background);
            line(x,4,x,20,3,ink);
        }
    }
    int height(Companion card,List<long[]> samples){
        if(!card.charging)return 0;
        return (Double.isFinite(card.chargePercent)?26+font:0)+(samples.size()>1?32+3*font:0);
    }
    void draw(float width,Companion card,ChargeTrace trace){
        List<long[]> samples=trace.points,temps=trace.temperatures;
        if(!card.charging || width<80)return;
        float top=0;
        if(Double.isFinite(card.chargePercent)){
            float left=3,span=width-6,fill=fillEnd(width,card);
            bar(width,fill);
            divisions(width,card);
            int step=span/5>=measure("100%")+measure("80%")/2+3?20:50;
            for(int n=0;n<=100;n+=step){
                String text=n+"%";
                float x=left+span*n/100;
                label(text,Math.max(0,Math.min(width-measure(text),x-measure(text)/2)),21+font);
            }
            top=26+font;
        }
        if(samples.size()<2)return;
        long first=samples.get(0)[0],endTime=samples.get(samples.size()-1)[0];
        if(!temps.isEmpty())endTime=Math.max(endTime,temps.get(temps.size()-1)[0]);
        long span=endTime-first;
        if(span<=0)return;
        ChargeTrace.Axis power=trace.powerAxis(),temperature=trace.temperatureAxis();
        String unit=power.tick(2)+" kW";
        String highLabel=temperature==null?"":temperature.tick(2)+"°C";
        String lowLabel=temperature==null?"":temperature.tick(0);
        float left=Math.max(measure(unit),Math.max(measure(power.tick(1)),measure(power.tick(0))))+6,right=width-2;
        float axis=Math.max(measure(highLabel),measure(lowLabel))+6;
        boolean dual=temperature!=null && right-left-axis>40;
        if(dual)right-=axis;
        float high=top+font,low=high+24+font,base=low+font+5;
        for(int i=0;i<=2;i++){
            float y=low-(low-high)*i/2;
            String tick=i==2?unit:power.tick(i);
            label(tick,left-6-measure(tick),y+font*.32f,accent);
            if(dual && i!=1)label(i==0?lowLabel:highLabel,right+6,y+font*.32f,heat);
            line(left,y,right,y,1,grid);
        }
        String end=elapsed(span),middle=elapsed(span/2);
        float mid=(left+right)/2;
        label("0",left,base);
        if(span>=4000 && mid+measure(middle)/2+4<right-measure(end)){
            line(mid,high,mid,low,1,grid);
            label(middle,mid-measure(middle)/2,base);
        }
        label(end,right-measure(end),base);
        float x0=0,y0=0;
        long last=-1;
        for(long[] p:samples){
            float x=left+(p[0]-first)*(right-left)/span;
            float y=low-power.fraction(p[1]/1000d)*(low-high);
            if(last>=0 && p[0]-last<=Math.max(15000,3*span/samples.size()))line(x0,y0,x,y,2.5f,accent);
            last=p[0];x0=x;y0=y;
        }
        if(dual){
            last=-1;
            for(long[] p:temps){
                float x=left+(p[0]-first)*(right-left)/span;
                float y=low-temperature.fraction(p[1]/100d)*(low-high);
                if(last>=0 && p[2]==0)line(x0,y0,x,y,1.8f,heat);
                last=p[0];x0=x;y0=y;
            }
            line(x0-1,y0,x0+1,y0,3,heat);
        }
    }
    static String elapsed(long millis){
        long seconds=millis/1000;
        if(seconds<60)return seconds+"s";
        if(seconds<600 && seconds%60!=0)return seconds/60+"m "+seconds%60+"s";
        return seconds/60+"m";
    }
}
