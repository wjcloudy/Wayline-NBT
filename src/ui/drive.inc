// A live view of the high-voltage pack. Positive current enters the pack.
// Report direction explicitly: this is not a torque meter or motor output.
namespace cockpit {
constexpr int windows[]={30,60,120};
constexpr unsigned output=0x58caff, input=0x63f2c6;
const char* flowLabel(double kw,bool charging,double kph){
    if(!std::isfinite(kw))return "Pack power";
    if(fabs(kw)<.05)return "Idle";
    if(kw<0)return "Power out";
    if(charging)return "Charging";
    return kph>=1?"Recovery":"Power in";
}
const char* const layoutNames[]={"Road","G-force","Power trace","Efficiency","Tyres",
    "Battery","Night","Next turn","Chassis","Twin dials","Panorama","Energy flow",
    "Orbit","Vector","Pulse","Thermal"};
static_assert(sizeof layoutNames/sizeof *layoutNames==Cockpit::ViewCount,"Drive layouts");
constexpr double tau=6.283185307179586;
void number(int cx,int y,int font,double n,int places,unsigned colour=white,const char* unit=""){
    char s[48];
    if(std::isfinite(n))snprintf(s,sizeof s,"%.*f%s",places,n,unit);
    else snprintf(s,sizeof s,"--");
    centre(cx,y,font,std::isfinite(n)?colour:dim,s);
}
void splitRule(int x,int y,int h){
    for(int i=0;i<h;i++)screen.pixel(x,y+i,0x8fcbfe,unsigned(95*ease(std::min(i,h-i)/26.)));
}
// A single translucent annulus with a fine outer highlight. Rasterising
// by radius avoids overpainting the glass at the joins between segments.
void rim(int cx,int cy,int r,double from,double to,double thickness,unsigned left,unsigned right,
         unsigned opacity=255){
    if(to<=from)return;
    const int pad=int(ceil(thickness*.5+1));
    const double d0=(r-pad)*(r-pad),d1=(r+pad)*(r+pad);
    for(int j=-r-pad;j<=r+pad;j++)for(int i=-r-pad;i<=r+pad;i++){
        const int d=i*i+j*j;
        if(d<d0||d>d1)continue;
        double a=atan2(double(j),double(i));
        while(a<from)a+=tau;
        if(a>=from+tau)a-=tau;
        if(a<from||a>to)continue;
        const double k=sqrt(double(d))-r;
        double cover=limit(thickness*.5+.5-fabs(k),0.,1.);
        if(cover==0)continue;
        unsigned c=blend(left,right,unsigned(255*(a-from)/(to-from)));
        if(thickness>4)c=blend(c,white,unsigned(83*ease(k-thickness*.5+2.)));
        screen.pixel(cx+i,cy+j,c,unsigned(opacity*cover));
    }
}
void ticks(int cx,int cy,int r,double start,double step,int n,int every){
    for(int i=0;i<=n;i++){
        double a=start+step*i,x=cos(a),y=sin(a);
        bool major=i%every==0;
        const int h=major?10:4;
        screen.stroke(cx+x*r,cy+y*r,cx+x*(r+h),cy+y*(r+h),major?1.8:1.2,
                      major?0xbae5ff:0x6590b9,major?210:155);
    }
}
void tip(double x,double y,unsigned hue){
    screen.disc(x,y,6.4,0x041024);
    screen.disc(x,y,5,hue);
    screen.disc(x,y,2.65,white);
}
void peakRail(double power,double regen){
    glass(36,319,748,43,13);
    text(58,348,1,dim,"60 s peaks");
    for(int i=0;i<2;i++){
        int x=i?491:196;double peak=i?regen:power;
        const unsigned col=i?input:output;
        rect(x-18,329,1,22,0x355372);
        glyph(i?Control::Down:Control::Up,x+10,340,col,false);
        text(x+34,348,2,col,i?"Regen":"Power");
        if(std::isfinite(peak))value(-(x+255),349,3,white,peak,1," kW");
        else text(-(x+268),347,1,dim,"-- kW");
    }
}
void instrument(const State& t,double kw,bool charging,double kph,int cx=165,int cy=215){
    PeakPair held=t.drivePeaks();
    double power=held.power.held(t.now),regen=held.regen.held(t.now);
    const bool live=std::isfinite(kw),in=live&&kw>=.05;
    const unsigned tint=in?input:output;
    const double amount=live?fabs(kw):0;
    // The two sides share one zero. Scale to the highest indicated mark
    // for the current reading. Tick spacing stays fixed on either side.
    const double scale=std::max(std::max(kw>0?amount*3:amount,0.),std::max(
        std::isfinite(power)?power:0.,std::isfinite(regen)?regen*3.:0.));
    const double unit=25.*std::max(1.,ceil(scale/150.)),sweep=.57,zero=4.71238898-1.14;
    const double needle=motion.needle.value(t.now);
    const bool into=needle>.05;
    const unsigned glow=into?input:output;
    const double fill=live?limit(needle/-unit,-2.,6.)*sweep:0;
    const double start=zero-2*sweep,end=zero+6*sweep;
    halo(cx,cy,120,120,0x03172b,135);
    rim(cx,cy,108,start,zero,4,0x155653,0x397687);
    rim(cx,cy,108,zero,end,4,0x356286,0x153355);
    if(live&&fabs(fill)>.001)
        rim(cx,cy,108,zero+std::min(0.,fill),zero+std::max(0.,fill),7,
            into?input:0x1678ff,into?0x18a6a5:output);
    ticks(cx,cy,116,start,sweep/5,40,5);
    screen.stroke(cx+101*cos(zero),cy+101*sin(zero),cx+122*cos(zero),cy+122*sin(zero),2.25,white);
    // Separate short radial lines mark the two 60-second peaks.
    for(int i=0;i<2;i++){
        double p=i?regen:power;
        if(!std::isfinite(p))continue;
        double a=zero+(i?-1.:1.)*p/unit*sweep,x=cos(a),y=sin(a);
        unsigned c=i?input:output;
        screen.stroke(cx+115*x,cy+115*y,cx+129*x,cy+129*y,5,c,191);
        screen.stroke(cx+115*x,cy+115*y,cx+129*x,cy+129*y,2,white);
    }
    if(live){
        tip(cx+108*cos(zero+fill),cy+108*sin(zero+fill),glow);
    }
    centre(cx,cy-34,2,live?tint:dim,flowLabel(kw,charging,kph));
    char reading[28];
    if(live)snprintf(reading,sizeof reading,amount>=100?"%.0f":"%.1f",amount);
    else snprintf(reading,sizeof reading,"--");
    centre(cx,cy+34,width(reading,15)>193?14:15,white,reading);
    centre(cx,cy+69,4,dim,"kW");
}
void history(const State& t,int top=382,int bottom=461,int start=108,int right=784){
    Trace trace(t,false);
    const double window=trace.elapsed;
    const int zero=(bottom+top)/2;
    const double begin=trace.end-window;
    double peak=0,low=0;
    for(int k=0;k<trace.count;++k){
        double ts,kw,c;trace.at(k,ts,kw,c);
        if(ts<begin-6||ts>trace.end+motion.traceClock.lag*.001||!std::isfinite(kw))continue;
        peak=std::max(peak,-kw);low=std::max(low,kw);
    }
    peak=std::ceil(std::max(25.,peak)/25.)*25.;
    low=std::ceil(std::max(25.,low)/25.)*25.;
    motion.smoothScale(peak,low);
    for(int i=0;i<3;++i){
        const int y=i==1?zero:i?bottom:top;
        const unsigned shade=i==1?0x375574:0x1b3650;
        rect(start,y,right-start,1,shade);
        text(-(start-12),y+6,12,i==1?dim:i?input:output,"%.0f",!i?peak:i==1?0.:low);
        if(i!=1)glyph(i==0?Control::Up:Control::Down,start-64,y,i==0?output:input,false);
    }
    for(int x=start;x<=right;x+=(right-start)/4)
        for(int y=top+1;y<bottom;y+=7)screen.pixel(x,y,dim,72);
    // Split at zero in data space. Colour changes exactly when the current
    // changes sign. Retain empty time on a dropped frame or a stale signal.
    auto segment=[&](double x,double u,double y,double v,bool in){
        unsigned colour=in?input:output;
        double scale=in?(bottom-zero)/low:(zero-top)/peak;
        double a=zero+u*scale,b=zero+v*scale;
        if(y-x<.01)return;
        for(int px=int(ceil(x));px<y;++px){
            double h=u+(v-u)*(px-x)/(y-x);
            int count=int(fabs(h*scale));
            if(!count)continue;
            for(int j=1;j<count;++j)
                screen.pixel(px,zero+(in?j:-j),colour,unsigned(6+38*j/count));
        }
        screen.stroke(x,a,y,b,2.35,colour);
    };
    double last=NAN,prior=NAN,endX=0,endY=0;
    auto axis=[&](double ts){return start+(right-start)*(ts-begin)/window;};
    trace.curve(right-start,[&](double ts,double kw,double,bool connected){
        if(!connected)prior=NAN;
        if(std::isfinite(kw))kw=limit(kw,-peak,low);
        if(ts>=begin&&std::isfinite(kw)){
            double y=axis(ts);
            if(std::isfinite(prior)&&ts>last&&ts-last<6){
                double x=axis(last);
                if(x<start){prior+=(kw-prior)*(begin-last)/(ts-last);x=start;}
                if(prior*kw<0){
                    const double mid=x+(y-x)*prior/(prior-kw);
                    segment(x,prior,mid,0,prior>0);
                    segment(mid,0,y,kw,kw>0);
                }else segment(x,prior,y,kw,kw>0||prior>0);
            }
            endX=y;endY=zero+kw*(kw>0?(bottom-zero)/low:(zero-top)/peak);
        }
        prior=kw;last=ts;
    });
    if(endX>0&&std::isfinite(prior)&&trace.end-last<6){
        const unsigned col=prior>0?input:output;
        tip(endX,endY,col);
    }
    if(!endX){
        int centreX=(start+right)/2;
        screen.span(start,right,zero,0x051930,235);
        centre(centreX,zero+7,2,dim,t.demo||t.enabled()?"Waiting for power":"OPTION for readings");
    }
}
// The graph duration is independent of the 60-second hold. A second
// row is never needed, including on the 960-pixel split surface.
void shortcuts(const State& t){
    const int dx=t.panorama()?302:0;
    if(t.comparing()){
        glass(dx+33,481,757,48,13,true);
        glyph(Control::Turn,dx+64,505,blue);
        text(dx+95,513,1,blue,"%02d / %02d",t.driveView()+1,int(Cockpit::ViewCount));
        text(dx+184,514,4,white,"%s",layoutNames[t.driveView()]);
        cue(dx+361,513,Control::Right,t.driveMap()?"Full":"Map");
        cue(dx+492,513,Control::Press,"Save");
        cue(dx+635,513,Control::Left,"Cancel");
        return;
    }
    cue(dx+45,513,Control::Turn,"History");
    for(int i=0;i<3;++i){
        bool on=i==t.driveWindow;const int x=dx+177+i*64;
        text(x,513,1,on?white:dim,"%d s",windows[i]);
        if(on)activeLine(x-3,524,48);
    }
    cue(dx+399,513,Control::Press,"Trip");
    cue(dx+515,513,Control::Right,!t.fullDrive()?"Charge":t.driveMap()?"Full":"Map");
    cue(dx+644,513,Control::Down,"Layouts");
}
// Render the same shaded frames as the vehicle inspector. Initialise the
// off-screen buffer from the actual road glow, then filter the result in
// both axes to preserve the wheel aspect and antialiased body silhouette.
void car(const State& t,double kw){
    constexpr int w=784,h=358,x=296,y=79,dw=522,dh=238;
    const bool incoming=kw>.05,moving=t.kph()>=1;
    const unsigned accent=incoming?input:output;
    const float cut=float(motion.cutaway.value(t.now));
    const float angle=float(motion.orbit.value(t.now));
    halo(550,201,352,164,incoming?0x0a8b96:0x135cba,147);
    halo(550,288,300,52,accent,75);
    if(std::isfinite(kw)&&(moving||t.charging())&&fabs(kw)>.15){
        const double magnitude=ease(fabs(kw)/45.);
        const double phase=fmod(t.now/2310.,1.);
        // Taper each reflection to the floor. Incoming and outgoing
        // particles move in opposite directions without implying speed.
        for(int i=0;i<7;i++){
            double u=fmod((incoming?1-phase:phase)+i*.391,1.);
            int length=64+i*9;
            double x0=331+(458-length)*u,y0=278+i*5;
            for(int j=0;j<length;++j){
                double f=double(j)/length,s=ease(1.-fabs(2*f-1));
                int row=int(y0+(f-.5)*3.);
                unsigned a=unsigned((54+100*magnitude)*s*ease(1.-fabs(2*u-1.)));
                screen.pixel(int(x0)+j,row,accent,a);
                screen.pixel(int(x0)+j,row-1,accent,a/3);
                screen.pixel(int(x0)+j,row+1,accent,a/3);
            }
        }
    }
    static unsigned work[w*h];
    for(int j=0;j<h;j++){
        unsigned* row=work+j*w;
        const unsigned* back=pixels[y+j*dh/h]+x;
        for(int i=0;i<w;++i)row[i]=back[i*dw/w];
    }
    Ink stage(work,w,h);
    if(!bodyModel.draw(stage,0,0,angle,cut,0,0,kw,t.now,t.brakeVisual())){
        centre(x+dw/2,198,3,dim,"Vehicle view unavailable");
        return;
    }
    for(int j=0;j<dh;++j){
        int v=((2*j+1)*h*128)/dh-128;
        unsigned* row=work+(v>>8)*w;
        for(int i=0;i<dw;++i){
            int u=((2*i+1)*w*128)/dw-128;
            unsigned* p=row+(u>>8);
            pixels[y+j][x+i]=blend(blend(p[0],p[1],u&255),blend(p[w],p[w+1],u&255),v&255);
        }
    }
}
}
void pedals(const State& t){
    double position=t.inputsFresh()?t.car.inputs.pedal:NAN;
    int brake=t.brakeVisual();
    const unsigned red=0xff606c;
    legend(340,Mark::Pedal,"Accelerator",145);
    value(-1156,340,2,white,position,0,"%");
    level(910,355,246,std::isfinite(position)?motion.accelerator.value(t.now):NAN);
    legend(340,Mark::Brake,"Brake",68,2,dim,1187);
    if(brake>0)halo(1285,352,104,45,0xf02434,84);
    text(-1337,340,2,brake>0?red:brake<0?dim:white,brake<0?"--":brake?"On":"Off");
    rect(1198,355,137,9,brake>0?0xb93042:0x284461);
    if(brake>0)activeLine(1199,355,135,red);
}
#include "driving_views.inc"
