package dev.wayline;

import java.nio.charset.StandardCharsets;

/** A Manager Wi-Fi invitation, never a pairing credential or a destination.
 * No serialisation, logging or intent extras. Discard as soon as Android is asked. */
final class CarCode {
    final String name,passphrase;
    private CarCode(String network,String secret){name=network;passphrase=secret;}
    static CarCode parse(String value){
        if(value==null||value.length()>256||!value.startsWith("WIFI:")||!value.endsWith(";;"))return null;
        String type=null,name=null,secret=null;
        int i=5;
        while(i<value.length()-1){
            char key=value.charAt(i++);
            if(value.charAt(i++)!=':')return null;
            StringBuilder text=new StringBuilder();
            boolean ended=false;
            while(i<value.length()-1){
                char c=value.charAt(i++);
                if(c==';'){ended=true;break;}
                if(c=='\\'){
                    if(i>=value.length()-1)return null;
                    c=value.charAt(i++);
                    if("\\;,:\"".indexOf(c)<0)return null;
                }
                if(Character.isISOControl(c))return null;
                text.append(c);
            }
            if(!ended||text.length()==0)return null;
            if(key=='S'&&name==null)name=text.toString();
            else if(key=='P'&&secret==null)secret=text.toString();
            else if(key=='T'&&type==null)type=text.toString();
            else return null;
        }
        if(!("WPA".equals(type)||"WPA2".equals(type))||secret==null||name==null||
           !secret.matches("[ -~]{8,63}")||name.getBytes(StandardCharsets.UTF_8).length>32||
           !StandardCharsets.UTF_8.newEncoder().canEncode(name))return null;
        return new CarCode(name,secret);
    }
}
