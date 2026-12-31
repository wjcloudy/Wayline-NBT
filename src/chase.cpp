#include "chase.hpp"
#include <GLES2/gl2.h>

namespace wayline {
namespace {
const char* vertex=
    "attribute vec2 pos; varying vec2 uv;\n"
    "void main(){uv=vec2(pos.x,-pos.y)*0.5+0.5;gl_Position=vec4(pos,0.0,1.0);}\n";
const char* fragment=
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
    "varying vec2 uv; uniform sampler2D road;\n"
    "uniform vec4 cam; uniform vec4 view; uniform vec4 display; uniform int ember; uniform vec2 projection;\n"
    "void main(){\n"
    " vec2 xy=(uv*display.xy-vec2(0.0,75.0))*display.z+vec2(display.w,75.0)-0.5;\n"
    " float k=view.z/max(1.0,xy.y-view.y);\n"
    " vec2 side=vec2(-cam.w,cam.z);\n"
    " vec2 p=cam.xy+cam.zw*((k-1.0)*view.w*projection.x)+side*((xy.x-view.x)*k*projection.y);\n"
    " vec2 dim=vec2(1120.0,1024.0);\n"
    " vec2 edge=min(p,dim-p);\n"
    " float mask=smoothstep(0.,42.,min(edge.x,edge.y))*smoothstep(158.,248.,xy.y);\n"
    " vec3 top=ember==1?vec3(24.,12.,16.):vec3(4.,14.,27.);\n"
    " vec3 haze=ember==1?vec3(106.,20.,28.):vec3(20.,57.,89.);\n"
    " vec3 sky=mix(top,haze,(1.-smoothstep(0.,131.,abs(xy.y-157.))))/255.0;\n"
    " vec2 span=(p-cam.xy+cam.zw*(view.w*projection.x))/max(1.,xy.y-view.y);\n"
    " vec2 t=fract(p); p+=0.55*t*(1.-t)*(2.*t-1.);\n"
    " vec3 c=texture2D(road,(p+0.5)/dim).bgr;\n"
    // At the horizon one display row covers several metres of road.
    // Filter along the receding axis only. Keep a single tap near the car.
    " if(xy.y<297. && mask>0.){\n"
    "  vec2 delta=span*min(.34,.34*(297.-xy.y)/60.);\n"
    "  c=(c+texture2D(road,(p+0.5-delta)/dim).bgr+texture2D(road,(p+0.5+delta)/dim).bgr)/3.;\n"
    " }\n"
    " gl_FragColor=vec4(mix(sky,c,mask),1.);\n"
    "}\n";
GLuint compile(GLenum which,const char* src){
    GLuint sh=glCreateShader(which);
    if(!sh)return 0;
    glShaderSource(sh,1,&src,nullptr);glCompileShader(sh);
    GLint ok=0;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
    if(ok)return sh;
    glDeleteShader(sh);return 0;
}
}
void Chase::software(unsigned* dest,int stride,const Image* frame)const{
    auto smooth=[](double x){double t=limit(x,0,1);return t*t*(3.-2.*t);};
    // Same fractional texel curve as the GPU. No extra taps or frame buffers.
    static const struct Weights{
        unsigned v[257];
        Weights(){for(int i=0;i<=256;i++){double t=i/256.;v[i]=unsigned(lround(256*(t+.55*t*(1.-t)*(2.*t-1.))));}}
    } weights;
    for(int y=75;y<540;y++){
        double visible=smooth((y-158)/90.);
        unsigned sky=blend(ember?0x180c10:0x040e1b,ember?0x6a141c:0x143959,unsigned(255*smooth(1.-abs(y-157)/131.)));
        Point a=inverse(0,y),b=inverse(1,y);
        double dx=b.x-a.x,dy=b.y-a.y;
        const double depth=y>=297?0.:std::min(.34,.34*(297.-y)/60.)/std::max(1.,y-horizon());
        const double hx=focal()*density()*fx-ox,hy=focal()*density()*fy-oy;
        auto tap=[&](double x,double y){
            int u=int(x),v=int(y);
            unsigned ax=weights.v[unsigned((x-u)*256)],ay=weights.v[unsigned((y-v)*256)];
            const auto* p=frame->pixels+v*Image::Width+u;
            unsigned near=blend(p[0],p[1],ax),far=blend(p[Image::Width],p[Image::Width+1],ax);
            return blend(near,far,ay);
        };
        unsigned* row=dest+y*stride;
        for(int x=0;x<880;x++,a.x+=dx,a.y+=dy){
            row[x]=sky;
            if(!frame||visible<=0||a.x<0||a.y<0||a.x>=Image::Width-1||a.y>=Image::Height-1)continue;
            double edge=std::min(std::min(a.x,Image::Width-a.x),std::min(a.y,Image::Height-a.y));
            unsigned alpha=unsigned(255.*visible*smooth(edge/42.));
            unsigned c=tap(a.x,a.y);
            if(depth>0&&edge>10){
                double du=(a.x+hx)*depth,dv=(a.y+hy)*depth;
                if(edge>std::max(fabs(du),fabs(dv))+1.)
                    c=blend(c,blend(tap(a.x-du,a.y-dv),tap(a.x+du,a.y+dv),128),171);
            }
            row[x]=blend(sky,c,alpha);
        }
    }
}
bool GroundGL::init(){
    static_assert(atlas::Backdrop::Width==1120&&atlas::Backdrop::Height==1024,"update shader size");
    GLuint vs=compile(GL_VERTEX_SHADER,vertex),fs=compile(GL_FRAGMENT_SHADER,fragment);
    if(vs&&fs){
        program_=glCreateProgram();
        glAttachShader(program_,vs);glAttachShader(program_,fs);glLinkProgram(program_);
    }
    if(vs)glDeleteShader(vs);
    if(fs)glDeleteShader(fs);
    GLint linked=0;
    if(program_)glGetProgramiv(program_,GL_LINK_STATUS,&linked);
    if(!linked){stop();return false;}
    pos_=glGetAttribLocation(program_,"pos");
    road_=glGetUniformLocation(program_,"road");
    camera_=glGetUniformLocation(program_,"cam");
    view_=glGetUniformLocation(program_,"view");
    screen_=glGetUniformLocation(program_,"display");
    ember_=glGetUniformLocation(program_,"ember");
    projection_=glGetUniformLocation(program_,"projection");
    GLfloat quad[]={-1,-1,1,-1,-1,1,1,1};
    glGenBuffers(1,&quad_);glBindBuffer(GL_ARRAY_BUFFER,quad_);
    glBufferData(GL_ARRAY_BUFFER,sizeof quad,quad,GL_STATIC_DRAW);glBindBuffer(GL_ARRAY_BUFFER,0);
    glGenTextures(1,&texture_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,atlas::Backdrop::Width,atlas::Backdrop::Height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    if(glGetError()!=GL_NO_ERROR||pos_<0||road_<0||camera_<0||view_<0||screen_<0){stop();return false;}
    return true;
}
void GroundGL::stop(){
    if(quad_)glDeleteBuffers(1,&quad_);
    if(texture_)glDeleteTextures(1,&texture_);
    if(program_)glDeleteProgram(program_);
    program_=texture_=quad_=loaded_=0;
}
bool GroundGL::draw(const Chase& c,const atlas::Backdrop& f,int w,int h,bool compact,int cols){
    if(!program_)return false;
    glViewport(0,0,w,h);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
    glUseProgram(program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture_);
    if(loaded_!=f.serial){
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,f.Width,f.Height,GL_RGBA,GL_UNSIGNED_BYTE,f.pixels);
        loaded_=f.serial;
    }
    glUniform1i(road_,0);
    glUniform1i(ember_,c.ember?1:0);
    glUniform2f(projection_,c.density(),c.density()/c.mag());
    glUniform4f(camera_,c.ox,c.oy,c.fx,c.fy);
    glUniform4f(view_,c.mid(),c.horizon(),c.base(),c.focal());
    glUniform4f(screen_,cols,540.f,compact?4.f/3.f:1.f,compact?8.f:0.f);
    glBindBuffer(GL_ARRAY_BUFFER,quad_);
    glEnableVertexAttribArray(pos_);
    glVertexAttribPointer(pos_,2,GL_FLOAT,GL_FALSE,0,nullptr);
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    glDisableVertexAttribArray(pos_);glBindBuffer(GL_ARRAY_BUFFER,0);
    return glGetError()==GL_NO_ERROR;
}
}
