package dev.wayline;

import android.content.Context;
import android.net.Uri;
import java.io.*;
import java.security.DigestOutputStream;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/** Create a Manager ZIP on the phone without retaining a second uncompressed
 * copy. The vector, charger and optional postcode files carry their own dates. */
final class MapArchive {
    static boolean available(Context c){
        return AutoPack.date(c)>0&&!AutoPack.revision(c,"uk.wlv").isEmpty()&&!AutoPack.revision(c,"uk.wlc").isEmpty();
    }
    static String name(Context c){return "Wayline-"+AutoPack.region(c).code+"-"+AutoPack.date(c)+"-phone.zip";}
    static void save(Context app,Uri uri,String expected){
        MapUpdater.task("Preparing ZIP",()->{
            if(!expected.equals(name(app))||!available(app))throw new NbtStorage.Limit("Phone map changed. Choose Save again.");
            List<NbtPack.Part> files=new ArrayList<>();
            for(String key:new String[]{"uk.wlc","gb.wlx","uk.wlh","uk.wlv"}){
                String id=AutoPack.revision(app,key);
                if(id.isEmpty()&&(key.equals("gb.wlx")||key.equals("uk.wlh")))continue;
                if(!id.matches("auto-[0-9a-f-]{36}-"+java.util.regex.Pattern.quote(key)))throw new NbtPack.Invalid();
                NbtPack part=new NbtPack(()->app.openFileInput(id),MapUpdater::progress);
                if(part.files.size()!=1||part.find(key)==null||part.region()!=AutoPack.region(app)||
                   (!key.equals("gb.wlx")&&part.find(key).date!=AutoPack.date(app)))throw new NbtPack.Invalid();
                files.add(part.find(key));
            }
            MapUpdater.check();
            try(OutputStream out=app.getContentResolver().openOutputStream(uri,"wt")){
                if(out==null)throw new IOException();
                write(files,out,expected);
            }
            return "Saved "+expected+". Import the ZIP through Wayline Files in Manager.";
        });
    }
    static void write(List<NbtPack.Part> files,OutputStream out,String title)throws Exception{
        String notice=title+"\nMap and charger data © OpenStreetMap contributors, via Geofabrik.\n"+
            "https://www.openstreetmap.org/copyright · https://opendatacommons.org/licenses/odbl/1-0/\n"+
            "Database and processing details · https://github.com/wjcloudy/Wayline-NBT/tree/main/maps";
        try(ZipOutputStream zip=new ZipOutputStream(new BufferedOutputStream(out,65536))){
            zip.setLevel(4);
            for(NbtPack.Part file:files){
                if(file.name.equals("uk.wlh"))notice+="\nThe GLO-90 elevation layer contains its licence notice in uk.wlh at byte 24.";
                if(file.name.equals("gb.wlx"))notice+="\nOS Code-Point Open. Open Government Licence v3.0.\n"+
                    "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/\n"+
                    "Contains Ordnance Survey data © Crown copyright and database right 2026.\n"+
                    "Contains Royal Mail data © Royal Mail copyright and database right 2026.\n"+
                    "Contains National Statistics data © Crown copyright and database right 2026.";
                MapUpdater.check();
                ZipEntry member=new ZipEntry(file.name);
                Calendar day=new GregorianCalendar(file.date/10000,file.date/100%100-1,file.date%100);
                member.setTime(day.getTimeInMillis());
                zip.putNextEntry(member);
                MessageDigest digest=MessageDigest.getInstance("SHA-256");
                file.send(new DigestOutputStream(zip,digest));
                if(!MessageDigest.isEqual(file.digest(),digest.digest()))throw new NbtPack.Invalid();
                zip.closeEntry();
            }
            zip.setComment(notice);
        }
    }
    static void saveRoads(Context app,Uri uri,MapCatalogue.Edition item){
        MapUpdater.task("Saving offline roads",()->{
            File roads=MapDownload.fetch((id,mime)->{throw new FileNotFoundException();},MapUpdater.dir(app),
                item.roads,"offline roads",MapUpdater::progress);
            try(InputStream in=new FileInputStream(roads); OutputStream out=app.getContentResolver().openOutputStream(uri,"wt")){
                if(out==null)throw new IOException();
                byte[] b=new byte[65536];long saved=0;
                for(int n;(n=in.read(b))!=-1;){
                    MapUpdater.check();out.write(b,0,n);
                    saved+=n;MapUpdater.progress("Saving offline roads",saved,item.roads.size);
                }
                if(saved!=item.roads.size)throw new NbtPack.Invalid();
            }
            return "Saved "+item.label()+". Import this file as uk.wlg in Wayline Files.";
        });
    }
}
