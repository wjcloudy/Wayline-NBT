package dev.wayline;

import android.content.Context;
import java.io.IOException;
import java.net.HttpURLConnection;
import java.net.URL;

/** The test APK has no network resolver for a physical car. */
final class NbtWifi {
    final String bssid="";
    private NbtWifi(){}
    static void release(){}
    static NbtWifi resolve(Context c,String host,String expected)throws IOException{
        throw new IOException("Car Wi-Fi is disabled in Wayline SIM");
    }
    HttpURLConnection open(Context c,String host,URL url)throws IOException{
        throw new IOException("Car Wi-Fi is disabled in Wayline SIM");
    }
}
