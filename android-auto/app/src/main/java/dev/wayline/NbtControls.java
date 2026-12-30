package dev.wayline;

import android.content.*;
import android.location.*;
import android.media.AudioManager;
import android.os.*;
import android.view.KeyEvent;
import java.util.*;
import java.lang.ref.WeakReference;
import java.util.concurrent.atomic.AtomicBoolean;

/** Foreground place lookup and optional media keys on this paired car Wi-Fi
 * for a single session. Pausing the setup activity withdraws place access.
 * An existing Drive session can retain button control. The separately
 * consented YouTube Music link is never authority to search or start routes. */
final class NbtControls {
    private static final Handler main=new Handler(Looper.getMainLooper());
    private static volatile WeakReference<NbtScreen> current=new WeakReference<>(null);
    private static NbtScreen screen(){return current.get();}
    private static volatile long until,start;
    private static volatile boolean routes;
    private static volatile int generation;
    private static volatile long next,beat;
    private static final AtomicBoolean checking=new AtomicBoolean();
    private static final LinkedHashSet<Integer> handled=new LinkedHashSet<>();
    private static volatile String message="";
    static boolean enabled(){return SystemClock.elapsedRealtime()<until;}
    static String state(){return enabled()?message:"Controls are off";}
    static void attach(NbtScreen page){current=new WeakReference<>(page);next=beat=0;}
    static void detach(NbtScreen page){
        if(screen()!=page)return;
        current.clear();routes=false;
        if(Drive.active==null)stop();
    }
    static boolean canPreview(){return enabled()&&routes&&screen()!=null&&Drive.active==null;}
    static void stop(){generation++;until=0;start=0;routes=false;}
    static void start(NbtScreen page,boolean preview){
        if(!NbtLink.paired(page)||screen()!=page)return;
        generation++;routes=preview&&Drive.active==null;start=utc();until=SystemClock.elapsedRealtime()+7200000L;next=beat=0;
        message="Connecting to Wayline on iDrive…";poll(page);
    }
    private static long utc(){return System.currentTimeMillis()/1000;}
    private static boolean permitted(int rev,Context app,NbtMusic music){
        return generation==rev&&music==NbtMusic.session()&&NbtLink.paired(app)&&
            ((enabled()&&(screen()!=null||Drive.active!=null))||(music!=null&&music.permitted()));
    }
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
    // Called from the setup activity or the existing trip loop. Do not wake
    // another Android service. Route and map transfers take priority.
    static void poll(Context context){
        long tick=SystemClock.elapsedRealtime();
        NbtMusic music=NbtMusic.session();
        if((!enabled()&&music==null)||tick<next||NbtLink.busy()||!checking.compareAndSet(false,true))return;
        next=tick+1150;
        Context app=context.getApplicationContext();
        int rev=generation;
        NbtScreen owner=enabled()?screen():null;
        NbtLink.worker.execute(()->{
            try{
                if(!permitted(rev,app,music))return;
                NbtProtocol client=NbtLink.connect(app);
                String response=client.page();
                if(!permitted(rev,app,music))return;
                if(!response.startsWith("COMPANION\tready\n")){
                    message="Open Wayline on iDrive and grant Companion access.";
                    if(music!=null)music.problem(message);
                    return;
                }
                NbtRequest request=NbtRequest.read(response,utc(),music==null?start:Math.max(start,music.since));
                int result=0,id=0;
                boolean review=false;
                if(request!=null&&handled.add(request.id)){
                    if(handled.size()>48)handled.remove(handled.iterator().next());
                    id=request.id;
                    try{
                        if(request.kind=='R'){
                            if(!canPreview()||owner==null||owner!=screen())result=5;
                            else{
                                message="Calculating the requested route…";
                                Road road=Network.route(request.endpoint(0),request.endpoint(1));
                                if(!permitted(rev,app,music)||!canPreview()||owner!=screen())return;
                                org.json.JSONObject profile=AutoProfile.saved(app);
                        byte[] preview=request.preview(road,utc(),AutoProfile.vehicle(profile),
                            Speeds.mph(profile.optInt("targetMph",70))*Guide.KM);
                                if(!permitted(rev,app,music)||!canPreview()||owner!=screen())return;
                                client.put("preview.wlr",preview);
                                result=1;
                            }
                        }else if(request.kind=='G'||request.kind=='F'){
                            if(!enabled()||owner==null||screen()!=owner)result=5;
                            else if(request.kind=='F'){
                                List<NbtRequest.Place> hits=find(app,request.value);
                                if(!enabled()||!permitted(rev,app,music)||owner!=screen()||utc()-request.at>18)return;
                                client.put("places.wlp",request.results(hits,utc()));
                                result=hits.isEmpty()?2:1;
                            }else{
                                review=true;result=4;
                            }
                        }else if(permitted(rev,app,music)){
                            boolean sent=music==null?media(app,request.kind):music.command(request.kind);
                            result=sent?1:3;
                        }
                    }catch(Exception unsupported){result=3;}
                }
                if(!permitted(rev,app,music))return;
                if(id!=0||tick>=beat){
                    client.controlEvent(NbtRequest.event(utc(),id,result,!enabled()||screen()==null?1:canPreview()?3:2));
                    beat=tick+4200;
                }
                if(music!=null&&permitted(rev,app,music))music.publish(client);
                message=result==3?"This action is unavailable. Check permissions and connection.":
                    canPreview()?"Dial previews on. Confirm the route on iDrive.":"Connected for this session. Confirm new trips on this phone.";
                if(review)main.post(()->{
                    if(enabled()&&owner==screen()&&owner!=null&&permitted(rev,app,music)&&!owner.isFinishing()&&utc()-request.at<=18){
                        stop();
                        owner.startActivity(new Intent(owner,Main.class).setAction(Intent.ACTION_SEND)
                            .setType("text/plain").putExtra(Intent.EXTRA_TEXT,request.value));
                    }
                });
            }catch(Exception ex){
                if(permitted(rev,app,music)){
                    message=NbtLink.explain(ex);
                    if(music!=null)music.problem(message);
                    next=SystemClock.elapsedRealtime()+4500;
                }
            }finally{checking.set(false);}
        });
    }
}
