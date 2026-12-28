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
void glass(int x,int y,int w,int h,int radius=13,bool bright=false){
    unsigned edge=bright?0x72c9ff:0x426a91;
    for(int j=0;j<h;j++){
        int k=std::max(0,radius-std::min(j,h-1-j));
        int inset=int(lround(radius-sqrt(radius*radius-k*k)));
        unsigned c=blend(bright?0x174b88:0x173654,bright?0x072345:0x061222,
                         unsigned(255*std::min(1.,2.*j/h)));
        screen.span(x+inset,x+w-inset,y+j,c,224);
        if(j==0||j==h-1)screen.span(x+inset,x+w-inset,y+j,edge,j?90:216);
        else{
            screen.pixel(x+inset,y+j,edge,130);screen.pixel(x+w-inset-1,y+j,edge,110);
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
        if(on)rect(x-9,66,177,3,blue);
    }
    if(t.demo){
        const Trip& trip=t.active();
        text(236,48,1,blue,"DEMO");
        if(trip.seconds>=trip.duration())text(-1277,48,2,dim,"Finished");
        else if(trip.paused)text(-1277,48,2,dim,"Paused");
        else text(-1277,48,2,dim,"%s  %dx",trip.scenario==Charging?"DC":trip.scenario==Winter?"Winter":"",t.rate);
    }else{
        text(231,48,1,blue,t.fromPhone()?"PHONE OBD":"READ ONLY");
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
void curveLine(int x,int y,int u,int v,int floor,unsigned c){
    for(int i=x;i<u;i++){
        int a=y+(v-y)*(i-x)/(u-x);
        for(int j=a;j<floor;++j)screen.pixel(i,j,c,unsigned(134*(floor-j)/(floor-a)));
    }
    screen.stroke(x,y,u,v,3.6,c);
}
void hint(const State& t){
    if(t.demo)return;
    if(!t.enabled())text(910,506,1,blue,t.granted()?"Options   /   Start diagnostics":"Settings   /   Phone battery");
    else if(!t.sample.any)text(910,506,1,amber,"%s",t.diagText());
}
