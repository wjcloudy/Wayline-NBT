// Wayline road markings. Project the outlines, including the bend and
// the tip, before rasterisation so every point belongs to the same road.
namespace navart {
struct Road {
    enum { Mid=1122, Top=164, Base=440, Contact=426 };
    int count,span;
    explicit Road(int n):count(n),span(std::min(432,n*124)){}
    static double horizon(){return Top-.43*(Base-Top)/.71;}
    double width(double y)const{return (span*.71/count)*(y-horizon())/(Base-Top);}
    double side(double lane,double y)const{return Mid+(lane-count*.5)*width(y);}
    double centre(int lane,double y)const{return side(lane+.5,y);}
};

struct Pt {double x,y;};

// Positions along a painted arrow are expressed in hundredths of a lane.
// Longitudinal markings are elongated on the floor to read in perspective.
struct Mark {
    const Road* road;
    int lane;
    double ox,oy;
    bool mirror;
    Pt project(double x,double f)const{
        if(mirror)x=-x;
        if(!road)return {ox+x*.76,oy+(52.-f)*.595};
        double origin=Road::horizon(),nearWidth=road->width(321);
        double depth=std::max(1.36,nearWidth*.020)*f;
        double y=origin+(321.-origin)*690./(690.+depth);
        return {road->side(lane+.5+x*.01,y),y};
    }
};

// A small closed path. Integrate horizontal coverage at eight subpixel
// heights, then blend each pixel once. The compact display is filtered
// again when its two panels are reduced. No extra framebuffer is needed.
template<class Projection> struct Outline {
    Projection plane;
    static constexpr int capacity=128;
    Pt p[capacity],last;
    int n;
    explicit Outline(Projection map):plane(map),last{0,0},n(0){}
    void line(double x,double y){
        last={x,y};
        if(n<capacity)p[n++]=plane.project(x,y);
#ifndef WAYLINE_HEADUNIT
        else std::abort(); // A clipped outline must fail the simulator checks.
#endif
    }
    void curve(double x1,double y1,double x2,double y2,double x3,double y3,int pieces=10){
        const Pt a=last;
        for(int j=1;j<=pieces;j++){
            double t=double(j)/pieces,s=1.-t;
            line(s*s*s*a.x+3*s*s*t*x1+3*s*t*t*x2+t*t*t*x3,
                 s*s*s*a.y+3*s*s*t*y1+3*s*t*t*y2+t*t*t*y3);
        }
    }
    void round(double x1,double y1,double x2,double y2){
        curve((last.x+2*x1)/3,(last.y+2*y1)/3,(x2+2*x1)/3,(y2+2*y1)/3,x2,y2,5);
    }
    void fill(Ink& pen,unsigned top,unsigned bottom,unsigned lip=0,int drop=0,unsigned light=0){
        if(n<3){n=0;return;}
        double l=p[0].x,r=l,t=p[0].y,b=t;
        for(int i=1;i<n;i++){
            l=std::min(l,p[i].x);r=std::max(r,p[i].x);
            t=std::min(t,p[i].y);b=std::max(b,p[i].y);
        }
        const int left=std::max(int(floor(l)),pen.x0),right=std::min(int(ceil(r)),pen.x1-1);
        if(left>right||right-left>=128||t>=b){n=0;return;}
        // The lower edge must be written before the face that covers it.
        for(int y=std::max(int(floor(t)),pen.y0);y<=std::min(int(ceil(b)),pen.y1-1);y++){
            float coverage[128]={};
            for(int sample=0;sample<8;sample++){
                double sy=y+(sample-3.5)/8.;
                double hits[16];int count=0;
                for(int k=n-1,i=0;i<n;k=i++){
                    const Pt& a=p[k];const Pt& z=p[i];
                    if((a.y>sy)==(z.y>sy)||count==16)continue;
                    double x=a.x+(sy-a.y)*(z.x-a.x)/(z.y-a.y);
                    int j=count++;
                    while(j>0&&hits[j-1]>x){hits[j]=hits[j-1];--j;}
                    hits[j]=x;
                }
                for(int i=1;i<count;i+=2){
                    const double a=hits[i-1]+.5,z=hits[i]+.5;
                    int x0=std::max(left,int(floor(a))),x1=std::min(right,int(floor(z)));
                    for(int x=x0;x<=x1;x++)
                        coverage[x-left]+=float(std::min(z,x+1.)-std::max(a,double(x)));
                }
            }
            // A common gradient keeps the two arms of a fork continuous.
            const double phase=drop&&t>=170?limit((y-248.)/73.,0.,1.):(y-t)/(b-t);
            unsigned c=blend(top,bottom,unsigned(255*ease(phase)));
            for(int x=left;x<=right;x++)if(coverage[x-left]>0){
                unsigned a=unsigned(coverage[x-left]*(255.f/8)+.5f);
                if(drop)pen.pixel(x,y+drop,lip,a*4/5);
                // Catch the same cool light along the left shoulder as the
                // glass position marker. Use the mask to keep it inside.
                unsigned face=c;
                if(light){
                    double neighbour=x-left<2?0:coverage[x-left-2];
                    face=blend(c,light,unsigned(158*(1.-neighbour/8.)));
                }
                pen.pixel(x,y,face,a);
            }
        }
        n=0;
    }
};

void indication(Ink& pen,Mark face,unsigned signs,bool selected,bool rightTraffic){
    if(!signs)return;
    Outline<Mark> p(face);
    // A thin blue lower edge gives the white marking contrast on mint.
    auto finish=[&](){
        if(!face.road)p.fill(pen,0xffffff,skin(0xe1f5ff));
        else if(selected)p.fill(pen,0xffffff,skin(0x8edcff),skin(0x186aa2),2,0xf6fdff);
        else p.fill(pen,skin(0x9bbbd7),skin(0x4f749a),skin(0x0c2540),1,skin(0x9fbdd7));
    };
    // Forked lanes share one continuous stem and one specular edge. With
    // separate overlaid arrows the two small heads met at the shoulder and
    // the lower lip cut a line through the forward shaft in the split view.
    if((signs&1)&&(signs&102)&&!(signs&~103u)&&(signs&34)!=34&&(signs&68)!=68){
        auto shoulder=[&](int d){
            int first=p.n;
            p.line(2.65*d,0);p.round(4.65*d,0,4.65*d,2);
            if(signs&(d<0?2:4)){
                p.line(4.65*d,23);
                p.curve(4.65*d,40,11.5*d,46,23*d,46,12);
                p.line(17*d,33);p.round(15*d,29,19*d,32);
                p.line(40*d,50.5);p.round(42*d,52,40*d,53.5);
                p.line(19*d,72);p.round(15*d,75,17*d,71);
                p.line(23*d,58);p.curve(15*d,58,9*d,56,4.65*d,52,8);
            }else if(signs&(d<0?32:64)){
                p.line(4.65*d,12);
                p.curve(4.65*d,26,15*d,37,29*d,52,12);
                p.line(37*d,41);p.round(39*d,38,39*d,43);
                p.line(40*d,81);p.round(40*d,84,37*d,83);
                p.line(10*d,69);p.round(6*d,67,10*d,66);
                p.line(21*d,62);p.curve(16*d,56,9*d,49,4.65*d,43,8);
            }
            p.line(4.65*d,90);
            if(d>0)std::reverse(p.p+first,p.p+p.n);
        };
        shoulder(-1);
        p.line(-15,82);p.round(-18,80,-16,85);
        p.line(-1.6,120);p.round(0,124,1.6,120);p.line(16,85);
        p.round(18,80,15,82);
        shoulder(1);
        finish();return;
    }
    if(signs&1){
        const double h=(signs&~1u)?14.:0.;
        p.line(-4.65,2);p.line(-4.65,73+h);p.line(-15.9,65.3+h);
        p.round(-19.2,63.5+h,-17.4,67.7+h);p.line(-1.6,103.7+h);
        p.round(0,107.4+h,1.6,103.7+h);p.line(17.4,67.7+h);
        p.round(19.2,63.5+h,15.9,65.3+h);p.line(4.65,73+h);p.line(4.65,2);
        p.round(4.65,0,2.65,0);p.line(-2.65,0);p.round(-4.65,0,-4.65,2);
        finish();
    }
    for(int d:{-1,1}){
        if(signs&(d<0?2:4)){
            const double h=(signs&(1|32|64))?-19.:2.;
            p.line(-4.65*d,2);p.line(-4.65*d,43+h);
            p.curve(-4.65*d,63+h,2.3*d,75.2+h,16.5*d,75.2+h,15);
            p.line(11.3*d,89+h);p.round(10.1*d,93.3+h,13.6*d,90.7+h);
            p.curve(20.3*d,85.1+h,27.3*d,77.7+h,32.9*d,70.9+h);
            p.round(34.5*d,69+h,32.9*d,67.1+h);
            p.curve(27.3*d,60.3+h,20.3*d,52.9+h,13.6*d,47.3+h);
            p.round(10.1*d,44.7+h,11.3*d,49+h);
            p.line(16.5*d,62.8+h);p.curve(9.2*d,62.8+h,4.65*d,56+h,4.65*d,43+h,14);
            p.line(4.65*d,2);p.round(4.65*d,0,2.65*d,0);
            p.line(-2.65*d,0);p.round(-4.65*d,0,-4.65*d,2);
            finish();
        }
        if(signs&(d<0?32:64)){
            const double h=(signs&1)?-20.:0.;
            p.line(-4.65*d,1);p.line(-4.65*d,37+h);
            p.curve(-4.65*d,56+h,1.2*d,67+h,15.2*d,83+h);
            p.line(5.2*d,88+h);p.round(3*d,89.4+h,6*d,90.5+h);
            p.line(33.8*d,103.5+h);p.round(36*d,104+h,35.8*d,101+h);
            p.line(33.2*d,64+h);p.round(32.8*d,60+h,30.8*d,63+h);
            p.line(23*d,74+h);p.curve(10*d,59+h,4.65*d,51+h,4.65*d,35+h);
            p.line(4.65*d,1);finish();
        }
        if(signs&(d<0?8:16)){
            p.line(-4.65*d,1);p.line(-4.65*d,48);
            p.curve(-4.65*d,98,14*d,99,27*d,68,16);
            p.line(35*d,79);p.round(37*d,81,37*d,77);
            p.line(35*d,38);p.round(35*d,35,33*d,36);
            p.line(10*d,54);p.round(8*d,56,11*d,57);
            p.line(19*d,59);p.curve(11*d,78,4.65*d,74,4.65*d,48,12);
            p.line(4.65*d,1);finish();
        }
    }
    if(signs&128){
        // Mirror only the return branch, never the lane order or the other arrows.
        p.plane.mirror=rightTraffic;
        double shift=(signs&127)?0:-11;
        p.line(shift-4.6,1);p.line(shift-4.6,59);
        p.curve(shift-4.6,109,shift+28.6,109,shift+28.6,59,24);
        p.line(shift+28.6,53);p.line(shift+36,59);p.round(shift+38,60,shift+37,57);
        p.line(shift+25,24);p.round(shift+24,21,shift+23,24);
        p.line(shift+11,57);p.round(shift+10,60,shift+12,59);
        p.line(shift+19.4,53);p.line(shift+19.4,59);
        p.curve(shift+19.4,90,shift+4.6,90,shift+4.6,59,20);
        p.line(shift+4.6,1);finish();
    }
}
// The route supplies an exit ordinal and circulation, not exit angles.
// Mirror the geometry before projection and keep the numeral upright.
struct Roundel {
    double x,y,d;
    Pt project(double u,double v)const{return {x+d*u,y+v};}
};
void roundabout(Ink& pen,int x,int y,bool rightTraffic){
    Outline<Roundel> mark({double(x),double(y-4),rightTraffic?-1.:1.});
    constexpr double pi=3.14159265359;
    mark.line(-3.3,37);
    mark.line(-3.3,32);
    mark.curve(-3.3,29,-6.6,29.2,-10.3,27.9,5);
    for(int i=0;i<=33;i++){
        double a=1.925+(2.*pi-1.925-.145)*i/33.;
        mark.line(29.75*cos(a),29.75*sin(a));
    }
    // A polished, gently rounded arrowhead on the tangent.
    mark.line(30.,-1.3);mark.line(35.4,-5.);
    mark.round(37.6,-6.3,36.5,-3.7);
    mark.line(27.5,15.9);mark.round(26.7,17.7,25.8,15.9);
    mark.line(16.9,-3.7);mark.round(15.7,-6.3,18.2,-5.);
    mark.line(23.3,-1.3);
    for(int i=0;i<=33;i++){
        double a=2.*pi-.145-(2.*pi-.145-1.55)*i/33.;
        mark.line(23.25*cos(a),23.25*sin(a));
    }
    mark.curve(2.2,23.25,3.3,24.3,3.3,26.2,4);
    mark.line(3.3,37);mark.round(3.3,39,1.3,39);
    mark.line(-1.3,39);mark.round(-3.3,39,-3.3,37);
    mark.fill(pen,0xffffff,skin(0x94deff),skin(0x105391),2,0xffffff);
}
// A low, rounded glass pointer. The map and lane cameras place the ground
// contact at the origin, with the upper facets slightly above the road.
struct Pointer {
    double cx,cy,dx,dy,scale,axis,rise,drop;
    Pt project(double u,double v)const{
        u*=scale;v*=scale;
        if(rise>0){
            // Rotate in the road plane before perspective foreshortening.
            const double forward=-v*dy-u*dx,right=v*dx-u*dy;
            double k=rise/(rise+forward);
            return {axis+(cx+right-axis)*k,cy-k*forward+drop};
        }
        return {cx+v*dx-u*dy,cy+v*dy+u*dx+drop};
    }
};

void pointer(Ink& pen,Pointer pose){
    Outline<Pointer> p(pose);
    // Give the marker a slim polished bevel above a dark blue return.
    auto body=[&](double size,double height,unsigned top,unsigned base){
        p.plane.scale=pose.scale*size;
        p.plane.drop=height*pose.scale;
        p.line(-2.2,32);
        p.round(0,36.6,2.2,32);
        p.curve(10.8,15.2,21.5,-6.3,28.4,-24.2);
        p.curve(29.4,-27,27.5,-28.9,24.8,-27.6);
        p.line(3.2,-17.6);p.round(0,-16.1,-3.2,-17.6);
        p.line(-24.8,-27.6);
        p.curve(-27.5,-28.9,-29.4,-27,-28.4,-24.2);
        p.curve(-21.5,-6.3,-10.8,15.2,-2.2,32);
        p.fill(pen,top,base);
    };
    body(1.14,4.1,skin(0x082c59),skin(0x000c20));
    body(1.106,2.2,skin(0x4186bf),skin(0x145399));
    body(1.11,0,0xfcffff,skin(0x96dbff));
    body(1.,0,skin(0x36c2ff),skin(0x064fce));
    p.line(0,34.1);p.curve(-10.4,15.7,-21.1,-6.1,-28.3,-24.3);
    p.round(-29.6,-29.4,-24.7,-27.4);
    p.line(-2.8,-17.4);p.line(.5,-14.6);
    p.fill(pen,skin(0xb6f7ff),skin(0x087cf5));
    p.line(0,34.1);p.curve(10.4,15.7,21.1,-6.1,28.3,-24.3);
    p.round(29.6,-29.4,24.7,-27.4);
    p.line(2.8,-17.4);p.line(-.1,-14.6);
    p.fill(pen,skin(0x3bcbff),skin(0x073fb9));
    // Edge reflection along the two wings and the raised centre line.
    p.line(-27.3,-26.7);p.line(0,-13.6);p.line(27.3,-26.7);
    p.line(0,-16.5);p.fill(pen,skin(0x6bdeff),skin(0x247fe5));
    p.line(0,33.6);p.line(.88,-14.2);p.line(-.88,-14.2);
    p.fill(pen,0xf5ffff,skin(0x95eaff));
}
} // namespace navart
