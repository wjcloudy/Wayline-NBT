package dev.wayline;

import java.nio.charset.StandardCharsets;
import java.text.Normalizer;
import java.util.Locale;
import java.util.zip.CRC32;

/** Short-lived Now Playing events. Keep tokens in the event id, outside
 * the 24-byte payload. Only printable ASCII is supported by the NBT atlas. */
final class MusicPacket {
    static final int CLEAR=0,PAUSED=1,PLAYING=2,BUFFERING=3,WAITING=4;
    final String key,title,artist;
    final int phase,pos,duration;
    final long utc;
    MusicPacket(long utc,int phase,String title,String artist,long positionMs,long durationMs){
        if(utc<=0||utc>0xffffffffL||phase<0||phase>4)throw new IllegalArgumentException();
        this.utc=utc;
        this.phase=phase;
        boolean empty=phase==CLEAR||phase==WAITING;
        this.title=empty?"":clean(title,48);
        this.artist=empty?"":clean(artist,24);
        duration=empty||durationMs<1000||durationMs>86400000L?0:(int)(durationMs/1000);
        pos=empty?0:(int)Math.max(0,Math.min(duration==0?86400:duration,positionMs/1000));
        CRC32 crc=new CRC32();
        if(!empty)crc.update((this.title+"\n"+this.artist+"\n"+duration).getBytes(StandardCharsets.US_ASCII));
        key=String.format(Locale.ROOT,"%08x",crc.getValue());
    }
    static String clean(String input,int limit){
        if(input==null)return "";
        String t=Normalizer.normalize(input.substring(0,Math.min(input.length(),256)),Normalizer.Form.NFKD)
            .replace('\u2019','\'').replace('\u2018','\'').replace('\u2013','-').replace('\u2014','-')
            .replaceAll("\\p{M}+","").replaceAll("[^ -~]|,"," ").replaceAll(" +"," ").trim();
        return t.length()<=limit?t:t.substring(0,limit-3)+"...";
    }
    String status(){
        return String.format(Locale.ROOT,"%08x%d%06x%06x",utc,phase,pos,duration);
    }
    interface Sender { void send(String id,String data)throws Exception; }
    void publish(boolean includeText,Sender out)throws Exception{
        out.send("yms"+key,status());
        if(!includeText||phase==WAITING||phase==CLEAR)return;
        out.send("ymt"+key,title.substring(0,Math.min(24,title.length())));
        if(title.length()>24)out.send("ymu"+key,title.substring(24));
        out.send("yma"+key,artist);
    }
}
