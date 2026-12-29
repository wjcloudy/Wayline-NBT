package dev.wayline;

import java.net.*;
import java.util.*;
import java.util.regex.*;

// Accept only public destination text. Do not open arbitrary shared URLs or resolve map viewport centres.
final class SharedPlace {
    static final Pattern URLS=Pattern.compile("https://[^\\s<>]+",Pattern.CASE_INSENSITIVE);
    static final Pattern POINT=Pattern.compile("([-+]?\\d{1,3}(?:\\.\\d+)?),\\s*([-+]?\\d{1,3}(?:\\.\\d+)?)");
    private static String destination(String value){
        value=value.trim();
        if(value.length()>200||value.contains("://")||value.startsWith("@"))return "";
        Matcher point=POINT.matcher(value.replaceFirst("(?i)^loc:\\s*","").replaceFirst("\\s*\\([^()]*\\)$",""));
        if(!point.matches())return value;
        if(Math.abs(Double.parseDouble(point.group(1)))>90||Math.abs(Double.parseDouble(point.group(2)))>180)return "";
        return point.group(1).replace("+","")+","+point.group(2).replace("+","");
    }
    private static String query(String query,String keys)throws Exception{
        if(query==null)return "";
        for(String field:query.split("&")){
            String[] pair=field.split("=",2);
            if(pair.length==2&&pair[0].matches(keys))return destination(URLDecoder.decode(pair[1],"UTF-8"));
        }
        return "";
    }
    static String parse(String input,boolean resolve)throws Exception{
        if(input==null || input.length()>6000)return "";
        Matcher m=URLS.matcher(input);
        if(!m.find()){
            String plain=input.trim();
            if(!plain.regionMatches(true,0,"geo:",0,4))return destination(plain);
            String[] geo=plain.substring(4).split("\\?",2);
            if(geo.length==2){
                String q=query(geo[1],"q");
                if(!q.isEmpty())return q;
            }
            return POINT.matcher(geo[0]).matches()&&!geo[0].equals("0,0")?destination(geo[0]):"";
        }
        URL u=new URL(m.group());
        for(int i=0;i<4;i++){
            String h=u.getHost().toLowerCase(Locale.ROOT);
            if(!"https".equals(u.getProtocol())||u.getUserInfo()!=null||u.getPort()!=-1)return "";
            boolean shortLink=h.equals("maps.app.goo.gl")||(h.equals("goo.gl")&&u.getPath().startsWith("/maps/"));
            if(shortLink&&resolve){
                HttpURLConnection c=(HttpURLConnection)u.openConnection();
                try{
                    c.setConnectTimeout(5000);c.setReadTimeout(5000);c.setInstanceFollowRedirects(false);
                    int code=c.getResponseCode();
                    String location=c.getHeaderField("Location");
                    if(code<300||code>=400||location==null)return "";
                    u=new URL(u,location);continue;
                }finally{c.disconnect();}
            }
            if(!h.matches("(?:(?:www|maps)\\.)?google\\.(?:com|co\\.uk|fr)")||
              (!u.getPath().equals("/maps")&&!u.getPath().startsWith("/maps/")&&!h.startsWith("maps.")))return "";
            String end=query(u.getQuery(),"destination|daddr");
            if(!end.isEmpty())return end;
            String decoded=URLDecoder.decode(u.getPath(),"UTF-8");
            Matcher pin=Pattern.compile("!3d(-?\\d+(?:\\.\\d+)?)!4d(-?\\d+(?:\\.\\d+)?)").matcher(decoded);
            String last="";
            while(pin.find())last=pin.group(1)+","+pin.group(2);
            if(!last.isEmpty())return destination(last);
            String q=query(u.getQuery(),"q|query");
            if(!q.isEmpty())return q;
            Matcher place=Pattern.compile("/maps/(?:place|search)/([^/@!]+)").matcher(decoded);
            if(place.find())return destination(place.group(1));
            Matcher directions=Pattern.compile("/maps/dir/[^/]*/([^/@!]+)(?:/[^/@!]+)*").matcher(decoded);
            if(!directions.find())return "";
            String path=directions.group();
            return destination(path.substring(path.lastIndexOf('/')+1));
        }
        return "";
    }
}
