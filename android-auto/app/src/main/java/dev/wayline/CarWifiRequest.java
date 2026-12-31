package dev.wayline;

import android.annotation.TargetApi;
import android.content.Context;
import android.net.ConnectivityManager;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.wifi.WifiNetworkSpecifier;
import android.os.Handler;
import android.os.Looper;
import java.net.UnknownHostException;
import java.util.Collections;

/** One explicit, local-only Wi-Fi request. All transitions run on the main
 * thread. Keep just the callback for the connection, never the QR payload,
 * an Activity or an Android network binding for the whole process. */
final class CarWifiRequest extends ConnectivityManager.NetworkCallback {
    private static CarWifiRequest active;
    private static String message="";
    private final ConnectivityManager cm;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final Runnable timeout=()->fail("Connection timed out. Reopen Pair a phone and scan again.");
    private Network network;
    private boolean requested;
    private CarWifiRequest(ConnectivityManager manager){cm=manager;}
    static boolean held(){return active!=null;}
    static boolean joining(){return active!=null&&active.network==null;}
    static String status(){return message;}
    static void stop(){
        CarWifiRequest old=active;
        active=null;message="";
        if(old==null)return;
        old.ui.removeCallbacks(old.timeout);
        if(old.requested){
            try{old.cm.unregisterNetworkCallback(old);}
            catch(IllegalArgumentException|SecurityException ignored){/* Android already released it. */}
        }
    }
    private void fail(String reason){
        if(active!=this)return;
        stop();message=reason;
    }
    @TargetApi(29)
    static NetworkRequest request(CarCode code){
        WifiNetworkSpecifier wifi=new WifiNetworkSpecifier.Builder().setSsid(code.name)
            .setWpa2Passphrase(code.passphrase).build();
        return new NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI)
            .removeCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET).setNetworkSpecifier(wifi).build();
    }
    @TargetApi(29)
    static void start(Context context,CarCode code){
        if(active!=null)return;
        Context app=context.getApplicationContext();
        // A second Android request can evict wireless Android Auto. Leave an
        // existing link alone. The protocol still checks BSSID and signatures.
        if(!NbtWifi.suggestion(app).isEmpty()){
            message="Car Wi-Fi is already connected. Use that connection.";
            return;
        }
        ConnectivityManager manager=app.getSystemService(ConnectivityManager.class);
        if(manager==null){message="Open Wi-Fi settings and connect manually.";return;}
        CarWifiRequest link=new CarWifiRequest(manager);
        active=link;
        message="Choose Connect in Android to join the car’s Wi-Fi.";
        try{
            manager.requestNetwork(request(code),link,link.ui,30000);
            link.requested=true;
            link.ui.postDelayed(link.timeout,35000);
        }catch(RuntimeException rejected){
            link.fail("Android could not start the connection. Check Wi-Fi or join manually.");
        }
    }
    @Override public void onLinkPropertiesChanged(Network n,LinkProperties properties){
        if(this!=active||network!=null)return;
        try{
            String host=NbtWifi.suggest(Collections.singleton(properties));
            if(host.isEmpty())return;
            network=n;
            ui.removeCallbacks(timeout);
            message="Car Wi-Fi connected.";
        }catch(UnknownHostException refused){fail("Check the network and try again.");}
    }
    @Override public void onLost(Network n){
        if(network==null||network.equals(n))fail("Car Wi-Fi disconnected.");
    }
    @Override public void onUnavailable(){fail("Wi-Fi connection cancelled. Scan again or connect manually.");}
}
