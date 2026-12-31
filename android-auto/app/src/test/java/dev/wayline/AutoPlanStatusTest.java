package dev.wayline;

import static org.junit.Assert.*;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34)
public class AutoPlanStatusTest {
    private static JSONObject trip()throws Exception{
        JSONObject stop=new JSONObject().put("name","First").put("leg",8).put("safe",true)
            .put("distance",8).put("arrival",23.8).put("target",75).put("free",1);
        return CarSessionTest.road().put("speed",0).put("plan",new JSONObject().put("active",true)
            .put("possible",true).put("finalPct",29).put("rows",new JSONArray().put(stop)));
    }

    private static void warning(JSONObject s,String expected){
        assertEquals(expected,AutoEnergy.sessionLabel(s));
        assertEquals(expected,AutoJourney.stops(s));
        assertEquals(expected,AutoJourney.rangeForecast(s));
        assertEquals(expected,AutoEnergy.destination(s));
    }

    @Test public void lostStopInvalidatesAllEnergyReadoutsWhileStationary()throws Exception{
        JSONObject s=trip(),stop=AutoStops.next(s);
        String prior=AutoEnergy.refreshKey(s);
        assertTrue(AutoJourney.rangeForecast(s).contains("23%"));
        assertTrue(AutoEnergy.sessionLabel(s).startsWith("Next "));
        for(String field:new String[]{"safe","tooFar","full","free"}){
            Object previous=stop.opt(field);
            if(field.equals("free"))stop.put(field,0);
            else stop.put(field,!field.equals("safe"));
            warning(s,"Check charge plan");
            assertNotEquals(prior,AutoEnergy.refreshKey(s));
            assertFalse(AutoStops.fits(stop,s));
            assertFalse(AutoStops.notes(stop,s,false).contains("23%"));
            assertSame(stop,AutoStops.next(s)); // Still available for removal.
            stop.put(field,previous);
        }
        s.getJSONObject("plan").put("possible",false);
        warning(s,"Check charge plan");
        assertNotEquals(prior,AutoEnergy.refreshKey(s));
    }

    @Test public void onwardArrivalWaitsForMeasuredChargeButDirectAlternativesRemainAvailable()throws Exception{
        JSONObject s=trip().put("chargingNow",true).put("soc",24);
        JSONObject next=new JSONObject().put("name","Second").put("leg",41).put("distance",41)
            .put("safe",true).put("arrival",39).put("target",62);
        s.getJSONObject("plan").getJSONArray("rows").put(next);
        String key=AutoEnergy.refreshKey(s);
        warning(s,"Charge to 75% first");
        assertFalse(AutoStops.fits(next,s));
        assertFalse(AutoStops.notes(next,s,false).contains("39%"));
        JSONObject detour=new JSONObject().put("arrival",63).put("directPct",16)
            .put("reachableWithStops",true).put("reachable",true);
        assertTrue(AutoStops.fits(detour,s));
        assertTrue(AutoStops.notes(detour,s,false).contains("16%"));
        assertFalse(AutoStops.fits(detour.put("reachable",false),s));
        s.put("soc",75);
        assertNotEquals(key,AutoEnergy.refreshKey(s));
        assertTrue(AutoJourney.rangeForecast(s).contains("39%"));
        assertTrue(AutoEnergy.sessionLabel(s).startsWith("Next "));
    }

    @Test public void pendingAndUnmatchedHandoffsCannotKeepTheLastArrival()throws Exception{
        JSONObject s=trip().put("external",true).put("maps",true).put("legShared",true);
        String key=AutoEnergy.refreshKey(s);
        warning(s.put("mapsPending",true),"Route changed");
        assertNotEquals(key,AutoEnergy.refreshKey(s));
        warning(s.put("mapsPending",false).put("legShared",false),"No shared stop");
        assertNotEquals(key,AutoEnergy.refreshKey(s));
        s.put("legShared",true).put("positionFresh",false);
        assertFalse(AutoEnergy.sessionLabel(s).startsWith("Next "));
        assertFalse(AutoJourney.rangeForecast(s).contains("%"));
    }
}
