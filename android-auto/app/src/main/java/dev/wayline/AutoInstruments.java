package dev.wayline;

import android.graphics.*;
import androidx.car.app.constraints.ConstraintManager;
import androidx.car.app.model.*;
import androidx.core.graphics.drawable.IconCompat;
import static dev.wayline.AutoStyle.*;

/** Static grid artwork. The host renders, labels and focuses each grid item.
 * Only the battery dial is quantitative. Other drawings identify a function. */
final class AutoInstruments {
    enum Art { RANGE, USE, PACK, CHARGE, TRIP, NEARBY, PREFERENCES }
    private final Bitmap bitmap=Bitmap.createBitmap(208,208,Bitmap.Config.ARGB_8888);
    private final Canvas c=new Canvas(bitmap);
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private AutoInstruments(int colour){
        AutoStyle.panel(c,p,new RectF(4,4,204,201),42,1.6f);
        WidgetGlass.pool(c,p,104,100,97,86,tint(colour,38));
        WidgetGlass.pool(c,p,104,179,82,16,tint(colour,37));
        p.setColor(0x48ceeaff);p.setStrokeWidth(1.4f);c.drawLine(47,6,161,6,p);
        p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);
    }
    static boolean grid(AutoHome home){
        if(home.map==null)return false;
        try{
            return home.getCarContext().getCarService(ConstraintManager.class)
                .getContentLimit(ConstraintManager.CONTENT_LIMIT_TYPE_GRID)>=4;
        }catch(RuntimeException unavailable){return false;}
    }
    private static int tint(int col,int alpha){return (col&0xffffff)|(alpha<<24);}
    private void fill(int col){p.setStyle(Paint.Style.FILL);p.setColor(col);}
    private void stroke(int col,float width){p.setColor(col);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(width);}
    private void path(int col,float width,float...xy){
        Path line=new Path();line.moveTo(xy[0],xy[1]);
        for(int i=2;i<xy.length;i+=2)line.lineTo(xy[i],xy[i+1]);
        if(width==0){line.close();fill(col);}else stroke(col,width);c.drawPath(line,p);
    }
    private void dial(double pct,double reserve){
        int main=pct<=reserve?WARNING:WidgetTrace.BLUE;
        boolean known=pct>=0&&pct<=100;
        for(int i=0;i<=40;i++){
            double a=Math.toRadians(137+6.65*i);
            float x=(float)Math.cos(a),y=(float)Math.sin(a);
            float r=i%5==0?75:80;
            stroke(known&&i<=pct*.4?main:0xff57697c,i%5==0?3:1.7f);
            c.drawLine(104+x*r,108+y*r,104+x*86,108+y*86,p);
        }
        RectF arc=new RectF(39,43,169,173);
        stroke(0xff29415e,10);c.drawArc(arc,137,266,false,p);
        if(known&&pct>0){
            float sweep=(float)pct*2.66f;
            stroke(main,9);
            if(pct>reserve)p.setShader(new LinearGradient(39,0,169,0,0xff138aff,main,Shader.TileMode.CLAMP));
            c.drawArc(arc,137,sweep,false,p);p.setShader(null);
            double a=Math.toRadians(137+sweep);float x=104+65*(float)Math.cos(a),y=108+65*(float)Math.sin(a);
            WidgetGlass.pool(c,p,x,y,16,16,main);fill(Color.WHITE);c.drawCircle(x,y,5.5f,p);
        }
        if(known&&reserve>0&&reserve<100){
            double a=Math.toRadians(137+reserve*2.66);float x=(float)Math.cos(a),y=(float)Math.sin(a);
            stroke(WARNING,3);c.drawLine(104+x*56,108+y*56,104+x*73,108+y*73,p);
        }
        if(known){
            p.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(pct>=99.5?37:44);fill(TEXT);c.drawText(HuReading.fmt(pct,"%.0f%%"),104,120,p);
        }else{
            stroke(SUB,6);c.drawRoundRect(74,90,128,119,6,6,p);c.drawLine(136,100,136,109,p);
        }
        path(known?main:SUB,0,111,138,87,160,103,160,99,179,122,154,107,154);
    }
    private void art(Art kind,double pct,double reserve,int hue){
        switch(kind){
            case RANGE:dial(pct,reserve);break;
            case USE:{
                Path leaf=new Path();leaf.moveTo(51,137);leaf.cubicTo(31,68,107,73,154,43);
                leaf.cubicTo(173,114,135,177,71,151);leaf.lineTo(125,82);leaf.close();
                fill(hue);c.drawPath(leaf,p);
                path(TEXT,7,44,159,73,130,101,104,124,83);break;
            }
            case PACK:
                for(int k=2;k>=0;k--){
                    int y=76+k*28;
                    int col=k==0?hue:k==1?0xff5d95d5:0xff3971aa;
                    path(col,0,36,y,104,y-35,172,y,172,y+12,104,y+48,36,y+12);
                    path(0x66122640,0,104,y+34,172,y,172,y+12,104,y+48);
                    path(0x44122640,0,36,y,104,y+34,104,y+48,36,y+12);
                    for(int i=-1;i<=1;i++)path(0x89132640,4,74+18*i,y-15+9*i,134+18*i,y+15+9*i);
                }break;
            case CHARGE:
                stroke(hue,9);c.drawRoundRect(50,46,127,156,12,12,p);
                path(hue,10,39,160,138,160);path(hue,7,130,96,146,107,146,134,160,134,160,77,147,63);
                path(TEXT,0,97,64,65,106,87,106,78,137,113,92,93,92);break;
            case TRIP:
                stroke(hue,8);Path route=new Path();route.moveTo(57,149);route.cubicTo(69,97,125,148,108,102);
                route.cubicTo(92,64,122,57,145,54);c.drawPath(route,p);
                fill(0xff20354b);c.drawCircle(57,149,16,p);stroke(TEXT,6);c.drawCircle(57,149,15,p);
                fill(hue);c.drawCircle(146,60,24,p);
                path(hue,0,124,70,146,96,168,70);
                fill(BASE);c.drawCircle(146,60,10,p);break;
            case NEARBY:
                stroke(hue,10);c.drawCircle(91,90,46,p);path(hue,16,126,126,160,160);
                path(TEXT,0,98,57,71,97,89,97,82,121,111,84,93,84);break;
            case PREFERENCES:
                for(int i=0;i<3;i++){
                    int y=64+i*40,x=i==0?80:i==1?129:98;
                    path(hue,7,48,y,160,y);fill(0xff142333);c.drawCircle(x,y,17,p);
                    fill(i==1?TEXT:hue);c.drawCircle(x,y,12,p);
                }break;
        }
    }
    static CarIcon image(Art art,double pct,double reserve){
        int hue=art==Art.USE||art==Art.CHARGE||art==Art.NEARBY?WidgetTrace.MINT:WidgetTrace.BLUE;
        AutoInstruments icon=new AutoInstruments(hue);icon.art(art,pct,reserve,hue);
        return new CarIcon.Builder(IconCompat.createWithBitmap(icon.bitmap)).build();
    }
    static GridItem tile(Art art,String label,String detail,double pct,double reserve,Runnable open){
        return new GridItem.Builder().setTitle(label).setText(AutoGuidance.shortText(detail,28))
            .setImage(image(art,pct,reserve),GridItem.IMAGE_TYPE_LARGE).setOnClickListener(open::run).build();
    }
    static GridTemplate menu(String heading,ActionStrip actions,GridItem...tiles){
        ItemList.Builder items=new ItemList.Builder();
        for(GridItem item:tiles)items.addItem(item);
        GridTemplate.Builder grid=new GridTemplate.Builder().setTitle(heading).setHeaderAction(Action.BACK).setSingleList(items.build());
        if(actions!=null)grid.setActionStrip(actions);
        return grid.build();
    }
}
