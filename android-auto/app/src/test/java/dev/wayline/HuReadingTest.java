package dev.wayline;

import static org.junit.Assert.*;
import java.nio.charset.StandardCharsets;
import java.util.Scanner;
import org.junit.Test;

public final class HuReadingTest {
    // Real NBT SDK page produced by tests/service.py with a simulated SME and DSC.
    static String page(){
        try(Scanner in=new Scanner(HuReadingTest.class.getResourceAsStream("/ev1.txt"),StandardCharsets.UTF_8.name())){
            return in.useDelimiter("\\A").next().replace("\r","")+"\n";
        }
    }
    static HuReading example(long now){return HuReading.parse(page(),1798477750L,now);}
    @Test public void desktopToPhone(){
        HuReading h=example(90000);
        assertNotNull(h);assertEquals('S',h.source);assertEquals(67.3,h.soc,0);
        assertEquals(156,h.rangeKm,0);assertEquals(8,h.outside,0);
        assertEquals(41.096,h.volts*h.amps/1000,.01);
        assertEquals(193,h.low*10,.001);assertEquals(20.2,h.temp,0);
        assertEquals(21.2,h.high,0);assertEquals(15,h.delta,0);
        assertEquals(2.25,h.bar[0],0);assertEquals(17,h.tyre[3],0);
        assertEquals(358194989L,h.powerId);
        assertTrue(h.level(94999));assertTrue(h.power(95999));assertFalse(h.power(96000));
        assertFalse(h.level(97000));assertFalse(h.thermal(97000));assertFalse(h.live(80000));
    }
    @Test public void refusePartialReplayedOrUntrustedResponses(){
        String p=page();
        for(String q:new String[]{p.replace("ready","unavailable"),p+p,p.replace("TY1 1798477750","TY1 1798477751"),
             p.replace(" 673 "," 1001 "),p.replace(" 673 "," 0.2 "),p.replace(" 193 "," 212 "),p.replace(" 2250 "," 6300 "),
             p.replace(" 36924 "," -9999 "),p.replace(" 1113 "," NaN "),p.replace(" 15 6"," 15 25"),p.replace(" 1113 "," 6001 "),
             p.replace("EV1","EV3"),p.replace(" S "," z "),p.replace(" 673 "," -9999 ")}){
            assertNull(q,HuReading.parse(q,1798477750L,90000));
        }
        assertNull(HuReading.parse(p,1798477757L,90000));
        assertNull(HuReading.parse(p,1798477747L,90000));
        assertNull(HuReading.parse(null,1798477750L,90000));
    }
    @Test public void countdownCannotExtendBatteryFreshness(){
        String line="text\tWayline LS1 1798477750 61\n";
        String p=page()+line;
        HuReading h=HuReading.parse(p,1798477750L,90000);
        assertNotNull(h);assertEquals(2,h.linkMinutes(90000));assertEquals(1,h.linkMinutes(91000));
        assertFalse(h.live(97000));
        assertNull(HuReading.parse(p+line,1798477750L,90000));
        assertNull(HuReading.parse(p.replace(" 61\n"," 7201\n"),1798477750L,90000));
        h=HuReading.parse(p.replace(" 61\n"," 2\n"),1798477750L,90000);
        assertTrue(h.live(91999));assertFalse(h.live(92000));
        assertEquals(0,example(90000).linkMinutes(90000));
    }
    @Test public void zeroIsValidAndMissingStaysMissing(){
        String p="COMPANION\tready\ntext\tWayline EV1 1798477750 X -9999 -1 -9999 -35 -9999 -9999 -1 0 -9999 -9999 -9999 -1 -9999 -1\n";
        HuReading h=HuReading.parse(p,1798477751L,90000);
        assertNotNull(h);assertTrue(Double.isNaN(h.soc));assertFalse(h.level(90001));
        assertFalse(h.power(90001));assertFalse(h.thermal(90001));assertEquals(-3.5,h.outside,0);
        h=HuReading.parse(p.replace("X -9999 -1","S 0 14"),1798477750L,90000);
        assertTrue(h.level(90000));assertFalse(h.level(91000));assertEquals(0,h.soc,0);
        HuReading c=HuReading.parse(page().replace(" S 673 1 "," C 400 59 "),1798477750L,90000);
        assertTrue(c.level(90000));assertFalse(c.level(91000));assertEquals('C',c.source);
        assertEquals(-111.3,HuReading.parse(page().replace(" 1113 "," -1113 "),1798477750L,90000).amps,0);
    }
}
