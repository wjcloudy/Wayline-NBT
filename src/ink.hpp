#pragma once
#include "wire.hpp"

namespace wayline {
inline unsigned blend(unsigned a,unsigned b,unsigned t){
    if(t>=255)return b;
    const unsigned rb=0xff00ff,g=0xff00;
    // The fourth byte carries the fraction of the road plane visible through
    // the HUD. BGRX sources are opaque. Retain it during compact downsampling.
    unsigned pass=((a|b)>>24)?(((a>>24)*(256-t)+(b>>24)*t+128)>>8)<<24:0;
    return pass|((((a&rb)*(256-t)+(b&rb)*t)>>8)&rb)|((((a&g)*(256-t)+(b&g)*t)>>8)&g);
}
// Software line drawing for the UI, route overlays and the vector map worker.
// Clips in floating point before rasterising. 'kind' gives roads priority over
// fills and their smaller neighbours regardless of the OSM order.
struct Ink {
    unsigned* p;
    int stride,x0,y0,x1,y1;
    uint8_t* rank;
    int kind;
    Ink(unsigned* data,int width,int height,uint8_t* priorities=nullptr):
        p(data),stride(width),x0(0),y0(0),x1(width),y1(height),rank(priorities),kind(1){}
    void pixel(int x,int y,unsigned c,unsigned a=255)const{
        if(x<x0||x>=x1||y<y0||y>=y1||!a)return;
        int i=y*stride+x;
        if(rank){
            if(rank[i]>kind)return;
            if(a>90)rank[i]=kind;
        }
        p[i]=blend(p[i],c,a);
    }
    void span(int x,int xx,int y,unsigned c,unsigned a=255)const{
        if(y<y0||y>=y1)return;
        for(int i=std::max(x,x0);i<std::min(xx,x1);i++)pixel(i,y,c,a);
    }
    void disc(double x,double y,double r,unsigned c,unsigned alpha=255)const{
        if(x+r+1<x0||x-r-1>x1||y+r+1<y0||y-r-1>y1)return;
        int lx=std::max(x0,int(x-r-1)),rx=std::min(x1,int(x+r+2));
        int ly=std::max(y0,int(y-r-1)),ry=std::min(y1,int(y+r+2));
        for(int j=ly;j<ry;j++)for(int i=lx;i<rx;i++){
            double d=r+.5-sqrt((i-x)*(i-x)+(j-y)*(j-y));
            if(d>0)pixel(i,j,c,unsigned(std::min(1.,d)*alpha));
        }
    }
    // A perspective route is a strip with varying width. Clamp to the
    // nearest point on the segment for a round end at each shared vertex.
    // Scan along the long axis to keep work proportional to the visible
    // length, even when a local tile contains a very long diagonal.
    void ribbon(double x,double y,double u,double v,double a,double b,unsigned c)const{
        bool swap=fabs(y-v)>fabs(x-u);
        if(swap){std::swap(x,y);std::swap(u,v);}
        if(x>u){std::swap(x,u);std::swap(y,v);std::swap(a,b);}
        double dx=u-x,dy=v-y,margin=std::max(a,b)+1;
        if(dx<.01){disc(x,y,std::max(a,b),c);return;}
        const double inv=1./(dx*dx+dy*dy),slope=dy/dx;
        double extent=margin*sqrt(1+slope*slope);
        int left=std::max(swap?y0:x0,int(floor(x-margin)));
        int right=std::min(swap?y1:x1,int(ceil(u+margin)));
        for(int i=left;i<right;i++){
            const double offset=i-x,centre=y+offset*slope;
            int begin=std::max(swap?x0:y0,int(floor(centre-extent)));
            int end=std::min(swap?x1:y1,int(ceil(centre+extent)));
            for(int j=begin;j<end;j++){
                double t=std::min(1.,std::max(0.,(offset*dx+(j-y)*dy)*inv));
                double r=a+t*(b-a),vx=offset-t*dx,vy=(j-y)-t*dy,d=vx*vx+vy*vy;
                if(d>=(r+.5)*(r+.5))continue;
                unsigned cover=r>=.5&&d<=(r-.5)*(r-.5)?255:unsigned(255*(r+.5-sqrt(d)));
                pixel(swap?j:i,swap?i:j,c,cover);
            }
        }
    }
    void stroke(double x,double y,double u,double v,double width,unsigned c,unsigned alpha=255)const{
        const double r=width*.5;
        if(std::max(x,u)+r+1<x0||std::min(x,u)-r-1>x1||
           std::max(y,v)+r+1<y0||std::min(y,v)-r-1>y1)return;
        bool swap=fabs(y-v)>fabs(x-u);
        if(swap){std::swap(x,y);std::swap(u,v);}
        if(x>u){std::swap(x,u);std::swap(y,v);}
        if(u-x<.2){pixel(int(lround(swap?y:x)),int(lround(swap?x:y)),c,alpha);return;}
        double m=(v-y)/(u-x),a=r*sqrt(1+m*m);
        int lo=std::max(swap?y0:x0,int(lround(x)));
        int hi=std::min((swap?y1:x1)-1,int(lround(u)));
        for(int i=lo;i<=hi;++i){
            double centre=y+(i-x)*m;
            int begin=int(floor(centre-a+.5)),end=int(floor(centre+a+.5));
            if(begin>=(swap?x1:y1)||end<(swap?x0:y0))continue;
            for(int j=begin;j<=end;++j){
                double cover=std::min(centre+a,j+.5)-std::max(centre-a,j-.5);
                if(cover>0)pixel(swap?j:i,swap?i:j,c,unsigned(alpha*cover));
            }
        }
    }
};
}
