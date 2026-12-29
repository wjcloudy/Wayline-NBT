package dev.wayline;

import android.os.SystemClock;
import androidx.car.app.Screen;
import androidx.car.app.model.*;
import androidx.car.app.navigation.model.Maneuver;
import org.json.JSONObject;

/** Upcoming manoeuvres from the same Guide used by the voice and Android Auto.
 * Paging stays in the same screen and only upcoming directions are offered. */
final class AutoDirections extends Screen {
    private final AutoHome home;
    private final AutoPreview.Page preview;
    private int page,version=-1,first=-1;
    private String trip="";
    private long next;
    private boolean ready;
    private String lastPosition="";
    AutoDirections(AutoHome home){super(home.getCarContext());this.home=home;preview=new AutoPreview.Page(home,this);}
    void refresh(){
        long now=SystemClock.elapsedRealtime();
        if(now<next)return;
        next=now+2400;
        if(!lastPosition.equals(signature(AutoHome.live())))invalidate();
    }
    private static String signature(JSONObject s){
        if(!AutoJourney.fresh(s))return "";
        return s.optString("tripId")+"/"+s.optInt("routeVersion")+"/"+s.optInt("turnIndex")+"/"+
            Math.round(s.optDouble("progress",0)*50)+"/"+s.optBoolean("external")+"/"+s.optBoolean("maps")+
            "/"+s.optBoolean("review")+"/"+s.optBoolean("chargingNow");
    }
    static String detail(Guide.Turn turn,boolean metric,double at){
        String dist=AutoGuidance.dist(Math.max(0,(turn.at-at)*Road.METRES),metric);
        String sign=AutoGuidance.shortText(turn.sign,55);
        String exit=AutoGuidance.shortText(turn.exit,12);
        String extra=exit.isEmpty()?"":"  ·  Exit "+exit;
        if(!sign.isEmpty()&&!turn.direction.contains(sign))extra+="  ·  "+sign;
        return dist+extra;
    }
    static String ahead(Guide g,int start,int index,boolean metric,double here){
        Guide.Turn t=g.steps.get(index);
        if(index==start)return "In "+detail(t,metric,here);
        double prior=g.steps.get(index-1).at;
        if((t.at-prior)*Road.METRES<5){
            String row=detail(t,metric,t.at);
            int extra=row.indexOf("  ·  ");
            return "Immediately after"+(extra<0?"":row.substring(extra));
        }
        return "Then in "+detail(t,metric,prior);
    }
    @Override public Template onGetTemplate(){
        JSONObject s=AutoHome.live();
        lastPosition=signature(s);
        Drive d=Drive.active;
        ItemList.Builder list=new ItemList.Builder();
        ActionStrip.Builder strip=new ActionStrip.Builder().addAction(home.mapAction());
        String title="Next turns";
        java.util.List<AutoPreview.Pin> pins=new java.util.ArrayList<>();
        boolean live=d!=null&&d.road!=null&&d.road.guide!=null&&AutoJourney.fresh(s)&&
            !s.optBoolean("external")&&!s.optBoolean("maps")&&!s.optBoolean("review")&&!s.optBoolean("chargingNow")&&
            s.optInt("routeVersion",-1)==d.generation&&s.optString("tripId").equals(d.tripId);
        if(!live||d.road.guide.steps.isEmpty()){
            ready=false;
            list.addItem(AutoHome.row("Directions unavailable","Waiting for active guidance and a recent position",null));
        }else{
            Guide g=d.road.guide;
            int max=home.limit();
            boolean beside=AutoPreview.supported(home,s),pagingRow=beside&&max>=2;
            int index=g.next(d.progress),count=Math.min(pagingRow?3:4,pagingRow?max-1:max);
            if(!ready||!trip.equals(d.tripId)||version!=d.generation||first!=index)page=0;
            trip=d.tripId;version=d.generation;first=index;ready=true;
            int pages=Math.max(1,(g.steps.size()-index+count-1)/count);
            page=Math.min(page,pages-1);
            int start=index+page*count;
            Runnable advance=()->{page=(page+1)%pages;invalidate();};
            if(pages>1){
                title+="  ·  "+(page+1)+" of "+pages;
                if(!pagingRow)strip.addAction(AutoHome.title(page+1<pages?"Next":"First",advance));
            }
            for(int n=start;n<Math.min(start+count,g.steps.size());n++){
                Guide.Turn t=g.steps.get(n);
                Maneuver move=AutoGuidance.maneuver(t.type,t.side,t.drivingSide,t.roundExit);
                Row.Builder row=new Row.Builder().setTitle(AutoGuidance.shortText(AutoGuidance.instruction(g.instruction(n)),62))
                    .addText(ahead(g,start,n,s.optBoolean("metric"),d.progress));
                if(beside){
                    AutoPreview.Pin pin=new AutoPreview.Pin(AutoRenderer.point(d.road,t.at),n-start+1,AutoStyle.ACCENT);
                    pins.add(pin);row.setImage(pin.badge(),Row.IMAGE_TYPE_SMALL);
                }else if(move.getIcon()!=null)row.setImage(move.getIcon());
                list.addItem(row.build());
            }
            if(pages>1&&pagingRow)list.addItem(home.item(R.drawable.aa_next,page+1<pages?"Later turns":"First turns","",advance));
        }
        ListTemplate rows=new ListTemplate.Builder().setTitle(title).setHeaderAction(Action.BACK)
            .setActionStrip(strip.build()).setSingleList(list.build()).build();
        return preview.beside(rows,live?s:null,false,pins);
    }
}
