package dev.wayline;

import android.content.Context;
import android.os.StatFs;
import java.io.*;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;

/** Import a Drive/Files selection once. Providers need not support seeking,
 * a second open, trustworthy names, lengths, or even local storage. */
final class MapPickup {
    private MapPickup(){}
    private static final class Pick {
        final File temp;
        final MapCatalogue.Edition item;
        final boolean roads;
        Pick(File temp,MapCatalogue.Edition item,boolean roads){this.temp=temp;this.item=item;this.roads=roads;}
        void keep(File folder)throws IOException{
            File target=MapDownload.target(folder,roads?item.roads:item.zip);
            Files.move(temp.toPath(),target.toPath(),StandardCopyOption.REPLACE_EXISTING);
        }
    }
    private static Pick read(File temp,MapCatalogue list,NbtPack.Source source,int index,int total)throws Exception{
        MessageDigest digest=MessageDigest.getInstance("SHA-256");
        long length=0,limit=0;
        for(MapCatalogue.Edition e:list.available.values())limit=Math.max(limit,Math.max(e.zip.size,e.roads.size));
        long budget=new StatFs(temp.getParent()).getAvailableBytes()-32*NbtStorage.MIB;
        byte[] data=new byte[65536];
        String prefix="Checking file "+index+" of "+total;
        MapUpdater.progress(prefix);
        try(InputStream in=source.open();FileOutputStream out=new FileOutputStream(temp)){
            if(in==null)throw new IOException("File unavailable");
            for(int n;(n=in.read(data))!=-1;){
                MapUpdater.check();
                length+=n;
                if(length>limit)throw new NbtStorage.Limit("This file is larger than any listed map. Choose the regional ZIP or its WLG.");
                if(length>budget)throw new NbtStorage.Limit("Not enough free space on this phone. Clear old downloads and try again.");
                digest.update(data,0,n);out.write(data,0,n);
                if((length>>22)!=((length-n)>>22))MapUpdater.progress(prefix+" · "+NbtStorage.format(length));
            }
            out.getFD().sync();
        }
        String sha=MapDownload.hex(digest.digest());
        for(MapCatalogue.Edition e:list.available.values()){
            if(length==e.zip.size&&sha.equals(e.zip.sha))return new Pick(temp,e,false);
            if(length==e.roads.size&&sha.equals(e.roads.sha))return new Pick(temp,e,true);
        }
        throw new NbtStorage.Limit("File does not match this app’s signed map list. Choose the original regional ZIP or WLG, or check for a newer map list.");
    }
    static String stage(Context app,NbtPack.Source... sources)throws Exception{
        if(sources.length<1||sources.length>2)throw new NbtStorage.Limit("Choose one map ZIP and its optional WLG file.");
        MapCatalogue list=MapUpdater.load(app);
        File folder=MapUpdater.dir(app);
        if(!folder.isDirectory()&&!folder.mkdirs())throw new IOException("Phone storage unavailable");
        File[] temp={new File(folder,"pick-0.part"),new File(folder,"pick-1.part")};
        try{
            Pick first=read(temp[0],list,sources[0],1,sources.length);
            MapCatalogue.Edition e=first.item;
            Pick second=sources.length==1?null:read(temp[1],list,sources[1],2,sources.length);
            if(second!=null&&(second.item!=e||second.roads==first.roads))
                throw new NbtStorage.Limit("Choose a ZIP and a WLG from the same area and date.");
            if(second==null&&first.roads&&!MapDownload.present(folder,e.zip))
                throw new NbtStorage.Limit("The WLG only adds routing. Select the matching ZIP as well.");
            MapUpdater.check();
            boolean graph=first.roads||second!=null;
            first.keep(folder);
            if(second!=null)second.keep(folder);
            MapUpdater.trim(app,e,true);
            MapUpdater.prefs(app).edit().putString("area",e.area.code).putBoolean("graph",graph).apply();
            return e.label()+" · Verified. Choose where to install.";
        }finally{
            for(File file:temp)if(file.exists())file.delete();
        }
    }
}
