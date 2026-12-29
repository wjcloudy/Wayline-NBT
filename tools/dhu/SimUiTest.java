package dev.wayline;

import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.annotation.*;
import org.robolectric.android.controller.ActivityController;
import static org.junit.Assert.*;

/** Render only the SIM controls with a local snapshot. Never read a phone screen. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=34,qualifiers="w412dp-h920dp-mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@LooperMode(LooperMode.Mode.PAUSED)
public class SimUiTest {
    private static void collect(View v,StringBuilder all,Set<String> keys){
        if(v instanceof TextView){
            TextView label=(TextView)v;
            all.append(label.getText()).append(" ");
            if(v instanceof Button){
                keys.add((String)v.getTag());
                assertTrue(label.getText().toString(),v.getHeight()>=48);
                int allowed=label.getText().toString().contains(" ")?2:1;
                assertTrue(label.getText().toString(),label.getLineCount()<=allowed);
                for(int i=0;i<label.getLineCount();i++)assertEquals(0,label.getLayout().getEllipsisCount(i));
            }
        }
        if(v instanceof ViewGroup){
            ViewGroup box=(ViewGroup)v;
            for(int i=0;i<box.getChildCount();i++)collect(box.getChildAt(i),all,keys);
        }
    }
    private static String render(SimActivity activity,int width,String label,Set<String> keys)throws Exception{
        LinearLayout root=activity.box;
        root.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),
            View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
        root.layout(0,0,width,root.getMeasuredHeight());
        Bitmap art=Bitmap.createBitmap(width,root.getHeight(),Bitmap.Config.ARGB_8888);
        root.draw(new Canvas(art));
        File out=new File("build/controls",label+"-"+width+".png");
        out.getParentFile().mkdirs();
        try(OutputStream f=new FileOutputStream(out)){assertTrue(art.compress(Bitmap.CompressFormat.PNG,100,f));}
        StringBuilder all=new StringBuilder();
        collect(root,all,keys);return all.toString();
    }
    @Test public void allControllerActionsHaveLabelsAndLoseStaleData()throws Exception{
        ActivityController<SimActivity> owner=Robolectric.buildActivity(SimActivity.class).create();
        try{
            SimActivity a=owner.get();
            Set<String> keys=new HashSet<>();
            for(int width:new int[]{320,412}){
                JSONObject q=new JSONObject().put("live",true).put("profile","high").put("scene","lanes")
                    .put("soc",67.3).put("outside",8).put("bmwMiles",88)
                    .put("hardware",true).put("width",1336).put("height",516)
                    .put("screen","AutoHome").put("turn","Exit left for A4142");
                a.box.<Button>findViewWithTag("tab0").performClick();a.showReadings(q);
                String map=render(a,width,"map",keys);
                assertTrue(map,map.contains("67.3%")&&map.contains("88 mi")&&map.contains("8.0 °C")&&map.contains("A4142"));
                assertTrue(a.box.findViewWithTag("lanes").isSelected());
                a.box.<Button>findViewWithTag("tab1").performClick();
                a.showReadings(q.put("profile","low").put("soc",25).put("bmwMiles",32).put("scene","approach").put("plan",1));
                String stations=render(a,width,"chargers",keys);
                assertTrue(stations.contains("25.0%")&&stations.contains("Add stop"));
                a.box.<Button>findViewWithTag("tab2").performClick();
                a.showReadings(q.put("profile","charge").put("soc",68.5).put("bmwMiles",89).put("charging",true).put("kw",41.1).put("delta",15));
                assertTrue(render(a,width,"battery",keys).contains("15 mV"));
                a.showReadings(new JSONObject().put("profile","lost"));
                String dropped=render(a,width,"lost",keys);
                assertFalse(dropped.contains("68.5%")||dropped.contains("15 mV")||dropped.contains("8.0 °C"));
                assertTrue(dropped.contains("switched off"));
            }
            assertTrue(keys.toString(),keys.containsAll(Arrays.asList("charge","low","high","lost","map","overview","camera","car","arrow","traffic","clearroad",
                "efficiency","learning","air","pack","wheels","session","finder","apply","remove","detail","filters","nearby","unknown","full","end","reset")));
        }finally{owner.destroy();}
    }
}
