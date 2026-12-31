// A small, bounded glass shader for the software HUD. It composites directly
// over each page (including the map's transmission channel). Antialias the
// rounded or cut edges and shade the inner fillet separately from the tint.
int focusFinish=0,markerFinish=1;
namespace optic {
inline double sat(double v){return v>1?1:v<0?0:v;}
inline double beam(double v){v=sat(1.-fabs(v));return v*v*(3.-2.*v);}
inline unsigned mix(unsigned a,unsigned b,double v){return blend(a,b,unsigned(255*sat(v)+.5));}
// The highlight follows the surface. It stays out of the centre, where
// digits and the thin strokes of the glyph need predictable contrast.
void pane(int x,int y,int w,int h,int radius,unsigned tint,int shape,double strength=1.,bool quiet=false){
    if(w<4||h<4||strength<=0)return;
    const int r=std::min(radius,std::min(h,w)/2);
    const bool cut=shape==2;
    const double iw=1./w,ih=1./h;
    const unsigned light=mix(tint,0xecfcff,.69);
    const double transmission=shape==3?.36:quiet?.40:shape==0?.62:shape==1?.39:.49;
    for(int j=0;j<h;++j){
        const double v=(j+.5)*ih;
        const double edge=std::min(j,h-1-j)+.5,dy=std::max(r-edge,0.);
        const double inset=cut?dy*.86:r-sqrt(r*r-dy*dy);
        const int start=int(inset);
        const double above=sat((.42-v)*2.38);
        const double pool=beam((v-.98)*4.2);
        unsigned wash=mix(skin(0x04152c),tint,.22+.55*above+.31*pool);
        const double alpha=strength*transmission;
        for(int i=start;i<w-start;++i){
            const double u=(i+.5)*iw;
            const double side=std::min(i,w-i-1)+.5-inset;
            const double rim=std::min(edge,side*(cut?.76:std::max(.39,1.-.67*dy/r)));
            const double coverage=sat(rim+.5);
            const double film=beam((u-.19+v*.26)*2.7);
            const double sweep=sat((.18+.21*u-v)*8.);
            const double reflection=above*(.12+.22*film)+sweep*(shape==0||shape==3?.07:.12);
            const double bluePool=pool*(.13+.36*beam((u-.72)*2.27));
            unsigned c=mix(wash,tint,bluePool+.19*film);
            c=mix(c,skin(0xc6f4ff),reflection);
            if(cut){
                // Crisp opposing facets, with a darker centre table.
                const double s=std::min(u,1.-u)*w;
                if(s<r*1.73&&s<fabs(v-.52)*h+3)
                    c=mix(c,v<.5?light:skin(0x021325),.18);
            }
            double a=alpha;
            if(rim<3.6){
                const double hair=sat(1.6-rim);
                const double glint=beam((u-.26)*3.1)+.54*beam((u-.93)*7.8);
                const double foot=beam((u-.75)*3.9);
                const double shine= v<.52?.37+.59*glint:.11+.61*foot;
                c=mix(c,light,.18*beam((rim-1.35)*.54));
                c=mix(c,mix(tint,0xffffff,shine),hair);
                a=std::max(a,strength*hair*(.42+.58*shine));
            }
            screen.pixel(x+i,y+j,c,unsigned(255*sat(a*coverage)+.5));
        }
    }
}
void key(int x,int y,int w,int h,bool lit=true){
    int style=markerFinish;
    int r=style==3?std::min(11,h/4+1):style==1?h/2:style==2?std::min(13,h/3):std::min(15,h/4+1);
    if(lit&&style!=3)halo(x+w/2,y+h*3/4,w*3/5,h*2/3,skin(0x1476e6),62);
    pane(x,y,w,h,r,style==0?skin(0x1180ee):style==1?skin(0x35cfff):style==3?skin(0x1384e0):skin(0x38a4ff),
         style,style==3?(lit?.82:.62):lit?.97:.62,!lit);
}
}
void focusBand(int x,int y,int w,int h,bool edit=false){
    if(w<5||h<5)return;
    const int mode=focusFinish;
    const unsigned ice=edit?0x91ffe1:skin(0x8ae8ff);
    const unsigned light=edit?0x00d49a:mode==0?skin(0x168dff):mode==1?skin(0x28bcff):skin(0x2284ff);
    if(mode==3){
        // Clear. A thin polished rim around dark glass. Concentrate the
        // blue reflection at the focus edge and keep the centre clear.
        halo(x+18,y+h/2,std::min(103,w/2),h*4/5,light,64);
        optic::pane(x,y,w,h,std::min(16,h/3),edit?light:skin(0x0980de),3,.84);
        halo(x+8,y+h/2,16,h/2,light,115);
        screen.stroke(x+6,y+13,x+6,y+h-13,2.6,ice);
        screen.stroke(x+6,y+16,x+6,y+h-16,1.1,white,180);
    }else if(mode==2){
        // Halo uses a continuous lens and a low reflected underline.
        halo(x+w/2,y+h*3/4,w*3/5,h*3/5,light,101);
        optic::pane(x,y,w,h,h/2,light,1,1.);
        const int length=std::min(w*2/3,240);
        for(int i=0;i<length;i++){
            double a=optic::beam((2.*i-length)/length);
            screen.span(x+(w-length)/2+i,x+(w-length)/2+i+1,y+h-2,ice,unsigned(255*a));
            screen.pixel(x+(w-length)/2+i,y+h-1,white,unsigned(244*a));
        }
    }else{
        halo(x+std::min(74,w/3),y+h/2,std::min(w*3/4,216),h,light,mode==1?79:158);
        const int r=std::min(18,h/3);
        optic::pane(x,y,w,h,r,light,mode==0?0:2,mode==0?1.:.86);
        if(mode==0){
            halo(x+8,y+h/2,29,h*3/5,light,128);
            screen.stroke(x+6,y+12,x+6,y+h-12,3,ice);
            screen.stroke(x+6,y+15,x+6,y+h-15,1.4,white,207);
        }else{
            halo(x+std::min(78,w/4),y,91,9,light,95);
            for(int i=0;i<2;i++){
                double sign=i?-1:1,ox=i?x+w-1:x,oy=i?y+h-1:y;
                screen.stroke(ox+2*sign,oy+r*sign,ox+(r+1)*sign,oy+sign,2.2,ice);
                screen.stroke(ox+(r+1)*sign,oy+sign,ox+sign*std::min(47,w/3),oy+sign,1.7,ice,208);
            }
        }
    }
}
