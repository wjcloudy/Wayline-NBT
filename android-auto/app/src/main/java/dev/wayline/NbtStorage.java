package dev.wayline;

import java.io.IOException;
import java.util.*;

/** Models the exact Manager file admission sequence. The reported "free"
 * already excludes the worker's disk reserve. Replacement temporarily needs
 * all incoming bytes on disk, but only the difference counts towards quota. */
final class NbtStorage {
    static final long MIB=1024L*1024, HARD_LIMIT=1536*MIB, MAX_FILE=1024*MIB;
    static final int[] CAPS={256,512,1024,1536};
    static final String[] MAPS={"uk.wlg","uk.wlc","uk.wlh","gb.wlx","uk.wlv"};
    static boolean mapFile(String key){return Arrays.asList(MAPS).contains(key);}
    static String format(long size){
        if(size>=1024*MIB)return String.format(Locale.UK,"%.2f GiB",size/(1024.*MIB));
        if(size>0&&size<MIB)return "<1 MiB";
        return String.format(Locale.UK,"%.0f MiB",size/(double)MIB);
    }
    static final class Limit extends IOException {Limit(String message){super(message);}}
    interface Pages {String next(String after)throws Exception;}
    final Map<String,Long> files=new LinkedHashMap<>();
    final Set<String> extensions=new HashSet<>();
    long used,quota,maxFile,room;
    int count;
    private NbtStorage(){}
    private static long number(String raw,long max)throws IOException{
        if(raw.matches("0|[1-9][0-9]{0,17}")){
            long n=Long.parseLong(raw);
            if(n<=max)return n;
        }
        throw new IOException("Invalid storage size");
    }
    static NbtStorage read(Pages pages)throws Exception{
        NbtStorage s=new NbtStorage();
        String after="";
        long listed=0;
        for(int page=0;page<512;page++){
            String data=pages.next(after);
            if(data==null||data.length()>8192||!data.endsWith("\n"))throw new IOException("Incomplete file list");
            String[] rows=data.split("\n");
            if(rows.length<1||rows.length>21)throw new IOException("Invalid file page");
            String[] h=rows[0].split("\t",-1);
            if(h.length!=8||!h[0].equals("FILES")||!h[6].matches("[01]")||
               !h[7].matches("[a-z0-9]{1,8}(,[a-z0-9]{1,8}){0,15}"))throw new IOException("Invalid Manager file policy");
            int count=(int)number(h[1],512);
            long used=number(h[2],65536*MIB),quota=number(h[3],65536*MIB);
            long largest=number(h[4],4096*MIB),room=number(h[5],Long.MAX_VALUE);
            Set<String> ext=new HashSet<>(Arrays.asList(h[7].split(",")));
            if(quota<largest||largest==0||!ext.contains("wlr"))throw new NbtProtocol.Problem(-3);
            if(page==0){
                s.count=count;s.used=used;s.quota=quota;s.maxFile=largest;s.room=room;
                s.extensions.addAll(ext);
            }else if(s.count!=count||s.used!=used||s.quota!=quota||s.maxFile!=largest||!s.extensions.equals(ext))
                throw new IOException("File listing changed");
            s.room=Math.min(s.room,room);
            for(int j=1;j<rows.length;j++){
                String[] f=rows[j].split("\t",-1);
                if(f.length!=2||f[0].isEmpty()||f[0].length()>96||f[0].matches(".*[\\p{Cntrl}/\\\\].*"))
                    throw new IOException("Bad file entry");
                long size=number(f[1],65536*MIB);
                if(s.files.put(f[0],size)!=null)throw new IOException("Repeated file");
                listed+=size;after=f[0];
            }
            if(h[6].equals("0")){
                if(listed!=s.used||s.files.size()!=count)throw new IOException("File listing incomplete");
                return s;
            }
            if(rows.length<2||s.files.size()>=count)break;
        }
        throw new IOException("Incomplete file page");
    }
    long bytes(String file){Long n=files.get(file);return n==null?0:n;}
    long maps(){long size=0;for(String f:MAPS)size+=bytes(f);return size;}
    String summary(){
        return "Wayline files "+format(used)+" of "+format(quota)+" · "+format(room)+" available on iDrive\n"+
                "Map files "+format(maps())+" · Offline roads "+format(bytes("uk.wlg"));
    }
    // Plan the entire group before sending anything. Manager commits one
    // replacement at a time. Recheck the remainder after every successful PUT.
    interface Target {
        NbtStorage inspect()throws Exception;
        void write(NbtPack.Part part)throws Exception;
    }
    static NbtStorage send(Target target,int capMiB,NbtPack... packs)throws Exception{
        Map<String,NbtPack.Part> files=new LinkedHashMap<>();
        Map<String,Long> sizes=new LinkedHashMap<>();
        for(NbtPack p:packs)if(p!=null)for(NbtPack.Part f:p.files){
            if(files.put(f.name,f)!=null)throw new Limit("Repeated file in update.");
            sizes.put(f.name,f.size);
        }
        NbtStorage state=target.inspect();
        while(!sizes.isEmpty()){
            String name=state.plan(sizes,capMiB).order.get(0);
            target.write(files.get(name));
            state=target.inspect();
            if(state.bytes(name)!=sizes.remove(name))throw new Limit("Check "+name+" in Manager. Retry this map to finish.");
        }
        return state;
    }
    static final class Plan {
        final long after,staging;
        final List<String> order;
        Plan(long after,long staging,List<String> order){this.after=after;this.staging=staging;this.order=order;}
    }
    private long staging(Map<String,Long> incoming,List<String> order){
        long change=0,peak=0;
        for(String name:order){
            long size=incoming.get(name);
            peak=Math.max(peak,change+size);
            change+=size-bytes(name);
        }
        return peak;
    }
    Plan plan(Map<String,Long> incoming,int capMiB)throws Limit{
        long budget=Math.min(quota,Math.min(HARD_LIMIT,capMiB*MIB));
        long usedAfter=used;
        int total=count;
        List<String> order=new ArrayList<>(incoming.keySet());
        for(String name:order){
            long n=incoming.get(name);
            if(name.equals("uk.wlh")&&!extensions.contains("wlh"))
                throw new Limit("Update Wayline on iDrive to 0.5.13 or later for maps with elevation.");
            if(!mapFile(name)||!extensions.contains(name.substring(3)))
                throw new Limit("This iDrive build does not accept "+name+". Check Wayline and Files permissions.");
            if(n<=0||n>Math.min(maxFile,MAX_FILE))throw new Limit(name+" exceeds the iDrive file limit.");
            if(!files.containsKey(name)&&++total>512)throw new Limit("Too many files in Manager.");
            usedAfter+=n-bytes(name);
        }
        if(usedAfter>budget)throw new Limit("Wayline would use "+format(usedAfter)+" of "+format(budget)+
                ". Raise the cap or leave offline roads off. Existing files are kept.");
        // A replacement needs the entire new file before the old one is freed.
        // For shrinking files stage the smallest first. For growing files
        // release the largest old copy first. This minimises the disk peak.
        order.sort((a,b)->{
            boolean shrinkA=incoming.get(a)<=bytes(a),shrinkB=incoming.get(b)<=bytes(b);
            if(shrinkA!=shrinkB)return shrinkA?-1:1;
            return shrinkA?Long.compare(incoming.get(a),incoming.get(b)):Long.compare(bytes(b),bytes(a));
        });
        long peak=staging(incoming,order);
        if(peak>room)throw new Limit("Update needs "+format(peak)+" temporary space. iDrive has "+format(room)+
                " available. Free space in Manager or choose a smaller pack.");
        // The WLV switches the visible area. Prefer it last, including after
        // the separate WLG, whenever the temporary space and quota allow it.
        if(order.contains("uk.wlv")&&!order.get(order.size()-1).equals("uk.wlv")&&
                usedAfter-incoming.get("uk.wlv")+bytes("uk.wlv")<=Math.max(used,budget)){
            List<String> last=new ArrayList<>(order);
            last.remove("uk.wlv");last.add("uk.wlv");
            long needed=staging(incoming,last);
            if(needed<=room)return new Plan(usedAfter,needed,last);
        }
        return new Plan(usedAfter,peak,order);
    }
}
