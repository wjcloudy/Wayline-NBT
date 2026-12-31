package dev.wayline;

import android.graphics.*;
import android.content.Context;
import java.io.*;
import java.util.*;
import org.json.*;
import static dev.wayline.AutoPack.*;

/** Dark, heading-up vector navigation. All map features use the same camera,
 * including route, traffic, pins and labels. The host owns guidance chrome. */
final class AutoRenderer {
    static final class Camera {
        final double lat,lon,mx,cos,sin,scale;
        final float cx,cy;
        final int w,h;
        final boolean perspective;
        float x,y;
        Camera(Road.Point origin,Rect visible,int width,int height,double angle,float zoom,float panX,float panY,boolean follow){
            this(origin,visible,width,height,angle,zoom,panX,panY,follow,follow);
        }
        Camera(Road.Point origin,Rect visible,int width,int height,double angle,float zoom,float panX,float panY,boolean follow,boolean tilt){
            lat=origin.lat;lon=origin.lon;mx=111195*Math.cos(Math.toRadians(lat));
            w=width;h=height;perspective=tilt;
            cos=Math.cos(angle);sin=Math.sin(angle);
            cx=visible.exactCenterX()+panX;cy=visible.top+visible.height()*(follow?.69f:.5f)+panY;
            scale=Math.max(1,visible.height())/1350.0*zoom;
        }
        // Fit all remaining segments in the host's unobstructed map rectangle.
        static Camera fit(Road r,double progress,Rect safe,int width,int height){
            Road.Point here=point(r,progress);
            return fit(r,progress,safe,width,height,here,Collections.emptyList());
        }
        static Camera fit(Road r,double progress,Rect safe,int width,int height,Road.Point here,List<AutoPreview.Pin> pins){
            double west=here.lon,east=west,south=here.lat,north=south;
            int first=pins.isEmpty()?segment(r,progress)+1:0;
            int last=pins.isEmpty()?r.line.length:pins.size();
            for(int i=first;i<last;i++){
                Road.Point point=pins.isEmpty()?r.line[i]:pins.get(i).point;
                west=Math.min(west,point.lon);east=Math.max(east,point.lon);
                south=Math.min(south,point.lat);north=Math.max(north,point.lat);
            }
            Road.Point centre=new Road.Point((west+east)/2,(south+north)/2);
            double dx=(east-west)*111195*Math.cos(Math.toRadians(centre.lat));
            double dy=(north-south)*111195;
            double inset=Math.min(66,Math.min(safe.width(),safe.height())*.18);
            double pixelsPerMetre=Math.min((safe.width()-2*inset)/Math.max(500,dx),
                (safe.height()-2*inset)/Math.max(500,dy));
            return new Camera(centre,safe,width,height,0,
                (float)(pixelsPerMetre*1350/Math.max(1,safe.height())),0,0,false);
        }
        double radius(){return Math.min(140000,(Math.hypot(w,h)+Math.abs(cx-w*.5)+Math.abs(cy-h*.5))*(perspective?1.85:1.1)/scale);}
        void project(double longitude,double latitude){
            double east=(longitude-lon)*mx*scale,north=(latitude-lat)*111195*scale;
            double forward=north*cos+east*sin;
            double z=perspective?Math.max(.55,1+forward*.74/h):1;
            x=(float)(cx+(east*cos-north*sin)/z);
            y=(float)(cy-forward*(perspective?.86:1)/z);
        }
        void project(Road.Point p){project(p.lon,p.lat);}
    }
    static final class Frame {
        final Road road;final Road.Point here;
        final double progress;final JSONObject state;final AutoPreview preview;
        final Rect visible;final float zoom,panX,panY;final boolean follow,overview;final int view;
        Frame(Road r,Road.Point pos,double at,JSONObject data,Rect area,float zoom,float panX,float panY,boolean follow){
            this(r,pos,at,data,area,zoom,panX,panY,follow,false);
        }
        Frame(Road r,Road.Point pos,double at,JSONObject data,Rect area,float zoom,float panX,float panY,boolean follow,boolean overview){
            this(r,pos,at,data,area,zoom,panX,panY,follow,overview,AutoMap.PERSPECTIVE);
        }
        Frame withProgress(double at){
            return new Frame(road,here,at,state,visible,zoom,panX,panY,follow,overview,view,preview);
        }
        Frame(Road r,Road.Point pos,double at,JSONObject data,Rect area,float zoom,float panX,float panY,boolean follow,boolean overview,int mode){
            this(r,pos,at,data,area,zoom,panX,panY,follow,overview,mode,null);
        }
        Frame(Road r,Road.Point pos,double at,JSONObject data,Rect area,float zoom,float panX,float panY,boolean follow,boolean overview,int mode,AutoPreview preview){
            this.preview=preview;
            view=mode;this.overview=overview;
            road=r;here=pos;progress=at;state=data;visible=new Rect(area);this.zoom=zoom;this.panX=panX;this.panY=panY;this.follow=follow;
        }
    }
    static final class Label {
        final float x,y;final String value;final int type;
        Label(float x,float y,String text,int level){this.x=x;this.y=y;value=text;type=level;}
    }
    private final Path[] geometry=new Path[14];
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final ArrayList<Label> labels=new ArrayList<>();
    private Camera camera;
    private final AutoDriveHud hud=new AutoDriveHud();
    void batteryMode(MapBattery.Mode mode){hud.batteryMode=mode;}
    private Bitmap vehicle,vehiclePlan;
    private boolean carMarker;
    private final Shader halo=new RadialGradient(0,0,51,new int[]{0xaf031128,0x8724659c,0x003a88db},
            new float[]{0,.54f,1},Shader.TileMode.CLAMP);
    // Same rounded silhouette and blue facets as the native map. Build the
    // paths once as the map can be redrawn on every location or pan event.
    private static Path pointer(boolean right){
        Path a=new Path();
        if(right){a.moveTo(0,-34.3f);a.quadTo(1.1f,-34.3f,2.2f,-32);}
        else{a.moveTo(-2.2f,-32);a.quadTo(0,-36.6f,2.2f,-32);}
        a.cubicTo(10.8f,-15.2f,21.5f,6.3f,28.4f,24.2f);
        a.cubicTo(29.4f,27,27.5f,28.9f,24.8f,27.6f);
        a.lineTo(3.2f,17.6f);
        if(right)a.lineTo(0,16.85f);
        else{
            a.quadTo(0,16.1f,-3.2f,17.6f);a.lineTo(-24.8f,27.6f);
            a.cubicTo(-27.5f,28.9f,-29.4f,27,-28.4f,24.2f);
            a.cubicTo(-21.5f,6.3f,-10.8f,-15.2f,-2.2f,-32);
        }
        a.close();return a;
    }
    private static Path rim(){
        Path a=new Path();a.moveTo(-27.3f,26.7f);a.lineTo(0,13.6f);
        a.lineTo(27.3f,26.7f);a.lineTo(0,16.5f);a.close();return a;
    }
    private final Path arrow=pointer(false),shade=pointer(true),bevel=rim();
    private final Shader arrowLight=new LinearGradient(0,-34,0,28,0xffb6f7ff,0xff087cf5,Shader.TileMode.CLAMP);
    private final Shader arrowShade=new LinearGradient(0,-34,0,28,0xff3bcbff,0xff073fb9,Shader.TileMode.CLAMP);
    private final Shader arrowTrim=new LinearGradient(0,-35,0,29,0xfffcffff,0xff96dbff,Shader.TileMode.CLAMP);
    private Shader horizon;
    private int horizonHeight;
    private final Region roadMask=new Region(), probe=new Region();
    private final Path routeMask=new Path();
    private final ArrayList<RectF> pins=new ArrayList<>();
    void setCarMarker(Context c,boolean value){
        carMarker=value;
        if(!value||(vehicle!=null&&vehiclePlan!=null))return;
        BitmapFactory.Options opt=new BitmapFactory.Options();
        opt.inSampleSize=2;opt.inScaled=false;
        vehicle=BitmapFactory.decodeResource(c.getResources(),R.drawable.i3_rear,opt);
        vehiclePlan=BitmapFactory.decodeResource(c.getResources(),R.drawable.i3_plan,opt);
        if(vehicle!=null)vehicle.setHasMipMap(true);
        if(vehiclePlan!=null)vehiclePlan.setHasMipMap(true);
    }
    private float unit;
    private int width,height;
    int features,tiles;
    private static final int INK=0xff081a30;
    private static final int[] COLORS={0,0xff0d313b,0xff0b406c,0xff10263d,0xff1b4969,0xff285771,
        0xff29415a,0xff294963,0xff31516b,0xff3c6480,0xff467594,0xff5487a6,0xff6e9cb8,0xff85b1cc};
    private static final float[] STROKE={0,0,0,0,1.3f,2,1,1.3f,2.1f,2.8f,3.7f,4.8f,5.8f,7};
    AutoRenderer(){for(int i=0;i<geometry.length;i++)geometry[i]=new Path();}
    void tile(byte[] a,int lon,int lat,int step){
        int i=0;
        while(i<a.length){
            int type=a[i]&255,len=a[i+1]&255,n=u16(a,i+2);i+=4;
            int points=i;i+=n*4;
            int name=i;i+=len;
            if(type==7&&camera.scale<.16||type==8&&camera.scale<.06)continue;
            if(type>=14){
                camera.project((lon+u16(a,points)*step)/1e6,(lat-u16(a,points+2)*step)/1e6);
                if(len>0&&labels.size()<500&&camera.x>=0&&camera.x<width&&camera.y>0&&camera.y<height)
                    labels.add(new Label(camera.x,camera.y,ascii(a,name,len),type));
                continue;
            }
            Path path=geometry[type];
            float prevX=0,prevY=0,span=0,lx=0,ly=0;boolean connected=false;
            for(int k=0;k<n;k++){
                int pos=points+4*k;
                camera.project((lon+u16(a,pos)*step)/1e6,(lat-u16(a,pos+2)*step)/1e6);
                float x=camera.x,y=camera.y;
                if(type<=3){
                    if(k==0)path.moveTo(x,y);else path.lineTo(x,y);
                }else if(k>0){
                    if((x< -12&&prevX< -12)||(y< -12&&prevY< -12)||(x>width+12&&prevX>width+12)||(y>height+12&&prevY>height+12))connected=false;
                    else{
                        if(!connected)path.moveTo(prevX,prevY);
                        path.lineTo(x,y);connected=true;
                        float dx=x-prevX,dy=y-prevY;
                        if(dx*dx+dy*dy>span){span=dx*dx+dy*dy;lx=(x+prevX)*.5f;ly=(y+prevY)*.5f;}
                    }
                }
                prevX=x;prevY=y;
            }
            if(type<=3)path.close();
            else if(type>=10&&len>0&&span>1800*unit*unit&&labels.size()<500&&lx>0&&lx<width&&ly>0&&ly<height)
                labels.add(new Label(lx,ly,ascii(a,name,len),type));
            features++;
        }
    }
    private void stroke(Canvas c,Path path,int colour,float pixels){
        p.setStyle(Paint.Style.STROKE);p.setColor(colour);p.setStrokeCap(Paint.Cap.ROUND);
        p.setStrokeJoin(Paint.Join.ROUND);p.setStrokeWidth(pixels*unit);c.drawPath(path,p);
    }
    static int segment(Road r,double at){
        int k=Arrays.binarySearch(r.at,at);
        return Math.max(0,Math.min(r.at.length-2,k<0?-k-2:k));
    }
    static Road.Point point(Road r,double at){
        int i=segment(r,at);Road.Point a=r.line[i],b=r.line[i+1];
        double t=Math.min(1,Math.max(0,(at-r.at[i])/Math.max(.00000001,r.at[i+1]-r.at[i])));
        return new Road.Point(a.lon+(b.lon-a.lon)*t,a.lat+(b.lat-a.lat)*t);
    }
    static double bearing(Road road,double at){
        Road.Point a=point(road,Math.max(0,at-.004)),b=point(road,Math.min(road.miles,at+.024));
        return Math.atan2((b.lon-a.lon)*Math.cos(Math.toRadians(a.lat)),b.lat-a.lat);
    }
    private Path part(Road r,double from,double end){
        Path shape=new Path();if(end<=from)return shape;
        camera.project(point(r,from));shape.moveTo(camera.x,camera.y);
        int a=segment(r,from),b=segment(r,end),stride=Math.max(1,(b-a)/8500);
        for(int i=a+1;i<=b;i+=stride){
            camera.project(r.line[i]);shape.lineTo(camera.x,camera.y);
        }
        camera.project(point(r,end));shape.lineTo(camera.x,camera.y);return shape;
    }
    private void lettering(Canvas c,String text,float x,float y,float size,int colour){
        p.setTextAlign(Paint.Align.CENTER);p.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
        p.setTextSize(size*unit);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(4*unit);p.setColor(0xea07111e);c.drawText(text,x,y,p);
        p.setColor(colour);p.setStyle(Paint.Style.FILL);c.drawText(text,x,y,p);
    }
    // Reserve the full painted corridor, including curves, before placing text.
    private void mask(Path past,Path future){
        Path centre=new Path(past);centre.addPath(future);
        p.setStyle(Paint.Style.STROKE);p.setStrokeJoin(Paint.Join.ROUND);
        p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeWidth(24*unit);
        routeMask.rewind();p.getFillPath(centre,routeMask);
        roadMask.setPath(routeMask,new Region(0,0,width,height));
    }
    private void names(Canvas c,Rect safe,String currentRoad){
        RectF allowed=new RectF(safe);
        allowed.inset(3*unit,6*unit);
        labels.sort((a,b)->Integer.compare(b.type,a.type));
        ArrayList<RectF> occupied=new ArrayList<>();
        HashSet<String> used=new HashSet<>();
        occupied.addAll(pins);
        p.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
        for(Label l:labels){
            if(occupied.size()>25)break;
            if(used.contains(l.value)||l.value.length()>25||l.value.equalsIgnoreCase(currentRoad))continue;
            boolean motorway=l.value.matches("M[0-9]{1,3}|A[0-9]{1,4}\\(M\\)");
            boolean major=!motorway&&l.value.matches("A[0-9]{1,4}");
            float size=l.type>=16?21:l.type>=14?17:15;
            p.setTextSize(size*unit);float half=p.measureText(l.value)/2+10*unit;
            RectF bounds=new RectF();
            for(int k=0;k<5;k++){
                float dx=half+16*unit,dy=36*unit;
                float x=l.x+(k==1?dx:k==2?-dx:0),y=l.y+(k==3?dy:k==4?-dy:0);
                bounds.set(x-half,y-20*unit,x+half,y+12*unit);
                if(!allowed.contains(bounds))continue;
                probe.set((int)bounds.left,(int)bounds.top,(int)Math.ceil(bounds.right),(int)Math.ceil(bounds.bottom));
                if(probe.op(roadMask,Region.Op.INTERSECT))continue;
                boolean overlap=false;
                for(RectF r:occupied)if(RectF.intersects(bounds,r)){overlap=true;break;}
                if(overlap)continue;
                occupied.add(bounds);used.add(l.value);
                if(motorway||major){
                    p.setStyle(Paint.Style.FILL);p.setColor(motorway?0xff1b4f80:0xff17534a);
                    c.drawRoundRect(bounds.left+2*unit,bounds.top+2*unit,bounds.right-2*unit,y+8*unit,5*unit,5*unit,p);
                    p.setColor(motorway?0xff8ebde9:0xff79ab9b);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(unit);
                    c.drawRoundRect(bounds.left+2*unit,bounds.top+2*unit,bounds.right-2*unit,y+8*unit,5*unit,5*unit,p);
                    p.setStyle(Paint.Style.FILL);p.setTextAlign(Paint.Align.CENTER);
                    p.setColor(major?0xfff9dd88:0xffeef6ff);c.drawText(l.value,x,y,p);
                }else lettering(c,l.value,x,y,size,l.type>=14?0xffe0e8f2:0xffbccde0);
                break;
            }
        }
    }
    private void marker(Canvas c,float x,float y,double heading,boolean valid,boolean compact){
        float scale=unit*(compact?.62f:1);
        c.save();c.translate(x,y);c.rotate((float)Math.toDegrees(heading));c.scale(scale,scale);
        p.setStyle(Paint.Style.FILL);
        Bitmap symbol=camera.perspective?vehicle:vehiclePlan;
        if(carMarker&&symbol!=null&&valid){
            // In perspective Camera.project puts the horizon .86*h/.74
            // above the car. Its matching 480-high render has the rear
            // axle at (40,104) on an 80x112 canvas. A flat map instead
            // turns the orthographic view about the vehicle centre.
            p.setShader(null);
            p.setColor(0x98020c1d);
            if(camera.perspective)c.drawOval(-29,-12,29,5,p);
            else c.drawOval(-23,-38,23,39,p);
            p.setFilterBitmap(true);
            p.setColor(Color.WHITE);
            RectF box=camera.perspective?new RectF(-40,-104,40,8):new RectF(-24,-40,24,40);
            c.drawBitmap(symbol,null,box,p);
            c.restore();return;
        }
        p.setColor(Color.WHITE);p.setShader(halo);c.drawCircle(0,0,51,p);p.setShader(null);
        c.scale(.91f,.91f);
        p.setStyle(Paint.Style.FILL_AND_STROKE);p.setStrokeJoin(Paint.Join.ROUND);
        p.setStrokeWidth(7);p.setColor(0xff031630);
        c.save();c.translate(0,3);c.drawPath(arrow,p);c.restore();
        p.setStrokeWidth(5);p.setColor(Color.WHITE);p.setShader(arrowTrim);
        c.drawPath(arrow,p);p.setShader(null);
        p.setStyle(Paint.Style.FILL);p.setColor(valid?Color.WHITE:0xff6e829b);
        if(valid)p.setShader(arrowLight);
        c.drawPath(arrow,p);
        if(valid){
            p.setShader(arrowShade);c.drawPath(shade,p);p.setShader(null);
            p.setColor(0xff55bfff);c.drawPath(bevel,p);
            p.setColor(0xccdcffff);p.setStrokeWidth(1.2f);c.drawLine(0,-33,0,14,p);
        }
        c.restore();
    }
    private void destination(Canvas c,Road.Point point){
        camera.project(point);
        float x=camera.x,y=camera.y;
        pins.add(new RectF(x-18*unit,y-38*unit,x+20*unit,y+11*unit));
        c.save();c.translate(x,y);c.scale(unit,unit);
        p.setStyle(Paint.Style.FILL);p.setColor(0xff09223b);c.drawCircle(0,0,10,p);
        p.setColor(0xfff3fcff);c.drawCircle(0,0,6,p);c.drawRoundRect(-2,-32,2,0,2,2,p);
        Path flag=new Path();flag.moveTo(2,-32);flag.lineTo(21,-24);flag.lineTo(2,-16);flag.close();
        p.setColor(0xff59e3cb);c.drawPath(flag,p);c.restore();
    }
    private boolean space(RectF box,Rect safe){
        if(!new RectF(safe).contains(box))return false;
        for(RectF pin:pins)if(RectF.intersects(box,pin))return false;
        return true;
    }
    private void stopLabel(Canvas c,Rect safe,float x,float y,JSONObject site,boolean active){
        String title=AutoGuidance.shortText(site.optString("name","CCS charger"),21);
        String pct=(int)Math.floor(site.optDouble("arrival"))+"% → "+site.optInt("target")+"%";
        String sub=(active?"Stop":"Suggested")+"  ·  "+pct;
        p.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(19*unit);float w=p.measureText(title);
        p.setTextSize(17*unit);float half=.5f*Math.max(w,p.measureText(sub))+17*unit;
        // Try along both sides, then above and below. Preserve map content
        // if there is no clear space for a label inside the host's insets.
        for(int n=0;n<8;n++){
            float dx=half+28*unit;
            float mid=x+(n==0||n==4||n==6?-dx:n==1||n==5||n==7?dx:0);
            float cy=y+(n<2?0:(n==2||n==4||n==5?-60:60)*unit);
            RectF box=new RectF(mid-half,cy-30*unit,mid+half,cy+30*unit);
            if(!space(box,safe))continue;
            probe.set((int)box.left,(int)box.top,(int)Math.ceil(box.right),(int)Math.ceil(box.bottom));
            if(probe.op(roadMask,Region.Op.INTERSECT))continue;
            AutoStyle.panel(c,p,box,15*unit,unit);
            p.setStyle(Paint.Style.FILL);p.setTextSize(19*unit);p.setColor(AutoStyle.TEXT);
            c.drawText(title,mid,cy-4*unit,p);
            p.setTextSize(17*unit);p.setColor(active?AutoStyle.POSITIVE:AutoStyle.WARNING);
            c.drawText(sub,mid,cy+18*unit,p);
            box.inset(-6*unit,-6*unit);pins.add(box);return;
        }
    }
    private void chargers(Canvas c,JSONObject s,Rect safe,boolean overview){
        JSONObject plan=s.optJSONObject("plan");
        if(plan==null||!AutoJourney.powered(s))return;
        boolean active=plan.optBoolean("active");
        if(!active&&!overview)return;
        JSONArray stops=plan.optJSONArray("rows");
        for(int i=0;stops!=null&&i<Math.min(12,stops.length());i++){
            JSONObject site=stops.optJSONObject(i);
            if(site==null||(!active&&!AutoJourney.suggested(s,site)))continue;
            double lon=site.optDouble("lon"),lat=site.optDouble("lat");
            if(!(Math.abs(lon)<=180&&Math.abs(lat)<=90))continue;
            camera.project(lon,lat);float x=camera.x,y=camera.y;
            RectF pin=new RectF(x-22*unit,y-22*unit,x+22*unit,y+22*unit);
            if(!space(pin,safe))continue;
            pins.add(pin);
            boolean ready=AutoStops.fits(site,s)&&!site.optBoolean("full")&&plan.optBoolean("possible");
            p.setStyle(Paint.Style.FILL);p.setColor(AutoStyle.SURFACE);c.drawCircle(x,y,19*unit,p);
            p.setColor(active&&ready?AutoStyle.POSITIVE:AutoStyle.WARNING);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(3*unit);c.drawCircle(x,y,17*unit,p);
            lettering(c,Integer.toString(i+1),x,y+6*unit,18,AutoStyle.TEXT);
            if(overview&&i==0&&ready&&site.optInt("target")>site.optDouble("arrival")&&site.optInt("target")<=100)
                stopLabel(c,safe,x,y,site,active);
        }
    }
    // Follow the actual bend instead of guessing an angle from the manoeuvre name.
    private void arrowAtTurn(Canvas c,Frame f,Rect visible,float hx,float hy){
        double metres=f.state.optDouble("metres");
        if(!(metres>0&&metres<1800)||f.state.optInt("roundExit")>0)return;
        double at=f.state.optDouble("progress",f.progress)+metres/Road.METRES;
        if(at>=f.road.miles-.01)return;
        camera.project(point(f.road,at));
        float x=camera.x,y=camera.y;
        if(Math.hypot(x-hx,y-hy)<91*unit)return;
        // Advance along the route until the arrowhead is beyond the corner.
        double tip=at;
        for(int i=1;i<=22;i++){
            tip=Math.min(f.road.miles,at+i*5/Road.METRES);
            camera.project(point(f.road,tip));
            if(Math.hypot(camera.x-x,camera.y-y)>=27*unit)break;
        }
        float tx=camera.x,ty=camera.y;
        RectF marker=new RectF(tx-23*unit,ty-23*unit,tx+23*unit,ty+23*unit);
        if(!new RectF(visible).contains(marker)||Math.hypot(tx-x,ty-y)<15*unit)return;
        for(RectF item:pins)if(RectF.intersects(marker,item))return;
        camera.project(point(f.road,Math.max(at,tip-24/Road.METRES)));
        float angle=(float)Math.toDegrees(Math.atan2(ty-camera.y,tx-camera.x));
        // A short white line joins the curved blue route to the arrow.
        double start=Math.max(f.progress,at-Math.min(100,24*unit/camera.scale)/Road.METRES);
        Path line=part(f.road,start,tip);
        stroke(c,line,0xff075aa6,12);stroke(c,line,0xfff3fcff,7);
        c.save();c.translate(tx,ty);c.rotate(angle);c.scale(unit,unit);
        Path arrow=new Path();arrow.moveTo(10,0);arrow.lineTo(-12,-10);arrow.lineTo(-8,0);arrow.lineTo(-12,10);arrow.close();
        p.setStrokeWidth(3);p.setColor(0xff075aa6);c.drawPath(arrow,p);
        p.setStyle(Paint.Style.FILL);p.setColor(0xfff3fcff);c.drawPath(arrow,p);c.restore();
        pins.add(marker);
    }
    // Direction chevrons belong to the future route. Never mirror the route
    // direction by drawing them on a past, stale or incident-coloured segment.
    private void chevrons(Canvas c,Path future,Rect safe,boolean overview){
        PathMeasure line=new PathMeasure(future,false);
        float[] pos=new float[2],direction=new float[2];
        float pitch=(overview?108:149)*unit;
        float length=Math.min(line.getLength()-16*unit,Math.max(width,height)*3f);
        int left=overview?6:3;
        for(float at=(overview?64:101)*unit;at<length&&left>0;at+=pitch){
            if(!line.getPosTan(at,pos,direction))continue;
            float x=pos[0],y=pos[1];
            RectF box=new RectF(x-16*unit,y-16*unit,x+16*unit,y+16*unit);
            if(!new RectF(safe).contains(box))continue;
            boolean occupied=false;
            for(RectF pin:pins)if(RectF.intersects(pin,box)){occupied=true;break;}
            if(occupied)continue;
            c.save();c.translate(x,y);c.rotate((float)Math.toDegrees(Math.atan2(direction[1],direction[0])));
            float u=unit*(overview?.65f:1);c.scale(u,u);
            p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(3.2f);p.setColor(0xff23589c);
            c.drawLine(-3.7f,-4,1.5f,0,p);c.drawLine(1.5f,0,-3.7f,4,p);c.restore();left--;
        }
    }
    // Keep closely spaced junctions legible. When a label has to move,
    // its leader stays anchored to the true site or manoeuvre location.
    private void numberedPins(Canvas c,Rect a,List<AutoPreview.Pin> labels){
        float r=19*unit;
        for(AutoPreview.Pin pin:labels){
            camera.project(pin.point);float ox=camera.x,oy=camera.y;
            float x=ox,y=oy;
            boolean found=false;
            for(int i=0;i<37;i++){
                double angle=(i-1)*Math.PI/6-Math.PI/2;
                float size=i==0?0:((i-1)/12+1)*r*2.42f;
                x=ox+size*(float)Math.cos(angle);y=oy+size*(float)Math.sin(angle);
                RectF rect=new RectF(x-r-4,y-r-4,x+r+4,y+r+4);
                if(!space(rect,a))continue;
                pins.add(rect);found=true;break;
            }
            if(!found)continue;
            p.setStyle(Paint.Style.STROKE);p.setColor(0xff122231);p.setStrokeWidth(6*unit);
            c.drawLine(ox,oy,x,y,p);
            p.setColor(pin.colour);p.setStrokeWidth(2.5f*unit);c.drawLine(ox,oy,x,y,p);
            p.setStyle(Paint.Style.FILL);c.drawCircle(ox,oy,3*unit,p);
            p.setColor(0xff0b1624);c.drawCircle(x,y,r+3*unit,p);
            p.setColor(pin.colour);c.drawCircle(x,y,r,p);
            p.setTextAlign(Paint.Align.CENTER);p.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));
            p.setTextSize(22*unit);p.setColor(0xff122231);
            c.drawText(String.valueOf(pin.index),x,y-(p.ascent()+p.descent())/2,p);
        }
    }
    void draw(Canvas c,Frame f,AutoTiles streets){
        draw(c,f,streets,null);
    }
    void draw(Canvas c,Frame f,AutoTiles streets,FollowCamera pose){
        width=c.getWidth();height=c.getHeight();features=tiles=0;
        if(width==0||height==0)return;
        unit=Math.max(.7f,Math.min(2.4f,height/480f));c.drawColor(INK);
        Rect a=new Rect(f.visible);
        if(!a.intersect(0,0,width,height)||a.width()<80||a.height()<80)a.set(0,0,width,height);
        if(f.here==null||f.road==null||f.state==null)return;
        boolean smooth=pose!=null&&pose.active;
        double heading=smooth?pose.marker.angle:bearing(f.road,f.progress);
        boolean following=f.follow&&AutoJourney.fresh(f.state);
        boolean rotate=following&&f.view!=AutoMap.NORTH;
        boolean tilt=following&&f.view==AutoMap.PERSPECTIVE;
        double cameraHeading=rotate?(smooth?pose.view.angle:heading):0;
        Road.Point anchor=following?point(f.road,f.progress):f.here;
        boolean numbered=f.preview!=null&&!f.preview.pins.isEmpty();
        camera=numbered?Camera.fit(f.road,f.progress,a,width,height,anchor,f.preview.pins):
            f.overview?Camera.fit(f.road,f.progress,a,width,height):
            new Camera(anchor,a,width,height,cameraHeading,smooth?pose.zoom:f.zoom,f.panX,f.panY,rotate,tilt);
        for(Path b:geometry)b.rewind();labels.clear();
        if(streets!=null)try{tiles=streets.draw(this,camera);}catch(IOException bad){for(Path b:geometry)b.rewind();labels.clear();}
        for(int i=1;i<=3;i++){p.setStyle(Paint.Style.FILL);p.setColor(COLORS[i]);c.drawPath(geometry[i],p);}
        for(int i=4;i<geometry.length;i++){
            if(i>=9)stroke(c,geometry[i],INK,STROKE[i]+2.5f);
            stroke(c,geometry[i],COLORS[i],STROKE[i]);
        }
        double span=Math.max(1,camera.radius()*1.6/Road.METRES);
        double end=f.overview?f.road.miles:Math.min(f.road.miles,f.progress+span);
        boolean valid=f.state.optBoolean("valid")&&f.state.optBoolean("positionFresh");
        Path behind=f.overview?new Path():part(f.road,Math.max(0,f.progress-span),f.progress);
        Path path=part(f.road,f.progress,end);
        if(camera.perspective){
            // Fade distant roads independently of signs, route and place names.
            p.setStyle(Paint.Style.FILL);p.setColor(Color.WHITE);
            if(horizon==null||horizonHeight!=height){
                horizonHeight=height;
                horizon=new LinearGradient(0,0,0,height*.45f,
                    new int[]{0xea051429,0xc514365c,0x6c1d456b,0x22254b72,0x00254b72},
                    null,Shader.TileMode.CLAMP);
            }
            p.setShader(horizon);
            c.drawRect(0,0,width,height*.45f,p);p.setShader(null);
        }
        stroke(c,behind,0xff647890,8);
        stroke(c,path,0x9812253b,f.overview?14:21);
        stroke(c,path,valid?AutoStyle.CASING:0xff445669,f.overview?10:15);
        stroke(c,path,valid?AutoStyle.ROUTE:0xff8897a5,f.overview?7:12);
        JSONObject traffic=f.state.optJSONObject("traffic");
        JSONArray incidents=traffic==null||traffic.optLong("age",0)>=Traffic.EXPIRE/1000?null:traffic.optJSONArray("items");
        for(int i=0;incidents!=null&&i<Math.min(incidents.length(),100);i++){
            JSONObject item=incidents.optJSONObject(i);if(item==null||!item.optBoolean("matched"))continue;
            double from=Math.max(f.progress,item.optDouble("start",end)),to=Math.min(end,item.optDouble("end",0));
            if(to>from)stroke(c,part(f.road,from,to),item.optBoolean("severe")?0xfffd685e:0xffffb149,f.overview?6:9);
        }
        pins.clear();
        camera.project(anchor);
        float hx=camera.x,hy=camera.y;
        pins.add(new RectF(hx-35*unit,hy-46*unit,hx+35*unit,hy+46*unit));
        if(f.overview&&!numbered)destination(c,f.road.line[f.road.line.length-1]);
        mask(behind,path);
        pins.add(new RectF(a.right-270*unit,a.bottom-28*unit,a.right,a.bottom));
        boolean drive=following&&valid&&!f.overview;
        if(drive){hud.heading(cameraHeading);hud.layout(a,unit,f.state,pins);arrowAtTurn(c,f,a,hx,hy);}
        if(valid&&numbered)numberedPins(c,a,f.preview.pins);
        else if(valid)chargers(c,f.state,a,f.overview);
        if(valid&&!numbered&&(drive||f.overview)&&(incidents==null||incidents.length()==0)&&
                (f.overview||f.state.optDouble("metres",5000)>850))chevrons(c,path,a,f.overview);
        names(c,a,drive?f.state.optString("road"):"");
        double relative=heading-cameraHeading;
        // The arrow lies on the projected road. A rear-view car image stays
        // upright, while the plan-view car turns about its own centre.
        if(tilt)relative=carMarker?0:Math.atan2(Math.sin(relative),.86*Math.cos(relative));
        marker(c,hx,hy,relative,valid,f.overview);
        if(drive)hud.paint(c);
        String attribution=tiles>0?"© OpenStreetMap contributors":"Route only · © OpenStreetMap contributors";
        p.setTextSize(12*unit);float size=p.measureText(attribution);
        lettering(c,attribution,Math.min(width-6-size/2,a.right-8-size/2),a.bottom-10*unit,12,0xffc9dbee);
    }
}
