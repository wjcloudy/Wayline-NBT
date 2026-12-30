#pragma once
#include "ink.hpp"

namespace wayline {
namespace vehicle3d {
struct Inspector {
    enum View {Body,Pack,Wheels};
    View view=Body;
    bool open=false;
    int angle=54,wheel=0;
    float target()const{
        // Follow the perimeter of the car rather than jumping diagonally.
        static const float bearing[]={39,141,-141,-39};
        return view==Wheels?bearing[wheel]:float(angle);
    }
    int corner()const{
        static const int order[]={0,1,3,2};
        return order[wheel];
    }
    void enter(View v){view=v;open=true;}
    void cycle(int d){view=View((int(view)+3+d%3)%3);}
    void rotate(int d){
        if(view==Wheels)wheel=(wheel+4+d%4)%4;
        else angle=(angle+360+18*(d%20))%360;
    }
};

// I/O and memory are independent of the number of triangles in Blender.
// Only the two visible layers and one compressed view need to be resident.
class Model {
    static constexpr int Width=784,Height=358,Count=120,CabinFrames=25,MaxFrame=512*1024;
    struct UV { float x,y; };
    struct Frame {
        unsigned* image=nullptr;
        int id=-1;
        UV points[45];
        bool decode(int index,const uint8_t* data,size_t n);
        void shadow(Ink& dst,int left,int top,unsigned opacity,bool battery,float scale=1.f)const;
        void composite(Ink& dst,int left,int top,unsigned opacity)const;
        void brakeOverlay(Ink& dst,int left,int top,bool active)const;
        void glow(Ink& dst,int left,int top,int corner,float angle,float weight)const;
        void current(Ink& dst,int left,int top,double power,uint64_t ms)const;
    } layers[2];
    int fd=-1;
    uint8_t table[2*Count*12];
    uint8_t* compressed=nullptr;
    unsigned capacity=0;
    bool attempted=false,sport=false,interior=false;
    bool load(int index,bool pack);
public:
    Model()=default;
    Model(const Model&)=delete;
    Model& operator=(const Model&)=delete;
    bool open(const char* dir,bool asSport=false,bool cabin=false);
    bool cutaway(Ink& dst,int x,int y,float camera,double heat,const double* doors,
                 bool showDoors,uint64_t tick);
    bool preview(Ink& dst,int x,int y);
    bool draw(Ink& dst,int x,int y,float degrees,float reveal,float wheel,
              int corner,double power,uint64_t ms,int brake=-1);
    size_t bytes()const{
        return capacity+sizeof(*this)+size_t(Width)*Height*sizeof(unsigned)*
               ((layers[0].image!=nullptr)+(layers[1].image!=nullptr));
    }
    void release();
    ~Model(){release();}
};
}
}
