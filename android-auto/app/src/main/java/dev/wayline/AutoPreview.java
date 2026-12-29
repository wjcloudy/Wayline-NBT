package dev.wayline;

import android.graphics.*;
import androidx.car.app.Screen;
import androidx.car.app.model.*;
import androidx.car.app.navigation.model.MapWithContentTemplate;
import androidx.core.graphics.drawable.IconCompat;
import androidx.lifecycle.*;
import java.util.*;
import org.json.JSONObject;

/** One immutable set of map annotations per host list. The only interactive
 * objects are Android Auto rows, so the same screens work with a rotary knob.
 * The underlying follow/tilt/pan state survives every trip to a subpage. */
final class AutoPreview {
    static final class Pin {
        final Road.Point point;
        final int index,colour;
        Pin(Road.Point p,int id,int rgb){point=p;index=id;colour=rgb;}
        static Pin site(JSONObject s,int id){
            double x=s.optDouble("lon"),y=s.optDouble("lat");
            if(!(Math.abs(x)<=180&&Math.abs(y)<=85))return null;
            int free=s.optInt("free",-1);
            int rgb=free<0?0xffc2c9d0:free==0?AutoStyle.WARNING:AutoStyle.POSITIVE;
            return new Pin(new Road.Point(x,y),id,rgb);
        }
        CarIcon badge(){
            Bitmap b=Bitmap.createBitmap(112,112,Bitmap.Config.ARGB_8888);
            Canvas c=new Canvas(b);
            Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);p.setColor(colour);
            c.drawCircle(56,56,49,p);p.setColor(0xff102134);
            p.setTextAlign(Paint.Align.CENTER);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));p.setTextSize(58);
            c.drawText(String.valueOf(index),56,56-(p.ascent()+p.descent())/2,p);
            return new CarIcon.Builder(IconCompat.createWithBitmap(b)).build();
        }
    }
    final String trip;
    final int version;
    final boolean fitRoute;
    final List<Pin> pins;
    AutoPreview(JSONObject s,boolean fit,List<Pin> labels){
        trip=s.optString("tripId");version=s.optInt("routeVersion",-1);
        fitRoute=fit;pins=Collections.unmodifiableList(new ArrayList<>(labels));
    }
    boolean matches(JSONObject s){
        return AutoJourney.fresh(s)&&!s.optBoolean("external")&&!s.optBoolean("maps")&&!s.optBoolean("review")
            &&!trip.isEmpty()&&trip.equals(s.optString("tripId"))&&version>=0&&version==s.optInt("routeVersion",-1);
    }
    static boolean supported(AutoHome home,JSONObject s){
        if(home.map==null||!AutoJourney.fresh(s)||s.optBoolean("review")||s.optBoolean("external")||s.optBoolean("maps"))return false;
        Drive d=Drive.active;
        if(d==null||d.road==null||d.here==null||d.generation!=s.optInt("routeVersion",-1)||!s.optString("tripId").equals(d.tripId))return false;
        try{return home.getCarContext().getCarAppApiLevel()>=7;}catch(IllegalStateException unavailable){return false;}
    }
    static final class Page implements LifecycleEventObserver {
        final AutoHome home;
        private final Screen screen;
        private boolean observed;
        AutoPreview current;
        Page(AutoHome h,Screen screen){
            home=h;this.screen=screen;
        }
        @Override public void onStateChanged(LifecycleOwner owner,Lifecycle.Event event){
            if(home.map==null)return;
            if(event==Lifecycle.Event.ON_START&&current!=null)home.map.preview(this,current);
            if(event==Lifecycle.Event.ON_STOP||event==Lifecycle.Event.ON_DESTROY)home.map.preview(this,null);
        }
        // The 1.4 library marks the container experimental. Old hosts use
        // the identical ListTemplate and never see MapWithContentTemplate.
        @androidx.annotation.OptIn(markerClass=androidx.car.app.annotations.ExperimentalCarApi.class)
        Template beside(Template rows,JSONObject s,boolean fit,List<Pin> pins){
            if(!supported(home,s)){
                current=null;
                if(home.map!=null)home.map.preview(this,null);
                return rows;
            }
            if(!observed&&screen.getLifecycle().getCurrentState().isAtLeast(Lifecycle.State.CREATED)){
                observed=true;screen.getLifecycle().addObserver(this);
            }
            current=new AutoPreview(s,fit,pins);home.map.preview(this,current);
            // The 540 px projection has room for just one action in the
            // embedded header. Put paging, Turns or sound on the map strip.
            MapWithContentTemplate.Builder result=new MapWithContentTemplate.Builder();
            ActionStrip strip=rows instanceof ListTemplate?((ListTemplate)rows).getActionStrip():((GridTemplate)rows).getActionStrip();
            if(strip!=null&&strip.getActions().size()>1){
                ActionStrip first=new ActionStrip.Builder().addAction(strip.getActions().get(0)).build();
                result.setActionStrip(new ActionStrip.Builder().addAction(strip.getActions().get(1)).build());
                if(rows instanceof ListTemplate){
                    ListTemplate list=(ListTemplate)rows;
                    rows=new ListTemplate.Builder().setTitle(list.getTitle().toString()).setHeaderAction(Action.BACK)
                        .setSingleList(list.getSingleList()).setActionStrip(first).build();
                }else{
                    GridTemplate grid=(GridTemplate)rows;
                    rows=new GridTemplate.Builder().setTitle(grid.getTitle().toString()).setHeaderAction(Action.BACK)
                        .setSingleList(grid.getSingleList()).setActionStrip(first).build();
                }
            }
            return result.setContentTemplate(rows).build();
        }
    }
}
