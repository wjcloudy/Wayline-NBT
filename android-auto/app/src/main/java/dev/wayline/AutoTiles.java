package dev.wayline;

import android.graphics.*;
import java.io.*;
import java.util.*;
import static dev.wayline.AutoPack.*;

/** Indexed Wayline vector tiles. Reads run on the surface worker. No HTTP
 * tile requests, and every tile is checked before drawing any of its data. */
final class AutoTiles implements Closeable {
    private final AutoPack.Reader file;
    private final byte[] index;
    final MapRegion region;
    private final LinkedHashMap<Integer,byte[]> cache=new LinkedHashMap<>(16,.75f,true);
    private int held;
    AutoTiles(AutoPack.Reader r)throws IOException{
        file=r;
        try{
            byte[] header=r.read(0,24);
            int n=word(header,12);
            region=MapRegion.identify(ascii(header,0,8),'V');
            if(region==null||n<1||n>100000||word(header,20)!=r.size)throw new IOException();
            index=r.read(24,n*16);
            if(check(index)!=word(header,16))throw new IOException();
            int prior=-1,end=24+index.length;
            for(int i=0;i<index.length;i+=16){
                int k=word(index,i),size=word(index,i+8);
                if(k<=prior||!region.key(k)||word(index,i+4)!=end||size<8||size>1048576||end>r.size-size)throw new IOException();
                end+=size;prior=k;
            }
            if(end!=r.size)throw new IOException();
        }catch(IOException bad){r.close();throw bad;}
    }
    public void close()throws IOException{cache.clear();held=0;file.close();}
    private int find(int key){
        int lo=0,hi=index.length/16;
        while(lo<hi){
            int i=(lo+hi)>>>1;
            int value=word(index,16*i);
            if(value==key)return i*16;
            if(value<key)lo=i+1;else hi=i;
        }
        return -1;
    }
    private static boolean valid(byte[] a){
        int i=0;
        while(i<a.length){
            if(i+4>a.length)return false;
            int k=a[i]&255,n=a[i+1]&255,points=u16(a,i+2);i+=4;
            if(k==0||k>16||n>32||(k>=14?points!=1||n==0:points<(k<=3?3:2))||i+points*4+n>a.length)return false;
            int end=i+points*4;
            while(i<end){if(u16(a,i)>32768)return false;i+=2;}
            for(int j=0;j<n;j++){int ch=a[i++]&255;if(ch<32||ch>126)return false;}
        }
        return i==a.length;
    }
    private byte[] load(int k,int i)throws IOException{
        byte[] a=cache.get(k);
        if(a!=null)return a;
        a=file.read(word(index,i+4),word(index,i+8));
        if(check(a)!=word(index,i+12)||!valid(a))throw new IOException("Bad map tile");
        while(held+a.length>6*1024*1024&&!cache.isEmpty())held-=cache.remove(cache.keySet().iterator().next()).length;
        cache.put(k,a);held+=a.length;return a;
    }
    int draw(AutoRenderer renderer,AutoRenderer.Camera camera)throws IOException{
        double radius=camera.radius();
        int x=(int)Math.round(camera.lon*1e6-region.west),y=(int)Math.round(region.north-camera.lat*1e6);
        int dx=(int)Math.ceil(radius*1e6/camera.mx),dy=(int)Math.ceil(radius*1e6/111195);
        if(x< -dx||y< -dy||x>region.width+dx||y>region.height+dy)return 0;
        int first=radius<5000?0:radius<20000?1:radius<70000?2:3;
        for(int z=first;z<4;z++){
            int shift=15+z*2,total=0;
            List<Integer> chosen=new ArrayList<>();
            int x0=Math.max(0,(x-dx)>>shift),x1=Math.min(region.width>>shift,(x+dx)>>shift);
            int y0=Math.max(0,(y-dy)>>shift),y1=Math.min(region.height>>shift,(y+dy)>>shift);
            boolean incomplete=false;
            for(int tx=x0;tx<=x1;tx++)for(int ty=y0;ty<=y1;ty++){
                int pos=find((z<<24)|(tx<<12)|ty);
                if(pos<0){incomplete=true;continue;}
                total+=word(index,pos+8);chosen.add(pos);
            }
            if(chosen.isEmpty()||z<3&&(total>5*1024*1024||incomplete&&find((z<<24)|((x>>shift)<<12)|(y>>shift))<0))continue;
            for(int pos:chosen){
                int k=word(index,pos);
                int lon=((k>>>12&4095)<<shift)+region.west;
                int lat=region.north-((k&4095)<<shift);
                renderer.tile(load(k,pos),lon,lat,1<<(z*2));
            }
            return chosen.size();
        }
        return 0;
    }
}
