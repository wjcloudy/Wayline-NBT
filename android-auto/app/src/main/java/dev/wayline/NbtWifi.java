package dev.wayline;

import android.annotation.TargetApi;
import android.content.Context;
import android.net.*;
import android.net.Network;
import android.net.wifi.WifiInfo;
import android.net.wifi.WifiManager;
import android.os.*;
import java.io.IOException;
import java.net.*;
import java.util.Locale;

/** Reuse an existing local network. Never request a Wi-Fi switch, change the
 * process default, scan for cars or send a request to an unverified peer. */
final class NbtWifi {
    final Network network;
    final String bssid;
    private NbtWifi(Network network,String bssid){this.network=network;this.bssid=bssid;}

    static String normal(String value){
        if(value==null||!value.matches("(?i)([0-9a-f]{2}:){5}[0-9a-f]{2}"))return "";
        String b=value.toLowerCase(Locale.ROOT);
        if(b.equals("02:00:00:00:00:00")||b.equals("00:00:00:00:00:00")||
            (Integer.parseInt(b.substring(0,2),16)&1)!=0)return "";
        return b;
    }
    static boolean sharesSubnet(InetAddress ip,int prefix,InetAddress car){
        if(!(ip instanceof Inet4Address)||!(car instanceof Inet4Address)||prefix<16||prefix>31)return false;
        byte[] phone=ip.getAddress(),peer=car.getAddress();
        // Only the selected Manager /24, even when Android reports a wider mask.
        return phone[0]==peer[0]&&phone[1]==peer[1]&&phone[2]==peer[2]&&phone[3]!=peer[3]&&
            (prefix<=24||(((phone[3]^peer[3])&255) >>> (32-prefix))==0);
    }
    // UI hint only. A subnet can suggest the transport, never a trusted car.
    // No packets, Wi-Fi scans or BSSIDs are needed before the user requests a code.
    static String suggest(Iterable<LinkProperties> links)throws UnknownHostException{
        String choice="";
        for(LinkProperties lp:links){
            if(lp==null)continue;
            for(String host:new String[]{NbtLink.DIRECT,NbtLink.HOTSPOT}){
                InetAddress target=InetAddress.getByName(host.split(":")[0]);
                for(LinkAddress address:lp.getLinkAddresses()){
                    if(!sharesSubnet(address.getAddress(),address.getPrefixLength(),target))continue;
                    if(!choice.isEmpty())return ""; // More than one possible link
                    choice=host;
                    break;
                }
            }
        }
        return choice;
    }
    private static boolean wifi(NetworkCapabilities cap){
        return cap!=null&&cap.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)&&
            !cap.hasTransport(NetworkCapabilities.TRANSPORT_VPN);
    }
    @SuppressWarnings("deprecation")
    static String suggestion(Context context){
        try{
            ConnectivityManager cm=context.getApplicationContext().getSystemService(ConnectivityManager.class);
            if(cm!=null){
                java.util.List<LinkProperties> links=new java.util.ArrayList<>();
                for(Network n:cm.getAllNetworks())
                    if(wifi(cm.getNetworkCapabilities(n)))links.add(cm.getLinkProperties(n));
                return suggest(links);
            }
        }catch(SecurityException|UnknownHostException unavailable){/* Manual selection remains available. */}
        return "";
    }
    static String identity(String specific,int count,String primary,String expected)throws IOException{
        String b=normal(specific);
        if(b.isEmpty()&&count==1)b=normal(primary);
        if(b.isEmpty())throw new NbtProtocol.Problem(-5);
        if(expected!=null&&!b.equals(expected))throw new NbtProtocol.Problem(-6);
        return b;
    }
    private static String from(NetworkCapabilities nc){
        if(Build.VERSION.SDK_INT>=29&&nc!=null&&nc.getTransportInfo() instanceof WifiInfo)
            return normal(((WifiInfo)nc.getTransportInfo()).getBSSID());
        return "";
    }
    @SuppressWarnings("deprecation")
    private static String singleWifi(Context c){
        WifiManager wm=(WifiManager)c.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        WifiInfo info=wm==null?null:wm.getConnectionInfo();
        return info==null?"":normal(info.getBSSID());
    }

    // On Android 12+ the primary WifiInfo can belong to the internet AP while
    // Android Auto owns the second link. Watch only the candidate car network.
    // Keep one passive callback across polls and release it after inactivity.
    @TargetApi(31)
    static final class Observation extends ConnectivityManager.NetworkCallback {
        final Network target;
        final ConnectivityManager manager;
        final Handler timer=new Handler(Looper.getMainLooper());
        private String value;
        private boolean lost;
        private static Observation current;
        private final Runnable expire=()->{
            synchronized(Observation.class){if(current==this)stop();}
        };
        Observation(ConnectivityManager m,Network n){
            super(FLAG_INCLUDE_LOCATION_INFO);
            manager=m;target=n;
        }
        @Override public synchronized void onCapabilitiesChanged(Network n,NetworkCapabilities nc){
            if(!target.equals(n))return;
            value=from(nc);notifyAll();
        }
        @Override public synchronized void onLost(Network n){
            if(target.equals(n)){lost=true;value="";notifyAll();}
        }
        static synchronized void stop(){
            Observation o=current;current=null;
            if(o==null)return;
            o.timer.removeCallbacks(o.expire);
            try{o.manager.unregisterNetworkCallback(o);}catch(IllegalArgumentException ignored){}
        }
        static synchronized String read(ConnectivityManager cm,Network n)throws IOException{
            if(current==null||!n.equals(current.target)||current.manager!=cm){
                stop();
                Observation o=new Observation(cm,n);
                NetworkRequest req=new NetworkRequest.Builder()
                    .addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build();
                cm.registerNetworkCallback(req,o);
                current=o;
            }
            Observation o=current;
            o.timer.removeCallbacks(o.expire);
            o.timer.postDelayed(o.expire,9000);
            synchronized(o){
                if(o.value==null&&Looper.myLooper()!=Looper.getMainLooper()){
                    try{o.wait(300);}
                    catch(InterruptedException ex){Thread.currentThread().interrupt();throw new IOException(ex);}
                    if(o.value==null)o.value="";
                }
                if(o.lost)throw new NbtProtocol.Problem(-6);
                return o.value;
            }
        }
    }
    static void release(){if(Build.VERSION.SDK_INT>=31)Observation.stop();}

    @SuppressWarnings("deprecation")
    static NbtWifi resolve(Context c,String host,String expected)throws IOException{
        if(!NbtLink.DIRECT.equals(host)&&!NbtLink.HOTSPOT.equals(host))throw new NbtProtocol.Problem(-6);
        ConnectivityManager cm=(ConnectivityManager)c.getApplicationContext().getSystemService(Context.CONNECTIVITY_SERVICE);
        InetAddress car=InetAddress.getByName(host.split(":")[0]);
        Network selected=null;
        String specific="";
        int count=0;
        if(cm!=null)for(Network n:cm.getAllNetworks()){
            NetworkCapabilities cap=cm.getNetworkCapabilities(n);
            if(!wifi(cap))continue;
            count++;
            LinkProperties lp=cm.getLinkProperties(n);
            if(lp==null)continue;
            for(LinkAddress addr:lp.getLinkAddresses()){
                if(!sharesSubnet(addr.getAddress(),addr.getPrefixLength(),car))continue;
                if(selected!=null)throw new NbtProtocol.Problem(-6);
                selected=n;specific=from(cap);break;
            }
        }
        if(selected==null)throw new NbtProtocol.Problem(-6);
        if(specific.isEmpty()&&Build.VERSION.SDK_INT>=31)specific=Observation.read(cm,selected);
        String primary=count==1&&normal(specific).isEmpty()?singleWifi(c):"";
        return new NbtWifi(selected,identity(specific,count,primary,expected));
    }
    HttpURLConnection open(Context c,String host,URL url)throws IOException{
        // Recheck both identity and network handle before every HTTP request,
        // including confirmation and every chunk of a long map transfer.
        if(!network.equals(resolve(c,host,bssid).network))throw new NbtProtocol.Problem(-6);
        return (HttpURLConnection)network.openConnection(url,java.net.Proxy.NO_PROXY);
    }
}
