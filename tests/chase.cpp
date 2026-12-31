#include "chase.hpp"
#include <cassert>
using namespace wayline;
int main(){
    {
        // Tapered joins keep the same width whichever direction the leg runs.
        unsigned a[64*64]={},b[64*64]={};
        Ink forward(a,64,64),reverse(b,64,64);
        forward.ribbon(8,12,52,46,2,9,0xffffff);
        reverse.ribbon(52,46,8,12,9,2,0xffffff);
        assert(!memcmp(a,b,sizeof a));
        assert(a[12*64+8]&&a[46*64+59]&&!a[12*64+4]&&!a[46*64+62]);
        forward.x0=6;forward.x1=57;
        forward.ribbon(25,-4000,25,4000,3,7,0x7487aa);
        for(int y=0;y<64;y++){
            assert(a[y*64+25]==0x7487aa);
            assert(a[y*64+5]==b[y*64+5]&&a[y*64+57]==b[y*64+57]);
        }
    }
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
    MapTrack freeMap;
    for(uint64_t now=1000;now<9200;now+=40){
        uint64_t latest=now/1000*1000;
        double p=(latest-1000)*.02;
        const double before=freeMap.x;
        freeMap.step(now,latest,0,false,p,0,1,1,72);
        if(now>=4000){
            const double moved=freeMap.x-before;
            assert(moved>.55&&moved<1.25);
            assert(fabs(freeMap.x-(now-1000)*.02)<6);
        }
    }
    for(unsigned now=9200;now<=13200;now+=40)
        freeMap.step(now,9000,0,false,160,0,1,1,72);
    assert(fabs(freeMap.x-180)<.01); // stale fix, bounded coast and stop
    freeMap.step(13240,13240,0,false,8000,5000,1,1,0);
    assert(freeMap.x==8000&&freeMap.y==5000);
    freeMap.step(13280,13280,0,false,8002,5001,1,1,0);
    assert(freeMap.x==8000&&freeMap.y==5000);
    freeMap.yaw=3.13;
    assert(freeMap.turn(-3.13)>3.13&&freeMap.yaw<3.16);
    puts("PASS 25 fps map travel on 1 Hz fixes, coast bound, stopped jitter, jump reset and heading wrap");
    // Synthetic right-angle bend. Exercise both sides, from a near-north
    // approach, with fresh, noisy and backwards GPS headings.
    static Route bend{};
    bend.length=200;bend.count=3;
    bend.line[0]={{0,51000000},0};bend.line[1]={{0,51000900},100};
    double maxYaw=0,maxLag=0;
    for(int sign:{-1,1})for(int frame:{16,33,50,100}){
        bend.line[2]={{sign*1430,51000900},200};
        MapTrack camera;
        double prev=0,start=0;
        for(int ms=0;ms<=6500;ms+=frame){
            const double m=55+ms*.015;
            camera.step(1000+ms,1000+ms,1,true,m,0,1,1,54);
            const double gps=ms<1500?3.14:ms<2400?.04:NAN;
            camera.followRoad(bend,m,54,gps,m);
            if(!ms)start=camera.yaw;
            double step=fabs(MapTrack::wrap(camera.yaw-prev));
            assert(step<=1.35*frame*.001+.0006);
            if(frame==33)maxYaw=std::max(maxYaw,step);
            maxLag=std::max(maxLag,fabs(MapTrack::wrap(camera.pointer-camera.yaw)));
            if(ms>2700&&ms<3150)assert(camera.yaw*sign>.12&&camera.yaw*sign<1.55);
            prev=camera.yaw;
        }
        assert(fabs(start)<.001&&fabs(camera.yaw*sign-1.570796)<.002);
        assert(!camera.settling);
        camera.step(9000,9000,2,true,5,0,1,1,45);
        camera.followRoad(bend,5,45,NAN,5);
        assert(fabs(camera.yaw)<.001&&fabs(camera.pointer)<.001&&!camera.settling);
    }
    assert(maxLag>.05&&maxLag<.9);
    MapTrack north;
    north.steer(-.025,-.025);north.elapsed=.033;
    for(int i=0;i<70;i++){
        north.steer(6.31,6.31);
        assert(fabs(north.yaw)<.05&&fabs(north.pointer)<.05);
    }
    printf("PASS road tangents and independent heading. Peak camera step %.2f degrees at 33 ms, peak offset %.2f degrees\n",
           maxYaw*57.29578,maxLag*57.29578);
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
    MapTrack guided;
    book.fixAt=1000;book.progress=76000;
    assert(guided.route(1000,book,55)==76000);
    book.fixAt=2000;book.progress=76015;
    const double eased=guided.route(2000,book,55);
    assert(eased>76000&&eased<76015);
    assert(book.progress==76015&&book.fixAt==2000);
    ++book.rev;book.fixAt=2040;book.progress=76025;
    assert(guided.route(2040,book,55)==76025);
    book.fixAt=3040;book.progress=r.length-10;guided.route(3040,book,50);
    book.fixAt=3540;book.progress=r.length-3;
    for(unsigned now=3540;now<5540;now+=40)assert(guided.route(now,book,50)<=r.length);
    puts("PASS route distance interpolation leaves confirmed progress unchanged, reroutes reset and arrival caps travel");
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
