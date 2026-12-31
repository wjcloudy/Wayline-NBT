package dev.wayline;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Build;
import android.view.*;
import android.widget.*;
import androidx.core.graphics.PathParser;

/** Shared layout for the handset. No projected Android Auto templates depend on this. */
abstract class PhonePage extends Activity {
    static final int BASE=0xff020b19,WHITE=0xfff6fbff,BLUE=0xff75e2ff,DIM=0xffbfd5eb,
        MINT=0xff62ebcd,AMBER=0xffffbb72,LINE=0xff325170;
    static final String CAR="M3 10l2-6h14l2 6m-18 0h18l1 2v6H2v-6l1-2M4 18v2m16-2v2M5 14h2m10 0h2",
        MAP="M2.5 5.5 9 3l6 2.5L21.5 3v15.5L15 21l-6-2.5L2.5 21zM9 3v15.5M15 5.5V21",
        TRIP="M4 12h16m-7-7 7 7-7 7",NAV="M20 3 3 10l8 3 3 8Z",
        WAVE="M2 12h5l3-7 4 14 3-7h5",NEXT="M9 5l7 7-7 7",BACK="M15 5l-7 7 7 7",
        AUDIO="M9 17V6l11-3v12M9 17a3 3 0 1 1-6 0a3 3 0 0 1 6 0M20 15a3 3 0 1 1-6 0a3 3 0 0 1 6 0",
        LINK="M4 8Q12 1 20 8M7 12Q12 7 17 12M10 16Q12 14 14 16M12 19v.1",
        PHONE="M7 2.5h10q1.5 0 1.5 1.5v16q0 1.5-1.5 1.5H7q-1.5 0-1.5-1.5V4Q5.5 2.5 7 2.5M10 18.5h4",
        FILES="M2.5 6q0-2 2-2H9l2.5 3H20q1.5 0 1.5 2v9q0 2-2 2h-15q-2 0-2-2Z",
        DRIVE="M3 15 6 5h12l3 10v4H3zM3 14h18M15 16.5h2";
    LinearLayout root;
    ScrollView scroll;
    final int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    final LinearLayout column(){
        LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;
    }
    private PhoneGlass glass(PhoneGlass.Kind kind){return new PhoneGlass(this,kind);}
    private RippleDrawable ripple(Drawable background){
        return new RippleDrawable(ColorStateList.valueOf(0x403297cc),background,null);
    }
    private View symbol(String data,int size){
        Path icon=PathParser.createPathFromPathData(data);
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setStyle(Paint.Style.STROKE);p.setColor(BLUE);p.setStrokeWidth(1.65f);
        p.setStrokeJoin(Paint.Join.ROUND);p.setStrokeCap(Paint.Cap.ROUND);
        View v=new View(this){
            @Override protected void onDraw(Canvas c){
                int save=c.save();c.scale(getWidth()/24f,getHeight()/24f);c.drawPath(icon,p);c.restoreToCount(save);
            }
        };
        v.setLayoutParams(new LinearLayout.LayoutParams(dp(size),dp(size)));
        v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);return v;
    }
    final void page(String title,String previous){page(title,previous,PhoneGlass.Kind.NIGHT);}
    final void page(String title,String previous,PhoneGlass.Kind backdrop){
        setTitle(title);
        scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(BASE);
        scroll.setOnApplyWindowInsetsListener((v,ins)->{
            v.setPadding(ins.getSystemWindowInsetLeft(),ins.getSystemWindowInsetTop(),
                ins.getSystemWindowInsetRight(),ins.getSystemWindowInsetBottom());return ins;
        });
        root=column();
        int pad=dp(Math.max(14,Math.min(26,getResources().getConfiguration().screenWidthDp/22)));
        root.setPadding(pad,dp(6),pad,dp(30));
        root.setBackground(glass(backdrop));
        scroll.addView(root,new ScrollView.LayoutParams(-1,-2));
        LinearLayout back=new LinearLayout(this);back.setGravity(Gravity.CENTER_VERTICAL);
        back.setMinimumHeight(dp(48));back.setBackground(new RippleDrawable(
            ColorStateList.valueOf(0x4058bfff),null,new ColorDrawable(WHITE)));
        back.addView(symbol(BACK,19));label(back,"  "+previous,16,BLUE,0);
        back.setContentDescription("Back to "+previous);back.setFocusable(true);
        back.setOnClickListener(v->finish());root.addView(back,new LinearLayout.LayoutParams(-2,-2));
        TextView heading=label(root,title,32,WHITE,2);heading.setLetterSpacing(-.02f);
        heading.setPadding(0,0,0,dp(5));
        if(Build.VERSION.SDK_INT>=28)heading.setAccessibilityHeading(true);
        setContentView(scroll);
    }
    final void add(LinearLayout parent,View view,int top){
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(top);parent.addView(view,p);
    }
    final LinearLayout card(LinearLayout parent){
        LinearLayout v=column();v.setPadding(dp(15),dp(13),dp(15),dp(15));
        v.setBackground(glass(PhoneGlass.Kind.PANEL));add(parent,v,13);return v;
    }
    final LinearLayout card(String icon,String name){
        LinearLayout v=card(root);rowTitle(v,icon,name);return v;
    }
    final TextView rowTitle(LinearLayout parent,String icon,String name){
        LinearLayout bar=new LinearLayout(this);bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.addView(symbol(icon,22));parent.addView(bar);
        TextView title=label(bar,name,18,WHITE,0);title.setPadding(dp(9),0,0,0);strong(title);
        if(Build.VERSION.SDK_INT>=28)title.setAccessibilityHeading(true);
        return title;
    }
    final TextView label(LinearLayout parent,String title,int size,int color){return label(parent,title,size,color,6);}
    final TextView label(LinearLayout parent,String title,int size,int color,int top){
        TextView v=new TextView(this);
        v.setTypeface(getResources().getFont(R.font.lato_regular));
        v.setTextSize(size);v.setTextColor(color);v.setText(title);v.setLineSpacing(dp(3),1);
        v.setPadding(0,dp(top),0,dp(1));parent.addView(v);return v;
    }
    final TextView statusLine(String path,int colour){
        LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER_VERTICAL);
        row.addView(symbol(path,20));add(root,row,9);
        TextView value=label(row,"",15,colour,0);value.setPadding(dp(10),0,0,0);
        return value;
    }
    final TextView note(LinearLayout parent,String copy){return label(parent,copy,15,DIM);}
    final TextView updates(LinearLayout parent){
        TextView v=label(parent,"",15,BLUE,9);
        v.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);return v;
    }
    static void strong(TextView text){text.setTypeface(text.getResources().getFont(R.font.lato_semibold));}
    static void text(TextView v,String next){if(!next.contentEquals(v.getText()))v.setText(next);}
    static void visible(View view,boolean show){
        int next=show?View.VISIBLE:View.GONE;if(view.getVisibility()!=next)view.setVisibility(next);
    }
    static void enabled(View view,boolean enable){view.setEnabled(enable);view.setAlpha(enable?1f:.48f);}
    final Button action(LinearLayout parent,String title,boolean primary,Runnable task){
        Button b=new Button(this);b.setAllCaps(false);b.setTextSize(16);b.setText(title);strong(b);
        b.setTextColor(primary?0xff031a32:WHITE);b.setMinHeight(dp(50));b.setStateListAnimator(null);
        b.setPadding(dp(12),dp(9),dp(12),dp(9));
        b.setLetterSpacing(0);b.setBackground(ripple(glass(primary?PhoneGlass.Kind.PRIMARY:PhoneGlass.Kind.ACTION)));
        b.setOnClickListener(v->task.run());add(parent,b,10);return b;
    }
    final TextView link(String icon,String title,String description,Runnable task){
        LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER_VERTICAL);row.setMinimumHeight(dp(76));
        row.setPadding(dp(14),dp(11),dp(11),dp(11));
        row.setBackground(ripple(glass(PhoneGlass.Kind.LINK)));row.addView(symbol(icon,25));
        LinearLayout group=column();group.setPadding(dp(12),0,dp(6),0);
        row.addView(group,new LinearLayout.LayoutParams(0,-2,1));row.addView(symbol(NEXT,19));
        strong(label(group,title,17,WHITE,0));TextView hint=label(group,description,14,DIM,2);
        row.setFocusable(true);row.setOnClickListener(v->task.run());add(root,row,10);return hint;
    }
    final Switch toggle(LinearLayout into,String title){
        Switch s=new Switch(this);s.setText(title);s.setTextSize(16);s.setTextColor(WHITE);
        s.setTypeface(getResources().getFont(R.font.lato_medium));s.setMinHeight(dp(50));s.setSwitchPadding(dp(12));s.setShowText(false);
        int[][] states={{android.R.attr.state_checked},{}};
        s.setThumbTintList(new ColorStateList(states,new int[]{BLUE,0xffa1b5cb}));
        s.setTrackTintList(new ColorStateList(states,new int[]{0xff276da1,0xff41607c}));add(into,s,5);return s;
    }
    final void explain(String title,String body,String yes,Runnable action){
        new AlertDialog.Builder(this).setTitle(title).setMessage(body).setNegativeButton("Cancel",null)
            .setPositiveButton(yes,(d,id)->action.run()).show();
    }
}
