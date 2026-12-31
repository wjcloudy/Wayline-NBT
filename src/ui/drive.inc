// A live view of the high-voltage pack. Positive current enters the pack.
// Report direction explicitly: this is not a torque meter or motor output.
namespace cockpit {
constexpr int windows[]={30,60,120};
constexpr unsigned input=0x63f2c6;
unsigned output=0x58caff;
const char* flowLabel(double kw,bool charging,double kph){
    if(!std::isfinite(kw))return "Pack power";
    if(fabs(kw)<.05)return "Idle";
    if(kw<0)return "Power out";
    if(charging)return "Charging";
    return kph>=1?"Recovery":"Power in";
}
constexpr double tau=6.283185307179586;
void number(int cx,int y,int font,double n,int places,unsigned colour=white,const char* unit=""){
    char s[48];
    if(std::isfinite(n))snprintf(s,sizeof s,"%.*f%s",places,n,unit);
    else snprintf(s,sizeof s,"--");
    centre(cx,y,font,std::isfinite(n)?colour:dim,s);
}
void splitRule(int x,int y,int h){
    for(int i=0;i<h;i++)screen.pixel(x,y+i,skin(0x8fcbfe),unsigned(95*ease(std::min(i,h-i)/26.)));
}
#include "drive_gauge.inc"
void tip(double x,double y,unsigned hue){
    screen.disc(x,y,6.4,skin(0x041024));
    screen.disc(x,y,5,hue);
    screen.disc(x,y,2.65,white);
}
void peakRail(double power,double regen){
    glass(36,319,748,43,13);
    text(58,348,1,dim,"60 s peaks");
    for(int i=0;i<2;i++){
        int x=i?491:196;double peak=i?regen:power;
        const unsigned col=i?input:output;
        rect(x-18,329,1,22,skin(0x355372));
        polarity(!i,x+10,340,col);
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
    const double unit=25.*std::max(1.,ceil(scale/150.));
    dial::instrumentFace.draw(cx,cy,live?motion.needle.value(t.now):kw,2*unit,6*unit,regen,power);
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
        const unsigned shade=i==1?skin(0x375574):skin(0x1b3650);
        rect(start,y,right-start,1,shade);
        text(-(start-12),y+6,12,i==1?dim:i?input:output,"%.0f",!i?peak:i==1?0.:low);
        if(i!=1)polarity(i==0,start-64,y,i==0?output:input);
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
        screen.span(start,right,zero,skin(0x051930),235);
        centre(centreX,zero+7,2,dim,t.demo||t.enabled()?"Waiting for power":"OPTION for readings");
    }
}
// The graph duration is independent of the 60-second hold. A second
// row is never needed, including on the 960-pixel split surface.
void shortcuts(const State& t){
    const int shift=t.panorama()?302:0;
    if(t.driveMap()){
        cue(39,514,Control::Turn,"Zoom");
        road::zoomMeter(t.zoom,160,514);
        if(t.zoomNotice>t.now&&(t.zoom==0||t.zoom==4))
            text(261,514,12,accent,t.zoom?"Widest":"Closest");
    }else{
        cue(shift+39,514,Control::Turn,"History");
        for(int i=0;i<3;i++){
            const int x=shift+174+i*68;
            const bool on=t.driveWindow==i;
            text(x,514,1,on?white:dim,"%d s",windows[i]);
            if(on)activeLine(x-4,525,i==2?55:46);
        }
    }
    cue(shift+397,514,Control::Press,"Trip");
    cue(shift+502,514,Control::Right,!t.fullDrive()?"Charge":t.driveMap()?"Instruments":"Map");
    cue(shift+673,514,Control::Down,t.driveDown());
}
}
#include "driving_views.inc"
