package dev.wayline;

import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;
import java.security.*;

/** Real full-size UK files, a low heap cap, bad data and provider changes. */
public final class NbtMapFixture {
    static void check(boolean yes){if(!yes)throw new AssertionError();}
    static final NbtPack.Progress quiet=(filename,done,total)->check(done>0&&done<=total);
    static final OutputStream discard=new OutputStream(){
        public void write(int x){}
        public void write(byte[] bytes,int start,int length){}
    };
    static void refused(byte[] bad)throws Exception{
        try{new NbtPack(()->new ByteArrayInputStream(bad),quiet);throw new AssertionError();}
        catch(IOException expected){}
    }
    static byte[] fakeZip(String name,byte[] data)throws IOException{
        ByteArrayOutputStream bytes=new ByteArrayOutputStream();
        try(ZipOutputStream z=new ZipOutputStream(bytes)){
            z.putNextEntry(new ZipEntry(name));z.write(data);z.closeEntry();
        }
        return bytes.toByteArray();
    }
    static NbtPack readPack(String name)throws Exception{
        return new NbtPack(()->Files.newInputStream(Paths.get(name)),quiet);
    }
    public static void main(String[] args)throws Exception{
        byte[] graph=Files.readAllBytes(Paths.get("tests/road-fixture/uk.wlg"));
        check(new NbtPack(()->new ByteArrayInputStream(graph),quiet).files.get(0).name.equals("uk.wlg"));
        for(int at:new int[]{0,8,32,62,65,graph.length-1}){
            graph[at]^=1;refused(graph);graph[at]^=1;
        }
        refused(Arrays.copyOf(graph,graph.length-1));refused(Arrays.copyOf(graph,graph.length+1));
        refused(fakeZip("uk.wlg",graph));
        System.out.println("PASS road file, damaged headers and pages, short file, extra tail and unexpected graph in ZIP");
        NbtPack zip=readPack(args[0]);
        check(zip.files.size()==(zip.find("uk.wlh")==null?3:4));
        for(NbtPack.Part part:zip.files){
            NbtPack.Part raw=readPack("build/pack/"+part.name).files.get(0);
            check(raw.size==part.size&&raw.date==part.date&&Arrays.equals(raw.digest(),part.digest()));
            MessageDigest out=MessageDigest.getInstance("SHA-256");
            part.send(new DigestOutputStream(discard,out));
            check(Arrays.equals(out.digest(),raw.digest()));
            System.out.println("PASS Android ZIP and raw "+part.name+" "+part.size+" bytes, streaming SHA-256");
        }
        byte[] good=Files.readAllBytes(Paths.get("build/pack/uk.wlc"));
        refused(Arrays.copyOf(good,19));refused(Arrays.copyOf(good,good.length-1));
        refused(Arrays.copyOf(good,good.length+1));refused(fakeZip("../uk.wlc",good));
        refused(fakeZip("uk.wlv",good));refused(fakeZip("uk.wlc",good));
        byte[] broken=good.clone();broken[broken.length-7]^=1;refused(broken);
        byte[] prefix=new byte[16384];
        try(DataInputStream in=new DataInputStream(Files.newInputStream(Paths.get("build/pack/uk.wlv")))){
            in.readFully(prefix);
        }
        refused(prefix);prefix[13]=(byte)255;prefix[15]=(byte)255;refused(prefix);
        // Reject an internally corrupt postal page even when the enclosing ZIP
        // is intact. Use a tiny synthetic page to keep this under the heap cap.
        byte[] post=new byte[48];
        java.nio.ByteBuffer head=java.nio.ByteBuffer.wrap(post).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        head.put("WLPOST01".getBytes("US-ASCII")).putInt(20261019).putInt(1).putInt(0);
        head.put("OX11AB".getBytes("US-ASCII")).position(32);
        head.put("OX11AB".getBytes("US-ASCII")).position(40);
        head.putInt(-1258836).putInt(51751023);
        CRC32 sum=new CRC32();sum.update(post,32,16);head.putInt(28,(int)sum.getValue());
        sum.reset();sum.update(post,20,12);head.putInt(16,(int)sum.getValue());
        check(new NbtPack(()->new ByteArrayInputStream(post),quiet).files.get(0).name.equals("gb.wlx"));
        post[47]^=1;refused(post);post[47]^=1;post[22]^=2;refused(post);
        final int[] reads={0};
        NbtPack replaced=new NbtPack(()->new ByteArrayInputStream(++reads[0]==1?good:prefix),quiet);
        try{replaced.files.get(0).send(discard);throw new AssertionError();}catch(IOException expected){}
        System.out.println("PASS shortened pack, flipped CRC, surplus data, unsafe or inconsistent ZIP members, changed provider");
    }
}
