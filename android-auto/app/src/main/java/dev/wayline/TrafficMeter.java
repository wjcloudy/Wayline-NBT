package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import java.io.IOException;
import java.time.Clock;
import java.time.YearMonth;
import org.json.JSONObject;

// Local attempts across all keys, including failures. Never store the key or location here.
final class TrafficMeter {
    static final int LIMIT=2500, SAVE=2000;
    static final String PAUSED="Monthly incident limit reached on this phone. Checks resume next month.";
    static final class Exhausted extends IOException {}
    interface Store {
        int read(String month);
        void write(String month,int used);
    }
    private final Store store;
    private final Clock clock;
    TrafficMeter(Store store,Clock clock){this.store=store;this.clock=clock;}
    static TrafficMeter open(Context context){
        SharedPreferences data=context.getSharedPreferences("incident-usage",Context.MODE_PRIVATE);
        return new TrafficMeter(new Store(){
            public int read(String month){return data.getInt(month,0);}
            public void write(String month,int used){data.edit().putInt(month,used).apply();}
        },Clock.systemUTC());
    }
    int used(){return store.read(YearMonth.now(clock).toString());}
    void reserve()throws Exhausted{
        // The activity's test and the service's background requests may overlap.
        synchronized(TrafficMeter.class){
            String month=YearMonth.now(clock).toString();
            int n=store.read(month);
            if(n>=LIMIT)throw new Exhausted();
            store.write(month,n+1);
        }
    }
    JSONObject status()throws org.json.JSONException{
        String month=YearMonth.now(clock).toString();
        int used=store.read(month);
        return new JSONObject().put("month",month).put("used",used).put("limit",LIMIT)
            .put("saving",used>=SAVE).put("paused",used>=LIMIT);
    }
}
