package dev.wayline;

import static org.junit.Assert.*;
import android.app.Application;
import android.content.Intent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.TextView;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.*;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=34,qualifiers="w412dp-h915dp-xxhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class PhoneFlowTest {
    private Application app;
    @Before public void start(){
        app=RuntimeEnvironment.getApplication();
        NbtLink.prefs(app).edit().clear().commit();
        MapUpdater.disconnected();
    }
    private void paired(){
        NbtLink.prefs(app).edit().putString("bssid","02:11:22:33:44:55")
            .putString("host",NbtLink.DIRECT).commit();
    }
    static TextView find(View v,String target){
        if(v instanceof TextView&&((TextView)v).getText().toString().contains(target))return (TextView)v;
        if(v instanceof ViewGroup){
            ViewGroup group=(ViewGroup)v;
            for(int i=0;i<group.getChildCount();i++){
                TextView candidate=find(group.getChildAt(i),target);
                if(candidate!=null)return candidate;
            }
        }
        return null;
    }
    static TextView item(PhonePage page,String label){
        TextView v=find(page.root,label);assertNotNull(label,v);return v;
    }
    static void click(PhonePage page,String label){
        View v=item(page,label);
        while(!v.isClickable()&&v.getParent() instanceof View)v=(View)v.getParent();
        assertTrue(label,v.isEnabled());assertTrue(label,v.performClick()||v instanceof android.widget.Switch);
    }
    private void untouched(){
        assertFalse(NbtLink.busy());assertFalse(NbtControls.enabled());
        assertFalse(NbtNavigation.running());assertFalse(NbtMusic.running());
        assertFalse(NbtDashboard.running());assertFalse(HeadUnitFeed.enabled(app));assertFalse(NbtLink.enabled(app));
    }
    @Test public void pairingIsExplicit()throws Exception{
        try(ActivityController<NbtScreen> page=Robolectric.buildActivity(NbtScreen.class).setup()){
            NbtScreen car=page.get();
            item(car,"own pairing");item(car,"Pair a phone");item(car,"Request code");item(car,"Wi-Fi Direct");
            item(car,"Scan car QR code");
            UpdateTest.picture(car.root,"phone-pair",1236);
            car.onRequestPermissionsResult(111,new String[]{android.Manifest.permission.ACCESS_FINE_LOCATION},
                new int[]{android.content.pm.PackageManager.PERMISSION_DENIED});
            assertTrue(org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().isShowing());
            untouched();assertFalse(NbtLink.paired(app));
        }
    }
    @Test public void phoneDisplaysOnlyFreshBatteryAndTyres()throws Exception{
        paired();
        android.os.SystemClock.sleep(90000);
        Intent open=new Intent(app,NbtScreen.class).putExtra("page","READINGS");
        try(ActivityController<NbtScreen> page=Robolectric.buildActivity(NbtScreen.class,open).setup()){
            NbtScreen car=page.get();
            // Inject after activity setup, with the main looper paused. No worker contacts a real car.
            HeadUnitFeed.configure(app,true,false);
            long now=android.os.SystemClock.elapsedRealtime();
            // Populate the plot with test data. All displayed values use the simulator EV1/TY1 response.
            for(int i=0;i<80;i++){
                int current=(int)(1130*(1-Math.exp(-(i+1)/9d))+16*Math.sin(i/4d));
                String sample=HuReadingTest.page().replace("1113 0 358194989",current+" 0 "+(500+i));
                long at=now-1000L*(80-i);
                HeadUnitFeed.history.accept(HuReading.parse(sample,1798477750L,at),at);
            }
            HeadUnitFeed.complete(HeadUnitFeed.generation(),HuReadingTest.example(now),null);
            org.robolectric.util.ReflectionHelpers.callInstanceMethod(car,"refreshReadings");
            item(car,"Live · Battery controller");item(car,"97 mi");item(car,"15 mV");
            item(car,"20.2 °C");item(car,"2.25 bar");item(car,"2.61 bar");item(car,"17 °C");
            TextView live=item(car,"67.3%");assertTrue(live.isShown());
            assertEquals(81,HeadUnitFeed.history.size());
            UpdateTest.picture(car.root,"phone-live",1236);
            android.graphics.Bitmap shot=android.graphics.BitmapFactory.decodeFile("build/auto-checks/phone-live.png");
            android.graphics.Rect area=new android.graphics.Rect();
            java.util.ArrayList<View> plots=new java.util.ArrayList<>();
            car.root.findViewsWithText(plots,"Net battery power",View.FIND_VIEWS_WITH_CONTENT_DESCRIPTION);
            assertEquals(1,plots.size());
            View plot=plots.get(0);plot.getDrawingRect(area);car.root.offsetDescendantRectToMyCoords(plot,area);
            int cyan=0;
            for(int y=area.centerY();y<area.bottom;y++)for(int x=area.left;x<area.right;x++){
                if(shot.getPixel(x,y)==PhonePage.BLUE)cyan++;
            }
            shot.recycle();
            assertTrue("Missing power trace",cyan>50);
            android.os.SystemClock.sleep(7100);
            org.robolectric.util.ReflectionHelpers.callInstanceMethod(car,"refreshReadings");
            assertFalse(live.isShown());
        }finally{
            HeadUnitFeed.configure(app,false,false);
        }
    }
    @Test public void pairedIsNotLiveAndBackAlwaysReturns()throws Exception{
        paired();
        try(ActivityController<NbtScreen> page=Robolectric.buildActivity(NbtScreen.class).setup()){
            NbtScreen car=page.get();item(car,"Car readings are off");untouched();
            UpdateTest.picture(car.root,"phone-link",1236);
            String[][] panels={{"Car readings","Read from iDrive","readings"},{"Send trip","Send trip to iDrive","send"},
                {"Navigate from iDrive","Start iDrive navigation","dial"},{"YouTube Music","Set up track details","music"},
                {"Car connection","Check file access","network"}};
            for(String[] panel:panels){
                click(car,panel[0].equals("Car readings")?"Show the battery":panel[0]);
                Intent next=Shadows.shadowOf(car).getNextStartedActivity();assertNotNull(next);
                try(ActivityController<NbtScreen> detail=Robolectric.buildActivity(NbtScreen.class,next).setup()){
                    NbtScreen sub=detail.get();
                    TextView v=item(sub,panel[1]);
                    if(panel[2].equals("send")){
                        assertFalse(v.isEnabled());click(sub,"Send trips automatically");
                        android.app.AlertDialog dialog=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
                        assertTrue(dialog.isShowing());dialog.cancel();
                    }
                    UpdateTest.picture(sub.root,"phone-"+panel[2],1236);
                    click(sub,"Car link");assertTrue(sub.isFinishing());untouched();
                }
            }
        }
    }
}
