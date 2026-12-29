package dev.wayline;

import org.json.JSONObject;
import org.json.JSONArray;

// Width and margins are dp, type sizes are sp. Keep aligned with the setup preview.
final class CardStyle {
    final int width,headline,caption,opacity;
    final boolean light,details,battery;
    final String primary;
    final String[] rows=new String[4];
    CardStyle(JSONObject saved){
        String size=saved==null?"large":saved.optString("size","large");
        switch(size){
            case "compact":width=237;headline=17;caption=12;break;
            case "xl":width=356;headline=29;caption=18;break;
            default:width=308;headline=24;caption=16;
        }
        opacity=saved==null?100:Math.max(80,Math.min(100,saved.optInt("opacity",100)));
        light=saved!=null && saved.optBoolean("light");
        primary=saved==null?"auto":saved.optString("primary","auto");
        battery=saved==null || saved.optBoolean("battery",true);
        JSONArray selection=saved==null?null:saved.optJSONArray("rows");
        // The old charger switch is migrated only when no individual choices exist.
        boolean legacy=saved==null || saved.optBoolean("details",true);
        boolean any=false;
        for(int i=0;i<rows.length;i++){
            rows[i]=selection!=null?selection.optString(i,""):legacy&&i==0?"charger":legacy&&i==1?"backups":"";
            any|=!rows[i].isEmpty();
        }
        details=any;
    }
    boolean showDetail(Companion summary){
        return !summary.detail.isEmpty() && (details || summary.urgent || summary.status);
    }
    static int offset(float fraction,int fallback,int screen,int extent){
        int room=Math.max(0,screen-extent);
        return Math.max(0,Math.min(room,fraction<0?fallback:Math.round(fraction*room)));
    }
}
