#include "i3.hpp"
#include <cstdlib>

namespace wayline {
namespace vehicle3d {
namespace {
// Run lengths never allocate memory. Byte 128 followed by zero means
// literal 128. A nonzero length means that many zeros plus two more.
struct ZeroStream {
    const uint8_t* p;
    const uint8_t* end;
    unsigned zeros;
    explicit ZeroStream(const Buffer& b):p(b.p),end(b.p+b.left),zeros(0){}
    unsigned next(){
        if(zeros){--zeros;return 0;}
        if(p==end)return 256;
        unsigned v=*p++;
        if(v!=128)return v;
        if(p==end)return 256;
        unsigned n=*p++;
        if(!n)return 128;
        zeros=n+1;
        return 0;
    }
    bool finished()const{return p==end&&!zeros;}
};
inline float unit(float v){return v<=0?0:v>=1?1:v;}
inline unsigned colour(const uint8_t* p){
    return unsigned(p[0])<<16|unsigned(p[1])<<8|p[2];
}
inline void shade(Ink& ink,float cx,float cy,float rx,float ry,unsigned c,float opacity){
    if(opacity<=0||rx<1||ry<1)return;
    const int first=std::max(ink.y0,int(cy-ry)),last=std::min(ink.y1,int(cy+ry+1));
    const float scale=1/(rx*rx);
    const int left=std::max(ink.x0,int(cx-rx)),right=std::min(ink.x1,int(cx+rx+1));
    for(int y=first;y<last;y++){
        const float v=(y-cy)/ry;
        const float row=1-v*v;
        if(row<=0)continue;
        for(int x=left;x<right;x++){
            const float a=row-(x-cx)*(x-cx)*scale;
            if(a>0)ink.pixel(x,y,c,unsigned(opacity*a*a));
        }
    }
}
}

// Descriptor lifetime is controlled by the foreground while it holds the
// same file gate as the map worker. The atlas is never opened by the service.
bool Model::open(const char* dir,bool asSport,bool cabin){
    if(attempted&&(sport!=asSport||interior!=cabin))release();
    if(attempted)return fd>=0;
    attempted=true;sport=asSport;interior=cabin;
    const int entries=2*(interior?CabinFrames:Count);
    const unsigned length=12*entries;
    const char* path=interior?(sport?"cabins.wl3":"cabin.wl3"):(sport?"i3s.wl3":"i3.wl3");
    int f=openRead(dir,path);
    if(f<0)return false;
    uint8_t header[16];
    bool good=readExact(f,header,sizeof header)&&!memcmp(header,interior?"WLC3":"WL3D",4)&&
        le16(header+4)==2&&le16(header+6)==Width&&le16(header+8)==Height&&
        le16(header+10)==unsigned(entries)&&readExact(f,table,length)&&
        le32(header+12)==crc(table,length);
    unsigned end=sizeof header+length;
    for(int i=0;good&&i<entries;i++){
        const uint8_t* at=table+i*12;
        const unsigned n=le32(at+4);
        if(le32(at)!=end||n<180||n>MaxFrame){good=false;break;}
        end+=n;
    }
    if(!good||lseek(f,0,SEEK_END)!=off_t(end)){
        ::close(f);return false;
    }
    fd=f;
    return true;
}
void Model::release(){
    if(fd>=0)::close(fd);
    fd=-1;
    attempted=false;
    free(compressed);
    compressed=nullptr;
    capacity=0;
    for(auto& layer:layers){
        free(layer.image);
        layer.image=nullptr;
        layer.id=-1;
    }
}

bool Model::preview(Ink& dst,int x,int y){
    if(fd<0||interior||!load(54/3,false))return false;
    const auto* buf=layers[0].image;
    layers[0].shadow(dst,x,y,255,false,.5f);
    for(int j=0;j<Height;j+=2)for(int i=0;i<Width;i+=2){
        const unsigned* p=buf+Width*j+i;
        unsigned a=0,r=0,g=0,b=0;
        for(int k:{0,1,int(Width),int(Width)+1}){
            unsigned c=p[k],w=c>>24;
            a+=w;r+=w*((c>>16)&255);g+=w*((c>>8)&255);b+=w*(c&255);
        }
        if(a)dst.pixel(x+i/2,y+j/2,(r/a<<16)|(g/a<<8)|b/a,(a+2)/4);
    }
    return true;
}

bool Model::Frame::decode(int index,const uint8_t* data,size_t n){
    id=-1;
    Buffer input(data,n);
    for(UV& p:points){
        p.x=input.u16()*(1.f/16);
        p.y=input.u16()*(1.f/16);
        if(!input.ok||p.x>=Width||p.y>=Height)return false;
    }
    if(!image)image=static_cast<unsigned*>(malloc(Width*Height*sizeof(unsigned)));
    if(!image)return false;
    memset(image,0,Width*Height*sizeof(unsigned));
    // The fixed part holds a palette per band and (start, width) per
    // row. Check all stream boundaries before using a single index.
    const size_t meta=254*3*((Height+31)/32)+4*Height;
    const uint8_t* header=input.take(meta);
    unsigned deltaSize=input.u32(),literals=input.u32();
    if(!input.ok||literals>unsigned(Width*Height))return false;
    const uint8_t* codes=input.take(deltaSize);
    const uint8_t* rgb=input.take(3*literals);
    if(!input.ok)return false;
    Buffer rows(header,meta);
    ZeroStream delta(Buffer(codes,deltaSize)),alpha(input);
    unsigned palette[255]={0},i=0;
    for(int y=0;y<Height;y++){
        if(y%32==0){
            const uint8_t* p=rows.take(254*3);
            if(!p)return false;
            for(int k=1;k<=254;k++,p+=3)palette[k]=colour(p)|0xff000000u;
        }
        unsigned first=rows.u16(),count=rows.u16();
        if(!rows.ok||first+count>Width)return false;
        unsigned* out=image+y*Width+first;
        for(unsigned k=0;k<count;k++){
            const unsigned step=delta.next();
            if(step>255)return false;
            i=(i+step)&255;
            if(i!=255){out[k]=palette[i];continue;}
            if(!literals)return false;
            const unsigned fade=alpha.next();
            if(fade>255)return false;
            const unsigned g=rgb[1],r=(rgb[0]+g)&255,b=(rgb[2]+g)&255;
            out[k]=((255-fade)<<24)|(r<<16)|(g<<8)|b;
            rgb+=3;--literals;
        }
    }
    if(literals||!rows.finished()||!delta.finished()||!alpha.finished())return false;
    id=index;
    return true;
}
bool Model::load(int index,bool pack){
    const int count=interior?CabinFrames:Count;
    if(index<0||index>=count)return false;
    Frame& layer=layers[pack?1:0];
    if(layer.id==index)return true;
    const uint8_t* entry=table+12*((pack?count:0)+index);
    const unsigned offset=le32(entry),size=le32(entry+4);
    if(size>capacity){
        const unsigned rounded=(size+65535u)&~65535u;
        void* p=realloc(compressed,rounded);
        if(!p)return false;
        compressed=static_cast<uint8_t*>(p);
        capacity=rounded;
    }
    if(lseek(fd,offset,SEEK_SET)!=off_t(offset)||!readExact(fd,compressed,size)||
            crc(compressed,size)!=le32(entry+8))return false;
    return layer.decode(index,compressed,size);
}

void Model::Frame::shadow(Ink& dst,int x,int y,unsigned opacity,bool battery,float scale)const{
    // Project the floor pan from the four tyre contacts of this camera.
    // The short overhang at each end belongs to the body, not the exposed pack.
    const UV* q=points+20;
    auto project=[&](float along,float across){
        const float a=(1-along)*(1-across),b=(1-along)*across;
        const float c=along*(1-across),d=along*across;
        return UV{x+scale*(a*q[0].x+b*q[1].x+c*q[2].x+d*q[3].x),
                  y+scale*(a*q[0].y+b*q[1].y+c*q[2].y+d*q[3].y)};
    };
    const float end=battery?.01f:.15f,inset=battery?.055f:.025f;
    const UV corners[]={project(-end,inset),project(1+end,inset),
                        project(1+end,1-inset),project(-end,1-inset)};
    const UV mid=project(.5f,.5f);
    const float sx=(battery?32:52)*scale,sy=(battery?28:14)*scale;
    float l=mid.x,r=l,t=mid.y,b=t;
    struct Edge {float nx,ny,k;} edges[4];
    for(int i=0;i<4;i++){
        const UV& a=corners[i];
        const UV& z=corners[(i+1)%4];
        l=std::min(l,a.x);r=std::max(r,a.x);t=std::min(t,a.y);b=std::max(b,a.y);
        // Feather perpendicular to each edge, foreshortened towards the camera.
        float nx=z.y-a.y,ny=a.x-z.x;
        float length=sqrtf(nx*nx*sx*sx+ny*ny*sy*sy);
        if(length<.01f)return;
        float sign=(mid.x-a.x)*nx+(mid.y-a.y)*ny<0?-.5f:.5f;
        nx*=sign/length;ny*=sign/length;
        edges[i]={nx,ny,.5f-nx*a.x-ny*a.y};
    }
    const int left=std::max(dst.x0,int(l-sx)),right=std::min(dst.x1,int(r+sx+1));
    const int top=std::max(dst.y0,int(t-sy)),bottom=std::min(dst.y1,int(b+sy+1));
    for(int row=top;row<bottom;row++){
        float k[4];
        for(int i=0;i<4;i++)k[i]=edges[i].k+row*edges[i].ny;
        for(int col=left;col<right;col++){
            float a=opacity*.91f;
            for(int i=0;i<4;i++){
                const float v=k[i]+col*edges[i].nx;
                if(v<=0){a=0;break;}
                if(v<1)a*=v*v*(3-2*v);
            }
            if(a>=1)dst.pixel(col,row,0x00040c,unsigned(a));
        }
    }
    for(int i=0;i<4;i++){
        const float px=x+scale*q[i].x,py=y+scale*q[i].y;
        shade(dst,px,py-2*scale,58*scale,(battery?17:10)*scale,0x010510,opacity*.67f);
        shade(dst,px,py,33*scale,(battery?10:5)*scale,0x00030a,opacity*.97f);
    }
}
void Model::Frame::composite(Ink& dst,int x,int y,unsigned opacity)const{
    const int left=std::max(0,dst.x0-x),right=std::min(int(Width),dst.x1-x);
    const int top=std::max(0,dst.y0-y),bottom=std::min(int(Height),dst.y1-y);
    if(left>=right||top>=bottom)return;
    for(int j=top;j<bottom;j++){
        const unsigned* src=image+j*Width+left;
        unsigned* out=dst.p+(y+j)*dst.stride+x+left;
        for(int i=left;i<right;i++,src++,out++){
            const unsigned p=*src;
            if(!p)continue;
            const unsigned a=((p>>24)*opacity+127)/255;
            if(a)*out=blend(*out,p&0xffffffu,a);
        }
    }
}
void Model::Frame::brakeOverlay(Ink& dst,int left,int top,bool active)const{
    // Isolate the projected ruby guides in the actual shaded frame. The
    // occluded lamp on a quarter view has no pixels, so it cannot glow
    // through the body. The bumper reflectors sit below this band.
    if(id<=60||id>=120||!image)return;
    const int high=80;
    for(int y=26;y<182;y++)for(int x=0;x<Width;x++){
        unsigned p=image[y*Width+x],r=(p>>16)&255,g=(p>>8)&255,b=p&255;
        if((p>>24)<165||r<49||2*r<3*g+40||r<b+32)continue;
        int u=left+x,v=top+y;
        if(!active){
            // Dim the high-level strip when brake contact is released.
            dst.pixel(u,v,y<high?0x350C12:0x690817,y<high?213:83);
        }else if(!(x%4)&&!(y%3)&&r>=125){
            shade(dst,u,v,23,17,0xff162c,y<high?37:15);
            shade(dst,u,v,9,6,0xff2631,45);
        }
    }
    if(!active)return;
    for(int y=26;y<182;y++)for(int x=0;x<Width;x++){
        unsigned p=image[y*Width+x],r=(p>>16)&255,g=(p>>8)&255,b=p&255;
        if((p>>24)<165||r<96||2*r<3*g+40||r<b+32)continue;
        const unsigned lux=std::min(255u,(r-90)*2);
        const unsigned c=blend(0xff0810,y<high?0xffcabb:0xff837c,lux);
        dst.pixel(left+x,top+y,c,lux);
    }
}
void Model::Frame::glow(Ink& dst,int x,int y,int corner,float angle,float weight)const{
    static const float facing[]={39,141,-39,-141};
    if(corner<0||corner>3)return;
    float delta=fmodf(fabsf(angle-facing[corner]),360);
    delta=std::min(delta,360-delta);
    weight*=unit(1-delta/40);
    if(weight<=0)return;
    const UV* w=points+corner*5;
    // The wheel's two projected diameters form a local basis. Project the
    // light in that plane so the bloom hugs the sidewall at oblique angles.
    const float dx=(w[1].x-w[3].x)*.5f,dy=(w[1].y-w[3].y)*.5f;
    const float ex=(w[2].x-w[4].x)*.5f,ey=(w[2].y-w[4].y)*.5f;
    const float det=dx*ey-dy*ex;
    if(fabsf(det)<1.f)return;
    const float sx=x+.5f*(w[1].x+w[3].x+w[2].x+w[4].x)-w[0].x;
    const float sy=y+.5f*(w[1].y+w[3].y+w[2].y+w[4].y)-w[0].y;
    const float rx=1.48f*sqrtf(dx*dx+ex*ex),ry=1.48f*sqrtf(dy*dy+ey*ey);
    const int left=std::max(dst.x0,int(sx-rx)),right=std::min(dst.x1,int(sx+rx)+1);
    const int first=std::max(dst.y0,int(sy-ry)),last=std::min(dst.y1,int(sy+ry)+1);
    const float stepU=ey/det,stepV=-dy/det;
    // Three smooth lobes, each evaluated once per pixel. No polyline joins,
    // dashes or white stroke. A soft floor wash anchors the selected wheel.
    for(int j=first;j<last;j++){
        const float fade=weight*unit((y+Height+3-j)/16.f);
        if(fade<=0)continue;
        float u=(left-sx)*stepU-(j-sy)*ex/det;
        float v=(left-sx)*stepV+(j-sy)*dx/det;
        for(int i=left;i<right;i++,u+=stepU,v+=stepV){
            const float r2=u*u+v*v;
            if(r2>2.19f)continue;
            auto bloom=[](float r){float k=unit(1-r*r);return k*k*k;};
            const float d=sqrtf(r2)-.968f;
            const float halo=bloom(d*1.98f);
            const float pool=bloom(d*4.8f);
            const float core=bloom(d*10.4f);
            dst.pixel(i,j,0x0084ff,unsigned(fade*(22*unit(1-r2)+98*halo)));
            dst.pixel(i,j,0x00bbff,unsigned(fade*108*pool));
            dst.pixel(i,j,0x71efff,unsigned(fade*107*core));
        }
    }
    const UV& p=points[20+corner];
    shade(dst,x+p.x,y+p.y-1,rx*1.35f,14,0x0082ff,76*weight);
}
void Model::Frame::current(Ink& dst,int x,int y,double power,uint64_t ms)const{
    if(!std::isfinite(power)||fabs(power)<.15)return;
    const bool charging=power>0;
    const unsigned colour=charging?0x47efbe:0x45caff;
    const unsigned tint=charging?0x009477:0x0066e9;
    const UV* a=points+24;
    // Depict the sign of net pack power only. Both ends move inward for
    // charge and outward for discharge. No inferred motor or HVAC split.
    const float period=1770.f-std::min(810.f,float(fabs(power))*12);
    float phase=float(fmod(double(ms),period)/period);
    shade(dst,x+a[10].x,y+a[10].y,24,17,tint,166);
    for(int side=-1;side<=1;side+=2){
        auto at=[&](float f){
            int k=std::min(9,int(f));
            UV p=a[10+side*k],q=a[10+side*(k+1)];
            return UV{x+p.x+(q.x-p.x)*(f-k),y+p.y+(q.y-p.y)*(f-k)};
        };
        const UV p=at(0),q=at(10);
        dst.stroke(p.x,p.y,q.x,q.y,10,0x041326,175);
        dst.stroke(p.x,p.y,q.x,q.y,5,tint,194);
        dst.stroke(p.x,p.y,q.x,q.y,2,colour,145);
        shade(dst,q.x,q.y,16,12,colour,97);
        dst.disc(q.x,q.y,3.35,colour,239);
        // A pair of feathered light trails. Wrap outside the visible span
        // and fade the tips instead of snapping back to the centre.
        for(int pulse=0;pulse<2;pulse++){
            const float head=fmodf(phase+pulse*.5f,1.f)*1.28f;
            for(int i=18;i>=0;i--){
                float pos=head-i*.015f;
                if(pos<0||pos>1)continue;
                float f=charging?10*(1-pos):pos*10;
                const UV v=at(f);
                float fade=unit(std::min(pos,1-pos)*13)*(1-i/19.f);
                if(i==1||i==7)shade(dst,v.x,v.y,24,20,colour,fade*226);
                dst.disc(v.x,v.y,2.2+2.7*fade,i<6?0xf6ffff:colour,unsigned(246*fade));
            }
            if(head>.04f&&head<.97f){
                const UV tip=at(10*(charging?1-head:head));
                const float length=hypotf(q.x-p.x,q.y-p.y);
                if(length<18)continue;
                float dx=(charging?-1:1)*(q.x-p.x)/length,dy=(charging?-1:1)*(q.y-p.y)/length;
                for(int sign:{-1,1}){
                    float x1=tip.x+dx*4,y1=tip.y+dy*4;
                    dst.stroke(x1,y1,x1-dx*7+sign*dy*6,y1-dy*7-sign*dx*6,2.2,0xeaffff,225);
                }
            }
        }
    }
    dst.disc(x+a[10].x,y+a[10].y,3.5,0xd7fff9,206);
}
bool Model::cutaway(Ink& dst,int x,int y,double heat,const double* doors,
                    bool showDoors,uint64_t tick){
    if(fd<0||!interior)return false;
    // The cutaway contains just one overhead pair, unlit and heated.
    const int index=0;
    const int level=(heat==1||heat==2||heat==3)?int(heat):0;
    if(!load(index,false))return false;
    Frame& base=layers[0];
    base.shadow(dst,x,y,208,false);
    base.composite(dst,x,y,255);
    float phase=(tick%2600u)*.00241661f;
    if(level&&load(index,true)){
        const float tx=x+base.points[5].x,ty=y+base.points[5].y;
        layers[1].composite(dst,x,y,unsigned(35+level*68+13*sinf(phase)));
        shade(dst,tx,ty,94,70,0xff7629,level*(10+3*sinf(phase)));
    }
    for(int i=0;i<6;++i){
        const double d=doors?doors[i]:NAN;
        if(!showDoors&&d!=1)continue;
        const auto* p=base.points;
        // Bonnet centre follows the same near/far axle projection as the
        // tailgate. The first five points use the exact body apertures.
        const float px=x+(i==5?(p[6].x+p[7].x)*.702f-p[4].x*.404f:p[i].x);
        const float py=y+(i==5?(p[6].y+p[7].y)*.702f-p[4].y*.404f:p[i].y);
        const unsigned c=d==1?0xffac52:d==0?0x56edc6:0x829db7;
        shade(dst,px,py,d==1?40:28,d==1?29:21,c,d==1?158+64*sinf(phase):80);
        dst.disc(px,py,d==1?10:7,0x03101e,239);
        dst.disc(px,py,d==1?8:5,c);
        if(d==1)dst.disc(px,py,3,0xffffde);
        if(!std::isfinite(d))dst.disc(px,py,3,0x051525);
    }
    return true;
}
bool Model::draw(Ink& dst,int x,int y,float degrees,float reveal,float wheel,
                 int corner,double power,uint64_t ms,int brake){
    if(fd<0||interior||!std::isfinite(degrees)||!std::isfinite(reveal)||!std::isfinite(wheel))return false;
    const float angle=fmodf(degrees,360);
    const int index=(int(lroundf(angle*(Count/360.f)))+Count)%Count;
    const unsigned cut=unsigned(unit(reveal)*255+.5f);
    if((cut<255&&!load(index,false))||(cut&&!load(index,true)))return false;
    if(cut<255)layers[0].shadow(dst,x,y,255-cut,false);
    if(cut)layers[1].shadow(dst,x,y,cut,true);
    if(cut<255)layers[0].composite(dst,x,y,255-cut);
    if(cut)layers[1].composite(dst,x,y,cut);
    if(!cut&&brake>=0)layers[0].brakeOverlay(dst,x,y,brake>0);
    if(cut>245)layers[1].current(dst,x,y,power,ms);
    if(cut<10&&wheel>0)layers[0].glow(dst,x,y,corner,angle,unit(wheel));
    return true;
}
}
}
