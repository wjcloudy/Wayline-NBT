constexpr int W=1440,H=540;
#include "palette.inc"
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

unsigned chargeColour(double level){
    if(!std::isfinite(level))return dim;
    // Classify the number the driver can actually see.
    int n=int(lround(level));
    return n<=10?0xff5151:n<=30?0xff8a37:white;
}
void batteryMark(int x,int y,unsigned color,bool small=false){
    const double k=small?.80:1.;
    auto stroke=[&](double a,double b,double u,double v,double w=2.){
        screen.stroke(x+a*k,y+b*k,x+u*k,y+v*k,w*k,color);
        screen.disc(x+a*k,y+b*k,w*k*.5,color);screen.disc(x+u*k,y+v*k,w*k*.5,color);
    };
    for(int d:{-1,1}){
        stroke(-13,9*d,10,9*d);stroke(-14*d-1.5,-6.7,-14*d-1.5,6.7);
        stroke(-15.5,6.7*d,-13,9*d);stroke(12.5,6.7*d,10,9*d);
    }
    stroke(15.5,-2.5,15.5,2.5,2.25);
    // The bolt is symmetric about the body, excluding the terminal.
    stroke(.2,-5,-4.6,.55);stroke(-4.6,.55,1.6,-.55);stroke(1.6,-.55,-3.2,5);
}
void icon(int i,int x,int y,unsigned color=accent){
    if(i==Cell){batteryMark(x+18,y+18,color);return;}
    if(i==Music){
        // Hollow noteheads match the weight and negative space of the line icons.
        for(int k=0;k<2;k++){
            const double cx=x+9.4+k*16,cy=y+26-k*3.6;
            screen.stroke(cx+4.4,cy,cx+4.4,cy-16.9,2.05,color);
            for(int j=-5;j<=5;j++)for(int i=-6;i<=6;i++){
                const double d=hypot(i*.865,j+.18*i);
                const double alpha=std::min(1.,1.5-fabs(d-3.7));
                if(alpha>0)screen.pixel(int(lround(cx))+i,int(lround(cy))+j,color,unsigned(alpha*255));
            }
        }
        screen.stroke(x+13,y+9,x+30.6,y+5.1,2.2,color);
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
        unsigned c=i>=len?skin(0x284461):warn?amber:blend(skin(0x156dff),skin(0x8fe6ff),255*i/std::max(1,len));
        int inset=i==0 || i==w-1?3:i<2 || i>=w-2?1:0;
        rect(x+i,y+inset,1,9-2*inset,c);
    }
}
// Tabler Icons, MIT (see Tabler-LICENSE.txt in the app resources).
// Masks are sampled once while building the atlas, never scaled or loaded
// from disk in the drawing loop. All coordinates here are top left.
void mark(Mark shape,int x,int y,unsigned color=accent,bool large=false){
    const unsigned char* mask=data+mark_offset+int(shape)*(28*28+36*36)+(large?28*28:0);
    const int side=large?36:28;
    for(int j=0;j<side;j++)for(int i=0;i<side;i++){
        unsigned a=mask[j*side+i];
        if(a)screen.pixel(x+i,y+j,color,a);
    }
}
Mark symbol(int old){
    static const Mark list[]={Mark::Car,Mark::Menu,Mark::Navigation,Mark::Charge,Mark::Plug,Mark::Range,
        Mark::Settings,Mark::Time,Mark::Location,Mark::Heat,Mark::Arrival,Mark::Chart,Mark::Power,Mark::Outside,Mark::Media};
    return old>=0&&old<=Music?list[old]:Mark::Info;
}
void title(Mark shape,const char* name){
    mark(shape,905,116,accent,true);
    text(955,148,6,white,"%s",name);
}
void title(int sym,const char* name){title(symbol(sym),name);}
void metric(double number,const char* unit,int places=0,int font=11,unsigned color=white){
    int end=std::isfinite(number)?text(910,283,font,color,"%.*f",places,number):text(910,283,font,dim,"--");
    text(end+16,282,8,dim,"%s",unit);
}
void chargeRow(const char* label,double pct,bool warn=false){
    mark(Mark::Charge,905,327,accent,true);
    text(954,357,4,white,"%s",label);
    if(std::isfinite(pct))text(-1314,359,7,warn?amber:white,"%d%%",int(lround(pct)));
    else text(-1314,359,7,dim,"--");
    level(906,382,406,pct,warn);
}
void bottom(int sym,const char* label){
    mark(symbol(sym),909,429,skin(0x83b6da));
    text(948,452,2,dim,"%s",label);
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
    // Extend the unbranded portion of each header scanline over the old mark.
    // The launcher still uses its own icon.
    for(int y=0;y<70;y++)screen.span(0,104,y,pixels[y][104]);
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
    halo(x+w/2,67,w*3/4,26,skin(0x2186ff),40);
    screen.stroke(x+1,67,x+w-2,67,3.0,accent);
    screen.span(x+3,x+w-3,67,accent);
}
// Quiet surfaces carry information. Focus uses a lateral pool of colour and
// a narrow reflected rail. There is no bevel around every row or control.
void glass(int x,int y,int w,int h,int radius=14,bool bright=false){
    if(w<2||h<2)return;
    const int r=std::max(1,std::min(std::max(10,radius),std::min(w,h)/2));
    for(int row=0;row<h;row++){
        const double v=(row+.5)/h;
        const int edge=std::min(row,h-1-row);
        const double b=std::max(0.,r-edge-.5),inset=r-sqrt(r*r-b*b);
        const int begin=int(ceil(inset));
        const unsigned tint=blend(bright?skin(0x13375f):skin(0x0c2643),bright?skin(0x091b35):skin(0x071629),unsigned(255*ease(v)));
        const unsigned alpha=bright?220:197;
        screen.span(x+begin,x+w-begin,y+row,tint,alpha);
        if(begin>0)for(int u:{begin-1,w-begin})
            screen.pixel(x+u,y+row,tint,unsigned(alpha*(begin-inset)));
        // Shallow diagonal softbox and a glint that dies before the ends.
        const int start=std::max(begin,int(w*.38)-row*2);
        if(start<w-begin)screen.span(x+start,x+w-begin,y+row,skin(0x8bceff),unsigned((bright?9:5)*(1.-v)));
        if(edge<=1){
            const double energy=(!edge?1.:.24)*(row<h/2?1.:.24);
            for(int i=begin;i<w-begin;i++){
                const double u=(i+.5)/w;
                const double glint=.13+.87*ease(1.-fabs(u-.34)/.67);
                screen.pixel(x+i,y+row,skin(0xc6f3ff),unsigned(energy*glint*(bright?105:61)));
            }
        }
    }
}
#include "optics.inc"
enum class Control {Press,Turn,Right,Left,Up,Down,Vertical,Across};
// The history axis is a value sign, never a controller prompt.
void polarity(bool up,int x,int y,unsigned colour){
    const int s=up?-1:1;
    auto stroke=[&](int u,int v){
        screen.stroke(x,y+s*9,x+u,y+v,2.45,colour);
        screen.disc(x+u,y+v,1.225,colour);
    };
    stroke(0,-s*9);
    stroke(-6,s*3);
    stroke(6,s*3);
    screen.disc(x,y+s*9,1.225,colour);
}
// Both treatments share the same silhouette, envelope and jog direction.
// Frost uses a filled lens for contrast over a map. Clear ring makes the
// two opposing turn arrows the rim, leaving space around the arrowheads.
bool clearCues=false;
void glyph(Control key,int x,int y,unsigned colour,bool full=true){
    const double radius=full?16.5:11.55;
    const unsigned ink=clearCues?(palette::warm?0xff813f:optic::mix(colour,0xbcf6ff,.30)):
                        palette::warm?0x250a04:0x031e3a;
    const int bound=int(radius+1.);
    if(!clearCues||key!=Control::Turn)for(int v=-bound;v<=bound;v++)for(int u=-bound;u<=bound;u++){
        const double r=sqrt(double(u*u+v*v));
        if(r>=radius+.5)continue;
        if(clearCues){
            const double w=full?2.65:2.05;
            double alpha=optic::sat(w*.5+.5-fabs(r-radius+w*.5));
            if(alpha>0)screen.pixel(x+u,y+v,ink,unsigned(255*alpha));
            continue;
        }
        const double l=-(v+.19*u)/radius;
        // Give the control surface its own copper finish. Keep yellow for warnings.
        unsigned tone=palette::warm?optic::mix(0xff591b,0xff9346,.54+.51*l):
                      optic::mix(optic::mix(0x5ecbff,0xdeffff,.54+.51*l),colour,.50);
        tone=optic::mix(tone,palette::warm?0xffaa6b:0xf3ffff,r-radius+1.9);
        screen.pixel(x+u,y+v,tone,unsigned(255*optic::sat(radius+.5-r)));
    }
    if(key==Control::Press){screen.disc(x,y,radius*(clearCues?.37:.40),ink);return;}
    auto lineTo=[&](double a,double b,double c,double d,double w){
        screen.stroke(x+a,y+b,x+c,y+d,w,ink);
        screen.disc(x+a,y+b,w*.5,ink);
        screen.disc(x+c,y+d,w*.5,ink);
    };
    if(key==Control::Turn){
        const double r=radius*(clearCues?.84:.58);
        const double weight=clearCues?(full?3.25:2.45):(full?2.65:1.94);
        for(int v=-bound;v<=bound;v++)for(int u=-bound;u<=bound;u++){
            const double d=sqrt(double(u*u+v*v));
            const double alpha=optic::sat(weight*.5+.5-fabs(d-r))*optic::sat(fabs(v)-r*.28+.5);
            if(alpha>0)screen.pixel(x+u,y+v,ink,unsigned(alpha*255));
        }
        for(int sign:{-1,1}){
            const double s=r*sign;
            lineTo(.95*s,-.29*s,.37*s,-.47*s,weight);
            lineTo(.95*s,-.29*s,1.14*s,-.86*s,weight);
        }
        return;
    }
    const bool hor=key==Control::Across||key==Control::Left||key==Control::Right;
    const int dx=hor?(key==Control::Left?-1:1):0,dy=hor?0:key==Control::Up?-1:1;
    const double span=radius*.50,w=full?3.25:2.45;
    lineTo(-dx*span,-dy*span,dx*span,dy*span,w);
    auto head=[&](int u,int v){
        const double tip=.53*radius,wing=.44*radius,tail=tip-wing;
        for(int side:{-1,1})
            lineTo(tip*u,tip*v,u*tail+v*side*wing,v*tail-u*side*wing,w);
    };
    head(dx,dy);
    if(key==Control::Across||key==Control::Vertical)head(-dx,-dy);
}
int cue(int x,int y,Control key,const char* label,int font=1,unsigned color=white){
    glyph(key,x+13,y-(font>=2&&font<=4?9:7),skin(0x87e4ff));
    return text(x+38,y,font,color,"%s",label);
}
void activeLine(int x,int y,int w,unsigned c=accent){
    halo(x+w/2,y,w*4/5,10,c==accent?skin(0x168afa):c,98);
    screen.stroke(x,y,x+w,y,2.8,c);
    screen.disc(x,y,1.4,c);screen.disc(x+w,y,1.4,c);
}
void rule(int y){
    rect(908,y,431,1,skin(0x2b435c));
}
void value(int x,int y,int font,unsigned color,double n,int dp,const char* suffix=""){
    if(std::isfinite(n))text(x,y,font,color,"%.*f%s",dp,n,suffix);
    else text(x,y,font,dim,"--");
}
// Give the actual measurement priority, including a sign and unit. Labels
// and values share a single icon column on both the wide and split display.
int legend(int y,Mark shape,const char* label,int space=390,int font=2,unsigned colour=dim,int x=909){
    if(font!=12&&font>1&&width(label,font)>space)font=font>4?3:1;
    if(font!=12&&font>1&&width(label,font)>space)font=1;
    const int offset=font==1||font==12?21:font>4?25:23;
    if(shape==Mark::Knob)glyph(Control::Turn,x+14,y-offset+14,dim,false);
    else mark(shape,x,y-offset,colour==amber?amber:skin(0x83bde1));
    return fit(x+39,y,font,colour,std::max(0,space),label);
}
int rowLabel(Mark shape,int y,int font,unsigned colour,const char* fmt,...){
    char label[128];
    va_list args;va_start(args,fmt);vsnprintf(label,sizeof label,fmt,args);va_end(args);
    return legend(y,shape,label,393,font,colour);
}
// Line weight and colour match the native reading icons. The arrow indicates
// climbing or descending, while the number gives the actual estimated angle.
void slopeMark(int x,int y,double slope,double size){
    const double rise=slope==0?0.:slope>0?.48:-.48;
    const double dx=size/sqrt(1+rise*rise),dy=-dx*rise;
    const double a=x-.5*dx,b=y-.5*dy,u=x+.5*dx,v=y+.5*dy;
    screen.stroke(x-size*.54,y+size*.41,x+size*.54,y+size*.41,size*.055,skin(0x5990b7));
    screen.stroke(a,b,u,v,size*.085,accent);
    for(int sign:{-1,1})
        screen.stroke(u,v,u-dx*.28-sign*dy*.23,v-dy*.28+sign*dx*.23,size*.085,accent);
}
void slopeValues(const atlas::Incline& incline,int right,int y,int font){
    double percent=incline.slope*100.;
    char angle[24],grade[24];
    snprintf(angle,sizeof angle,percent?"%+.1f\177":"0.0\177",incline.degrees());
    snprintf(grade,sizeof grade,percent?"%+.1f%%":"0.0%%",percent);
    text(-right,y,2,dim,"%s",grade);
    text(-(right-94),y,font,white,"%s",angle);
}
void stat(int y,Mark shape,const char* label,double number,int dp,const char* unit,unsigned c=white){
    char s[56];
    if(std::isfinite(number))snprintf(s,sizeof s,"%.*f%s",dp,number,unit);
    else snprintf(s,sizeof s,"--");
    int font=5;
    if(width(s,font)+width(label,2)>372)font=3;
    legend(y,shape,label,372-width(s,font));
    text(-1335,y,font,std::isfinite(number)?c:dim,"%s",s);
}
void statusLine(int y,Mark shape,const char* label,const char* val,unsigned c=white){
    int font=width(label,2)+width(val,3)>370?1:2;
    int end=legend(y,shape,label,std::min(205,width(label,font)),font);
    fit(-1335,y,3,c,1320-end,val);
}
void clockText(int right,int y,int font,int when){
    if(when<0)text(-right,y,font,dim,"--:--");
    else text(-right,y,font,white,"%02d:%02d",when/60%24,when%60);
}
constexpr int CW=960;
Motion motion;
int headerCue(Control control,int x,const char* label){
    glyph(control,x+10,53,skin(0x89e9ff),false);
    return text(x+26,59,12,accent,"%s",label);
}
// Top destinations stay in the same order across both sizes. The main
// title always names the actual page, even inside a secondary screen.
void quickBar(const State& t,bool small){
    static const char* const labels[]={"Car","Drive","Map","Energy","Music","Setup"};
    static const int icons[]={CarIcon,Graph,Nav,Cell,Music,Sliders};
    const int first=small?196:254,gap=t.musicShown()?(small?79:131):(small?98:163);
    const bool focus=t.inShortcuts();
    const int active=t.quickIndex(t.highlighted());
    const int pos=first+int(lround(motion.group.value(t.now)*gap));
    if(focus)focusBand(pos-gap/2+2,9,gap-3,54);
    for(int slot=0;slot<t.quickCount();slot++){
        int i=t.tabNumber(slot);
        int cx=first+gap*slot;
        const bool on=slot==active;
        int font=small?12:2;
        int x=cx-width(labels[i],font)/2;
        if(!small){icon(icons[i],x-21,19,on?accent:dim);x+=19;}
        text(x,46,font,on?white:dim,"%s",labels[i]);
    }
    if(!focus){int size=small?68:108;activeTab(pos-size/2,size);}
}
void header(const State& t){
    const bool small=t.compact();
    const int end=small?CW:W,left=small?18:40;
    const char* page=t.directory?"All pages":t.carView.open?"3D view":
        t.page==Drive&&t.tripView?"Trip data":t.page==Charge&&t.chargeSummary?"Session":
        destinationName(t.destinationIndex());

    if(t.controlsVisible){
        text(left,34,small?3:5,white,"Controls");
        text(left,59,12,accent,"Control guide");
        cue(small?180:260,46,Control::Up,"Top menu",small?1:2);
        cue(small?358:474,46,Control::Press,small?"Close":"Close guide",small?1:2);
        if(!small)text(710,46,1,dim,"Try a turn or a tilt");
    }else{
        if(t.inShortcuts()){
            // The left end of the strip is a portal into the full list.
            const bool next=t.quick==0;
            const unsigned color=next?accent:dim;
            int x=left+(small?2:4);
            if(next)halo(x+38,37,105,43,skin(0x1476ff),84);
            glyph(Control::Turn,x+9,37,color);
            text(x+34,46,small?1:2,next?white:dim,"All pages");
            rect(small?144:180,21,1,32,skin(0x2f4a68));
        }else{
            fit(left,34,small?3:5,white,small?136:161,page);
            const char* hint=t.page==Options&&(t.editing||t.resetArmed)?"Cancel":
                 t.page==Efficiency&&t.plot!=State::Contours?"Contours":"Back";
            if(t.directory&&t.minimiseFocus)text(left,59,12,dim,"Press to leave");
            else if(t.rootNotice>t.now)text(left,59,12,accent,"MENU for pages");
            else{
                const bool actions=t.choices()&&!t.choosingAction();
                // Reserve the Up cue first. Never omit Menu when the previous
                // page name or edit action is long on the 960 px surface.
                const int gap=small?9:13;
                const int maxX=(small?174:211)-26-width("Menu",12);
                if(left+26+width(hint,12)+gap>maxX)hint="Back";
                const int next=actions?headerCue(Control::Turn,left,small?"Select":"Actions"):
                    t.canStepBack()?headerCue(Control::Left,left,hint):left-gap;
                headerCue(Control::Up,std::min(next+gap,maxX),"Menu");
            }
        }
        quickBar(t,small);
    }
    // Leave dedicated space for outside air and charge. Never make the
    // sharing indicator, an active demo or a phone source hide the temperature.
    const int clockEdge=end-(small?85:117),airEdge=clockEdge-(small?14:22);
    rect(clockEdge,25,1,24,skin(0x365572));
    clockText(end-(small?13:31),46,small?1:3,t.clock());
    const double air=t.air(),level=t.shownLevel();
    const int smallFont=small?12:1;
    if(std::isfinite(air))text(-airEdge,46,smallFont,white,"%.1f\177C",air);
    else text(-airEdge,46,smallFont,dim,"--\177C");
    const int batteryEdge=airEdge-(small?78:99);
    const bool unverified=t.unverifiedDisplay();
    const unsigned batteryInk=chargeColour(level);
    char percent[12]="--%";
    if(std::isfinite(level))snprintf(percent,sizeof percent,unverified?"%d%%*":"%d%%",int(lround(level)));
    text(-batteryEdge,46,smallFont,batteryInk,"%s",percent);
    const int batteryCentre=batteryEdge-width(percent,smallFont)-(small?19:23);
    batteryMark(batteryCentre,38,batteryInk,small);
    const int statusEdge=batteryCentre-(small?25:33);
    if(t.demo)text(-statusEdge,46,12,accent,small?"DEMO":t.active().paused?"DEMO   II":"DEMO");
    else if(t.sharing())text(-statusEdge,46,12,mint,"EV LINK");
    else if(t.charging())icon(Plug,statusEdge-31,18,mint);
    else if(unverified)text(-statusEdge,46,12,amber,"BMW");
}
// Keep the live view underneath, including the GPU road plane. The strip
// temporarily owns the action prompts so there is only one set of controls.
void tabPrompts(const State& t){
    const double f=motion.topMenu.value(t.now);
    if(f<=0.)return;
    const bool small=t.compact();
    const int edge=small?CW:W;
    const int y0=H-int(lround((small?117:70)*f));
    for(int y=75;y<y0;y++){
        double feather=ease((y-y0+52.)/52.);
        screen.span(0,edge,y,0x010b18,unsigned(f*(73+166*feather)));
    }
    for(int y=y0;y<H;y++)
        rect(0,y,edge,1,blend(skin(0x102c49),skin(0x041121),unsigned(255*ease((y-y0)/60.))));
    if(!t.inShortcuts())return;
    rect(0,y0,edge,1,skin(0x2a5376));
    const int y=y0+(small?68:44);
    char open[48]={};
    snprintf(open,sizeof open,"Open %s",destinationName(t.highlighted()));
    cue(small?88:348,y,Control::Turn,"Choose tab",2);
    cue(small?323:598,y,Control::Press,open,2);
    cue(small?613:907,y,Control::Down,"Return",2);
    const int x=small?753:1059;
    if(y+9<H){
        optic::key(x,y-24,72,33);
        centre(x+36,y,12,white,"BACK");
    }
    if(!small&&!t.directory&&(t.page==Journey||t.page==Overview||t.page==Chargers||
            (t.page==Places&&t.remote.mode==Controls::Preview)))
        text(24,y,0,dim,"~ OpenStreetMap contributors");
}
void point(int x,int y,unsigned c=accent){
    screen.disc(x,y,12,skin(0x081c35));screen.disc(x,y,9,c);screen.disc(x,y,4,white);
}
void curveLine(int x,int y,int u,int v,int floor,int reserve){
    // Colour by the charge at each point, including a single long offline
    // segment that crosses the reserve. Fade the fill across the threshold.
    for(int i=x;i<u;i++){
        double here=y+(v-y)*(i-x)/double(u-x);
        unsigned c=blend(accent,amber,unsigned(255*ease((here-reserve+6.)/12.)));
        for(int j=int(ceil(here));j<floor;++j)
            screen.pixel(i,j,c,unsigned(134*ease((floor-j)/(floor-here))));
    }
    auto colour=[&](int row){return row>reserve?amber:accent;};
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
    if(!t.enabled())text(910,506,1,dim,t.page==Plan?"Choose a route in Places":"OPTION   /   Car readings");
    else if(!t.sample.any)text(910,506,1,amber,"%s",t.diagText());
}
