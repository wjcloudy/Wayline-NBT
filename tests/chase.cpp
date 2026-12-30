#include "chase.hpp"
#include <cassert>
using namespace wayline;
int main(){
    TravelCourse course;
    Fix fix;
    auto observe=[&](double x,double y,uint64_t now,double kph){
        fix.lon=x;fix.lat=y;fix.at=now;
        course.observe(fix,kph,now);
    };
    observe(-1.,51.,1000,0);
    observe(-1.,51.00024,2000,0);assert(!course.known()); // stationary drift
    observe(-1.00001,51.00025,2300,25);assert(!course.known());
    observe(-.99972,51.00024,3300,65);assert(fabs(sin(course.radians)-1)<.001);
    observe(-.99972,51.0001,4300,61);assert(fabs(cos(course.radians)+1)<.001);
    observe(-.99973,50.99999,5100,42);assert(course.radians>3.14&&course.radians<3.3);
    observe(-.99973,50.99999,5600,0);assert(course.known());
    observe(-.8,51.,6100,64);assert(!course.known()); // jump
    observe(-.8,51.00011,6850,60);assert(fabs(course.radians)<.001);
    course.observe(fix,NAN,16000);assert(!course.known());
    observe(-.8,51.00030,16100,73);assert(!course.known());
    puts("PASS free map position, motion bearing, angle wrap, stationary jitter, gap and teleport");
    using G=Chase::Ground;
    for(int angle=0;angle<360;angle++){
        Chase c;double a=angle*.01745329251994;
        c.fx=sin(a);c.fy=-cos(a);c.ox=560;c.oy=512;
        auto east=c.ground(c.ox-c.fy,c.oy+c.fx);
        auto ahead=c.ground(c.ox+c.fx,c.oy+c.fy);
        assert(east.right>0&&ahead.forward>0);
        auto centre=c.project({0,0});
        assert(centre.x==414&&centre.y==430&&c.project(ahead).y<centre.y);
        for(double f:{-49.,0.,21.,302.,650.})for(double r:{-125.,0.,125.}){
            auto p=c.project({r,f});
            auto q=c.inverse(p.x,p.y);
            G g=c.ground(q.x,q.y);
            assert(fabs(g.right-r)<1e-8&&fabs(g.forward-f)<1e-8);
        }
    }
    G a={0,-60},b={4,-70},c={11,740},d={0,900};
    assert(!Chase::clip(a,b)&&!Chase::clip(c,d));
    assert(Chase::clip(a,c)&&a.forward==-49&&c.forward==650);
    G behind={-20,-70},here={-20,0};
    assert(Chase::clip(here,behind)&&behind.forward==-49&&here.forward==0);
    RouteBook book{};
    book.scan("assets/replay",0);assert(book.active());
    const Route& r=*book.active();
    assert(r.lanesAhead(76000)&&!r.lanesAhead(66800));
    for(unsigned i=0;i+7<r.length;i+=9){
        Geo at=r.point(i);
        Chase proj;
        atlas::Camera cam(at,1.8);
        if(!proj.follow(r,i,cam))continue;
        proj.anchor(cam,at);
        auto car=proj.ground(560,512);
        auto ahead=r.point(i+23);
        auto axis=proj.ground(560+cam.dx(ahead),512+cam.dy(ahead));
        assert(hypot(car.right,car.forward)<.001);
        assert(axis.forward>=-1.);
    }
    puts("PASS all camera headings, forward and inverse projection, clipping and real-route lane timing");
}
