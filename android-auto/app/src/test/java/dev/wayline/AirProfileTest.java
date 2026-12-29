package dev.wayline;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
public class AirProfileTest {
    static AirProfile trained(){
        AirProfile h=new AirProfile();
        // All samples have the same speed mix. A 25% increase in use is a
        // 20% reduction in efficiency. These are artificial observations.
        for(int g=0;g<4;g++){
            h.cells[g][AirProfile.MILD].add(100,25,25);
            h.cells[g][2].add(100,31.25,25);
        }
        return h;
    }
    @Test public void measuredSamplesIncludeRegenAndRejectSeeksGapsAndMissingAir(){
        AirProfile a=new AirProfile();
        a.observe(1000,6000,90,-30,7);
        a.observe(3000,8000,90,10,8);
        a.observe(3000,8200,90,10,8);
        assertEquals(90*2/3600./Guide.KM,a.total(),1e-7);
        assertEquals(10*2/3600.,a.cells[2][2].net,1e-7);
        double before=a.total();
        a.observe(11000,16000,90,-10,8);
        a.observe(13000,18000,90,-10,Double.NaN);
        a.observe(15000,20000,90,-10,7);
        a.observe(19000,24000,90,-10,22);
        a.observe(21000,26000,0,45,22);
        a.observe(21600,26600,90,0,19);
        a.observe(100,27000,90,0,19);
        a.observe(200,33000,90,0,19);
        assertEquals(before,a.total(),0);
        assertEquals(0,AirProfile.bucket(-2));
        assertEquals(1,AirProfile.bucket(0));
        assertEquals(4,AirProfile.bucket(19.9));
        assertEquals(7,AirProfile.bucket(30));
        assertEquals(-1,AirProfile.bucket(75));
        assertEquals(-1,AirProfile.group(Double.NaN));
    }
    @Test public void temperatureComparisonRequiresBothBandsAtTheSameSpeed()throws Exception{
        AirProfile h=new AirProfile();
        h.cells[2][2].add(24,7.5,6);h.cells[3][4].add(80,20,20);
        assertTrue(Double.isNaN(h.delta(2,2)));
        h.cells[2][4].add(19,4.75,4.75);
        assertEquals(0,h.weight(2,2),0);
        h.cells[2][4].add(1,.25,.25);
        assertEquals(-.2,h.delta(2,2),1e-10);
        assertEquals(.12,h.weight(2,2),1e-8);
        assertEquals(0,h.weight(2,-1),0);
        assertEquals(0,h.weight(2,4),0);
        String encoded=h.encode();
        assertEquals(-.2,AirProfile.load(encoded).delta(2,2),1e-10);
        assertEquals(0,AirProfile.load("[]").total(),0);
        assertEquals(0,AirProfile.load(encoded.replace("24,7.5","-24,7.5")).total(),0);
        assertNull(h.view(Double.NaN,90,null).getJSONArray("groups").getJSONObject(2).opt("delta"));
    }
    @Test public void sensorReplacesLocalWeatherOnceAndOnlyInfluencesTrainedSpeeds(){
        AirProfile h=trained();
        Trim trim=new Trim(3.7,0,0);
        Trim.Curve c=new Trim.Curve(trim,h,8,10);
        double speed=90;
        double measured=c.environment(speed,null,0,10);
        assertEquals(1+.22*.6,measured,1e-7);
        Conditions sky=new Conditions(new Conditions.Sample(10,1,0,0,0));
        assertEquals(measured,c.environment(speed,sky,0,16),1e-7);
        assertEquals(sky.factor(0,40),c.environment(speed,sky,0,40),1e-7);
        Conditions rain=new Conditions(new Conditions.Sample(10,1,1,0,0));
        assertEquals(measured*1.018,c.environment(speed,rain,0,10),1e-7);
        Trim.Curve missing=new Trim.Curve(trim,h,Double.NaN,10);
        assertEquals(1,missing.environment(speed,null,0,10),0);
        assertEquals(sky.factor(0,10),missing.environment(speed,sky,0,10),1e-7);
        java.util.Arrays.fill(trim.exposure,30);
        assertEquals(1+.22*.6*.3,new Trim.Curve(trim,h,8,0).environment(speed,null,0,1),1e-7);
        Trim alreadyCold=new Trim(3.7,1.25,100);
        assertEquals(1,new Trim.Curve(alreadyCold,h,8,0).environment(speed,null,0,1),1e-7);
    }
    @Test public void longRoadIntegratesNearCarTemperatureAndEachLocalForecast(){
        Trim.Curve c=new Trim.Curve(new Trim(3.7,0,0),trained(),8,10);
        Conditions sky=new Conditions(new Conditions.Sample(10,1,0,0,0),
            new Conditions.Sample(40,21,1,0,0),new Conditions.Sample(55,9,0,12,270));
        double full=c.environmentOver(90,sky,0,10,60);
        double parts=0;
        for(int i=10;i<60;i++)parts+=c.environmentOver(90,sky,0,i,i+1);
        assertEquals(parts/50,full,1e-10);
        Conditions one=new Conditions(new Conditions.Sample(10,1,0,0,0));
        double near=c.environment(90,null,0,10),far=one.factor(0,50);
        assertEquals((17.5*near+32.5*far)/50,c.environmentOver(90,one,0,10,60),1e-10);
        assertEquals(far,c.environmentOver(90,one,0,40,70),1e-10);
    }
}
