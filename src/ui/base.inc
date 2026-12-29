constexpr int W=1440,H=540;
constexpr unsigned bg=0x030e1b, dim=0xaec5db, white=0xf8fcff, mint=0x65edc3, blue=0x69d6ff, amber=0xffbe64;
Updates updates;
uint32_t pixels[H][W];
Ink screen(&pixels[0][0],W,H);
alignas(4) unsigned char data[asset_size];
void rect(int x,int y,int w,int h,unsigned c){
    if(x>=W || x+w<=0 || w<=0)return;
    for(int j=std::max(0,y);j<std::min(H,y+h);++j)
        std::fill(pixels[j]+std::max(0,x),pixels[j]+std::min(W,x+w),c);
}
void dot(int x,int y,int r,unsigned c){
    for(int j=-r;j<=r;++j){
        int dx=int(sqrt(r*r-j*j)); rect(x-dx,y+j,dx*2+1,1,c);
    }
}
void line(int x,int y,int u,int v,int r,unsigned c){
    int n=std::max(1,std::max(abs(x-u),abs(y-v)));
    for(int i=0;i<=n;++i)dot(x+(u-x)*i/n,y+(v-y)*i/n,r,c);
}
// Text coordinates refer to the baseline. A negative x right-aligns.
int text(int x,int y,int font,unsigned color,const char* format,...){
    char buf[128];
    va_list args; va_start(args,format); vsnprintf(buf,sizeof buf,format,args); va_end(args);
    if(x<0){
        x=-x;
        for(char* p=buf;*p;p++) x-=glyphs[font][*p>=32 && *p<127 ? *p-32:95].advance;
    }
    for(char* p=buf;*p;++p){
        const Glyph& g=glyphs[font][*p>=32 && *p<127 ? *p-32:95];
        for(int i=0;i<g.h;i++)for(int j=0;j<g.w;j++){
            int v=y+i+g.y,u=x+j+g.x;
            if(u>=0&&u<W&&v>=0&&v<H) pixels[v][u]=blend(pixels[v][u],color,data[g.pos+i*g.w+j]);
        }
        x+=g.advance;
    }
    return x;
}

void icon(int i,int x,int y,unsigned color=blue){
    if(i==Music){
        screen.stroke(x+13,y+23,x+13,y+9,3,color);
        screen.stroke(x+29,y+20,x+29,y+6,3,color);
        screen.stroke(x+12,y+9,x+30,y+5,4,color);
        screen.disc(x+9,y+25,5.6,color);screen.disc(x+25,y+22,5.6,color);
        return;
    }
    const unsigned char* mask=data+icon_offset+i*36;
    for(int j=0;j<36;++j)for(int k=0;k<36;++k){
        unsigned a=mask[j*504+k];
        if(a)pixels[y+j][x+k]=blend(pixels[y+j][x+k],color,a);
    }
}
void sprite(const Sprite& sp){
    for(int i=0;i<sp.h;++i)memcpy(pixels[i],data+sp.offset+i*sp.w*4,sp.w*4);
}
void wash(int x,int y,int w,int h,unsigned c,unsigned a){
    for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)
        pixels[j][i]=blend(pixels[j][i],c,a);
}
void level(int x,int y,int w,double pct,bool warn=false){
    const int len=std::isfinite(pct)?int(std::max(0.,std::min(100.,pct))*w/100.):0;
    for(int i=0;i<w;i++){
        unsigned c=i>=len?0x284461:warn?amber:blend(0x156dff,0x8fe6ff,255*i/std::max(1,len));
        int inset=i==0 || i==w-1?3:i<2 || i>=w-2?1:0;
        rect(x+i,y+inset,1,9-2*inset,c);
    }
}
void title(int sym,const char* name){
    icon(sym,915,117);
    text(972,148,6,white,"%s",name);
}
void metric(double number,const char* unit,int places=0,int font=11,unsigned color=white){
    int end=std::isfinite(number)?text(910,283,font,color,"%.*f",places,number):text(910,283,font,dim,"--");
    text(end+16,282,8,dim,"%s",unit);
}
void chargeRow(const char* label,double pct,bool warn=false){
    icon(Cell,905,326);
    text(954,357,4,white,"%s",label);
    if(std::isfinite(pct))text(-1314,359,7,warn?amber:white,"%.0f%%",pct);
    else text(-1314,359,7,dim,"--");
    level(906,382,406,pct,warn);
}
void bottom(int sym,const char* label){
    icon(sym,896,423,dim);
    text(946,452,2,dim,"%s",label);
}
void marker(int x,int y,int radius,unsigned color){
    screen.disc(x,y,radius,bg);
    screen.disc(x,y,radius-2,white);
    screen.disc(x,y,radius-5,color);
}
// Fixed, aligned map artwork. Import the optional layer once, never per frame.
// Keep Wayline's own header and attribution outside the imported region.
void installLayer(){
    if(!updates.external)return;
    unsigned char* layer=data+roadMap.offset;
    for(int y=76;y<489;y++)for(int x=0;x<920;x++){
        unsigned char* dst=layer+(y*920+x)*4;
        if(updates.legacy){
            // The v1 pack used a smaller frame and a scale of 376.
            int xx=int(std::lround(63+(x-86)*376./458));
            int yy=int(std::lround(79+(y-164)*376./458));
            if(xx>=0 && xx<672 && yy>=0 && yy<329)
                memcpy(dst,updates.map+4*(yy*672+xx),4);
        }else{
            const unsigned char* src=updates.map+2*(y*920+x);
            unsigned n=src[0]+256u*src[1];
            dst[0]=(n&31)*255/31;dst[1]=((n>>5)&63)*255/63;dst[2]=(n>>11)*255/31;
        }
    }
}


int width(const char* label,int font){
    int n=0;
    while(*label){
        unsigned c=static_cast<uint8_t>(*label++);
        n+=glyphs[font][c>=32&&c<127?c-32:95].advance;
    }
    return n;
}
void cut(char* dst,size_t cap,const char* s,int font,int space){
    snprintf(dst,cap,"%s",s);
    if(width(dst,font)<=space)return;
    int l=int(strlen(dst));
    while(l>0 && (width(dst,font)+width("...",font)>space||size_t(l+4)>cap))dst[--l]=0;
    if(cap>=4)memcpy(dst+l,"...",4);
}
int fit(int x,int y,int font,unsigned c,int space,const char* s){
    char b[128];cut(b,sizeof b,s,font,space);
    return text(x,y,font,c,"%s",b);
}
void centre(int x,int y,int font,unsigned c,const char* s){
    text(std::max(0,x-width(s,font)/2),y,font,c,"%s",s);
}
void paint(const Sprite& sp,int x,int y){
    const unsigned char* src=data+sp.offset;
    for(int j=0;j<sp.h;j++)for(int i=0;i<sp.w;i++,src+=4)
        if(src[3])screen.pixel(x+i,y+j,le32(src)&0xffffff,src[3]);
}
void halo(int x,int y,int w,int h,unsigned color,unsigned opacity){
    for(int j=-h;j<=h;j++){
        double yy=j/double(h),s=1-yy*yy;
        int right=int(w*sqrt(s));
        for(int i=-right;i<=right;i++){
            double xx=i/double(w),k=s-xx*xx;
            screen.pixel(x+i,y+j,color,unsigned(opacity*k*k));
        }
    }
}
// Smoothstep keeps both ends flat, even after the compact resample.
double ease(double t){
    t=limit(t,0.,1.);
    return t*t*(3.-2.*t);
}
// The same continuous sheet sits behind every page. Tint the in-memory
// chrome once, avoiding gradients over the whole viewport on each redraw.
void prepareChrome(){
    sprite(chrome);
    for(int y=74;y<H;y++){
        double z=(y-74.)/(H-74);
        double sweep=ease(z*4.)*(1.-ease((z-.35)*1.65));
        unsigned tone=blend(0x123356,0x061124,unsigned(255*ease(z*1.12)));
        for(int x=772;x<W;x++){
            double u=(x-772.)/(W-772);
            double a=ease(u*4.)*ease(z*6.)*(.62-.32*ease(u));
            screen.pixel(x,y,tone,unsigned(a*255));
        }
        // A narrow edge light that tapers away into the surface.
        for(int i=0;i<50;i++)
            screen.pixel(880+i,y,0x338eee,unsigned(22*sweep*ease(1.-i/50.)));
        screen.pixel(880,y,0x5dacfa,unsigned(69*sweep));
    }
    for(int y=0;y<H;y++)memcpy(data+chrome.offset+y*W*4,pixels[y],W*4);
}
void activeTab(int x,int w){
    halo(x+w/2,67,w*3/4,15,0x2186ff,57);
    screen.stroke(x+1,67,x+w-2,67,3.0,blue);
    screen.span(x+3,x+w-3,67,blue);
}
void glass(int x,int y,int w,int h,int radius=13,bool bright=false){
    radius=std::max(1,std::min(radius,std::min(w,h)/2));
    const unsigned ice=bright?0x96dcff:0x77b7ee;
    for(int j=0;j<h;j++){
        const double t=(j+.5)/h,k=1.-t;
        unsigned color=blend(bright?0x1b5493:0x193f67,bright?0x092445:0x061425,
                             unsigned(255*(1.-k*k*k)));
        const int nearest=std::min(j,h-1-j);
        const int r=nearest<radius?radius:1;
        const unsigned edge=unsigned((bright?157:111)*(1.-.70*ease(t)));
        screen.span(x+r,x+w-r,y+j,color,231);
        if(nearest==0){
            screen.span(x+r,x+w-r,y+j,ice,edge);
            if(!j)for(int i=r;i<w-r;i++){
                double s=1.-fabs(i-.26*w)/(.44*w);
                screen.pixel(x+i,y,white,unsigned(80*ease(s)));
            }
        }
        // Analytic coverage of the curved part of the 1px rim. Keep alpha
        // intact where the renderer will composite a GLES map underneath.
        for(int i=0;i<r;i++){
            double u=radius-i-.5,v=std::max(0.,radius-nearest-.5);
            double d=radius+.5-sqrt(u*u+v*v);
            if(d<=0)continue;
            const unsigned a=unsigned(231*std::min(1.,d));
            const unsigned b=unsigned(edge*limit(1.-fabs(d-1.),0.,1.));
            for(int X:{x+i,x+w-i-1}){
                screen.pixel(X,y+j,color,a);
                if(b)screen.pixel(X,y+j,ice,b);
            }
        }
    }
}
void rule(int y){
    rect(908,y,431,1,0x2b435c);
}
void value(int x,int y,int font,unsigned color,double n,int dp,const char* suffix=""){
    if(std::isfinite(n))text(x,y,font,color,"%.*f%s",dp,n,suffix);
    else text(x,y,font,dim,"--");
}
void stat(int y,const char* label,double number,int dp,const char* unit,unsigned c=white){
    text(910,y,2,dim,"%s",label);value(-1335,y,5,c,number,dp,unit);
}
void statusLine(int y,const char* label,const char* val,unsigned c=white){
    text(910,y,2,dim,"%s",label);fit(-1335,y,3,c,246,val);
}
void clockText(int right,int y,int font,int when){
    if(when<0)text(-right,y,font,dim,"--:--");
    else text(-right,y,font,white,"%02d:%02d",when/60%24,when%60);
}
void header(const State& t){
    text(102,49,5,white,"Wayline");
    int first=t.page==Options?3:t.page/3*3;
    for(int i=0;i<3;i++){
        int j=t.page==Options?(i==2?Options:Charge+i):first+i,x=385+i*237;
        bool on=t.page==j;
        icon(symbols[j],x-3,21,on?blue:dim);
        text(x+41,49,on?3:2,on?white:dim,"%s",titles[j]);
        if(on)activeTab(x-9,177);
    }
    if(t.demo){
        const Trip& trip=t.active();
        text(236,48,1,blue,"DEMO");
        if(trip.seconds>=trip.duration())text(-1277,48,2,dim,"Finished");
        else if(trip.paused)text(-1277,48,2,dim,"Paused");
        else text(-1277,48,2,dim,"%s  %dx",trip.scenario==Charging?"DC":trip.scenario==Winter?"Winter":"",t.rate);
    }else{
        if(t.sharing()&&t.shareMinutes()<=10)text(231,48,1,amber,"LINK %u min",t.shareMinutes());
        else text(231,48,1,blue,t.fromPhone()?"PHONE OBD":t.sharing()?"SHARING":"READ ONLY");
        if(std::isfinite(t.air())){
            icon(Sun,t.air()<=-10?1124:1151,20,white);text(-1276,48,2,white,"%.1f\177C",t.air());
        }
    }
    rect(1300,29,1,21,0x475b70);
    clockText(1393,49,3,t.clock());
}
void point(int x,int y,unsigned c=blue){
    screen.disc(x,y,12,0x081c35);screen.disc(x,y,9,c);screen.disc(x,y,4,white);
}
void curveLine(int x,int y,int u,int v,int floor,int reserve){
    // Colour by the charge at each point, including a single long offline
    // segment that crosses the reserve. Fade the fill across the threshold.
    for(int i=x;i<u;i++){
        double here=y+(v-y)*(i-x)/double(u-x);
        unsigned c=blend(blue,amber,unsigned(255*ease((here-reserve+6.)/12.)));
        for(int j=int(ceil(here));j<floor;++j)
            screen.pixel(i,j,c,unsigned(134*ease((floor-j)/(floor-here))));
    }
    auto colour=[&](int row){return row>reserve?amber:blue;};
    if(colour(y)==colour(v)){
        screen.stroke(x,y,u,v,3.6,colour(y));
    }else{
        double cross=x+(u-x)*(reserve-y)/double(v-y);
        screen.stroke(x,y,cross,reserve,3.6,colour(y));
        screen.stroke(cross,reserve,u,v,3.6,colour(v));
    }
}
void hint(const State& t){
    if(t.demo)return;
    if(!t.enabled())text(910,506,1,blue,t.granted()?"Options   /   Start diagnostics":"Settings   /   Phone battery");
    else if(!t.sample.any)text(910,506,1,amber,"%s",t.diagText());
}
