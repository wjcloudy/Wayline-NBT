// M1-1. One bevelled glass rail in two sizes. Keep the optics independent
// of the sampled power. prepare() runs once per size on the UI thread.
// A frame composites the cached lens and changes only the lit interval,
// live pointer and the two peaks. No per-pixel trigonometry during a sweep.
namespace dial {
using optic::sat;
using optic::mix;
constexpr double halfWidth=9.2;
constexpr unsigned ice=0xd8fbff;
inline double aa(double d){return sat(d+.5);}
inline double thin(double d,double w){return aa(w*.5-fabs(d));}
inline double spot(double x){
    double a=std::max(0.,1.-x*x);
    return a*a;
}
// blend() leaves the remaining transmission in the high byte. Convert
// from colour over clear black to straight RGB with a coverage byte once.
// The live composite then preserves any underlying map transmission.
inline unsigned layer(unsigned premultiplied){
    unsigned a=255-(premultiplied>>24);
    if(!a)return 0;
    auto channel=[&](int shift){
        unsigned t=(premultiplied>>shift)&255;
        return std::min(255u,(t*255+a/2)/a)<<shift;
    };
    return (a<<24)|channel(16)|channel(8)|channel(0);
}
struct Pixel {
    unsigned dark,lit;
    int16_t distance;  // signed length along the rail in 1/64 pixels
};
template<bool map>
struct Face {
    enum { radius=map?114:108, pad=radius+29, bottom=map?0:95 };
    static double zero(){return map?0.:-1.14;}
    static double span(){return map?1.24:2.28;}
    Pixel lens[pad+bottom+1][pad*2+1];
    bool ready,paintedWarm;
    void prepare(){
        for(int y=-pad;y<=bottom;y++){
            double fade=1.-ease((y-(map?-67.:21.))/(map?71.:72.));
            for(int x=-pad;x<=pad;x++){
                double r=sqrt(double(x*x+y*y)),t=r-radius;
                if(t>=halfWidth+15.||r<.01)continue;
                const double a=atan2(double(x),double(-y));
                const double end=(span()-fabs(a))*radius;
                if(end<=-11.)continue;
                const double k=(a-zero())*radius;
                Pixel& p=lens[y+pad][x+pad];
                p.distance=int16_t(lround(k*64.));
                const double spec=spot((a+.58)*3.25)+.7*spot((a-.41)*4.4);
                unsigned c=0xff000000;
                if(t<0&&fade>0){
                    double mask=fade*ease((end+11.)/(map?56.:54.))*ease(r/64.);
                    double radial=r*r/(radius*radius);
                    c=mix(c,skin(0x041227),mask*(.56-.11*radial));
                    c=mix(c,skin(0x14589d),mask*(.19+.26*radial));
                    c=mix(c,skin(0x7dbce9),mask*radial*spec*.16);
                    c=mix(c,skin(0x62c6ff),mask*radial*.19*spot((y+73+x*.18)*.065));
                }
                if(t<-halfWidth-16.||end<-10.){
                    p.dark=p.lit=layer(c);
                    continue;
                }
                const double h=halfWidth,z=.5+.5*t/h;
                const double side=aa(end),rail=side*aa(h-fabs(t));
                const double gleam=spot((a+.64)*14.)+.58*spot((a-.5)*11.);
                const double glow=(spot((t+h+1.)/14.)*.27+spot((t-h)/12.)*.12)*ease((end+10.)/18.);
                const double tail=.52+.48*ease((end+4.)/25.);
                const unsigned hue=k<0?0x30e8c7:skin(0x2aa7ff),deep=k<0?0x038b84:skin(0x036df5);
                const unsigned light=k<0?0x9bffea:skin(0x9ddfff),led=k<0?0x5bf8ce:skin(0x45bdff);
                auto finish=[&](int on){
                    unsigned tint=mix(c,deep,glow*(.44+.7*on));
                    tint=mix(tint,0x020a16,thin(fabs(t)-h-1.5,3.)*.84*side);
                    tint=mix(tint,skin(0x86c6ec),tail*.3*side*thin(t+h+4.,1.));
                    if(rail>0.){
                        unsigned glass=mix(k<0?0x0b2b3f:skin(0x082346),k<0?0x206584:skin(0x145691),ease(z));
                        glass=mix(glass,skin(0x030d23),.5*spot((z-.36)*3.));
                        glass=mix(glass,skin(0x479cdc),.26*spot((z-.1)*6.));
                        if(on)glass=mix(glass,mix(deep,led,ease(z)),.94);
                        glass=mix(glass,light,(.14+.17*spec+.18*on)*spot((z-.83)*5.));
                        glass=mix(glass,skin(0xcaeeff),(.12+.12*spec)*ease((z-.57)*20.));
                        glass=mix(glass,ice,(.18*spec+.31*gleam)*(.31+.68*z));
                        glass=mix(glass,ice,.20*spot(((t+.18*x)/h+.44)*4.));
                        if(on)glass=mix(glass,hue,.36*spot((z-.33)*3.));
                        glass=mix(glass,ice,(.53+.44*on)*thin(t-h+1.,1.6));
                        glass=mix(glass,light,(.49+.34*on)*thin(t+h-1.,1.2));
                        glass=mix(glass,ice,.51*thin(end-1.,1.6));
                        tint=mix(tint,glass,rail*tail);
                    }
                    return layer(tint);
                };
                p.dark=finish(0);
                p.lit=finish(1);
            }
        }
        paintedWarm=palette::warm;
        ready=true;
    }
    // A short annular window, concentric with the lens. Straight strokes
    // have axis-aligned end cuts, conspicuous at the sides of the dial.
    // Clip the inner end of each window at zero without moving its sample.
    static void hold(int cx,int cy,int side,double angle,unsigned hue){
        const double u=sin(angle),v=-cos(angle);
        const double centre=radius+halfWidth+11.5;
        const double across=cos(zero()),down=sin(zero());
        const int x=int(lround(centre*u)),y=int(lround(centre*v));
        for(int j=y-13;j<=y+13;j++)for(int i=x-13;i<=x+13;i++){
            const double at=side*(i*across+j*down);
            if(at<.5)continue;
            const double distance=sqrt(double(i*i+j*j));
            const double along=fabs(i*v-j*u)*centre/std::max(1.,distance);
            const double radial=fabs(distance-centre);
            // Rounded corners on the segment, with a dark separation from
            // regular ticks and a white reflected band along the arc.
            const double q=std::max(0.,along-5.),r=std::max(0.,radial-1.9);
            const double cover=2.1-sqrt(q*q+r*r);
            if(cover<=-2.5)continue;
            screen.pixel(cx+i,cy+j,0x010a16,unsigned(245*aa(cover+1.8)));
            screen.pixel(cx+i,cy+j,hue,unsigned(255*aa(cover)*aa(at-1.)));
            screen.pixel(cx+i,cy+j,ice,unsigned(242*thin(distance-centre+.55,2.65)*aa(5.45-along)*aa(at-1.4)));
        }
    }
    // Angles run clockwise from twelve o'clock. A positive pack reading
    // enters the battery and moves left from the zero divider.
    static double position(double kw,double recovery,double output){
        return zero()+((kw>0?-span():span())-zero())*sat(fabs(kw)/(kw>0?recovery:output));
    }
    void draw(int cx,int cy,double needle,double recovery,double output,double regenPeak,double drawPeak){
        if(!ready||paintedWarm!=palette::warm)prepare();
        const bool live=std::isfinite(needle)&&fabs(needle)>=.05;
        const double angle=live?position(needle,recovery,output):zero();
        const int end=int(lround((angle-zero())*radius*64.));
        const int left=std::min(0,end),right=std::max(0,end);
        for(int j=-pad;j<=bottom;j++){
            const Pixel* row=lens[j+pad];
            for(int i=-pad;i<=pad;i++){
                const Pixel& p=row[i+pad];
                const unsigned sample=(p.distance>=left&&p.distance<right)?p.lit:p.dark;
                if(sample)screen.pixel(cx+i,cy+j,sample&0xffffff,sample>>24);
            }
        }
        auto radial=[&](double a,double from,double to,double w,unsigned tint,unsigned alpha=255){
            double dx=sin(a),dy=-cos(a);
            screen.stroke(cx+from*dx,cy+from*dy,cx+to*dx,cy+to*dy,w,tint,alpha);
        };
        radial(zero(),radius-14.,radius+14.,2.15,ice);
        for(int s:{-1,1}){
            int count=map?6:(s<0?5:15);
            for(int k=1;k<=count;k++)
                radial(zero()+(s*span()-zero())*k/count,radius+12.,radius+16.5,1.5,skin(0xb1e4ff),167);
        }
        // The outer light stays clear of the moving blade even at a peak.
        for(int s:{-1,1}){
            const double peak=s<0?regenPeak:drawPeak;
            if(!std::isfinite(peak)||peak<=0)continue;
            hold(cx,cy,s,position(-s*peak,recovery,output),s<0?0x56ffe1:skin(0x58cdff));
        }
        if(!live)return;
        const double u=sin(angle),v=-cos(angle);
        const double lo=radius-halfWidth,hi=radius+halfWidth-.7;
        auto bar=[&](double w,unsigned tint,unsigned alpha=255){
            radial(angle,lo,hi,w,tint,alpha);
            screen.disc(cx+lo*u,cy+lo*v,w*.5,tint,alpha);
            screen.disc(cx+hi*u,cy+hi*v,w*.5,tint,alpha);
        };
        bar(9.5,skin(0x0d3758),145);
        bar(6.5,needle>0?0x53ffd8:skin(0x4fbfff));
        bar(3.2,white);
    }
};
static Face<true> mapFace;
static Face<false> instrumentFace;
}
