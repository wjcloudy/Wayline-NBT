package dev.wayline;

import android.annotation.SuppressLint;
import android.animation.ObjectAnimator;
import android.animation.ValueAnimator;
import android.app.KeyguardManager;
import android.content.*;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.provider.Settings;
import android.text.TextUtils;
import android.util.DisplayMetrics;
import android.view.*;
import android.widget.*;

// Optional, explicitly enabled trip display. Does not inspect the foreground app.
final class RangeCard {
    final Drive drive;
    final CardStyle style;
    final WindowManager windows;
    final WindowManager.LayoutParams params;
    final LinearLayout card;
    final TextView heading,liveBadge,estimate,detail;
    final BatteryPulse pulse=new BatteryPulse();
    final ObjectAnimator blink;
    final View chart,highlight,speedRing;
    private SpeedLimits.Sign reserveSign;
    private final Runnable expireSign=()->setSign(null);
    private void setSign(SpeedLimits.Sign sign){
        reserveSign=sign;
        speedRing.setContentDescription(sign==null?"Range maximum unavailable":"Range maximum "+sign.value+" "+sign.unit);
        speedRing.invalidate();
    }
    final FrameLayout plot;
    final ValueAnimator chargingPulse;
    final ChargeReadout readings=new ChargeReadout();
    private long shownLevel=-1,shownPower=-1;
    final ChargeGauge gauge;
    private Companion current;
    private Canvas surface;
    final TextView[] fields=new TextView[5];
    final SharedPreferences position;
    boolean attached,dragging;
    int dp(int value){return Math.round(value*drive.getResources().getDisplayMetrics().density);}
    TextView line(int sp,int color,int maxLines){
        TextView view=new TextView(drive);
        view.setTextSize(sp);view.setTextColor(color);view.setMaxLines(maxLines);
        view.setEllipsize(TextUtils.TruncateAt.END);view.setIncludeFontPadding(false);
        view.setTypeface(Typeface.DEFAULT_BOLD);return view;
    }
    @SuppressLint("ClickableViewAccessibility")
    RangeCard(Drive service,CardStyle appearance){
        drive=service;style=appearance;windows=drive.getSystemService(WindowManager.class);
        position=drive.getSharedPreferences("card-location",Context.MODE_PRIVATE);
        params=new WindowManager.LayoutParams(dp(style.width),WindowManager.LayoutParams.WRAP_CONTENT,
            WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE,PixelFormat.TRANSLUCENT);
        params.gravity=Gravity.TOP|Gravity.START;
        card=new LinearLayout(drive);card.setGravity(Gravity.CENTER_VERTICAL);
        GradientDrawable shape=new GradientDrawable();shape.setCornerRadius(dp(18));
        shape.setColor(style.light?Color.WHITE:0xff10263a);
        shape.setAlpha(Math.round(style.opacity*2.55f));
        int padding=style.width<250?10:14;
        card.setBackground(shape);card.setElevation(dp(6));card.setPadding(dp(padding+3),dp(padding),0,dp(padding));
        LinearLayout lines=new LinearLayout(drive);lines.setOrientation(LinearLayout.VERTICAL);
        int ink=style.light?0xff10263a:Color.WHITE;
        heading=line(style.caption,style.light?0xff00654f:0xff91dfcc,2);
        liveBadge=line(style.caption,heading.getCurrentTextColor(),1);
        liveBadge.setText(R.string.overlay_live);liveBadge.setPadding(dp(5),0,0,0);
        liveBadge.setContentDescription(drive.getString(R.string.overlay_live_description));
        blink=ObjectAnimator.ofFloat(liveBadge,View.ALPHA,1f,.62f,1f);
        blink.setDuration(950);
        LinearLayout header=new LinearLayout(drive);
        header.setGravity(Gravity.CENTER_VERTICAL);
        header.addView(heading,new LinearLayout.LayoutParams(-2,-2,1));
        header.addView(liveBadge);
        estimate=line(style.headline,ink,2);estimate.setPadding(0,dp(3),0,0);
        detail=line(style.caption,style.light?0xff24415d:0xffe2edfc,4);
        detail.setPadding(0,dp(5),0,0);
        lines.addView(header,new LinearLayout.LayoutParams(-1,-2));
        lines.addView(estimate);lines.addView(detail);
        Paint pen=new Paint(Paint.ANTI_ALIAS_FLAG);
        pen.setTypeface(Typeface.DEFAULT_BOLD);
        gauge=new ChargeGauge(style){
            float measure(String text){return pen.measureText(text);}
            void label(String text,float x,float baseline,int color){
                pen.setColor(color);surface.drawText(text,x,baseline,pen);
            }
            void line(float x,float y,float endX,float endY,float thickness,int color){
                pen.setColor(color);pen.setStrokeWidth(thickness);
                pen.setStrokeCap((color==accent || color==heat) && thickness<=3?Paint.Cap.ROUND:Paint.Cap.BUTT);
                surface.drawLine(x,y,endX,endY,pen);
            }
        };
        pen.setTextSize(gauge.font);
        chart=new View(drive){
            @Override protected void onDraw(Canvas canvas){
                float density=getResources().getDisplayMetrics().density;
                canvas.save();canvas.scale(density,density);
                surface=canvas;
                try{gauge.draw(getWidth()/density,current,drive.chargeTrace);}
                finally{surface=null;canvas.restore();}
            }
        };
        plot=new FrameLayout(drive);
        plot.addView(chart,new FrameLayout.LayoutParams(-1,-1));
        // Only animate this small layer. The chart underneath can contain 120 samples.
        Paint glow=new Paint(Paint.ANTI_ALIAS_FLAG);
        glow.setShader(new LinearGradient(0,0,1,0,
            new int[]{0,0x8000896e,Color.WHITE,Color.WHITE,0},
            new float[]{0,.32f,.68f,.78f,1},Shader.TileMode.CLAMP));
        chargingPulse=ValueAnimator.ofFloat(0f,1f);
        chargingPulse.setDuration(2200);
        chargingPulse.setInterpolator(new android.view.animation.LinearInterpolator());
        chargingPulse.setRepeatCount(ValueAnimator.INFINITE);
        highlight=new View(drive){
            @Override protected void onDraw(Canvas canvas){
                float density=getResources().getDisplayMetrics().density,width=getWidth()/density;
                if(width<80 || current==null || !(current.chargePercent>0))return;
                float end=gauge.fillEnd(width,displayLevel(drive.now()));
                if(end<=3)return;
                canvas.save();canvas.scale(density,density);surface=canvas;
                try{
                    gauge.bar(width,end);
                    float span=end-3;
                    canvas.save();
                    canvas.clipRect(3,7.5f,end,16.5f);
                    canvas.translate(3+span*ChargeGauge.bandLeft(chargingPulse.getAnimatedFraction()),0);
                    canvas.scale(span*ChargeGauge.BAND,1);
                    canvas.drawRect(0,7.5f,1,16.5f,glow);canvas.restore();
                    gauge.divisions(width,current);
                }finally{surface=null;canvas.restore();}
            }
        };
        plot.addView(highlight,new FrameLayout.LayoutParams(-1,dp(22)));
        chargingPulse.addUpdateListener(animation->{
            showMeasurements(drive.now());
            highlight.invalidate();
        });
        lines.addView(plot,new LinearLayout.LayoutParams(-1,0));
        // A long operator name must never push a later selection off the card.
        for(int i=0;i<fields.length;i++){
            TextView field=line(style.caption,detail.getCurrentTextColor(),1);
            field.setPadding(0,dp(i==0?5:2),0,0);
            fields[i]=field;lines.addView(field);
        }
        card.addView(lines,new LinearLayout.LayoutParams(0,-2,1));
        TextView close=line(25,ink,1);close.setText("×");close.setGravity(Gravity.CENTER);
        close.setContentDescription("Hide until you return to Maps from Wayline");
        close.setOnClickListener(v->drive.dismissCard());
        // Share the close-button column without taking space from the text.
        LinearLayout side=new LinearLayout(drive);
        side.setOrientation(LinearLayout.VERTICAL);side.setGravity(Gravity.CENTER);
        side.addView(close,new LinearLayout.LayoutParams(dp(48),dp(48)));
        Paint badge=new Paint(Paint.ANTI_ALIAS_FLAG);
        badge.setTextAlign(Paint.Align.CENTER);badge.setTypeface(Typeface.DEFAULT_BOLD);
        speedRing=new View(drive){
            @Override protected void onDraw(Canvas canvas){
                canvas.save();
                canvas.scale(getWidth()/48f,getHeight()/48f);
                badge.setColor(0xff27df91);canvas.drawCircle(24,24,23,badge);
                badge.setColor(0xff082d2c);canvas.drawCircle(24,24,19.5f,badge);
                badge.setColor(0xff8dffcf);badge.setTextSize(8);
                canvas.drawText("MAX",24,14,badge);
                badge.setColor(Color.WHITE);badge.setTextSize(17);
                canvas.drawText(reserveSign==null?"—":String.valueOf(reserveSign.value),24,29,badge);
                if(reserveSign!=null){
                    badge.setTextSize(8);
                    canvas.drawText(reserveSign.unit,24,38,badge);
                }
                canvas.restore();
            }
        };
        side.addView(speedRing,new LinearLayout.LayoutParams(dp(48),dp(48)));
        side.setPadding(0,0,dp(5),0);
        card.addView(side,new LinearLayout.LayoutParams(-2,-2));
        lines.setContentDescription("Open trip options in Wayline");
        lines.setOnClickListener(v->openWayline(false));
        fields[0].setOnClickListener(v->openWayline(true));
        fields[0].setClickable(false);
        View.OnTouchListener drag=new View.OnTouchListener(){
            float x,y;int left,top;
            public boolean onTouch(View v,MotionEvent e){
                switch(e.getActionMasked()){
                    case MotionEvent.ACTION_DOWN:
                        x=e.getRawX();y=e.getRawY();left=params.x;top=params.y;dragging=false;break;
                    case MotionEvent.ACTION_MOVE:
                        int dx=(int)(e.getRawX()-x),dy=(int)(e.getRawY()-y);
                        if(card.getLayoutDirection()==View.LAYOUT_DIRECTION_RTL)dx=-dx;
                        if(Math.abs(dx)+Math.abs(dy)>dp(6))dragging=true;
                        if(dragging){
                            DisplayMetrics m=drive.getResources().getDisplayMetrics();
                            params.x=CardStyle.offset(-1,left+dx,m.widthPixels,card.getWidth());
                            params.y=CardStyle.offset(-1,top+dy,m.heightPixels,card.getHeight());
                            update();
                        }
                        break;
                    case MotionEvent.ACTION_UP:
                        if(!dragging)v.performClick();
                        else{
                            DisplayMetrics m=drive.getResources().getDisplayMetrics();
                            position.edit().putFloat("x",(float)params.x/Math.max(1,m.widthPixels-card.getWidth()))
                                .putFloat("y",(float)params.y/Math.max(1,m.heightPixels-card.getHeight())).apply();
                        }
                        dragging=false;break;
                    case MotionEvent.ACTION_CANCEL:dragging=false;break;
                }
                return true;
            }
        };
        lines.setOnTouchListener(drag);
        fields[0].setOnTouchListener((v,e)->v.isClickable() && drag.onTouch(v,e));
        card.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{
            if(attached && (r-l!=or-ol || b-t!=ob-ot))card.post(this::place);
        });
    }
    void openWayline(boolean crossing){
        try{drive.startActivity(new Intent(drive,Main.class).putExtra(crossing?"checkIn":"chargers",drive.tripId)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_SINGLE_TOP|Intent.FLAG_ACTIVITY_CLEAR_TOP));}
        catch(RuntimeException ignored){Toast.makeText(drive,"Open Wayline from the trip notification",Toast.LENGTH_SHORT).show();}
    }
    void update(){
        if(attached)try{windows.updateViewLayout(card,params);}catch(RuntimeException ignored){hide();}
    }
    void place(){
        if(dragging)return;
        DisplayMetrics m=drive.getResources().getDisplayMetrics();
        int w=Math.min(dp(style.width),Math.max(1,m.widthPixels-dp(16)));
        int x=CardStyle.offset(position.getFloat("x",-1),dp(9),m.widthPixels,w);
        int y=CardStyle.offset(position.getFloat("y",-1),dp(155),m.heightPixels,card.getHeight());
        if(params.width!=w || params.x!=x || params.y!=y){
            params.width=w;params.x=x;params.y=y;update();
        }
    }
    static void textIfChanged(TextView view,String text){
        if(!TextUtils.equals(view.getText(),text))view.setText(text);
    }
    private final BatteryProjection.ChargingLevel chargeLevel=new BatteryProjection.ChargingLevel();
    private long chargeSession;
    double displayLevel(long now){
        double level=drive.batteryProjection.displaySoc(now,drive.energy.soc,drive.energy.capacity,current.chargeTarget);
        return chargeLevel.update(now,chargeSession,drive.energy.soc,level,current.chargeTarget);
    }
    private boolean showLevel,showRate;
    private TextView batteryField;
    private final Runnable refreshLevel=new Runnable(){
        @Override public void run(){
            if(!attached || drive.paused || drive.batteryProjection.remaining(drive.now())==0)return;
            showMeasurements(drive.now());
            card.postDelayed(this,180);
        }
    };
    void showMeasurements(long now){
        long level=Math.round(displayLevel(now)*10);
        if(shownLevel!=level){
            String value=(level/10)+"."+(level%10)+"%";
            if(showLevel)textIfChanged(heading,"Wayline · "+value);
            if(batteryField!=null)textIfChanged(batteryField,value+" now");
            shownLevel=level;
        }
        if(showRate){
            long power=Math.round(readings.at(now)*10);
            if(shownPower!=power)textIfChanged(estimate,(power/10)+"."+(power%10)+" kW in");
            shownPower=power;
        }
    }
    void show(Companion summary,org.json.JSONObject state){
        if(!Settings.canDrawOverlays(drive)||drive.getSystemService(KeyguardManager.class).isKeyguardLocked()){hide();return;}
        boolean live=state.optBoolean("live");
        drive.ui.removeCallbacks(expireSign);
        long wall=System.currentTimeMillis();
        setSign(SpeedLimits.reserveSign(state,wall));
        if(reserveSign!=null)drive.ui.postDelayed(expireSign,Math.min(4000,state.optLong("speedUntil")-wall));
        String title=summary.heading;
        long now=drive.now();
        current=summary;
        card.removeCallbacks(refreshLevel);
        boolean projecting=!drive.paused && drive.batteryProjection.remaining(now)>0;
        boolean receiving=projecting && summary.charging && drive.chargeDetection.confirmed(now);
        boolean stale=drive.gotReading && now-drive.lastReading>=BatteryProjection.LEVEL_MS;
        org.json.JSONObject stats=state.optJSONObject("chargeStats");
        chargeSession=summary.charging && !drive.paused && !stale && stats!=null &&
            (receiving || stats.optDouble("lastKw",0)>0)?stats.optLong("session"):0;
        showLevel=(projecting || chargeSession>0) && title.contains("%");
        batteryField=null;showRate=receiving;
        shownLevel=shownPower=-1;
        boolean animate=receiving && ValueAnimator.areAnimatorsEnabled();
        if(live){
            // The live suffix moves to a separate view so the SOC digits never fade.
            if(title.endsWith(" live") || title.endsWith(" Live"))title=title.substring(0,title.length()-5);
            if(title.endsWith(" ·"))title=title.substring(0,title.length()-2);
            liveBadge.setVisibility(View.VISIBLE);
        }else{
            blink.cancel();liveBadge.setAlpha(1f);liveBadge.setVisibility(View.GONE);
            if(stale && !drive.paused)title+="\nSOC stale";
        }
        if(!showLevel)textIfChanged(heading,title);
        if(receiving)readings.sample(now,drive.volts*drive.amps/1000,animate);
        else textIfChanged(estimate,summary.estimate);
        if(!animate)stopPulse();
        if(projecting && !summary.status && !summary.urgent && "battery".equals(style.primary))
            batteryField=estimate;
        textIfChanged(detail,summary.detail);
        int height=dp(gauge.height(summary,drive.chargeTrace.points));
        plot.setVisibility(height>0?View.VISIBLE:View.GONE);
        if(plot.getLayoutParams().height!=height){
            plot.getLayoutParams().height=height;plot.requestLayout();
        }
        if(height>0)chart.invalidate();
        boolean priority=summary.urgent || summary.status;
        detail.setVisibility(priority && style.showDetail(summary)?View.VISIBLE:View.GONE);
        String[] values=priority||summary.detail.isEmpty()?new String[0]:summary.detail.split("\n");
        org.json.JSONObject crossing=state.optJSONObject("crossing");
        boolean checkIn=!priority && crossing!=null && crossing.has("eta");
        fields[0].setClickable(checkIn);
        int firstLines=checkIn?2:1;
        if(fields[0].getMaxLines()!=firstLines)fields[0].setMaxLines(firstLines);
        for(int i=0;i<fields.length;i++){
            if(i<values.length){
                if(projecting && (values[i].endsWith("% now") || values[i].endsWith("% est.")))
                    batteryField=fields[i];
                else textIfChanged(fields[i],values[i]);
            }
            fields[i].setVisibility(i<values.length?View.VISIBLE:View.GONE);
        }
        estimate.setTextColor(summary.urgent?(style.light?0xffa33300:0xffffbc80):(style.light?0xff10263a:Color.WHITE));
        place();
        if(!attached){
            windows.addView(card,params);
            attached=true;
        }
        if(showLevel || showRate || batteryField!=null){
            showMeasurements(now);
            if(!animate)card.postDelayed(refreshLevel,180);
        }
        if(animate){
            highlight.setVisibility(View.VISIBLE);
            if(!chargingPulse.isStarted())chargingPulse.start();
        }
        if(attached && live && pulse.take(drive.lastReading,now) && ValueAnimator.areAnimatorsEnabled()){
            blink.cancel();blink.start();
        }
    }
    void stopPulse(){
        if(chargingPulse.isStarted())chargingPulse.cancel();
        readings.reset();
        highlight.setVisibility(View.GONE);
    }
    void hide(){
        drive.ui.removeCallbacks(expireSign);
        card.removeCallbacks(refreshLevel);stopPulse();
        blink.cancel();liveBadge.setAlpha(1f);
        if(attached || card.isAttachedToWindow())try{windows.removeViewImmediate(card);}catch(RuntimeException ignored){}
        attached=dragging=false;
    }
}
