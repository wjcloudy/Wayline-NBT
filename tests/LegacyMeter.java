package dev.wayline;

import java.nio.file.*;
import java.util.Arrays;

/** Optional encoder check in the separate Wayline Android 0.76 checkout. */
public final class LegacyMeter {
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    static void meter(Path f)throws Exception{
        long now=1800000000L;
        String sample=NbtBattery.record(now,369.24,111.25,67.3,19.2,21.1,20.2,3.836,3.851);
        check(sample.matches("[0-9a-zA-Z_-]{24}"));
        check(NbtBattery.record(now,999,0,0,0,0,0,0,0)==null);
        check(NbtBattery.record(now,369,Double.NaN,0,0,0,0,0,0)==null);
        check(NbtBattery.record(now,369,601,0,0,0,0,0,0)==null);
        String partial=NbtBattery.record(now+1,362.56,-122.8,255,22,11,14,4.2,3.8);
        check(partial!=null);
        I3Session reader=new I3Session();
        reader.volts=362.56;reader.amps=-122.8;
        reader.diagnostics.level("",57.1,3500);
        check(!NbtBattery.snapshot(reader,4000,now+1).equals(partial));
        check(NbtBattery.snapshot(reader,5500,now+1).equals(partial));
        check(NbtBattery.snapshot(reader,3000,now+1).equals(partial));
        Files.write(f.resolve("meter.txt"),Arrays.asList(sample,partial));
        System.out.println("PASS read-only battery transfer, paired power, missing level, implausible and stale readings");
    }
    public static void main(String[] args)throws Exception{
        Path out=Paths.get(args[0]);Files.createDirectories(out);
        meter(out);
    }
}
