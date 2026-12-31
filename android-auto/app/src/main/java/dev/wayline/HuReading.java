package dev.wayline;

import java.util.Arrays;
import java.util.Locale;

/** Wayline NBT 0.5.1+ (EV1 and TY1). Responses to signed Manager requests arrive over HTTP.
 * Treat the entire page as untrusted. A reading is never a command. */
final class HuReading {
    static final int MISSING=-9999;
    static final long LINK_MS=7000;
    final long stamp,received,base,powerId,linkUntil;
    final char source;
    final double soc,rangeKm,outside,volts,amps,low,temp,high,delta;
    final long levelAt,powerAt,tempAt,deltaAt;
    final double[] bar=new double[4],tyre=new double[4];

    private static long integer(String s,long lo,long hi){
        if(!s.matches("-?(0|[1-9][0-9]{0,9})"))throw new IllegalArgumentException();
        long v=Long.parseLong(s);
        if(v<lo||v>hi)throw new IllegalArgumentException();
        return v;
    }
    private static double val(String s,int lo,int hi,int scale){
        return s.equals("-9999")?Double.NaN:integer(s,lo,hi)/(double)scale;
    }
    private long at(String str,int limit,boolean exists){
        long age=integer(str,-1,limit-1);
        if((age>=0)!=exists)throw new IllegalArgumentException();
        return age<0?-1:base-age*1000L;
    }
    static boolean timely(long stamp,long wall){
        return stamp<=wall+2&&wall-stamp<LINK_MS/1000;
    }
    private HuReading(String[] f,String[] wheels,String[] lease,long wall,long now){
        if(f.length!=18)throw new IllegalArgumentException();
        stamp=integer(f[2],1609459200L,4294967295L);
        if(!timely(stamp,wall))throw new IllegalArgumentException();
        received=now;
        base=now-Math.max(0,wall-stamp)*1000L;
        if(lease!=null&&(lease.length!=4||!lease[2].equals(f[2])))throw new IllegalArgumentException();
        linkUntil=lease==null?Long.MAX_VALUE:base+integer(lease[3],1,7200)*1000;
        if(linkUntil<=now)throw new IllegalArgumentException();
        if(!f[3].matches("[SCX]"))throw new IllegalArgumentException();
        source=f[3].charAt(0);
        soc=val(f[4],0,1000,10);
        if((source=='X')!=Double.isNaN(soc))throw new IllegalArgumentException();
        levelAt=at(f[5],source=='S'?15:60,source!='X');
        rangeKm=val(f[6],0,10000,10);
        outside=val(f[7],-400,800,10);
        volts=val(f[8],20000,45000,100);amps=val(f[9],-6000,6000,10);
        if(Double.isNaN(volts)!=Double.isNaN(amps))throw new IllegalArgumentException();
        powerAt=at(f[10],6,Double.isFinite(volts));
        powerId=integer(f[11],0,4294967295L);
        if(Double.isNaN(volts)&&powerId!=0)throw new IllegalArgumentException();
        low=val(f[12],-600,1200,10);temp=val(f[13],-600,1200,10);high=val(f[14],-600,1200,10);
        if(Double.isNaN(low)!=Double.isNaN(temp)||Double.isNaN(high)!=Double.isNaN(temp)||
           low>temp||temp>high)throw new IllegalArgumentException();
        tempAt=at(f[15],30,Double.isFinite(temp));
        delta=val(f[16],0,4000,1);deltaAt=at(f[17],25,Double.isFinite(delta));
        Arrays.fill(bar,Double.NaN);Arrays.fill(tyre,Double.NaN);
        if(wheels!=null){
            if(wheels.length!=11||!wheels[2].equals(f[2]))throw new IllegalArgumentException();
            for(int i=0;i<4;++i){
                bar[i]=val(wheels[3+2*i],0,6299,1000);tyre[i]=val(wheels[4+2*i],-50,120,1);
            }
        }
    }
    static HuReading parse(String page,long wall,long elapsed){
        if(page==null||page.length()>4200||!page.startsWith("COMPANION\tready\n"))return null;
        try{
            String[] ev=null,ty=null,lease=null;
            for(String line:page.split("\n")){
                if(line.startsWith("text\tWayline LS1 ")){
                    if(lease!=null||line.length()>52)return null;
                    lease=line.substring(5).split(" ",-1);continue;
                }
                boolean battery=line.startsWith("text\tWayline EV1 ");
                if(!battery&&!line.startsWith("text\tWayline TY1 "))continue;
                if(line.length()>125||(battery?ev:ty)!=null)return null;
                String[] fields=line.substring(5).split(" ",-1);
                if(battery)ev=fields;else ty=fields;
            }
            return ev==null?null:new HuReading(ev,ty,lease,wall,elapsed);
        }catch(IllegalArgumentException e){return null;}
    }
    private static boolean recent(long now,long at,long ttl){return at>=0&&now>=at&&now-at<ttl;}
    boolean live(long now){return recent(now,base,LINK_MS)&&now>=received&&now<linkUntil;}
    int linkMinutes(long now){return linkUntil==Long.MAX_VALUE||!live(now)?0:(int)((linkUntil-now+59999)/60000);}
    boolean level(long now){return live(now)&&recent(now,levelAt,source=='S'?15000:60000);}
    boolean power(long now){return live(now)&&recent(now,powerAt,6000);}
    boolean thermal(long now){return live(now)&&recent(now,tempAt,30000);}
    boolean spread(long now){return live(now)&&recent(now,deltaAt,25000);}
    static String fmt(double value,String format){
        return Double.isFinite(value)?String.format(Locale.UK,format,value):"—";
    }
    String battery(long now){return level(now)?fmt(soc,"%.1f%%")+(source=='C'?" CDS":" SME"):"—";}
    String details(long now){
        if(!live(now))return "Waiting for a fresh iDrive reading";
        StringBuilder b=new StringBuilder(battery(now)+"   ·   "+fmt(rangeKm/1.609344,"%.0f mi")+"   ·   "+fmt(outside,"%.1f °C")+" outside");
        b.append("\nPack    ").append(power(now)?fmt(volts*amps/1000,"%+.1f kW"):"—");
        b.append("   ·   ").append(spread(now)?fmt(delta,"%.0f mV"):"—").append(" cell spread");
        if(thermal(now))b.append("\nCells    ").append(fmt(low,"%.1f")).append(" / ").append(fmt(temp,"%.1f")).append(" / ").append(fmt(high,"%.1f °C"));
        String[] labels={"FL","FR","RL","RR"};
        for(int i=0;i<4;i++){
            if(!Double.isFinite(bar[i])&&!Double.isFinite(tyre[i]))continue;
            b.append(i%2==0?"\n":"     ").append(labels[i]).append(" ").append(fmt(bar[i],"%.2f bar")).append(" ").append(fmt(tyre[i],"%.0f °C"));
        }
        return b.toString();
    }
}
