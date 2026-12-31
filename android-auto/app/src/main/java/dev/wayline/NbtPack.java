package dev.wayline;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.*;
import java.util.zip.*;

/** Validate a complete release before replacing any car file. Stream a raw
 * pack or the members of a regional ZIP. Never extract paths or allocate a
 * map-sized byte array. The original provider must be readable a second time. */
final class NbtPack {
    interface Source { InputStream open()throws IOException; }
    interface Progress { void show(String file,long sent,long total); }
    private static final int MAX=512*1024*1024;
    private static int word(byte[] b,int at){
        return (b[at]&255)|((b[at+1]&255)<<8)|((b[at+2]&255)<<16)|(b[at+3]<<24);
    }
    private static void check(boolean ok)throws IOException{
        if(!ok)throw new Invalid();
    }
    static final class Invalid extends IOException {}
    static final class Part implements NbtProtocol.Content {
        final String name;
        final long size;
        final int date;
        final MapRegion region;
        private final byte[] hash;
        private final NbtPack owner;
        Part(String filename,long n,int day,MapRegion area,byte[] digest,NbtPack p){
            region=area;
            name=filename;size=n;date=day;hash=digest;owner=p;
        }
        public long length(){return size;}
        public byte[] digest(){return hash;}
        public void send(OutputStream out)throws IOException{owner.send(this,out);}
    }
    final List<Part> files=new ArrayList<>();
    MapRegion region(){return files.get(0).region;}
    Part find(String name){
        for(Part p:files)if(p.name.equals(name))return p;
        return null;
    }
    private boolean archive;
    private final byte[] buffer=new byte[65536];
    private final Source source;
    private final Progress progress;
    private BufferedInputStream input()throws IOException{
        InputStream in=source.open();
        if(in==null)throw new IOException();
        return new BufferedInputStream(in,buffer.length);
    }
    NbtPack(Source source,Progress progress)throws Exception{
        this.source=source;this.progress=progress;
        try(BufferedInputStream raw=input()){
            raw.mark(5);
            archive=raw.read()=='P'&&raw.read()=='K'&&raw.read()==3&&raw.read()==4;
            raw.reset();
            if(archive){
                try(ZipInputStream zip=new ZipInputStream(raw)){
                    ZipEntry item;
                    Set<String> seen=new HashSet<>();
                    int mapDate=0;
                    while((item=zip.getNextEntry())!=null){
                        String name=item.getName();
                        boolean gb=name.equals("gb.wlx");
                        check((gb||name.equals("uk.wlh")||name.equals("uk.wlv")||name.equals("uk.wlc"))&&seen.add(name)&&!item.isDirectory());
                        Part p=read(zip);
                        check(p.name.equals(name)&&(files.isEmpty()||p.region==region()));
                        if(!gb){
                            check(mapDate==0||mapDate==p.date);
                            mapDate=p.date;
                        }
                        files.add(p);
                    }
                    check(seen.contains("uk.wlv")&&seen.contains("uk.wlc"));
                }
            }else files.add(read(raw));
        }
    }
    private void block(DataInputStream in,int length,CRC32 crc)throws IOException{
        int left=length;
        crc.reset();
        while(left>0){
            int n=Math.min(left,buffer.length);
            in.readFully(buffer,0,n);crc.update(buffer,0,n);left-=n;
        }
    }
    // Eight ASCII bytes, zero padded. The unsigned lexical order matches
    // positive longs, so each page can be verified without allocating Strings.
    private static long postalKey(byte[] data,int pos)throws IOException{
        long key=0;
        int n=0;
        for(int i=0;i<8;i++){
            int c=data[pos+i]&255;
            if(c!=0){
                check(i==n&&((c>=65&&c<=90)||(c>=48&&c<=57)));
                n++;
            }
            key=(key<<8)|c;
        }
        check(n>=5&&n<=7&&data[pos]>=65&&data[pos+n-3]<65&&data[pos+n-2]>=65&&data[pos+n-1]>=65);
        return key;
    }
    private Part read(InputStream raw)throws Exception{
        MessageDigest digest=MessageDigest.getInstance("SHA-256");
        DataInputStream in=new DataInputStream(new DigestInputStream(raw,digest));
        byte[] header=new byte[64];in.readFully(header,0,20);
        String magic=new String(header,0,8,StandardCharsets.US_ASCII);
        int date=word(header,8),count=word(header,12),checksum=word(header,16);
        check(MapRegion.validDate(date)&&count>0);
        CRC32 crc=new CRC32();
        String name;long total;
        MapRegion region;
        if((region=MapRegion.identify(magic,'R'))!=null){
            // The graph is an independent, optional native file. It is not
            // part of the Android Auto drawing pack. Validate in bounded RAM.
            name="uk.wlg";
            check(!archive&&checksum>0);
            in.readFully(header,20,44);
            crc.update(header,0,60);
            int arcs=word(header,20),rows=word(header,24),shapes=word(header,28),
                names=word(header,32),index=word(header,36),size=word(header,40);
            check((int)crc.getValue()==word(header,60)&&arcs>=0&&8L*count+12L*arcs==rows&&
                  rows<shapes&&shapes<names&&names<index&&index<size&&size<=1024*1024*1024&&
                  (index-names)%8==0&&index-names>=16&&(size-index)%4==0);
            int pages=(size+8191)/8192;
            total=64L+8196L*pages;
            check(total<=1024L*1024*1024);
            for(int p=0;p<pages;p++){
                in.readFully(buffer,0,8196);
                crc.reset();crc.update(buffer,0,8192);
                check((int)crc.getValue()==word(buffer,8192));
                if((p&1023)==0||p+1==pages)progress.show(name,64L+8196L*(p+1),total);
            }
            check(in.read()==-1);
        }else if((region=MapRegion.identify(magic,'H'))!=null){
            name="uk.wlh";
            check(count<=120000);in.readFully(header,20,4);
            int size=word(header,20);
            check(size<=256*1024*1024&&size>=1048+count*16);
            in.readFully(buffer,0,1024);
            String notice=new String(buffer,0,1024,StandardCharsets.UTF_8);
            check(notice.contains("Copernicus WorldDEM")&&notice.contains("do not incur any liability"));
            byte[] index=new byte[16*count];
            in.readFully(index);crc.update(index);
            check((int)crc.getValue()==checksum);
            int end=1048+index.length,previous=-1;
            for(int pos=0;pos<index.length;pos+=16){
                int key=word(index,pos),offset=word(index,pos+4),bytes=word(index,pos+8);
                check(key>previous&&key<7200*3600&&offset==end&&bytes>=184&&bytes<=7204&&bytes<=size-end);
                int x=(key%7200-3600)*50000,y=(1800-key/7200)*50000;
                check(region.contains(x,y)&&region.contains(x+50000,y-50000));
                block(in,bytes,crc);
                int width=buffer[0]&255,format=buffer[1]&255;
                check((int)crc.getValue()==word(index,pos+12)&&width>=3&&width<=60&&
                        (format==1||format==2)&&bytes==4+60*width*format);
                end+=bytes;previous=key;
                if((pos&8191)==0)progress.show(name,end,size);
            }
            check(end==size&&in.read()==-1);total=end;
        }else if((region=MapRegion.identify(magic,'V'))!=null){
            name="uk.wlv";
            check(count<=100000);in.readFully(header,20,4);
            int size=word(header,20);
            check(size<=MAX&&size>=24+count*16);
            byte[] index=new byte[16*count];
            in.readFully(index);crc.update(index);
            check((int)crc.getValue()==checksum);
            int end=24+index.length,previous=-1;
            for(int pos=0;pos<index.length;pos+=16){
                int key=word(index,pos),offset=word(index,pos+4),bytes=word(index,pos+8);
                check(region.key(key)&&key>previous&&
                     offset==end&&bytes>=8&&bytes<=1048576&&bytes<=size-end);
                block(in,bytes,crc);
                check((int)crc.getValue()==word(index,pos+12));
                end+=bytes;previous=key;
                if((pos&8191)==0)progress.show(name,end,size);
            }
            check(end==size&&in.read()==-1);total=end;
        }else if((region=MapRegion.identify(magic,'X'))!=null){
            name="gb.wlx";
            check(count<=2500000);
            byte[] index=new byte[((count+127)/128)*12];
            in.readFully(index);crc.update(index);
            check((int)crc.getValue()==checksum);
            total=20+index.length+16L*count;
            long previous=0;
            for(int pos=0,first=0;pos<index.length;pos+=12,first+=128){
                int bytes=16*Math.min(count-first,128);
                in.readFully(buffer,0,bytes);
                crc.reset();crc.update(buffer,0,bytes);
                check((int)crc.getValue()==word(index,pos+8)&&postalKey(index,pos)==postalKey(buffer,0));
                for(int i=0;i<bytes;i+=16){
                    long key=postalKey(buffer,i);
                    int lon=word(buffer,i+8),lat=word(buffer,i+12);
                    check(key>previous&&lon>=-10000000&&lon<=3000000&&lat>=49000000&&lat<=62000000);
                    previous=key;
                }
                if((first&32767)==0)progress.show(name,total-16L*(count-first)+bytes,total);
            }
            check(in.read()==-1);
        }else{
            region=MapRegion.identify(magic,'C');
            check(region!=null&&count<=60000);
            name="uk.wlc";
            byte[] row=new byte[56];total=20;
            for(int i=0;i<count;i++){
                in.readFully(row,0,12);
                int lon=word(row,0),lat=word(row,4),kw=(row[8]&255)+256*(row[9]&255),len=row[11]&255;
                check(region.contains(lon,lat)&&kw<=1000&&
                    (row[10]&255)<=7&&len>=1&&len<=44);
                in.readFully(row,12,len);
                for(int j=12;j<len+12;j++)check(row[j]>=32&&row[j]<=126);
                crc.update(row,0,12+len);total+=12+len;
            }
            check((int)crc.getValue()==checksum&&in.read()==-1);
        }
        return new Part(name,total,date,region,digest.digest(),this);
    }
    private void transfer(InputStream in,Part part,OutputStream out)throws IOException{
        long sent=0,last=-1;
        for(int n;(n=in.read(buffer))!=-1;){
            if(sent+n>part.size)throw new Invalid();
            if(out!=null)out.write(buffer,0,n);
            sent+=n;
            long percent=sent*100/part.size;
            if(out!=null&&last!=percent){progress.show(part.name,sent,part.size);last=percent;}
        }
        check(sent==part.size);
    }
    private void send(Part part,OutputStream out)throws IOException{
        try(BufferedInputStream raw=input()){
            if(!archive){transfer(raw,part,out);return;}
            try(ZipInputStream zip=new ZipInputStream(raw)){
                for(Part entry:files){
                    ZipEntry item=zip.getNextEntry();
                    check(item!=null&&entry.name.equals(item.getName()));
                    transfer(zip,entry,part==entry?out:null);
                    if(part==entry)return;
                }
                throw new Invalid();
            }
        }
    }
}
