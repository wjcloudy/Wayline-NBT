package dev.wayline;

import org.json.JSONObject;
import org.json.JSONArray;

// One per trip. Evaluate only the current snapshot when the speech channel is free.
final class TrafficVoice {
    private int lastDelay,lastGain;
    private boolean severe;
    private long nextSpeech,nextOffer;
    private String offered="";

    private String incident(JSONObject traffic,boolean metric,boolean severe){
        JSONArray items=traffic.optJSONArray("items");
        for(int i=0;items!=null && i<items.length();i++){
            JSONObject item=items.optJSONObject(i);
            if(item==null || !item.optBoolean("matched") || (severe?!item.optBoolean("severe"):item.optInt("delay")<=0))continue;
            String name=item.optString("text").replace(" · ",", ").trim();
            double miles=item.optDouble("distance",-1);
            if(miles<0 || name.isEmpty() || name.length()>70)continue;
            int distance=(int)Math.round(miles*(metric?Guide.KM:1));
            String unit=metric?" kilometre":" mile";
            return name+(distance==0?" just ahead.":" in "+distance+unit+(distance==1?"":"s")+".");
        }
        return severe?"Major disruption reported on the route ahead.":"Traffic ahead.";
    }
    String message(long now,JSONObject traffic,JSONObject offer,boolean maps){
        return message(now,traffic,offer,maps,false);
    }
    String message(long now,JSONObject traffic,JSONObject offer,boolean maps,boolean metric){
        if(now<nextSpeech)return "";
        String text="";
        if(traffic!=null){
            int delay=traffic.optInt("delay");
            boolean serious=traffic.optBoolean("severe");
            if(serious && !severe){
                text=incident(traffic,metric,true)+(delay>0?" Total delay, "+delay+" minutes.":" Delay unknown.");
            }else if(!serious && lastDelay>=5 && delay<2){
                text="Reported delay now under two minutes.";
            }else if(!serious && ((delay>=5 && (lastDelay<5 || severe)) || Math.abs(delay-lastDelay)>=5)){
                text=incident(traffic,metric,false)+" Total delay, "+delay+" minutes.";
            }
            if(!text.isEmpty() || serious)lastDelay=delay;
            severe=serious;
        }
        // Proposal IDs change every search. Use the road and net saving for deduplication.
        if(offer!=null && offer.optInt("gain")>=Diversion.MIN_GAIN){
            int gain=offer.optInt("gain");
            String via=offer.optString("via");
            if(now>=nextOffer && (lastGain==0 || !offered.equals(via) || gain>=lastGain+5)){
                String source=offer.optBoolean("live")?"Wayline found a faster route":"Wayline estimate without live traffic";
                String road=via.length()<=32 && via.matches("[A-Za-z0-9 ,.'()-]+")?" via "+via:"";
                text+=(text.isEmpty()?"":" ")+source+road+". Save about "+gain+" minutes including charging.";
                if(offer.optInt("extra")>0)text+=" Additional charging stop required.";
                if(maps || offer.optInt("extra")>0)text+=" Review in Wayline.";
                offered=via;lastGain=gain;nextOffer=now+Diversion.REGULAR;
            }
        }
        if(!text.isEmpty())nextSpeech=now+20000;
        return text;
    }
}
