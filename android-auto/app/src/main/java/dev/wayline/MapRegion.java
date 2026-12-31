package dev.wayline;

import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.Locale;

/** Identifies an on-disk coordinate frame. See src/regions.hpp and tests/regions.py.
 * The legacy filenames are Manager transport slots, independent of geography. */
final class MapRegion {
    final String code,name;
    final int west,north,width,height;
    final boolean left;
    private MapRegion(String code,String name,int w,int n,int e,int s,boolean left){
        this.code=code;this.name=name;
        west=w*1000000;north=n*1000000;width=(e-w)*1000000;height=(n-s)*1000000;
        this.left=left;
    }
    static final MapRegion[] ALL={
        new MapRegion("UK","United Kingdom",-10,62,3,49,true),
        new MapRegion("IE","Ireland",-12,57,-4,50,true),
        new MapRegion("LU","Luxembourg",5,51,7,49,false),
        new MapRegion("BE","Belgium",2,52,7,49,false),
        new MapRegion("NL","Netherlands",3,54,8,50,false),
        new MapRegion("FR","France",-6,52,11,40,false),
        new MapRegion("DE","Germany",5,56,16,47,false),
        new MapRegion("AT","Austria",9,50,18,46,false),
        new MapRegion("CH","Switzerland",5,48,11,45,false),
        new MapRegion("IT","Italy",6,48,19,35,false),
        new MapRegion("ES","Spain",-10,45,5,35,false),
        new MapRegion("PT","Portugal",-10,43,-5,36,false),
        new MapRegion("DK","Denmark",7,59,16,54,false),
        new MapRegion("CZ","Czechia",11,52,20,48,false),
        new MapRegion("PL","Poland",13,56,25,48,false),
        new MapRegion("MT","Malta",13,37,16,35,true),
        new MapRegion("CY","Cyprus",31,36,35,34,true),
        new MapRegion("FN","Nord-Pas-de-Calais",1,52,5,49,false),
        new MapRegion("US","United States",-180,73,-65,18,false),
    };
    static final MapRegion UK=ALL[0];
    // Used only for providers that omit driving_side on a leg.
    static volatile MapRegion installed=UK;
    static MapRegion code(String code){
        for(MapRegion r:ALL)if(r.code.equals(code))return r;
        return null;
    }
    static MapRegion identify(String tag,char type){
        if(type=='H'&&"WLUKH002".equals(tag)||type=='V'&&"WLUKV001".equals(tag)||type=='C'&&"WLPOI001".equals(tag)||
           type=='R'&&"WLRNET01".equals(tag)||type=='X'&&"WLPOST01".equals(tag))return UK;
        if(type=='X'||tag==null||tag.length()!=8||!tag.startsWith("WL")||
           tag.charAt(4)!=type||!tag.endsWith("002"))return null;
        MapRegion r=code(tag.substring(2,4));
        return r==UK?null:r;
    }
    boolean contains(int lon,int lat){
        return lon>=west&&lon<=west+width&&lat<=north&&lat>=north-height;
    }
    boolean key(int k){
        int x=k>>>12&4095,y=k&4095,z=k>>>24;
        if(z>=4)return false;
        int shift=15+z*2;
        return this==UK?x<410&&y<410:x<=width>>shift&&y<=height>>shift;
    }
    static boolean usa(double lon,double lat){
        return lon<=-65&&lon>=-180&&lat>=18&&lat<=73;
    }
    static boolean validDate(int day){
        if(day<20200101||day>21001231)return false;
        try{LocalDate.of(day/10000,day/100%100,day%100);return true;}
        catch(DateTimeException invalid){return false;}
    }
    static String date(int day){
        return validDate(day)?LocalDate.of(day/10000,day/100%100,day%100)
                .format(DateTimeFormatter.ofPattern("d MMM yyyy",Locale.UK)):"No date";
    }
    String traffic(){return left?"Left-hand traffic":"Right-hand traffic";}
}
