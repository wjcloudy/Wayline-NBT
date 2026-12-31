package dev.wayline;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.security.spec.X509EncodedKeySpec;
import java.util.*;

/** The only remote inputs are a signed list of asset IDs and the assets.
 * Never interpret an archive, URL or filename from unsigned metadata. */
final class MapCatalogue {
    static final int LIMIT=32*1024;
    static final class Asset {
        final long id,size;
        final String sha;
        Asset(String[] parts,int start,long limit)throws IOException{
            id=positive(parts[start],Long.MAX_VALUE);
            size=positive(parts[start+1],limit);
            sha=parts[start+2];
            if(!sha.matches("[0-9a-f]{64}"))throw new IOException("Invalid checksum");
        }
    }
    static final class Edition {
        final MapRegion area;
        final int date,revision;
        final Asset zip,roads;
        final long chargers,postcodes,tiles,heights;
        Edition(String[] p)throws IOException{
            if(p.length!=12&&p.length!=13)throw new IOException("Bad map edition");
            area=MapRegion.code(p[0]);
            date=(int)positive(p[1],21001231);
            if(!MapRegion.validDate(date))throw new IOException("Bad snapshot date");
            revision=(int)positive(p[2],9999);
            zip=new Asset(p,3,512L<<20);
            roads=new Asset(p,6,1024L<<20);
            chargers=positive(p[9],4L<<20);
            postcodes=p[10].equals("0")?0:positive(p[10],64L<<20);
            tiles=positive(p[11],512L<<20);
            heights=p.length==12||p[12].equals("0")?0:positive(p[12],256L<<20);
            if(disk(true)>(1536L<<20))throw new IOException("Region exceeds Manager limit");
            if(postcodes>0&&area!=MapRegion.UK)throw new IOException("Postcode index outside GB");
        }
        String version(){return MapRegion.date(date)+" · r"+revision;}
        String label(){return area.name+" · "+version();}
        String stem(){return "Wayline-"+area.code+"-"+date+"-r"+revision;}
        long size(boolean graph){return zip.size+(graph?roads.size:0);}
        long disk(boolean graph){return tiles+chargers+postcodes+heights+(graph?roads.size:0);}
        Map<String,Long> files(boolean graph){
            Map<String,Long> result=new LinkedHashMap<>();
            result.put("uk.wlc",chargers);
            if(postcodes>0)result.put("gb.wlx",postcodes);
            if(heights>0)result.put("uk.wlh",heights);
            if(graph)result.put("uk.wlg",roads.size);
            result.put("uk.wlv",tiles);
            return result;
        }
        boolean older(Edition e){return date<e.date||date==e.date&&revision<e.revision;}
        void validate(NbtPack map,NbtPack graph)throws IOException{
            NbtPack.Part vector=map.find("uk.wlv"),plugs=map.find("uk.wlc");
            if(map.region()!=area||vector==null||plugs==null||vector.date!=date||plugs.date!=date)
                throw new IOException("Unexpected map contents");
            for(Map.Entry<String,Long> f:files(false).entrySet()){
                NbtPack.Part part=map.find(f.getKey());
                if(part==null||part.size!=f.getValue())throw new IOException("Wrong uncompressed file size");
            }
            if(map.files.size()!=files(false).size())throw new IOException("Unexpected extra file");
            if(graph!=null&&(graph.files.size()!=1||graph.find("uk.wlg")==null||
                    graph.region()!=area||graph.find("uk.wlg").date!=date||graph.find("uk.wlg").size!=roads.size))
                throw new IOException("Unexpected road network");
        }
    }
    static long positive(String s,long limit)throws IOException{
        if(!s.matches("[1-9][0-9]{0,18}"))throw new IOException("Invalid number");
        try{
            long x=Long.parseLong(s);
            if(x<=limit)return x;
        }catch(NumberFormatException ignored){}
        throw new IOException("Map value out of range");
    }
    final long serial;
    final Map<String,Edition> available;
    final String text;
    static String small(InputStream input)throws IOException{
        try(InputStream stream=input; ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] b=new byte[4096];
            for(int n;(n=stream.read(b))!=-1;){
                if(out.size()+n>LIMIT)throw new IOException("Catalogue too large");
                out.write(b,0,n);
            }
            return new String(out.toByteArray(),StandardCharsets.US_ASCII);
        }
    }
    static PublicKey key(InputStream pem)throws Exception{
        String content=small(pem).replace("-----BEGIN PUBLIC KEY-----","")
            .replace("-----END PUBLIC KEY-----","").replaceAll("\\s","");
        return KeyFactory.getInstance("RSA").generatePublic(new X509EncodedKeySpec(Base64.getDecoder().decode(content)));
    }
    MapCatalogue(String encoded,PublicKey key)throws Exception{
        int last=encoded.lastIndexOf("\nSIG ")+1;
        if(last<=0||encoded.length()>LIMIT||!encoded.endsWith("\n"))throw new IOException("Incomplete map catalogue");
        String body=encoded.substring(0,last);
        Signature verifier=Signature.getInstance("SHA256withRSA");
        verifier.initVerify(key);verifier.update(body.getBytes(StandardCharsets.US_ASCII));
        byte[] sig=Base64.getDecoder().decode(encoded.substring(last+4,encoded.length()-1));
        if(!verifier.verify(sig))throw new SignatureException("Untrusted catalogue");
        String[] lines=body.split("\n");
        boolean heights=lines[0].startsWith("WAYLINE-MAPS 2 ");
        if(lines.length<2||lines.length>250||(!heights&&!lines[0].startsWith("WAYLINE-MAPS 1 ")))
            throw new IOException("Unsupported map catalogue");
        serial=positive(lines[0].substring("WAYLINE-MAPS 1 ".length()),999999999999L);
        Map<String,Edition> all=new LinkedHashMap<>();
        for(int i=1;i<lines.length;i++){
            String[] parts=lines[i].split(" ",-1);
            if(parts.length!=(heights?13:12))throw new IOException("Incomplete map edition");
            Edition entry=new Edition(parts);
            // Older APKs can ignore a signed profile introduced by a newer release.
            if(entry.area!=null&&all.put(entry.area.code,entry)!=null)throw new IOException("Duplicate region");
        }
        if(all.isEmpty())throw new IOException("No compatible regions");
        available=Collections.unmodifiableMap(all);
        text=encoded;
    }
    void checkUpgrade(MapCatalogue old)throws IOException{
        if(serial<old.serial||serial==old.serial&&!text.equals(old.text))throw new IOException("Earlier catalogue");
        for(Edition r:available.values()){
            Edition prior=old.available.get(r.area.code);
            if(prior!=null&&(r.older(prior)||r.date==prior.date&&r.revision==prior.revision&&
                    (!r.zip.sha.equals(prior.zip.sha)||!r.roads.sha.equals(prior.roads.sha))))
                throw new IOException("Earlier or conflicting map revision");
        }
    }
}
