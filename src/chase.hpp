#pragma once
#include "painter.hpp"

namespace wayline {
// A position subscription has no reliable compass heading. Estimate the
// direction of travel only from separated, recent BMW fixes. Hold the last
// course at a stop with fresh speed evidence. A new fix after a GPS gap has
// no heading until a second point confirms the new direction.
struct TravelCourse {
    double radians=NAN;
    Geo reference{};
    uint64_t at=0,last=0;
    void observe(const Fix& f,double kph,uint64_t now){
        if(!f.valid(now)){at=last=0;radians=NAN;return;}
        if(f.at==last)return;
        Geo p=Geo::degrees(f.lon,f.lat);
        const bool stopped=kph>=0&&kph<2;
        if(!at||f.at<last||f.at-last>=8000){
            radians=NAN;reference=p;at=last=f.at;return;
        }
        last=f.at;
        const double metres=reference.metres(p);
        if(metres>18.+.065*(last-at)){
            radians=NAN;reference=p;at=last;return;
        }
        if(stopped){reference=p;at=last;return;}
        if(metres<7){
            if(last-at>=6000){reference=p;at=last;radians=NAN;}
            return;
        }
        const double angle=atan2((p.lon-reference.lon)*p.scale(),double(p.lat-reference.lat));
        // Keep the nearest equivalent angle across the north/south meridian.
        radians=std::isfinite(radians)?radians+atan2(sin(angle-radians),cos(angle-radians)):angle;
        reference=p;at=last;
    }
    bool known()const{return std::isfinite(radians);}
};
// Camera above the route tangent. Coordinates on the ground are the worker's
// local map pixels, increasing east and south. Projection and its inverse use
// the same parameters on the CPU and the GLES 2 path.
struct Chase {
    static constexpr double mid(){return 414.;}
    static constexpr double horizon(){return 80.;}
    static constexpr double base(){return 350.;}
    static constexpr double focal(){return 180.;}
    static constexpr double mag(){return 2.93;}
    // Oversample the nearby ground in the existing bounded texture. Keep
    // navigation geometry in logical units so turns and labels stay locked.
    static constexpr double density(){return 1.45;}
    typedef atlas::Backdrop Image;
    bool active=false,ember=false;
    double fx=0,fy=-1,ox=0,oy=0;
    struct Ground {double right,forward;};
    struct Point {double x,y;};
    bool follow(const Route& r, double m, const atlas::Camera& camera){
        if(m+3>=r.length)return false;
        Geo a=r.point(std::max(0.,m-11)),b=r.point(m+23);
        double dx=camera.dx(b)-camera.dx(a),dy=camera.dy(b)-camera.dy(a);
        double len=hypot(dx,dy);
        if(len*camera.metres<1.)return false;
        fx=dx/len;fy=dy/len;active=true;return true;
    }
    void anchor(const atlas::Camera& camera,Geo here){
        ox=Image::Width*.5+camera.dx(here);
        oy=Image::Height*.5+camera.dy(here);
    }
    Ground ground(double x,double y)const{
        x=(x-ox)/density();y=(y-oy)/density();
        return {fx*y-fy*x,fx*x+fy*y};
    }
    Point project(Ground g)const{
        double t=focal()/(focal()+std::max(-49.,g.forward));
        return {mid()+g.right*mag()*t,horizon()+base()*t};
    }
    Point inverse(double x,double y)const{
        double t=base()/std::max(1.,y-horizon());
        double f=focal()*(t-1),r=(x-mid())*t/mag();
        return {ox+(fx*f-fy*r)*density(),oy+(fy*f+fx*r)*density()};
    }
    // Clip both ends in ground coordinates. No division across the camera
    // plane or inverted routes when a road turns behind the vehicle.
    static bool clip(Ground& a,Ground& b){
        const double back=-49.,far=650.;
        for(double edge:{back,far}){
            bool below=a.forward<edge,other=b.forward<edge;
            if(below==other){if(below==(edge==back))return false;continue;}
            double r=a.right+(b.right-a.right)*((edge-a.forward)/(b.forward-a.forward));
            if(below==(edge==back))a={r,edge};else b={r,edge};
        }
        return true;
    }
    void software(unsigned* dst,int stride,const Image* image)const;
};
// The map texture changes only when the worker swaps a validated backdrop.
// The i3, turn panel, road names and lane cues are a separate HUD pass.
class GroundGL {
    unsigned program_=0,texture_=0,quad_=0,loaded_=0;
    int pos_=-1,road_=-1,camera_=-1,view_=-1,screen_=-1,ember_=-1,projection_=-1;
public:
    bool init();
    bool draw(const Chase& c,const atlas::Backdrop& frame,int w,int h,bool compact,int columns);
    void stop();
};
}
