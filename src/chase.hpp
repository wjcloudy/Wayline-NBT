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
// Render-time tracking, isolated from route matching, instructions and the
// trip log. On a route interpolate chainage so the marker follows bends.
// In free drive interpolate in the local tangent plane of the latest fix.
struct MapTrack {
    uint64_t frame=0,fix=0;
    uint32_t revision=0;
    bool guided=false;
    double x=0,y=0,mx=0,my=0,vx=0,vy=0,yaw=NAN;
    double elapsed=0,yawRate=0,pointer=NAN,pointerRate=0;
    bool settling=false;
    // Continue through the usual interval between fixes, then coast to a
    // stop. This pose never updates a sensor timestamp.
    static double coast(double age){
        double tail=limit(age-.75,0.,.50);
        return std::min(age,.75)+tail*(1-tail);
    }
    void step(uint64_t now,uint64_t sample,uint32_t routeVersion,bool onRoute,
              double a,double b,double sx,double sy,double kph,double ceiling=INFINITY){
        const double gap=sample>=fix?(sample-fix)*.001:0;
        const double dx=a-mx,dy=b-my,travel=hypot(dx*sx,dy*sy);
        const bool reset=!frame||now<frame||now-frame>1200||sample<fix||
            gap>3.5||revision!=routeVersion||onRoute!=guided||
            (sample!=fix&&(travel>18.+65.*gap||(onRoute&&dx< -3)));
        elapsed=reset?0:(now-frame)*.001;
        frame=now;guided=onRoute;revision=routeVersion;
        if(reset){
            x=mx=a;y=my=b;vx=vy=0;fix=sample;
            yaw=pointer=NAN;yawRate=pointerRate=0;settling=false;return;
        }
        const bool stopped=kph>=0&&kph<1.8;
        if(sample!=fix){
            if(stopped&&!onRoute&&travel<5){vx=vy=0;fix=sample;return;}
            // Reject a zero-time derivative and GPS jitter. Road speed
            // constrains the short prediction without overriding the fix.
            double speed=gap>=.12?travel/gap:0;
            if(stopped||speed<.8||speed>65||travel<.45)speed=0;
            else if(std::isfinite(kph)&&kph>=0)
                speed=limit(.65*speed+.35*kph/3.6,0.,std::min(kph/3.6+3.,1.4*speed));
            const double rate=travel>0?std::min(36.,speed)/travel:0;
            vx=dx*rate;vy=dy*rate;
            mx=a;my=b;fix=sample;
        }
        if(stopped)vx=vy=0;
        const double age=now>=fix?(now-fix)*.001:0;
        const double lead=coast(age),gain=1.-exp(-elapsed/.22);
        const double tx=std::min(mx+lead*vx,ceiling),ty=my+lead*vy;
        x+=(tx-x)*gain;y+=(ty-y)*gain;
    }
    double route(uint64_t now,const RouteBook& book,double kph){
        const Route& r=*book.active();
        const double m=book.progress;
        double end=r.length;
        // Never lead the confirmed position through a junction or arrival.
        if(r.nTurns){
            const int next=r.next(m);
            if(next>0&&r.turns[next-1].at>m)end=r.turns[next-1].at;
            else end=std::max(m,double(r.turns[next].at));
        }
        step(now,book.fixAt,book.rev,true,m,0,1,1,kph,end);
        return limit(x,0.,double(r.length));
    }
    Geo free(uint64_t now,const Fix& f,Geo here,double kph){
        step(now,f.at,0,false,here.lon,here.lat,.111195*here.scale(),.111195,kph);
        return {int32_t(lround(limit(x,-180e6,180e6))),int32_t(lround(limit(y,-85e6,85e6)))};
    }
    static double wrap(double value){return atan2(sin(value),cos(value));}
    // The marker follows the road under the tyres. The camera sees a
    // longer stretch and retains angular velocity across GPS packets.
    // Same damping, time constants and angular bounds as FollowCamera.
    double followAngle(double target,double& angle,double& rate,bool camera){
        if(!std::isfinite(target)||!std::isfinite(angle)){rate=0;return angle=target;}
        const double seconds=limit(elapsed,0.,.12);
        const int count=std::max(1,int(ceil(seconds*90)));
        const double w=camera?6.2:15.,speed=camera?1.35:2.8,dt=seconds/count;
        const double accel=(camera?5.:14.)*dt,decay=exp(-w*dt);
        const double goal=angle+wrap(target-angle);
        for(int i=0;i<count;i++){
            double v=(rate+w*(w*(goal-angle)-rate)*dt)*decay;
            v=limit(rate+limit(v-rate,-accel,accel),-speed,speed);
            angle+=.5*(rate+v)*dt;
            rate=v;
        }
        if(fabs(goal-angle)>.0005||fabs(rate)>.003)settling=true;
        else {angle=goal;rate=0;}
        return angle;
    }
    double turn(double target){return followAngle(target,yaw,yawRate,true);}
    static double tangent(const Route& r,double m,double behind,double ahead){
        Geo a=r.point(std::max(0.,m-behind)),b=r.point(std::min(double(r.length),m+ahead));
        // Avoid spanning the centre of a tight roundabout or hairpin.
        if(behind>1&&a.metres(b)<(behind+ahead)*.22)return tangent(r,m,1,1);
        return atan2((double(b.lon)-a.lon)*a.scale(),double(b.lat)-a.lat);
    }
    static double direction(const Route& r,double m,double speed){
        const double radius=4+std::min(7.,speed*.25);
        return tangent(r,m,radius,radius+1);
    }
    void steer(double heading,double aim){
        settling=false;
        followAngle(heading,pointer,pointerRate,false);
        turn(aim);
    }
    void followRoad(const Route& r,double m,double kph,double course,double measured){
        const double speed=kph>0&&kph<=350?kph/3.6:0;
        const double look=9+std::min(11.,speed*.38);
        double heading=direction(r,m,speed);
        double aim=heading+.72*limit(wrap(tangent(r,m,look,look*2.05)-heading),-.76,.76);
        // The measured course belongs to the actual fix. It cannot
        // advance the displayed position or steer down a side road.
        if(speed>=3&&std::isfinite(course)){
            double error=wrap(course-direction(r,measured,speed));
            double bias=error*std::max(0.,1-fabs(error)/.96);
            heading+=.45*bias;aim+=.24*bias;
        }
        steer(heading,aim);
    }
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
