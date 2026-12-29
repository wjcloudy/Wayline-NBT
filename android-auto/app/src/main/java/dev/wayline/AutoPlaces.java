package dev.wayline;

import android.content.*;
import android.location.*;
import android.net.Uri;
import android.os.*;
import androidx.car.app.*;
import androidx.car.app.model.*;
import androidx.lifecycle.*;
import org.json.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.regex.*;

/** Voice, host keyboard, recent destinations and explicit geo links converge
 * at the same confirmation screen. Never start a trip from incoming text. */
final class AutoPlaces extends Screen implements SearchTemplate.SearchCallback {
    static final ExecutorService io=Executors.newFixedThreadPool(2);
    static final Pattern PAIR=Pattern.compile("^\\s*([+-]?\\d{1,2}(?:\\.\\d+)?)\\s*,\\s*([+-]?\\d{1,3}(?:\\.\\d+)?)(?:\\s*\\(([^()]{1,90})\\))?\\s*$");
    static final class Place {
        final String name;
        final double lat,lon;
        Place(String title,double y,double x){
            lat=y;lon=x;name=AutoGuidance.shortText(title,90);
        }
        boolean valid(){return !name.isEmpty()&&Double.isFinite(lat)&&Double.isFinite(lon)&&
            Math.abs(lat)<=85&&Math.abs(lon)<=180&&(lat!=0||lon!=0);}
        String label(){return String.format(Locale.UK,"%.5f, %.5f",lat,lon);}
    }
    static Place parse(String text){
        if(text==null||text.trim().isEmpty()||text.length()>170)return null;
        Matcher m=PAIR.matcher(text);
        if(!m.matches()){
            if(text.indexOf(',')>=0&&text.matches("[+0-9.,\\s-]+"))return null;
            String name=AutoGuidance.shortText(text,90);
            return name.isEmpty()?null:new Place(name,Double.NaN,Double.NaN);
        }
        Place p=new Place(m.group(3)==null?text:m.group(3),Double.parseDouble(m.group(1)),Double.parseDouble(m.group(2)));
        return p.valid()?p:null;
    }
    static Place intent(Intent i){
        if(i==null||(!CarContext.ACTION_NAVIGATE.equals(i.getAction())&&!Intent.ACTION_VIEW.equals(i.getAction())))return null;
        Uri uri=i.getData();
        if(uri==null||!"geo".equals(uri.getScheme())||uri.toString().length()>1024)return null;
        String[] pair=uri.getEncodedSchemeSpecificPart().split("\\?",2);
        Place coordinates=parse(Uri.decode(pair[0]));
        if(pair.length==2)for(String field:pair[1].split("&")){
            if(!field.startsWith("q="))continue;
            Place q=parse(Uri.decode(field.substring(2).replace('+',' ')));
            if(q==null)return null;
            if(!q.valid()&&coordinates!=null&&coordinates.valid())
                return new Place(q.name,coordinates.lat,coordinates.lon);
            return q;
        }
        return coordinates!=null&&coordinates.valid()?coordinates:null;
    }
    static SharedPreferences prefs(Context c){return c.getSharedPreferences("projected",Context.MODE_PRIVATE);}
    static List<Place> recent(Context c){
        List<Place> entries=new ArrayList<>();
        try{
            JSONArray list=new JSONArray(prefs(c).getString("recent","[]"));
            for(int i=0;i<Math.min(5,list.length());i++){
                JSONArray row=list.getJSONArray(i);
                Place p=new Place(row.getString(0),row.getDouble(1),row.getDouble(2));
                if(p.valid())entries.add(p);
            }
        }catch(JSONException bad){entries.clear();}
        return entries;
    }
    static void remember(Context c,Place p){
        if(p==null||!p.valid())return;
        try{
            JSONArray list=new JSONArray().put(new JSONArray().put(p.name).put(p.lat).put(p.lon));
            for(Place old:recent(c))if(list.length()<5&&!old.label().equals(p.label()))
                list.put(new JSONArray().put(old.name).put(old.lat).put(old.lon));
            prefs(c).edit().putString("recent",list.toString()).apply();
        }catch(JSONException ignored){}
    }
    private final AutoHome home;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private String query="",empty="Enter a postcode, address or coordinates";
    private boolean loading,closed;
    private int serial;
    private List<Place> results;
    AutoPlaces(AutoHome home,String initial){
        super(home.getCarContext());this.home=home;
        results=recent(getCarContext());
        getLifecycle().addObserver((LifecycleEventObserver)(o,e)->{
            if(e==Lifecycle.Event.ON_DESTROY){closed=true;serial++;handler.removeCallbacksAndMessages(null);}
        });
        if(!initial.isEmpty())search(initial,0);
    }
    @Override public void onSearchSubmitted(String q){search(q,0);}
    @Override public void onSearchTextChanged(String q){if(!q.trim().equals(query))search(q,650);}
    private void search(String input,int delay){
        int token=++serial;query=AutoGuidance.shortText(input,120);
        handler.removeCallbacksAndMessages(null);
        Context app=getCarContext().getApplicationContext();
        Place p=parse(query);
        loading=false;empty="Enter a postcode, address or coordinates";
        if(query.isEmpty())results=recent(app);
        else if(p==null){results=Collections.emptyList();empty="Check latitude and longitude";}
        else if(p.valid())results=Collections.singletonList(p);
        else if(query.length()<3)results=Collections.emptyList();
        else{
            results=Collections.emptyList();loading=true;
            handler.postDelayed(()->io.execute(()->{
                LinkedHashMap<String,Place> found=new LinkedHashMap<>();
                Place postal=AutoPack.postcode(app,p.name);
                if(postal!=null)found.put(postal.label(),postal);
                try{
                    if(postal==null&&Geocoder.isPresent()){
                        List<Address> hits=new Geocoder(app,Locale.UK).getFromLocationName(p.name,5);
                        if(hits!=null)for(Address a:hits){
                            if(!a.hasLatitude()||!a.hasLongitude())continue;
                            Place candidate=new Place(a.getAddressLine(0)==null?p.name:a.getAddressLine(0),a.getLatitude(),a.getLongitude());
                            if(candidate.valid())found.put(candidate.label(),candidate);
                        }
                    }
                }catch(Exception ignored){}
                handler.post(()->{
                    if(closed||serial!=token)return;
                    results=new ArrayList<>(found.values());loading=false;
                    empty="No results · try a full postcode or coordinates";invalidate();
                });
            }),delay);
        }
        if(getLifecycle().getCurrentState().isAtLeast(Lifecycle.State.STARTED))invalidate();
    }
    @Override public Template onGetTemplate(){
        SearchTemplate.Builder view=new SearchTemplate.Builder(this).setHeaderAction(Action.BACK)
            .setSearchHint("Postcode or destination").setShowKeyboardByDefault(query.isEmpty()&&results.isEmpty());
        if(!query.isEmpty())view.setInitialSearchText(query);
        if(loading)return view.setLoading(true).build();
        ItemList.Builder list=new ItemList.Builder().setNoItemsMessage(empty);
        int count=0;
        for(Place p:results){
            if(++count>home.limit())break;
            list.addItem(home.item(R.drawable.aa_location,p.name,(query.isEmpty()?"Recent · ":"")+p.label(),()->home.destination(p)));
        }
        return view.setItemList(list.build()).build();
    }
}
