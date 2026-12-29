package dev.wayline;

import org.json.*;

// One writer on the service thread. The WebView bridge reads only immutable
// strings from a single frame, even if another fix arrives during a read.
final class TripUpdates {
    private long serial;
    private JSONArray line,plot;
    private int plotVersion;
    private volatile Frame latest;
    private static final class Frame {
        final String live,line,plot;
        final long id,lineAt,plotAt;
        Frame(long id,String live,Frame old,JSONArray geometry,JSONArray history,boolean newLine,boolean newPlot){
            this.id=id;
            this.live=live;
            lineAt=newLine?id:old.lineAt;
            plotAt=newPlot?id:old.plotAt;
            line=newLine?(geometry==null?"null":geometry.toString()):old.line;
            plot=newPlot?history.toString():old.plot;
        }
    }
    String publish(JSONObject data,JSONArray geometry,Logbook history)throws JSONException{
        Frame old=latest;
        long id=++serial;
        String live=data.put("_update",id).toString();
        latest=new Frame(id,live,old,geometry,history.plot,old==null||line!=geometry,
            old==null||plot!=history.plot||plotVersion!=history.plotVersion);
        line=geometry;
        plot=history.plot;
        plotVersion=history.plotVersion;
        return live;
    }
    // Null means no change. Empty means the trip has ended. A new WebView
    // passes zero. Readers can skip any number of updates while Maps is open.
    String since(long seen){
        Frame f=latest;
        if(f==null)return "";
        if(seen==f.id)return null;
        if(seen>f.id)seen=0;
        if(seen>=f.lineAt && seen>=f.plotAt)return f.live;
        StringBuilder text=new StringBuilder().append(f.live,0,f.live.length()-1);
        if(seen<f.lineAt)text.append(",\"line\":").append(f.line);
        if(seen<f.plotAt)text.append(",\"plot\":").append(f.plot);
        return text.append('}').toString();
    }
    void clear(){
        latest=null;
        line=plot=null;
    }
}
