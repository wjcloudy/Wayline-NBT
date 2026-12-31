package dev.wayline;

import java.io.*;
import java.math.BigInteger;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.security.interfaces.ECPublicKey;
import java.util.Locale;

/** NBT Manager protocol 1. Keys are per pairing and stay in Android Keystore.
 * Only the pairing handshake, Wayline files and Wayline events are used here.
 * Manager authenticates writes. The car WLAN carries the body in cleartext. */
final class NbtProtocol {
    interface Link { HttpURLConnection open(URL url)throws IOException; }
    interface Content {
        long length();
        byte[] digest();
        void send(OutputStream out)throws IOException;
    }
    static final class Problem extends IOException {
        final int code;
        Problem(int code){super("Manager response "+code);this.code=code;}
    }
    private static final char[] HEX="0123456789abcdef".toCharArray();
    private final String host,publicHex,keyId;
    private final KeyPair keys;
    private final Link link;
    private String nonce;
    static String hex(byte[] data){
        char[] out=new char[data.length*2];
        for(int i=0;i<data.length;i++){
            out[2*i]=HEX[(data[i]&255)>>>4];out[2*i+1]=HEX[data[i]&15];
        }
        return new String(out);
    }
    private static byte[] point(BigInteger v){
        byte[] b=v.toByteArray(),out=new byte[32];int n=Math.min(32,b.length);
        System.arraycopy(b,b.length-n,out,32-n,n);return out;
    }
    private static byte[] ascii(String s){return s.getBytes(StandardCharsets.US_ASCII);}
    static byte[] sha(byte[] data)throws GeneralSecurityException{
        return MessageDigest.getInstance("SHA-256").digest(data);
    }
    NbtProtocol(String host,KeyPair pair,Link conn)throws GeneralSecurityException{
        if(!host.matches("(?:[0-9]{1,3}\\.){3}[0-9]{1,3}:[0-9]{1,5}"))throw new IllegalArgumentException();
        this.host=host;keys=pair;link=conn;
        ECPublicKey pub=(ECPublicKey)pair.getPublic();
        if(pub.getParams().getCurve().getField().getFieldSize()!=256)throw new InvalidKeyException();
        byte[] raw=new byte[65];raw[0]=4;
        System.arraycopy(point(pub.getW().getAffineX()),0,raw,1,32);
        System.arraycopy(point(pub.getW().getAffineY()),0,raw,33,32);
        publicHex=hex(raw);keyId=hex(sha(raw));
    }
    private static Content content(byte[] bytes)throws GeneralSecurityException{
        byte[] hash=sha(bytes);
        return new Content(){
            public long length(){return bytes.length;}
            public byte[] digest(){return hash;}
            public void send(OutputStream out)throws IOException{out.write(bytes);}
        };
    }
    private String request(String path,Content data,boolean signed,int expect)throws Exception{
        boolean binary=path.equals("/v1/files/data");
        String method=data==null?"GET":"POST";
        long len=data==null?0:data.length();
        if(signed&&nonce==null)challenge();
        String use=nonce;nonce=null; // A failed request never reuses a challenge.
        HttpURLConnection c=link.open(new URL("http://"+host+path));
        try{
            c.setInstanceFollowRedirects(false);
            c.setConnectTimeout(3500);c.setReadTimeout(len>1048576?60000:6000);
            c.setRequestMethod(method);c.setUseCaches(false);
            c.setRequestProperty("Connection","close");c.setRequestProperty("Accept-Encoding","identity");
            if(signed){
                String hash=hex(data==null?sha(new byte[0]):data.digest());
                String message="NBT-REQ-1\n"+method+"\n"+path+"\n"+host+"\n"+use+"\n"+len+"\n"+hash+"\n";
                Signature signer=Signature.getInstance("SHA256withECDSA");
                signer.initSign(keys.getPrivate());signer.update(ascii(message));
                c.setRequestProperty("X-NBT-Key",keyId);
                c.setRequestProperty("X-NBT-Nonce",use);
                c.setRequestProperty("X-NBT-Signature",hex(signer.sign()));
            }
            if(data!=null){
                c.setDoOutput(true);c.setFixedLengthStreamingMode(len);
                c.setRequestProperty("Content-Type",binary?"application/octet-stream":"text/plain");
                try(OutputStream out=c.getOutputStream()){data.send(out);}
            }
            int code=c.getResponseCode();
            if(code!=expect)throw new Problem(code);
            String next=c.getHeaderField("X-NBT-Nonce");
            if(next!=null&&next.matches("[0-9a-f]{64}"))nonce=next;
            try(InputStream in=c.getInputStream()){
                byte[] buf=new byte[1024];
                ByteArrayOutputStream body=new ByteArrayOutputStream();
                for(int n;(n=in.read(buf))!=-1;){
                    if(body.size()+n>8192)throw new Problem(-1);
                    body.write(buf,0,n);
                }
                return new String(body.toByteArray(),StandardCharsets.UTF_8);
            }
        }finally{c.disconnect();}
    }
    private void challenge()throws Exception{
        if(!request("/v1/nonce",null,false,200).equals("NBT-REQ-1\n")||nonce==null)throw new Problem(-1);
    }
    private static void confirm(String result)throws IOException{
        if(!"OK\n".equals(result))throw new Problem(-1);
    }
    String pair()throws Exception{
        challenge();
        String input=nonce+publicHex;
        byte[] material=new byte[input.length()/2];
        for(int i=0;i<material.length;i++)material[i]=(byte)Integer.parseInt(input.substring(i*2,i*2+2),16);
        byte[] hash=sha(material);
        long value=0;
        for(int i=0;i<4;i++)value=value*256+(hash[i]&255);
        String pin=String.format(Locale.ROOT,"%06d",value%1000000);
        String reply=request("/v1/pair",content(ascii("NBTPAIR1\nname=Wayline Auto\nkey="+publicHex+"\n")),true,202);
        if(!reply.equals("PAIR\tpending\t"+pin+"\n"))throw new Problem(-2);
        return pin;
    }
    String paired()throws Exception{
        String s=request("/v1/status",null,true,200);
        if(s.startsWith("STATUS\twaiting\t"))return null;
        String[] parts=s.split("\n");
        if(parts.length!=2||!parts[0].equals("STATUS\tpaired\tPhone paired"))throw new Problem(-2);
        String[] car=parts[1].split("\t");
        if(car.length!=3||!car[0].equals("CAR")||!car[2].equals(host)||
           !car[1].matches("(?:[0-9a-f]{2}:){5}[0-9a-f]{2}"))throw new Problem(-2);
        return car[1];
    }
    NbtStorage storage()throws Exception{
        return NbtStorage.read(after->request("/v1/files/list",content(ascii("wayline\t"+after+"\n")),true,200));
    }
    void checkFiles()throws Exception{storage();}
    void removeMap(String name)throws Exception{
        if(!NbtStorage.mapFile(name))throw new IllegalArgumentException();
        confirm(request("/v1/files/remove",content(ascii("wayline\t"+name+"\n")),true,200));
    }
    void put(String name,byte[] data)throws Exception{put(name,content(data));}
    void put(String name,Content data)throws Exception{
        if(!name.matches("(?:route[0-2]|preview)\\.wlr|(?:updates|preview)\\.wlf|uk\\.wl[vcgh]|gb\\.wlx|places\\.wlp")||data.length()<20||
           data.length()>(name.equals("uk.wlg")?1024L:512L)*1024*1024||data.digest().length!=32)throw new IllegalArgumentException();
        String header="wayline\t"+name+"\t"+data.length()+"\t"+hex(data.digest())+"\n";
        confirm(request("/v1/files/put",content(ascii(header)),true,200));
        confirm(request("/v1/files/data",data,true,200));
    }
    String page()throws Exception{
        return request("/v1/companion",content(ascii("wayline\n")),true,200);
    }
    void controlEvent(String value)throws Exception{
        // Match NbtRequest.event and Receipt in src/handset.hpp. Modes 4–6
        // advertise navigation without music or with incident reports.
        if(value==null||!value.matches("[0-9a-f]{16}[0-5][0-6]"))throw new IllegalArgumentException();
        confirm(request("/v1/companion/event",content(ascii("wayline\tdesk\t"+value+"\n")),true,200));
    }
    void musicEvent(String id,String value)throws Exception{
        if(id==null||!id.matches("ym[stua][0-9a-f]{8}")||value==null||
           !value.matches("[ -~]{0,24}")||value.indexOf(',')>=0||
           (id.charAt(2)=='s'&&!value.matches("[0-9a-f]{8}[0-4][0-9a-f]{12}")))
            throw new IllegalArgumentException();
        confirm(request("/v1/companion/event",content(ascii("wayline\t"+id+"\t"+value+"\n")),true,200));
    }
    void progress(String value)throws Exception{
        if(!value.matches("[0-9a-f]{22}(?:[0-9a-f]{2})?"))throw new IllegalArgumentException();
        confirm(request("/v1/companion/event",content(ascii("wayline\tprogress\t"+value+"\n")),true,200));
    }
}
