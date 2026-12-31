package dev.wayline;

import static dev.wayline.Road.*;
import java.util.*;
import org.json.*;

final class Itinerary {
    final Guide guide;
    final double progress,pace,factor,capacity,soc,reserve;
    final long stamp;
    final double destination,maxChargeKw;
    String preferred="",firstId="";
    Stop startSite;
    Set<String> stars=Collections.emptySet();
    int minimum;
    double netRate;
    int stopTarget;
    Guide.Forecast forecast;
    final int preferredTarget,checkInTarget;
    Tariffs tariffs=new Tariffs(new JSONObject());
    static final double EFFICIENCY=.95;
    // Warm i3 120 Ah planning curve, charger-side kW. An approximation, not a guarantee.
    static double curve(double soc){
        if(soc<=85)return 50;
        if(soc<=90)return 50-(soc-85)*4.2;
        if(soc<=95)return 29-(soc-90)*2.6;
        return Math.max(5,16-(soc-95)*2.2);
    }
    // Integrate energy / min(net input, taper) exactly on each linear segment.
    // A slower charger can set the limit for just the first part of a segment.
    static double chargeHours(double from,double to,double capacity,double kw){
        double hours=0;
        for(double x=from;x<to;){
            double end=Math.min(to,x<85?85:x<90?90:x<95?95:to);
            double energy=(end-x)*capacity/100;
            double startKw=curve(x)*EFFICIENCY,endKw=curve(end)*EFFICIENCY;
            if(kw<=endKw || startKw==endKw)hours+=energy/Math.min(kw,endKw);
            else{
                double peak=Math.min(kw,startKw);
                double capped=(startKw-peak)/peak;
                double taper=Math.log1p((peak-endKw)/endKw);
                hours+=energy*(capped+taper)/(startKw-endKw);
            }
            x=end;
        }
        return hours;
    }
    static int minutes(double from,double to,double capacity,double kw){
        if(to<=from)return 0;
        if(!(kw>0) || to>100)return -1;
        return (int)Math.ceil(chargeHours(from,to,capacity,kw)*60);
    }
    boolean favourite(Stop s){
        if(!stars.isEmpty() && stars.contains(s.coords()))return true;
        if(preferred.isEmpty())return false;
        String name=s.network().toLowerCase(Locale.ROOT);
        for(String network:preferred.toLowerCase(Locale.ROOT).split(","))
            if(!network.trim().isEmpty() && name.contains(network.trim()))return true;
        return false;
    }
    double penalty(Stop s){
        boolean known=s.status!=null&&s.status.valid(stamp);
        int count=known?s.status.total:s.count;
        boolean fav=favourite(s);
        double size=count>=8?0:count>=4?1:count>1?2:3;
        double access=!known||s.status.free<0?5:s.status.free>=4?0:s.status.free>=2?1:3;
        return size+access+(count<minimum?6:0)+(fav?-2:0);
    }
    final List<Stop> selected=new ArrayList<>();
    boolean possible=true,atCharger;
    double finalPct,minutes;
    Itinerary(Guide g,double start,double speed,double correction,Energy e,long now){
        checkInTarget=e.checkInTarget;
        preferredTarget=e.preferredTarget;maxChargeKw=e.maxChargeKw;destination=e.destination();guide=g;progress=start;pace=speed;factor=correction;
        capacity=e.capacity;soc=e.soc;reserve=e.reserve;stamp=now;
    }
    boolean unavailable(Stop s){return s.status!=null && s.status.valid(stamp) && s.status.free==0;}
    // Retain the time/arrival-charge frontier at each stop. The route between
    // stops is fixed, so only detour time and charging time differ between paths.
    static final class Label {
        final Label previous;
        final Stop stop;
        final double arrival,time,preference;
        Label(Label from,Stop at,double soc,double mins,double tie){
            previous=from;stop=at;arrival=soc;time=mins;preference=tie;
        }
        boolean beats(Label b){
            return time<b.time-1e-6 || Math.abs(time-b.time)<1e-6 && preference<=b.preference;
        }
    }
    // 'target' is the minimum departure level for a leg. A visit can be kept
    // even if the car is already expected to arrive above that minimum.
    static boolean noTopUp(JSONObject visit){
        if(visit==null||visit.optBoolean("tooFar")||!visit.optBoolean("safe",true))return false;
        int target=visit.optInt("target",-1);
        double arrival=visit.optDouble("arrival",Double.NaN);
        return target>0&&target<=100&&arrival>=target&&arrival<=100;
    }
    int target(double needed){
        // Three points of headroom unless that alone would take us over the preferred cutoff.
        return (int)Math.min(needed<=preferredTarget?preferredTarget:100,Math.ceil(needed+3-1e-7));
    }
    void suggest(List<Stop> sites,Set<String> skip){
        suggest(sites,skip,Collections.emptyList(),Collections.emptySet());
    }
    void suggest(List<Stop> sites,Set<String> skip,List<Stop> visits,Set<String> required){
        suggest(sites,skip,visits,required,"");
    }
    // Only the next onward visit changes. The current charging site stays at index zero.
    void chooseNext(String id,List<Stop> sites,Set<String> skip,List<Stop> visits,Set<String> required){
        int index=atCharger?1:0;
        if(visits.size()>index){
            String old=visits.get(index).coords();
            required.remove(old);
            if(!old.equals(id))skip.add(old);
        }
        required.add(id);
        suggest(sites,skip,visits,required,id);
        possible=possible && selected.size()>index && selected.get(index).coords().equals(id);
    }
    // A live, unplanned top-up has no inbound leg. Retain the actual location
    // while replanning, just as for an already planned charging stop.
    void chooseFromCharge(Road.Point here,String id,List<Stop> sites,Set<String> skip,List<Stop> visits,Set<String> required){
        Stop charging=new Stop(here,"Current charging location",maxChargeKw+" kW");
        charging.plannedAt=charging.along=charging.distance=progress;
        charging.missingDetour=true;
        List<Stop> anchored=new ArrayList<>(visits);
        anchored.add(0,charging);atCharger=true;
        chooseNext(id,sites,skip,anchored,required);
    }
    // Guide the bounded road-access sample to the end of a useful leg.
    // Only a sampling hint. Every site is still checked with its actual detour.
    double searchMile(double departure){
        double lo=progress,hi=guide.road.miles;
        while(hi-lo>.25){
            double mid=(lo+hi)/2;
            if(needed(leg(progress,mid,0,0),reserve)<=departure)lo=mid;
            else hi=mid;
        }
        return lo;
    }
    double neededAt(Stop site,int mph){
        double slower=mph*Guide.KM;
        double need=needed(guide.leg(progress,site.along,slower,factor).detours(0,site.extraIn()*.32),reserve);
        double port=guide.road.checkInAt;
        if(checkInTarget>0 && progress<port && port<=site.along)
            need=Math.max(need,guide.leg(progress,port,slower,factor).need(checkInTarget,reserve,capacity));
        return need;
    }
    // Keep the existing prefix in order for this edit without permanently
    // pinning every earlier automatic stop.
    void replaceLater(int index,String id,List<Stop> sites,Set<String> skip,List<Stop> visits,Set<String> required){
        possible=false;
        if(index<=(atCharger?1:0)||index>=visits.size())return;
        Stop replacement=null;
        for(Stop s:sites)if(s.coords().equals(id)){replacement=s;break;}
        if(replacement==null || replacement.along<=visits.get(index-1).plannedAt ||
            index+1<visits.size()&&replacement.along>=visits.get(index+1).plannedAt)return;
        for(Stop s:visits)if(s.coords().equals(id))return;
        String old=visits.get(index).coords();
        required.remove(old);skip.add(old);required.add(id);
        Set<String> fixed=new HashSet<>(required);
        for(int i=0;i<index;i++)fixed.add(visits.get(i).coords());
        List<Stop> remaining=new ArrayList<>();
        for(Stop s:sites)if(s==replacement||s.along>replacement.along)remaining.add(s);
        suggest(remaining,skip,visits,fixed);
        possible=possible && selected.size()>index && selected.get(index).coords().equals(id)
            && selected.subList(0,index).equals(visits.subList(0,index));
    }
    private void suggest(List<Stop> sites,Set<String> skip,List<Stop> visits,Set<String> required,String nextId){
        // Existing visits are already on the routed line. Their old discovery
        // distances are relative to a different route and must not be reused.
        Stop parked=atCharger&&!visits.isEmpty()?visits.get(0):startSite;
        List<Stop> pool=new ArrayList<>();
        Set<String> included=new HashSet<>();
        if(parked!=null)included.add(parked.coords());
        for(Stop s:visits){
            if(s!=parked && s.plannedAt>progress && !skip.contains(s.coords()) && !unavailable(s)
                    && included.add(s.coords()))pool.add(s);
        }
        for(Stop s:firstChoices(sites,progress)){
            if((s.wider || s.extra>MAX_DETOUR) && !s.coords().equals(firstId) && !required.contains(s.coords()))continue;
            if(!unavailable(s) && !skip.contains(s.coords()) && s.along<guide.road.miles-.1
                    && included.add(s.coords()))pool.add(s);
        }
        if(!included.containsAll(required)){possible=false;return;}
        pool.sort(Comparator.comparingDouble(s->visits.contains(s)?s.plannedAt:s.along));
        boolean hasPreferences=!preferred.isEmpty() || !stars.isEmpty() && pool.stream().anyMatch(s->stars.contains(s.coords()));
        int end=pool.size()+1;
        double[] where=new double[end+1],into=new double[end+1],out=new double[end+1],power=new double[end+1],tie=new double[end+1],risk=new double[end+1];
        List<List<Label>> states=new ArrayList<>();
        for(int i=0;i<=end;i++)states.add(new ArrayList<>());
        states.get(0).add(new Label(null,null,soc,0,0));
        where[0]=progress;where[end]=guide.road.miles;
        if(parked!=null)power[0]=power(parked)*EFFICIENCY;
        boolean[] mustVisit=new boolean[end+1];
        for(int i=1;i<end;i++){
            Stop s=pool.get(i-1);
            boolean routed=visits.contains(s);
            where[i]=routed?s.plannedAt:s.along;if(!routed){into[i]=s.extraIn();out[i]=s.extraOut();}
            mustVisit[i]=required.contains(s.coords());
            power[i]=power(s)*EFFICIENCY;tie[i]=penalty(s);
            // A small ranking penalty for relying on the last reported open plug.
            // This is not a measured queue and is excluded from the displayed ETA.
            if(s.status!=null && s.status.valid(stamp) && s.status.free==1)risk[i]=2;
            // Preferences affect the selection only. Keep all other sites eligible.
            if(hasPreferences && !favourite(s))risk[i]+=5;
        }
        // Each candidate departure has just one energy cost to check-in,
        // independent of the charger chosen on the far side.
        double[] portNeed=new double[end];
        double port=guide.road.checkInAt;
        if(checkInTarget>0 && port>progress)
            for(int j=0;j<end && where[j]<port;j++)portNeed[j]=toCheckIn(where[j],out[j]);
        Guide.Leg[] sections=new Guide.Leg[end+1],tails=new Guide.Leg[end+1];
        int lastRequired=0;
        for(int i=1;i<=end;i++){
            // No edge can jump over a chosen site. Continue optimising both
            // sides of it, including any earlier charges needed to get there.
            if(mustVisit[i-1])lastRequired=i-1;
            sections[i]=guide.leg(where[i-1],where[i],pace,factor);
            tails[i]=new Guide.Leg();
            for(int j=i-1;j>=lastRequired;j--)tails[j]=sections[j+1].then(tails[j+1]);
            Stop next=i==end?null:pool.get(i-1);
            List<Label> options=states.get(i);
            for(int j=lastRequired;j<i;j++){
                if(states.get(j).isEmpty() || where[i]<=where[j])continue;
                if(j==0){
                    String first=nextId.isEmpty() && parked==null?firstId:nextId;
                    if(!first.isEmpty() && (next==null || !next.coords().equals(first)))continue;
                }
                Guide.Leg leg=tails[j].detours(out[j]*.32,into[i]*.32);
                if(where[i]>=port)leg.checkInNeed=portNeed[j];
                double need=leg.need(i==end?destination:reserve,reserve,capacity);
                if(need>(j==0 && parked==null?soc:100))continue;
                int goal=departureTarget(leg,need);
                for(Label prev:states.get(j)){
                    boolean charge=(j>0 || parked!=null) && goal>prev.arrival;
                    if(j>0 && !charge && !mustVisit[j] && !(next==null && prev.previous.stop==null && !firstId.isEmpty()))continue;
                    int dwell=charge?(j==0?0:3)+minutes(prev.arrival,goal,capacity,power[j]):0;
                    double arrival=leg.arrival(charge?goal:prev.arrival,capacity);
                    double time=prev.time+dwell+risk[i]+(next==null?0:next.delay());
                    // Prefer moving charging past check-in when that helps meet
                    // a lower target. Ranking only, never added to the ETA.
                    if(charge && leg.checkInNeed>0)time+=Math.max(0,goal-Math.ceil(leg.checkInNeed))*.6;
                    Label test=new Label(prev,next,arrival,time,prev.preference+tie[i]+(charge?Math.max(0,goal-preferredTarget):0));
                    boolean worse=false;
                    for(Label old:options)if(old.arrival>=arrival-1e-6 && old.beats(test)){worse=true;break;}
                    if(worse)continue;
                    for(int k=options.size()-1;k>=0;k--){
                        Label old=options.get(k);
                        if(arrival>=old.arrival-1e-6 && test.beats(old))options.remove(k);
                    }
                    options.add(test);
                }
            }
        }
        Label best=null;
        for(Label candidate:states.get(end))if(best==null||candidate.beats(best))best=candidate;
        possible=best!=null;
        if(possible)for(Label t=best.previous;t.stop!=null;t=t.previous)selected.add(0,t.stop);
        if(possible && parked!=null)selected.add(0,parked);
    }
    double power(Stop s){
        try{
            double kw=Double.parseDouble(s.power.replace(',','.').split("[^0-9.]")[0]);
            return Math.min(maxChargeKw,kw>0?kw:35);
        }catch(Exception ignore){return Math.min(maxChargeKw,35);}
    }
    Guide.Leg leg(double a,double b,double before,double after){
        Guide.Leg result=guide.leg(a,b,pace,factor).detours(before*.32,after*.32);
        return withCheckIn(result,a,b,before);
    }
    // Reuse the common prefix when assessing many alternatives beyond the port.
    private Map<Double,Guide.Leg> portLegs;
    double toCheckIn(double from,double exit){
        if(portLegs==null)portLegs=new HashMap<>();
        Guide.Leg prefix=portLegs.computeIfAbsent(from,start->guide.leg(start,guide.road.checkInAt,pace,factor));
        return prefix.detours(exit*.32,0).need(checkInTarget,reserve,capacity);
    }
    Guide.Leg withCheckIn(Guide.Leg result,double from,double to,double exit){
        double port=guide.road.checkInAt;
        if(checkInTarget>0 && from<port && port<=to)result.checkInNeed=toCheckIn(from,exit);
        return result;
    }
    int departureTarget(Guide.Leg leg,double required){
        // Manual check-in targets replace the optional buffer, never the reserve.
        return leg.checkInNeed>0?Math.min(100,(int)Math.ceil(required-1e-7)):target(required);
    }
    double needed(Guide.Leg l,double goal){return l.need(goal,reserve,capacity);}
    // Reprice only the current leg, using exactly the same speed curve,
    // terrain, temperature, weather and reserve constraints as the plan.
    // A proposed stop is never credited until its route has been accepted.
    int ceiling(Stop next,boolean metric){
        double end=next==null?guide.road.miles:next.plannedAt;
        if(!(end>progress&&end<=guide.road.miles+.001&&capacity>0&&soc>=0&&soc<=100))return 0;
        double motorway=0;
        for(Guide.Turn t:guide.steps){
            if(t.at>=end)break;
            if(t.motorway&&!t.carried&&t.length>=1)
                motorway+=Math.max(0,Math.min(t.at+t.length,end)-Math.max(t.at,progress));
        }
        int upper=metric?130:70,lower=metric?80:50;
        double port=guide.road.checkInAt;
        for(int v=upper;v>=lower;v-=5){
            double speed=metric?v:v*Guide.KM;
            Guide.Leg leg=guide.leg(progress,end,speed,factor);
            if(checkInTarget>0&&progress<port&&port<=end)
                leg.checkInNeed=needed(guide.leg(progress,port,speed,factor),checkInTarget);
            if(soc>=needed(leg,next==null?destination:reserve))return motorway>=1?v:-1;
            if(motorway==0)break;
        }
        return 0;
    }
    double direct(double at,double extra){return leg(progress,at,0,extra).arrival(soc,capacity);}
    // Only the next inbound leg. An active route already includes the access road.
    void nextArrival(JSONObject plan,Traffic traffic)throws JSONException{
        JSONArray rows=plan.getJSONArray("rows");
        JSONObject next=rows.optJSONObject(atCharger?1:0);
        if(next==null || guide.steps.isEmpty())return;
        double at=progress+next.getDouble("along");
        double travel=guide.eta(progress,pace)-guide.eta(at,pace);
        if(traffic!=null)travel+=traffic.delayMinutes(progress,at);
        if(!plan.getBoolean("active"))travel+=next.optDouble("accessMinutes",0);
        if(atCharger){
            JSONObject current=rows.getJSONObject(0);
            if(current.optBoolean("tooFar"))return;
            travel+=current.getInt("minutes");
        }
        if(Double.isFinite(travel) && travel>=0)next.put("etaMinutes",travel);
    }
    JSONObject report(List<Stop> active)throws Exception{
        return report(active,null);
    }
    // Validate a prospective road without changing any live stop's checkpoint.
    JSONObject report(List<Stop> active,List<Double> checkpoints)throws Exception{
        boolean routed=!active.isEmpty();
        List<Stop> path=routed?active:selected;
        JSONArray rows=new JSONArray();
        double from=progress,charge=soc,previousOut=0,gbp=0,eur=0,detours=0,billed=0;
        double port=guide.road.checkInAt,portPct=Double.NaN;
        minutes=0;
        for(int i=0;i<path.size();i++){
            Stop s=path.get(i);
            Stop next=i+1<path.size()?path.get(i+1):null;
            double at=Math.max(from,checkpoints!=null?checkpoints.get(i):routed?s.plannedAt:s.along);
            double to=next==null?guide.road.miles:checkpoints!=null?checkpoints.get(i+1):routed?next.plannedAt:next.along;
            if(from<=port && port<=at && !Double.isFinite(portPct))
                portPct=leg(from,port,previousOut,0).arrival(charge,capacity);
            Guide.Leg inbound=leg(from,at,previousOut,routed?0:s.extraIn());
            Guide.Leg onward=leg(at,to,routed?0:s.extraOut(),routed||next==null?0:next.extraIn());
            double arrive=inbound.arrival(charge,capacity);
            double required=needed(onward,next==null?destination:reserve);
            int target=departureTarget(onward,required);
            boolean here=i==0 && (routed?atCharger:s==startSite);
            boolean safe=required<=100 && (here || (charge>=needed(inbound,reserve)-.00001 && !unavailable(s)));
            if(!safe)possible=false;
            Tariffs.Rate price=tariffs.forSite(s);
            double rate=here && netRate>0?Math.min(netRate,power(s)):EFFICIENCY*power(s);
            boolean shifted=false;
            // Buy more at the cheaper stop only if the next stop still needs energy,
            // the currencies match, and the change does not add charging minutes.
            if(safe && onward.checkInNeed==0 && next!=null && target<preferredTarget && target>arrive){
                Tariffs.Rate later=tariffs.forSite(next);
                if(price.unit.equals(later.unit) && price.value<later.value){
                    Stop following=i+2<path.size()?path.get(i+2):null;
                    double until=following==null?guide.road.miles:checkpoints!=null?checkpoints.get(i+2):routed?following.plannedAt:following.along;
                    Guide.Leg laterLeg=leg(to,until,routed?0:next.extraOut(),routed||following==null?0:following.extraIn());
                    int after=departureTarget(laterLeg,needed(laterLeg,following==null?destination:reserve));
                    double nextRate=power(next)*EFFICIENCY;
                    int base=minutes(arrive,target,capacity,rate)+minutes(onward.arrival(target,capacity),after,capacity,nextRate);
                    for(int goal=preferredTarget;goal>target;goal--){
                        double there=onward.arrival(goal,capacity);
                        if(there>=after)continue;
                        if(minutes(arrive,goal,capacity,rate)+minutes(there,after,capacity,nextRate)<=base){
                            target=goal;shifted=true;break;
                        }
                    }
                }
            }
            // A local choice affects dwell, cost and downstream arrivals, never the car preference.
            int automatic=target,minimumTarget=Math.max(1,(int)Math.ceil(required-1e-7));
            if(here && atCharger && safe && stopTarget>0 && stopTarget<=100){
                target=Math.max(minimumTarget,stopTarget);
                shifted=false;
            }
            double add=Math.max(0,target-Math.max(0,arrive));
            double metered=capacity*add/100/EFFICIENCY,cost=price.cost(metered);
            if(price.unit.equals("GBP"))gbp+=cost;else eur+=cost;
            billed+=metered;
            if(!routed)detours+=s.delay();
            int dwell=add==0?0:(here?0:3)+minutes(Math.max(0,arrive),target,capacity,rate);
            minutes+=dwell;
            Guide.Forecast ahead=i==(atCharger?1:0)?forecast:null;
            Guide.Leg direct=guide.leg(progress,at,pace,factor,ahead).detours(0,routed?0:s.extraIn()*.32);
            withCheckIn(direct,progress,at,0);
            if(ahead!=null)ahead.values[ahead.values.length-1]=direct.arrival(soc,capacity);
            rows.put(Availability.describe(s,stamp).put("autoTarget",automatic).put("minimumTarget",minimumTarget)
                .put("atStart",here).put("requiredPct",here?0:needed(direct,reserve)).put("reachable",here || soc>=needed(direct,reserve))
                .put("id",s.coords()).put("name",s.name).put("brand",s.network()).put("logo",s.logo).put("teslaSite",s.teslaSite)
                .put("lat",s.lat).put("lon",s.lon).put("arrival",arrive).put("along",at-progress)
                .put("accessMinutes",routed||s.extra<=0?0:s.delay()*Math.min(1,s.extraIn()/s.extra))
                .put("directPct",direct.arrival(soc,capacity)).put("power",s.power).put("limitKw",power(s))
                .put("service",s.service).put("motorwayService",s.motorwayService).put("access",s.access)
                .put("offset",s.missingDetour?null:s.offset).put("extra",s.missingDetour?null:s.extra)
                .put("detourMinutes",s.missingDetour?null:Math.ceil(s.delay())).put("preferredSite",favourite(s)).put("rateSource",price.source).put("rateTime",price.checked).put("rate",price.value).put("currency",price.unit).put("cost",cost).put("metered",metered).put("shifted",shifted)
                .put("kwh",capacity*add/100).put("target",target).put("minutes",dwell).put("distance",Math.max(0,(routed||s.distance<=0?at:s.distance)-progress))
                .put("tooFar",required>100).put("full",!here && unavailable(s)).put("safe",safe).put("leg",at-from+previousOut+(routed?0:s.extraIn())));
            from=at;charge=Math.max(arrive,target);previousOut=routed?0:s.extraOut();
        }
        Guide.Leg last=leg(from,guide.road.miles,previousOut,0);
        finalPct=last.arrival(charge,capacity);
        if(charge<needed(last,destination)-.00001)possible=false;
        if(from<=port && port<=guide.road.miles && !Double.isFinite(portPct))
            portPct=leg(from,port,previousOut,0).arrival(charge,capacity);
        if(checkInTarget>0 && Double.isFinite(portPct) && portPct+1e-6<checkInTarget)possible=false;
        JSONObject report=new JSONObject();
        if(possible && Double.isFinite(portPct))report.put("checkInPct",Math.floor(portPct+1e-6));
        return report.put("rows",rows).put("active",routed).put("possible",possible)
            .put("gbp",gbp).put("eur",eur).put("metered",billed).put("detours",detours)
            .put("finalPct",finalPct).put("minutes",minutes);
    }
}
