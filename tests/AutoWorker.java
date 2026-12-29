package dev.wayline;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.net.Proxy;
import java.security.KeyPairGenerator;
import java.security.spec.ECGenParameterSpec;

/** Phone half of auto_worker.py. Only runs against the disposable localhost worker. */
public final class AutoWorker {
    private static void check(boolean ok, String what) {
        if (!ok) throw new AssertionError(what);
    }

    private static HuReading reading(NbtProtocol link) throws Exception {
        String page = link.page();
        check(page.startsWith("COMPANION\tready\n"), "Expected a running publisher");
        return HuReading.parse(page, System.currentTimeMillis() / 1000, 100000);
    }

    public static void main(String[] args) throws Exception {
        check(args.length == 1 && args[0].matches("127\\.0\\.0\\.1:[0-9]+"), "Only loopback is allowed");
        var key = KeyPairGenerator.getInstance("EC");
        key.initialize(new ECGenParameterSpec("secp256r1"));
        var link = new NbtProtocol(args[0], key.generateKeyPair(),
            url -> (HttpURLConnection)url.openConnection(Proxy.NO_PROXY));
        try {
            link.page();
            throw new AssertionError("Guest should not see the page");
        } catch (NbtProtocol.Problem expected) {
            check(expected.code == 403, "Unexpected response to unpaired phone");
        }
        var input = new BufferedReader(new InputStreamReader(System.in));
        System.out.println(link.pair());
        check("approved".equals(input.readLine()), "Pairing not approved");
        check("02:11:22:33:44:55".equals(link.paired()), "Test Manager identity");
        check("COMPANION\toff\n".equals(link.page()), "Page should be off before launch");
        System.out.println("paired");
        String mode=input.readLine();
        if("beside".equals(mode)) {
            long previous=0, power=-1;
            int pages=0, pairs=0;
            for (int i=0;i<23&&pages<5;i++) {
                HuReading h=reading(link);
                check(h!=null && h.source=='S' && h.level(100000), "Expected fresh SME reading");
                check(h.thermal(100000) && h.spread(100000) && h.outside==8 && h.bar[0]==2.25, "Missing cells, CDS or tyres");
                check(h.stamp>=previous, "Clock moved backwards");
                if(h.stamp>previous){previous=h.stamp;pages++;}
                if(h.power(100000)&&h.powerId!=power){power=h.powerId;pairs++;}
                if(pages<5)Thread.sleep(520);
            }
            check(pages>=5&&pairs>=2, "Need distinct timestamps and independent power samples");
            System.out.println("received "+pages+" live pages and "+pairs+" power samples");
        } else {
            check("running".equals(mode), "Publisher not ready");
            HuReading sample = reading(link);
            check(sample != null && sample.source == 'S' && sample.level(100000), "Battery source");
            check(sample.soc == 67.3 && sample.rangeKm == 156 && sample.outside == 8, "BMW readings");
            check(sample.power(100000) && Math.abs(sample.volts * sample.amps / 1000 - 41.0964) < .01, "Power");
            check(sample.thermal(100000) && sample.temp == 20.2 && sample.delta == 15, "Cell readings");
            check(sample.bar[0] == 2.25 && sample.tyre[3] == 17, "Tyres");
            check(!sample.live(107000), "Expired reading must not be re-used");
            System.out.println("received");
        }
        check("revoked".equals(input.readLine()), "Revocation not sent");
        check(reading(link) == null, "Revoked page retained car readings");
        System.out.println("revoked");
        check("stopped".equals(input.readLine()), "Stop not sent");
        // STOP is asynchronous. Some Manager versions briefly retain a revoked page.
        boolean stopped = false;
        for (int attempt = 0; attempt < 20; attempt++) {
            String page = link.page();
            check(HuReading.parse(page, System.currentTimeMillis()/1000, 101000) == null,
                  "Old values returned while shutting down");
            if ("COMPANION\toff\n".equals(page)) {
                stopped = true;
                break;
            }
            Thread.sleep(250);
        }
        check(stopped, "Page should be off after exit");
        System.out.println("PASS local pairing, live values, expiry, revocation and shutdown");
    }
}
