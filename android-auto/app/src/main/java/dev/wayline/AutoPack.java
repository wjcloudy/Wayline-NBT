package dev.wayline;

import android.content.*;
import android.content.res.AssetFileDescriptor;
import java.io.*;
import java.nio.*;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.*;
import java.util.zip.*;
import org.json.*;
import static dev.wayline.Road.*;

/** App-private immutable generations. Validate the first pass, compare each
 * staged digest on the second, then switch file names as a single edit. */
final class AutoPack {
    private static SharedPreferences prefs(Context c){return c.getSharedPreferences("offline-v1",Context.MODE_PRIVATE);}
    static String revision(Context c,String name){return prefs(c).getString(name,"");}
    static MapRegion region(Context c){
        MapRegion r=MapRegion.code(prefs(c).getString("region","UK"));
        return r!=null?r:MapRegion.UK;
    }
    static int date(Context c){return prefs(c).getInt("uk.wlv-date",0);}
    static String status(Context c){
        int day=date(c);
        MapRegion r=region(c);
        return day==0?"UK overview · detailed M40 · GB postcodes":
            r.name+" · "+MapRegion.date(day)+(prefs(c).getInt("release",0)>0?
                " · r"+prefs(c).getInt("release",0):"")+" · "+r.traffic();
    }
    static boolean matches(Context c,MapCatalogue.Edition e){
        if(region(c)!=e.area||date(c)!=e.date||!prefs(c).getString("source-hash","").equals(e.zip.sha))return false;
        for(java.util.Map.Entry<String,Long> expected:e.files(false).entrySet()){
            String key=revision(c,expected.getKey());
            if(key.isEmpty()||new File(c.getFilesDir(),key).length()!=expected.getValue())return false;
        }
        return true;
    }
    static void install(Context c,NbtPack pack)throws Exception{install(c,pack,null);}
    static synchronized void install(Context c,NbtPack pack,MapCatalogue.Edition edition)throws Exception{
        File root=c.getFilesDir();
        List<File> staging=new ArrayList<>(),old=new ArrayList<>();
        SharedPreferences.Editor edit=prefs(c).edit();
        MapRegion region=pack.region();
        if(region!=region(c)){
            if(pack.find("uk.wlv")==null||pack.find("uk.wlc")==null)
                throw new IOException("Change regions with a complete map ZIP");
            String previous=revision(c,"gb.wlx");
            if(previous.matches("auto-[a-f0-9-]{36}-gb[.]wlx"))old.add(new File(root,previous));
            edit.remove("gb.wlx").remove("gb.wlx-date");
        }
        if(pack.find("uk.wlv")!=null&&pack.find("uk.wlh")==null){
            String previous=revision(c,"uk.wlh");
            if(previous.matches("auto-[a-f0-9-]{36}-uk[.]wlh"))old.add(new File(root,previous));
            edit.remove("uk.wlh").remove("uk.wlh-date");
        }else if(pack.find("uk.wlv")==null&&pack.find("uk.wlh")!=null&&pack.find("uk.wlh").date!=date(c)){
            throw new IOException("Use an elevation file from the installed map edition");
        }
        edit.putString("region",region.code);
        if(edition==null)edit.remove("source-hash").remove("release");
        else edit.putString("source-hash",edition.zip.sha).putInt("release",edition.revision);
        long needed=16*1024*1024;
        for(NbtPack.Part p:pack.files){
            if("uk.wlg".equals(p.name))throw new IOException("iDrive routing only");
            needed+=p.size;
        }
        // Require current free space. Never ask Android to evict other applications' caches.
        if(new android.os.StatFs(root.getAbsolutePath()).getAvailableBytes()<needed)throw new IOException("No space for map");
        boolean committed=false;
        try{
            for(NbtPack.Part part:pack.files){
                String previous=revision(c,part.name);
                if(previous.matches("auto-[a-f0-9-]{36}-(uk[.]wl[vch]|gb[.]wlx)"))old.add(new File(root,previous));
                String key="auto-"+UUID.randomUUID()+"-"+part.name;
                File next=new File(root,key);
                staging.add(next);
                MessageDigest digest=MessageDigest.getInstance("SHA-256");
                try(FileOutputStream f=new FileOutputStream(next);
                    DigestOutputStream out=new DigestOutputStream(new BufferedOutputStream(f,65536),digest)){
                    part.send(out);out.flush();f.getFD().sync();
                }
                if(next.length()!=part.size||!MessageDigest.isEqual(part.digest(),digest.digest()))
                    throw new IOException("Source changed during import");
                edit.putString(part.name,key).putInt(part.name+"-date",part.date);
            }
            if(!edit.commit())throw new IOException("Storage unavailable");
            committed=true;MapRegion.installed=region;
        }finally{
            for(File f:committed?old:staging)if(f.exists()&&!f.delete())f.deleteOnExit();
        }
    }
    static final class Reader implements Closeable {
        final long start,size;
        private final AssetFileDescriptor fd;
        private final FileInputStream input;
        private final FileChannel channel;
        Reader(Context c,String name)throws IOException{
            if(name.equals("gb.wlx")&&region(c)!=MapRegion.UK)throw new IOException("GB postcode index inactive");
            String version=revision(c,name);
            if(version.isEmpty()){
                fd=c.getAssets().openFd("offline/"+name);
                input=new FileInputStream(fd.getFileDescriptor());
                start=fd.getStartOffset();size=fd.getLength();
            }else{
                fd=null;input=c.openFileInput(version);start=0;size=input.getChannel().size();
            }
            channel=input.getChannel();
        }
        Reader(File file)throws IOException{
            fd=null;input=new FileInputStream(file);channel=input.getChannel();start=0;size=file.length();
        }
        byte[] read(long offset,int bytes)throws IOException{
            if(offset<0||bytes<0||bytes>4000000||offset>size-bytes)throw new EOFException();
            ByteBuffer b=ByteBuffer.allocate(bytes);
            while(b.hasRemaining()){
                int n=channel.read(b,start+offset+b.position());if(n<=0)throw new EOFException();
            }
            return b.array();
        }
        public void close()throws IOException{
            try{input.close();}finally{if(fd!=null)fd.close();}
        }
    }
    static int u16(byte[] d,int i){return (d[i]&255)|((d[i+1]&255)<<8);}
    static int word(byte[] d,int i){return u16(d,i)|(u16(d,i+2)<<16);}
    static int check(byte[] d){CRC32 crc=new CRC32();crc.update(d);return (int)crc.getValue();}
    static String ascii(byte[] d,int i,int n){return new String(d,i,n,StandardCharsets.US_ASCII);}
    static AutoPlaces.Place postcode(Context c,String input){
        String code=input.toUpperCase(Locale.UK).replace(" ","");
        if(!code.matches("[A-Z][A-Z0-9]{1,3}[0-9][A-Z]{2}"))return null;
        try(Reader r=new Reader(c,"gb.wlx")){return find(r,code);}catch(IOException invalid){return null;}
    }
    static AutoPlaces.Place find(Reader r,String code)throws IOException{
        byte[] h=r.read(0,20);
        int n=word(h,12);
        if(!ascii(h,0,8).equals("WLPOST01")||n<1||n>2500000)return null;
        int pages=(n+127)/128;
        byte[] index=r.read(20,pages*12);
        if(check(index)!=word(h,16)||r.size!=20L+index.length+16L*n)return null;
        int lo=0,hi=pages;
        while(lo<hi){
            int k=(lo+hi)/2;
            if(ascii(index,k*12,8).trim().compareTo(code)<=0)lo=k+1;else hi=k;
        }
        int i=Math.max(0,lo-1);
        byte[] rows=r.read(20L+index.length+2048L*i,Math.min(n-i*128,128)*16);
        if(check(rows)!=word(index,i*12+8))return null;
        for(int j=0;j<rows.length;j+=16)if(ascii(rows,j,8).trim().equals(code)){
            int x=word(rows,j+8),y=word(rows,j+12);
            if(x< -10000000||x>3000000||y<49000000||y>62000000)return null;
            return new AutoPlaces.Place(code.substring(0,code.length()-3)+" "+code.substring(code.length()-3)+" · postcode centre",y/1e6,x/1e6);
        }
        return null;
    }
    // The offline gazetteer includes AC-only, Tesla and access-restricted sites.
    // Only positive CCS records with no access warning enter route planning.
    static List<Stop> publicCcs(Reader r)throws IOException{
        ArrayList<Stop> out=new ArrayList<>();
        byte[] h=r.read(0,20);int count=word(h,12);
        MapRegion rgn=MapRegion.identify(ascii(h,0,8),'C');
        if(rgn==null||count<1||count>60000||r.size>20+56L*count)throw new IOException();
        byte[] a=r.read(20,(int)r.size-20);
        if(check(a)!=word(h,16))throw new IOException();
        int i=0;
        for(int n=0;n<count;n++){
            if(i+12>a.length)throw new IOException();
            int x=word(a,i),y=word(a,i+4),power=u16(a,i+8),flags=a[i+10]&255,len=a[i+11]&255;
            if(len<1||len>44||i+12+len>a.length||!rgn.contains(x,y)||power>1000||flags>7)throw new IOException();
            String label=ascii(a,i+12,len);i+=12+len;
            String lower=label.toLowerCase(Locale.ROOT);
            if((flags&5)!=1||lower.contains("tesla")||lower.contains("supercharger"))continue;
            Stop site=new Stop(new Point(x/1e6,y/1e6),label,power>0?power+" kW":"");
            out.add(site);
        }
        if(i!=a.length)throw new IOException();
        return out;
    }
    static InputStream ccs(Context c,InputStream original)throws IOException{
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        List<Point> seen=new ArrayList<>();
        try(BufferedReader b=new BufferedReader(new InputStreamReader(original,StandardCharsets.UTF_8))){
            String line;
            while((line=b.readLine())!=null){
                try{
                    JSONArray a=new JSONArray(line);
                    seen.add(new Point(a.getDouble(0),a.getDouble(1)));
                }catch(JSONException bad){continue;}
                out.write(line.getBytes(StandardCharsets.UTF_8));out.write('\n');
            }
        }
        try(Reader r=new Reader(c,"uk.wlc")){
            next:for(Stop s:publicCcs(r)){
                for(Point p:seen)if(Math.abs(s.lat-p.lat)<.002&&s.distance(p)<.08)continue next;
                JSONArray row=new JSONArray().put(s.lon).put(s.lat).put(s.name).put(s.power).put("").put(0).put(new JSONArray());
                out.write(row.toString().getBytes(StandardCharsets.UTF_8));out.write('\n');
                seen.add(s);
            }
        }catch(IOException|JSONException invalid){/* The bundled directory remains usable. */}
        return new ByteArrayInputStream(out.toByteArray());
    }
}
