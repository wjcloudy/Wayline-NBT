#pragma once
#include "atlas.hpp"
#include "ink.hpp"
#include <pthread.h>

namespace wayline {
namespace atlas {
// Local metric projection in microdegrees. Each cached view carries its exact
// projection so the foreground never draws a route against a different camera.
struct FileAccess {
    static pthread_mutex_t gate;
    bool locked;
    FileAccess():locked(true){pthread_mutex_lock(&gate);}
    void release(){if(locked){locked=false;pthread_mutex_unlock(&gate);}}
    ~FileAccess(){release();}
    FileAccess(const FileAccess&)=delete;
    FileAccess& operator=(const FileAccess&)=delete;
};
struct Camera {
    Geo centre{0,0};
    double metres=0,sx=0,sy=0;
    bool perspective=false,ember=false;  // A cached backdrop belongs to exactly one palette.
    Camera()=default;
    Camera(Geo position,double mpp):centre(position),metres(mpp),
        sx(.111195*position.scale()/mpp),sy(.111195/mpp){}
    double dx(Geo g)const{return (g.lon-centre.lon)*sx;}
    double dy(Geo g)const{return (centre.lat-g.lat)*sy;}
    bool covers(const Camera& next,int pad)const{
        return perspective==next.perspective&&ember==next.ember&&metres>0&&metres==next.metres&&fabs(dx(next.centre))<pad&&fabs(dy(next.centre))<pad;
    }
    Geo offset(double x,double y)const{
        return {int32_t(limit(centre.lon+x/sx,-180e6,180e6)),int32_t(limit(centre.lat-y/sy,-85e6,85e6))};
    }
};
struct Label {short x,y;unsigned kind;char value[33];};
struct Backdrop {
    enum {Width=1120,Height=1024,MaxText=750};
    Camera camera;
    unsigned pixels[Width*Height];
    Label labels[MaxText];
    unsigned serial=0,n=0,tiles=0,bad=0,layer=0,date=0;
    void add(unsigned kind,double x,double y,const char* label);
};
// Only the worker opens the vector file and touches tile scratch storage.
// Publication exchanges pointers on the UI thread, never a full image.
class Painter {
    Backdrop* views_[2]={};
    uint8_t* rank_=nullptr;
    pthread_mutex_t lock_;
    pthread_t thread_{};
    bool running_=false,stop_=false,pending_=false,ready_=false,reload_=false;
    Camera wanted_,submitted_;
    int front_=0;
    const Region* region_=&home();
    unsigned date_=0,serial_=0;
    bool invalid_=false;
    const char* dir_=nullptr;
    Tiles tiles_;
    void loop();
    static void* run(void* v){static_cast<Painter*>(v)->loop();return nullptr;}
public:
    Painter(){pthread_mutex_init(&lock_,nullptr);}
    ~Painter(){stop();pthread_mutex_destroy(&lock_);}
    bool start(const char* dir);
    void stop();
    void reload();
    const Backdrop* request(const Camera& camera);
    unsigned date(bool& bad,const Region** profile=nullptr){
        pthread_mutex_lock(&lock_);
        unsigned d=date_;bad=invalid_;if(profile)*profile=region_;
        pthread_mutex_unlock(&lock_);return d;
    }
};
}
}
