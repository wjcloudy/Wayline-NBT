#pragma once
#include "ink.hpp"
#include "next_stop.hpp"
#include <cstdarg>
#include <cstdio>

namespace wayline {
namespace split {
// Keep the optional bench independent of Screen and of the app viewer. A host
// must reserve this area OUTSIDE projection and grant access to Wayline's atlas.
namespace art {
#include "atlas.h"
}
struct Panel {
    enum { Width=432, Height=540 };
    enum : unsigned { white=0xf3f6fc, blue=0x9ac4ff, dim=0xadc0d7, mint=0x76dfb6, orange=0xffc16f };
    Ink g;
    const uint8_t* data;
    Panel(unsigned* dst,const uint8_t* atlas):g(dst,Width,Height),data(atlas){}
    int text(int x,int y,int f,unsigned colour,const char* format,...){
        char buf[96];va_list a;va_start(a,format);vsnprintf(buf,sizeof buf,format,a);va_end(a);
        if(x<0){
            x=-x;
            for(const char* p=buf;*p;p++)x-=art::glyphs[f][*p>=32&&*p<127?*p-32:95].advance;
        }
        for(const char* p=buf;*p;p++){
            const art::Glyph& c=art::glyphs[f][*p>=32&&*p<127?*p-32:95];
            for(int j=0;j<c.h;++j)for(int i=0;i<c.w;++i)
                g.pixel(x+c.x+i,y+c.y+j,colour,data[c.pos+j*c.w+i]);
            x+=c.advance;
        }
        return x;
    }
    void card(int x,int y,int w,int h,int rad,unsigned color,unsigned alpha){
        for(int j=0;j<h;j++){
            double dy=std::max(0.,rad-std::min(j,h-j-1)-.5);
            int inset=int(rad-std::sqrt(rad*rad-dy*dy)+.5);
            g.span(x+inset,x+w-inset,y+j,color,alpha);
        }
    }
    void studio(){
        for(int y=0;y<Height;y++)for(int x=0;x<Width;x++){
            double dx=(x-230.)/251,dy=(y-142.)/141;
            g.pixel(x,y,blend(0x0e121a,0x244a73,unsigned(238*std::exp(-dx*dx-dy*dy))));
        }
        for(int y=0;y<56;++y)for(int x=8;x<424;x++){
            double dx=(x-216.)/150,dy=(y-28.)/11;
            g.pixel(x,y+173,0x010309,unsigned(222*std::exp(-dx*dx-dy*dy)));
        }
        // 2x2 premultiplied box sampling, uniform half-scale.
        const art::Sprite& car=art::sideCar;
        for(int j=0;j<car.h/2;j++)for(int i=0;i<car.w/2;i++){
            const uint8_t* p=data+car.offset+8*(j*car.w+i);
            unsigned b=0,green=0,r=0,a=0;
            for(int y=0;y<2;y++)for(int x=0;x<2;x++){
                const uint8_t* c=p+4*(y*car.w+x);
                b+=c[0]*c[3];green+=c[1]*c[3];r+=c[2]*c[3];a+=c[3];
            }
            if(a)g.pixel((Width-car.w/2)/2+i,62+j,(r/a<<16)|(green/a<<8)|b/a,a/4);
        }
    }
    void degree(int x,int y,int f,unsigned c,double value){
        if(!std::isfinite(value)){text(x,y,f,dim,"--");return;}
        int end=text(x,y,f,c,"%.0f",value);
        g.disc(end+6,y-16,3.5,c);g.disc(end+6,y-16,1.9,0x182131);
        text(end+13,y,1,c,"C");
    }
    // charging is a confirmed stationary charging session, never just a
    // positive instantaneous current (which could also be regeneration).
    void paint(const Vehicle& v,const Estimate& e,uint64_t now,bool charging,
               bool demo=true){
        bool live=v.fresh(now),known=live&&std::isfinite(v.soc);
        charging=live&&charging&&v.kW>0&&std::isfinite(v.kW);
        studio();
        unsigned accent=charging?mint:blue;
        g.stroke(24,26,31,40,4,blue);g.stroke(31,40,40,24,4,blue);
        g.stroke(40,24,48,40,4,blue);g.stroke(48,40,57,21,4,mint);
        text(70,40,3,white,"Wayline");
        if(demo){card(179,17,56,29,9,0x335982,175);text(190,38,12,blue,"SIM");}
        if(live&&std::isfinite(v.air)){text(286,39,1,dim,"Air");degree(326,39,3,white,v.air);}
        else text(-405,39,1,dim,live?"BMW i3":"Offline");
        text(25,239,1,dim,"Battery");
        text(-405,239,1,dim,"BMW range");
        if(known){
            int end=text(22,307,9,white,"%.0f",v.soc);
            text(end+3,305,7,blue,"%%");
        }else text(24,307,15,dim,"--");
        if(live&&std::isfinite(v.rangeMi)){
            text(-363,305,14,white,"%.0f",v.rangeMi);text(368,305,3,dim,"mi");
        }else text(-405,305,14,dim,"--");
        card(24,325,384,10,5,0x304456,255);
        if(known&&v.soc>0){
            int w=int(std::round(std::min(100.,v.soc)*3.84));
            if(w>=2)card(24,325,w,10,std::min(5,w/2),v.soc<12?orange:accent,255);
        }
        card(14,358,404,168,24,0x253143,240);
        card(15,359,402,166,23,0x192330,252);
        if(!live||!known){
            text(34,415,6,white,live?"Battery unverified":"Waiting for iDrive");
            text(34,460,2,dim,live?"Check the source in Wayline":"No recent battery reading");
            text(34,496,1,blue,"Arrival estimate paused");
            return;
        }
        if(charging){
            text(34,397,2,mint,"Charging");
            text(-396,397,2,dim,"Cell spread");
            int end=text(32,454,14,white,"%.1f",v.kW);text(end+6,452,3,mint,"kW");
            if(std::isfinite(v.spread))text(-396,453,7,white,"%.0f mV",v.spread);
            else text(-396,453,7,dim,"--");
            text(34,498,2,dim,"Battery temperature");degree(315,498,3,white,v.temp);
        }else if(std::isfinite(e.miles)){
            unsigned c=e.belowReserve?orange:blue;
            text(34,397,2,c,"Next stop");text(-396,397,2,dim,"Est. battery");
            int end=text(32,456,e.miles<1000?14:13,white,e.miles<10?"%.1f":"%.0f",e.miles);
            text(end+7,454,3,dim,"mi");
            if(!std::isfinite(e.pct))text(-396,455,13,dim,"--");
            else if(e.pct<0)text(-396,449,5,orange,"Out of range");
            else text(-396,455,14,c,"%.0f%%",std::round(e.pct));
            text(34,498,1,e.belowReserve?orange:dim,e.belowReserve?
                "Estimated below reserve":"Wayline estimate by distance");
        }else{
            text(34,401,3,white,"No stop distance");
            text(34,444,2,dim,"Battery temperature");degree(315,444,3,white,v.temp);
            text(34,493,2,dim,"Cell spread");
            if(std::isfinite(v.spread))text(-395,493,3,white,"%.0f mV",v.spread);
            else text(-395,493,3,dim,"--");
        }
    }
};
}
}
