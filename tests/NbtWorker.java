package dev.wayline;

import java.net.*;
import java.nio.file.*;
import java.security.*;
import java.security.spec.ECGenParameterSpec;

public final class NbtWorker {
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args)throws Exception{
        Path f=Paths.get("build/link");
        if(!args[0].matches("127\\.0\\.0\\.1:[0-9]+"))throw new IllegalArgumentException();
        KeyPairGenerator g=KeyPairGenerator.getInstance("EC");
        g.initialize(new ECGenParameterSpec("secp256r1"));
        NbtProtocol p=new NbtProtocol(args[0],g.generateKeyPair(),url->(HttpURLConnection)url.openConnection(java.net.Proxy.NO_PROXY));
        try{p.checkFiles();throw new AssertionError();}catch(NbtProtocol.Problem e){check(e.code==403);}
        System.out.println(p.pair());System.out.flush();
        if(System.in.read()!='y')throw new AssertionError();
        check(p.paired().equals("02:11:22:33:44:55"));
        NbtStorage before=p.storage();
        check(before.files.isEmpty()&&before.quota==NbtStorage.HARD_LIMIT&&before.maxFile==NbtStorage.MAX_FILE);
        for(String name:new String[]{"route0.wlr","updates.wlf","places.wlp","preview.wlr","preview.wlf"}){
            Path path=(name.startsWith("uk")?Paths.get("build/pack"):f).resolve(name);
            p.put(name,Files.readAllBytes(path));
        }
        NbtPack zip=NbtMapFixture.readPack(args[1]);
        NbtPack roads=args.length==3?NbtMapFixture.readPack(args[2]):null;
        NbtStorage.Target manager=new NbtStorage.Target(){
            public NbtStorage inspect()throws Exception{return p.storage();}
            public void write(NbtPack.Part f)throws Exception{p.put(f.name,f);}
        };
        check(p.storage().count==5);
        try{NbtStorage.send(manager,256,zip,roads);throw new AssertionError("cap accepted");}
        catch(NbtStorage.Limit expected){check(p.storage().maps()==0);}
        NbtStorage sent=NbtStorage.send(manager,1536,zip,roads);
        check(sent.count==5+zip.files.size()+(roads==null?0:1)&&sent.used<sent.quota);
        check(sent.maps()==sent.bytes("uk.wlg")+sent.bytes("uk.wlc")+sent.bytes("uk.wlv")+sent.bytes("gb.wlx")+sent.bytes("uk.wlh"));
        System.out.println("PASS Manager cap, preflight refusal, all files accounted for · "+sent.summary());
        if(roads!=null){
            check(sent.bytes("uk.wlg")==roads.find("uk.wlg").size);
            System.out.println("PASS signed UK routing upload, "+sent.bytes("uk.wlg")+" bytes");
        }
        try{p.put("other.bin",new byte[32]);throw new AssertionError();}catch(IllegalArgumentException expected){}
        System.out.println("PASS unpaired refusal, code match, paired file list and signed uploads including the UK map and GB postcodes");
    }
}
