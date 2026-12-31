package dev.wayline;

import android.content.*;
import android.location.*;
import android.media.AudioManager;
import android.os.*;
import android.view.KeyEvent;
import java.util.*;
import java.lang.ref.WeakReference;
import java.util.concurrent.atomic.AtomicBoolean;

/** All three opt-ins share one serial transport. Only a visible setup screen
 * can accept an explicit phone review. A notification-backed navigation
 * connection can answer a dial search or route without opening an activity. */
final class NbtControls {
    private static final Handler main=new Handler(Looper.getMainLooper());
    private static volatile WeakReference<NbtScreen> current=new WeakReference<>(null);
    private static NbtScreen screen(){return current.get();}
    private static volatile long start;
    private static volatile int generation;
    private static volatile long next,beat;
    private static final AtomicBoolean checking=new AtomicBoolean();
    private static final LinkedHashSet<Integer> handled=new LinkedHashSet<>();
    private static volatile String message="";
    static boolean enabled(){return start!=0;}
    static String state(){
        if(enabled()||NbtNavigation.running())return message;
        String reason=NbtNavigation.status();
        return reason.isEmpty()?"Start the link before searching on iDrive.":reason;
    }
    static void attach(NbtScreen page){current=new WeakReference<>(page);next=beat=0;}
    static void detach(NbtScreen page){
        if(screen()!=page)return;
        current.clear();
        if(enabled()&&Drive.active==null)stop();
    }
    static void stop(){if(enabled())changeOwner();}
    static void changeOwner(){
        generation++;start=next=beat=0;
        message=NbtNavigation.running()?"Connecting to iDrive…":"Controls are off";
    }
    static void start(NbtScreen page){
        if(!NbtLink.paired(page)||screen()!=page||NbtNavigation.running())return;
        changeOwner();start=utc();
        message="Connecting to Wayline on iDrive…";poll(page);
    }
    private static long utc(){return System.currentTimeMillis()/1000;}
    private static boolean authorised(NbtNavigation nav){return nav!=null&&nav.permitted();}
    private static boolean permitted(int rev,Context app,NbtMusic music,NbtNavigation nav){
        return generation==rev&&music==NbtMusic.session()&&nav==NbtNavigation.session()&&NbtLink.paired(app)&&
            ((enabled()&&(screen()!=null||Drive.active!=null))||authorised(nav)||(music!=null&&music.permitted()));
    }
    static int mode(boolean route,boolean review,boolean media){
        return route?(media?3:4):review?2:media?1:0;
    }
    static int mode(boolean route,boolean review,boolean media,boolean traffic){
        return traffic&&route?(media?6:5):mode(route,review,media);
    }
    private static boolean review(NbtScreen page){return enabled()&&page!=null&&screen()==page;}
    private static boolean media(Context app,char action){
        AudioManager a=(AudioManager)app.getSystemService(Context.AUDIO_SERVICE);
        if(a==null)return false;
        int code=action=='B'?KeyEvent.KEYCODE_MEDIA_PREVIOUS:action=='N'?KeyEvent.KEYCODE_MEDIA_NEXT:
                 action=='T'?KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE:0;
        if(code==0)return false;
        a.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN,code));
        a.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_UP,code));
        return true;
    }
    private static List<NbtRequest.Place> find(Context app,String name)throws Exception{
        if(!Geocoder.isPresent())throw new java.io.IOException();
        List<Address> matches=new Geocoder(app,Locale.UK).getFromLocationName(name,5);
        List<NbtRequest.Place> out=new ArrayList<>();
        if(matches!=null)for(Address a:matches){
            if(out.size()>=5)break;
            if(!a.hasLatitude()||!a.hasLongitude()||Math.abs(a.getLatitude())>85||Math.abs(a.getLongitude())>180)continue;
            String s=a.getAddressLine(0);
            if(s==null||s.trim().isEmpty())s=name;
            out.add(new NbtRequest.Place(s,a.getLatitude(),a.getLongitude()));
        }
        return out;
    }
    // No request from the car starts a service or wakes a screen. Explicit
    // transfers have priority over polling.
    static void poll(Context context){
        long tick=SystemClock.elapsedRealtime();
        NbtMusic music=NbtMusic.session();
        NbtNavigation nav=NbtNavigation.session();
        if((!enabled()&&music==null&&nav==null)||tick<next||NbtLink.busy()||!checking.compareAndSet(false,true))return;
        next=tick+1150;
        Context app=context.getApplicationContext();
        int rev=generation;
        NbtScreen owner=enabled()?screen():null;
        NbtLink.worker.execute(()->{
            try{
                if(!permitted(rev,app,music,nav))return;
                NbtProtocol client=NbtLink.connect(app);
                String response=client.page();
                if(!permitted(rev,app,music,nav))return;
                if(!response.startsWith("COMPANION\tready\n")){
                    message="Open Wayline on iDrive and grant Companion access.";
                    if(music!=null)music.problem(message);
                    return;
                }
                if(nav!=null)nav.connected();
                NbtRequest request=NbtRequest.read(response,utc(),0);
                int result=0,id=0;
                boolean openReview=false;
                if(request!=null&&handled.add(request.id)){
                    if(handled.size()>48)handled.remove(handled.iterator().next());
                    id=request.id;
                    try{
                        boolean route=authorised(nav)&&request.at>=nav.since;
                        boolean setup=review(owner)&&request.at>=start;
                        switch(request.kind){
                            case 'R':
                                if(!route){result=5;break;}
                                message="Calculating your iDrive route…";
                                Road road=Network.route(request.endpoint(0),request.endpoint(1));
                                if(!permitted(rev,app,music,nav)||!authorised(nav))return;
                                org.json.JSONObject profile=AutoProfile.saved(app);
                                byte[] preview=request.preview(road,utc(),AutoProfile.vehicle(profile),
                                        Speeds.mph(profile.optInt("targetMph",70))*Guide.KM);
                                if(!permitted(rev,app,music,nav)||!authorised(nav)||utc()-request.at>52)return;
                                client.put("preview.wlr",preview);
                                if(nav.traffic())nav.incidents.remember(request.id,road);
                                result=1;
                                break;
                            case 'I':
                                if(!route||!nav.traffic()){result=5;break;}
                                NbtIncidents.Query query=nav.incidents.take(request,SystemClock.elapsedRealtime());
                                if(query==null){result=2;break;}
                                String token=TrafficKey.read(app);
                                if(!permitted(rev,app,music,nav)||!nav.traffic())return;
                                Traffic current=Traffic.fetch(query.road,query.progress,query.here,token,TrafficMeter.open(app));
                                byte[] feed=NbtTrip.incidents(query.id,utc(),query.road,query.progress,current);
                                if(!permitted(rev,app,music,nav)||!nav.traffic()||utc()-request.at>40)return;
                                client.put("preview.wlf",feed);
                                result=1;
                                break;
                            case 'F':
                                if(!route&&!setup){result=5;break;}
                                List<NbtRequest.Place> hits=find(app,request.value);
                                if(!permitted(rev,app,music,nav)||(!authorised(nav)&&!review(owner))||utc()-request.at>18)return;
                                client.put("places.wlp",request.results(hits,utc()));
                                result=hits.isEmpty()?2:1;
                                break;
                            case 'G':
                                openReview=setup;
                                result=setup?4:5;
                                break;
                            default:
                                if(!permitted(rev,app,music,nav))return;
                                if(music!=null&&music.permitted()&&request.at>=music.since)
                                    result=music.command(request.kind)?1:3;
                                else if(music==null&&enabled()&&request.at>=start)
                                    result=media(app,request.kind)?1:3;
                                else result=5;
                        }
                    }catch(Exception unsupported){result=3;}
                }
                if(!permitted(rev,app,music,nav))return;
                if(id!=0||tick>=beat){
                    int capability=mode(authorised(nav),review(owner),enabled()||(music!=null&&music.permitted()),nav!=null&&nav.traffic());
                    client.controlEvent(NbtRequest.event(utc(),id,result,capability));
                    beat=tick+4200;
                }
                if(music!=null&&permitted(rev,app,music,nav))music.publish(client);
                message=result==3?"Request failed. Check mobile data and car Wi-Fi.":
                    nav!=null&&nav.traffic()?"iDrive navigation and traffic enabled. Incidents update during guidance.":
                    authorised(nav)?"Navigation active. Select a charger on iDrive to start guidance. You can lock your phone.":
                    "Connected for this session. Confirm new trips on this phone.";
                if(openReview)main.post(()->{
                    if(review(owner)&&permitted(rev,app,music,nav)&&!owner.isFinishing()&&utc()-request.at<=18){
                        stop();
                        owner.startActivity(new Intent(owner,Main.class).setAction(Intent.ACTION_SEND)
                            .setType("text/plain").putExtra(Intent.EXTRA_TEXT,request.value));
                    }
                });
            }catch(Exception ex){
                if(permitted(rev,app,music,nav)){
                    message=NbtLink.explain(ex);
                    if(music!=null)music.problem(message);
                    next=SystemClock.elapsedRealtime()+4500;
                }
            }finally{checking.set(false);}
        });
    }
}
