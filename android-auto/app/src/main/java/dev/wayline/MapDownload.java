package dev.wayline;

import java.io.*;
import java.net.*;
import java.security.MessageDigest;
import javax.net.ssl.HttpsURLConnection;

/** Bounded private staging. Interrupted downloads never replace a complete file.
 * A completed download is re-hashed before it can be installed or resent. */
final class MapDownload {
    static final String API="https://api.github.com/repos/wjcloudy/Wayline-NBT/";
    static final class Access extends IOException {}
    static final class Integrity extends IOException {}
    interface Fetch {
        InputStream open(String endpoint,String accept)throws IOException;
    }
    static boolean permitted(URL url){
        String host=url.getHost();
        return "https".equals(url.getProtocol())&&url.getUserInfo()==null&&url.getPort()==-1&&
            ("release-assets.githubusercontent.com".equals(host)||"objects.githubusercontent.com".equals(host)
             ||"raw.githubusercontent.com".equals(host)||"github-releases.githubusercontent.com".equals(host));
    }
    static final class GitHub implements Fetch {
        private final String token;
        GitHub(String value){token=value;}
        public InputStream open(String endpoint,String accept)throws IOException{
            if(!endpoint.matches("releases/assets/[1-9][0-9]*|contents/maps/catalogue[.]txt[?]ref=main"))
                throw new IOException("Unexpected map endpoint");
            URL url=new URL(API+endpoint);
            for(int hop=0;hop<4;hop++){
                if(hop!=0&&!permitted(url))throw new IOException("Unexpected asset redirect");
                HttpsURLConnection c=(HttpsURLConnection)url.openConnection();
                c.setUseCaches(false);
                c.setInstanceFollowRedirects(false);
                c.setRequestProperty("Accept",accept);
                c.setRequestProperty("Accept-Encoding","identity");
                c.setRequestProperty("User-Agent","Wayline-offline-maps/1");
                c.setConnectTimeout(15000);c.setReadTimeout(45000);
                // Never forward a credential to release storage or a signed URL.
                if(hop==0&&!token.isEmpty())c.setRequestProperty("Authorization","Bearer "+token);
                boolean close=true;
                try{
                    int status=c.getResponseCode();
                    if(status==200){
                        InputStream stream=c.getInputStream();close=false;
                        return new FilterInputStream(stream){
                            @Override public void close()throws IOException{
                                try{super.close();}finally{c.disconnect();}
                            }
                        };
                    }
                    if(status==401||status==403||status==404)throw new Access();
                    if(status!=301&&status!=302&&status!=303&&status!=307&&status!=308)
                        throw new IOException("Map server unavailable");
                    String next=c.getHeaderField("Location");
                    if(next==null)throw new IOException("Missing asset");
                    url=new URL(next);
                }finally{if(close)c.disconnect();}
            }
            throw new IOException("Too many redirects");
        }
    }
    static String catalogue(Fetch source)throws IOException{
        return MapCatalogue.small(source.open("contents/maps/catalogue.txt?ref=main","application/vnd.github.raw+json"));
    }
    static File target(File dir,MapCatalogue.Asset a){return new File(dir,a.sha+".verified");}
    static boolean present(File dir,MapCatalogue.Asset a){
        File file=target(dir,a);return file.isFile()&&file.length()==a.size;
    }
    static String hex(byte[] bytes){
        String digits="0123456789abcdef";
        StringBuilder out=new StringBuilder(bytes.length*2);
        for(byte b:bytes)out.append(digits.charAt(b>>4&15)).append(digits.charAt(b&15));
        return out.toString();
    }
    static File fetch(Fetch source,File dir,MapCatalogue.Asset item,String title,NbtPack.Progress progress)throws Exception{
        File stored=target(dir,item);
        boolean cached=present(dir,item);
        File partial=new File(dir,item.sha+".part");
        File file=cached?stored:partial;
        MessageDigest digest=MessageDigest.getInstance("SHA-256");
        long total=0,last=-1;
        String action=(cached?"Checking ":"Downloading ")+title;
        try{
            try(InputStream in=new BufferedInputStream(cached?new FileInputStream(stored):
                    source.open("releases/assets/"+item.id,"application/octet-stream"),65536);
                FileOutputStream out=cached?null:new FileOutputStream(partial)){
                byte[] b=new byte[65536];
                for(int n;(n=in.read(b))!=-1;){
                    total+=n;
                    if(total>item.size)throw new Integrity();
                    digest.update(b,0,n);
                    if(out!=null)out.write(b,0,n);
                    long pct=100*total/item.size;
                    if(pct!=last){progress.show(action,total,item.size);last=pct;}
                }
                if(out!=null)out.getFD().sync();
            }
            if(total!=item.size||!hex(digest.digest()).equals(item.sha))throw new Integrity();
            if(!cached&&!file.renameTo(stored))throw new IOException("Could not store map");
            return stored;
        }catch(Integrity bad){
            if(cached)stored.delete();
            throw bad;
        }finally{
            if(!cached&&partial.exists())partial.delete();
        }
    }
}
