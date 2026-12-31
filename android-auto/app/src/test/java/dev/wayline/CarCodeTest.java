package dev.wayline;

import android.content.Context;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.wifi.WifiNetworkSpecifier;
import com.google.zxing.BarcodeFormat;
import com.google.zxing.BinaryBitmap;
import com.google.zxing.RGBLuminanceSource;
import com.google.zxing.common.BitMatrix;
import com.google.zxing.common.HybridBinarizer;
import com.google.zxing.qrcode.QRCodeReader;
import com.google.zxing.qrcode.QRCodeWriter;
import org.junit.Test;
import static org.junit.Assert.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
public final class CarCodeTest {
    private static final String SAMPLE="WIFI:T:WPA;S:DEMO\\;NET\\:A;P:abc\\,xyz\\\\123;;";
    @Test public void cameraDataBuildsOnlyLocalWifiRequest()throws Exception{
        BitMatrix qr=new QRCodeWriter().encode(SAMPLE,BarcodeFormat.QR_CODE,320,320);
        int[] pixels=new int[320*320];
        for(int y=0;y<320;y++)for(int x=0;x<320;x++)pixels[y*320+x]=qr.get(x,y)?0xff000000:0xffffffff;
        BinaryBitmap image=new BinaryBitmap(new HybridBinarizer(new RGBLuminanceSource(320,320,pixels)));
        CarCode c=CarCode.parse(new QRCodeReader().decode(image).getText());
        assertNotNull(c);assertEquals("DEMO;NET:A",c.name);assertEquals("abc,xyz\\123",c.passphrase);
        NetworkRequest req=CarWifiRequest.request(c);
        assertTrue(req.hasTransport(NetworkCapabilities.TRANSPORT_WIFI));
        assertFalse(req.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET));
        assertTrue(req.getNetworkSpecifier() instanceof WifiNetworkSpecifier);
        assertFalse(c.toString().contains(c.passphrase));
        assertFalse(CarWifiRequest.held());
    }
    @Test public void refuseUrlsUnexpectedCredentialsAndAmbiguousFields(){
        for(String value:new String[]{null,"","http://example.org","WIFI:T:WPA;S:D;P:1234567;;",
            SAMPLE+"x",SAMPLE.replace("WPA","WEP"),SAMPLE.replace("T:","T:WPA;T:"),
            SAMPLE.replace("S:","S:demo;S:"),SAMPLE.replace("P:","H:true;P:"),
            SAMPLE.replace("xyz","xy\nz"),SAMPLE.replace("DEMO","\\z"),
            SAMPLE.replace("DEMO","012345678901234567890123456789012")}){
            assertNull(CarCode.parse(value));
        }
        assertNull(CarCode.parse("WIFI:T:WPA;S:;P:12345678;;"));
        assertNotNull(CarCode.parse("WIFI:P:12345678;T:WPA2;S:Demo;;"));
    }
    @Test public void cancellingWifiDoesNotSaveCredentialsOrGrantAccess(){
        Context app=RuntimeEnvironment.getApplication();
        NbtLink.prefs(app).edit().clear().commit();
        CarWifiRequest.start(app,CarCode.parse(SAMPLE));
        CarWifiRequest.stop();
        assertFalse(CarWifiRequest.held());assertFalse(CarWifiRequest.joining());
        assertFalse(NbtLink.pending());assertFalse(NbtLink.paired(app));
        assertTrue(NbtLink.prefs(app).getAll().isEmpty());
    }
}
