package dev.wayline;

import java.net.InetAddress;
import android.net.*;
import static org.robolectric.util.ReflectionHelpers.*;
import static org.robolectric.util.ReflectionHelpers.ClassParameter.from;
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
    // Android builds these objects for real links. Construct fixtures in Robolectric.
    private static LinkProperties link(String ip)throws Exception{
        LinkProperties properties=new LinkProperties();
        LinkAddress address=callConstructor(LinkAddress.class,from(InetAddress.class,InetAddress.getByName(ip)),from(int.class,24));
        callInstanceMethod(properties,"addLinkAddress",from(LinkAddress.class,address));
        return properties;
    }
    @Test public void connectedNetworkIsOnlyAHint()throws Exception{
        LinkProperties direct=link("172.16.222.12"),hotspot=link("172.16.224.25"),home=link("192.168.1.10");
        assertEquals(NbtLink.HOTSPOT,NbtWifi.suggest(java.util.Arrays.asList(hotspot,home)));
        assertEquals(NbtLink.DIRECT,NbtWifi.suggest(java.util.Arrays.asList(home,direct)));
        assertEquals("",NbtWifi.suggest(java.util.Arrays.asList(home,null)));
        assertEquals("",NbtWifi.suggest(java.util.Arrays.asList(hotspot,direct)));
        assertEquals("",NbtWifi.suggest(java.util.Arrays.asList(direct,direct)));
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
