package dev.wayline;

import java.net.InetAddress;
import android.net.*;
import android.content.Context;
import org.junit.Test;
import static org.junit.Assert.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
public class NbtWifiTest {
    private static final String CAR="12:34:56:78:ab:cd", HOME="20:34:56:78:12:34";
    @Test public void avoidPrimaryWhenAndroidAutoHoldsASecondNetwork()throws Exception{
        assertEquals(CAR,NbtWifi.identity(CAR.toUpperCase(),2,HOME,CAR));
        assertEquals(CAR,NbtWifi.identity(CAR,2,HOME,null));
        assertEquals(CAR,NbtWifi.identity(null,1,CAR,CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.identity(null,2,CAR,CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.identity(HOME,2,CAR,CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.identity("02:00:00:00:00:00",2,CAR,CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.identity("ff:ff:ff:ff:ff:ff",1,null,null));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.identity(null,1,HOME,CAR));
    }
    @Test public void onlyManagerLinksOnTheSelectedInterface()throws Exception{
        InetAddress car=InetAddress.getByName("172.16.222.1");
        assertFalse(NbtWifi.sharesSubnet(car,24,car));
        assertTrue(NbtWifi.sharesSubnet(InetAddress.getByName("172.16.222.3"),24,car));
        assertTrue(NbtWifi.sharesSubnet(InetAddress.getByName("172.16.222.3"),28,car));
        assertFalse(NbtWifi.sharesSubnet(InetAddress.getByName("172.16.222.210"),25,car));
        assertFalse(NbtWifi.sharesSubnet(InetAddress.getByName("172.16.224.3"),16,car));
        assertFalse(NbtWifi.sharesSubnet(InetAddress.getByName("::1"),64,car));
        Context app=RuntimeEnvironment.getApplication();
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.resolve(app,"127.0.0.1:8080",CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.resolve(app,"172.16.222.1:5277",CAR));
        assertThrows(NbtProtocol.Problem.class,()->NbtWifi.resolve(app,NbtLink.DIRECT,CAR));
    }
}
