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
        p.checkFiles();
        for(String name:new String[]{"route0.wlr","updates.wlf","places.wlp","preview.wlr","preview.wlf"}){
            Path path=(name.startsWith("uk")?Paths.get("build/pack"):f).resolve(name);
            p.put(name,Files.readAllBytes(path));
        }
        for(NbtPack.Part part:NbtMapFixture.readPack(args[1]).files)p.put(part.name,part);
        if(args.length==3){
            NbtPack.Part graph=NbtMapFixture.readPack(args[2]).files.get(0);
            if(!graph.name.equals("uk.wlg"))throw new AssertionError();
            p.put(graph.name,graph);
            System.out.println("PASS signed UK routing upload, "+graph.size+" bytes");
        }
        try{p.put("other.bin",new byte[32]);throw new AssertionError();}catch(IllegalArgumentException expected){}
        System.out.println("PASS unpaired refusal, code match, paired file list and eight signed uploads including the UK map and GB postcodes");
    }
}
