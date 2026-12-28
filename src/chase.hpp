#pragma once
#include "painter.hpp"

namespace wayline {
// Camera above the route tangent. Coordinates on the ground are the worker's
// local map pixels, increasing east and south. Projection and its inverse use
// the same parameters on the CPU and the GLES 2 path.
struct Chase {
    static constexpr double mid(){return 414.;}
    static constexpr double horizon(){return 80.;}
    static constexpr double base(){return 350.;}
    static constexpr double focal(){return 180.;}
    static constexpr double mag(){return 2.93;}
    typedef atlas::Backdrop Image;
    bool active=false;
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
        x-=ox;y-=oy;
        return {fx*y-fy*x,fx*x+fy*y};
    }
    Point project(Ground g)const{
        double t=focal()/(focal()+std::max(-49.,g.forward));
        return {mid()+g.right*mag()*t,horizon()+base()*t};
    }
    Point inverse(double x,double y)const{
        double t=base()/std::max(1.,y-horizon());
        double f=focal()*(t-1),r=(x-mid())*t/mag();
        return {ox+fx*f-fy*r,oy+fy*f+fx*r};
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
    int pos_=-1,road_=-1,camera_=-1,view_=-1,screen_=-1;
public:
    bool init();
    bool draw(const Chase& c,const atlas::Backdrop& frame,int w,int h,bool compact,int columns);
    void stop();
};
}
