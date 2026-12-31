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
// Tabler Icons, MIT (see Tabler-LICENSE.txt in the app resources).
// Masks are sampled once while building the atlas, never scaled or loaded
// from disk in the drawing loop. All coordinates here are top left.
void mark(Mark shape,int x,int y,unsigned color=blue,bool large=false){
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
    mark(shape,905,116,blue,true);
    text(955,148,6,white,"%s",name);
}
void title(int sym,const char* name){title(symbol(sym),name);}
void metric(double number,const char* unit,int places=0,int font=11,unsigned color=white){
    int end=std::isfinite(number)?text(910,283,font,color,"%.*f",places,number):text(910,283,font,dim,"--");
    text(end+16,282,8,dim,"%s",unit);
}
void chargeRow(const char* label,double pct,bool warn=false){
    mark(Mark::Charge,905,327,blue,true);
    text(954,357,4,white,"%s",label);
    if(std::isfinite(pct))text(-1314,359,7,warn?amber:white,"%.0f%%",pct);
    else text(-1314,359,7,dim,"--");
    level(906,382,406,pct,warn);
}
void bottom(int sym,const char* label){
    mark(symbol(sym),909,429,0x83b6da);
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
    halo(x+w/2,67,w*3/4,26,0x2186ff,40);
    screen.stroke(x+1,67,x+w-2,67,3.0,blue);
    screen.span(x+3,x+w-3,67,blue);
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
        const unsigned tint=blend(bright?0x13375f:0x0c2643,bright?0x091b35:0x071629,unsigned(255*ease(v)));
        const unsigned alpha=bright?220:197;
        screen.span(x+begin,x+w-begin,y+row,tint,alpha);
        if(begin>0)for(int u:{begin-1,w-begin})
            screen.pixel(x+u,y+row,tint,unsigned(alpha*(begin-inset)));
        // Shallow diagonal softbox and a glint that dies before the ends.
        const int start=std::max(begin,int(w*.38)-row*2);
        if(start<w-begin)screen.span(x+start,x+w-begin,y+row,0x8bceff,unsigned((bright?9:5)*(1.-v)));
        if(edge<=1){
            const double energy=(!edge?1.:.24)*(row<h/2?1.:.24);
            for(int i=begin;i<w-begin;i++){
                const double u=(i+.5)/w;
                const double glint=.13+.87*ease(1.-fabs(u-.34)/.67);
                screen.pixel(x+i,y+row,0xc6f3ff,unsigned(energy*glint*(bright?105:61)));
            }
        }
    }
}
#include "optics.inc"
enum class Control {Press,Turn,Right,Left,Up,Down,Vertical,Across};
void glyph(Control key,int x,int y,unsigned c,bool badge=true){
    const int shape=markerFinish;
    const bool lit=c==blue||c==white||c==mint;
    const unsigned colour=lit?(shape==0?0x168bff:shape==1?0x27caff:0x2d99ff):dim;
    const int r=shape==1?15:shape==2?10:8;
    if(badge){
        optic::pane(x-15,y-15,31,31,r,shape==3?0x1384e0:colour,shape,lit?(shape==3?.79:.93):.5);
        c=lit?0xecfcff:dim;
    }
    auto lineAt=[&](double l,double a,double r,double b){
        screen.stroke(x+l,y+a,x+r,y+b,2.1,c);
        screen.disc(x+l,y+a,1.02,c);screen.disc(x+r,y+b,1.02,c);
    };
    auto arrow=[&](int dx,int dy,int at){
        lineAt(dx*at,dy*at,dx*(at-5)+dy*5,dy*(at-5)-dx*5);
        lineAt(dx*at,dy*at,dx*(at-5)-dy*5,dy*(at-5)+dx*5);
    };
    if(key==Control::Press||key==Control::Turn){
        const bool turn=key==Control::Turn;
        const double pi=3.14159265359;
        for(int i=0;i<36;i++){
            double a=pi*i/18.,b=a+pi/18.;
            if(turn&&fabs(sin((a+b)*.5))<.35)continue;
            screen.stroke(x+9*cos(a),y+9*sin(a),x+9*cos(b),y+9*sin(b),2,c);
        }
        if(turn){lineAt(6,-8,10,-3);lineAt(10,-3,11,-9);lineAt(-6,8,-10,3);lineAt(-10,3,-11,9);}
        else screen.disc(x,y,4.5,c);
        return;
    }
    bool across=key==Control::Across||key==Control::Right||key==Control::Left;
    int dx=across?(key==Control::Left?-1:1):0,dy=across?0:key==Control::Up?-1:1;
    lineAt(-dx*9,-dy*9,dx*9,dy*9);arrow(dx,dy,9);
    if(key==Control::Across||key==Control::Vertical)arrow(-dx,-dy,9);
}
int cue(int x,int y,Control key,const char* label,int font=1,unsigned color=white){
    glyph(key,x+11,y-(font==3?9:7),blue);
    return text(x+36,y,font,color,"%s",label);
}
void activeLine(int x,int y,int w,unsigned c=blue){
    halo(x+w/2,y,w*4/5,10,c==blue?0x168afa:c,98);
    screen.stroke(x,y,x+w,y,2.8,c);
    screen.disc(x,y,1.4,c);screen.disc(x+w,y,1.4,c);
}
void rule(int y){
    rect(908,y,431,1,0x2b435c);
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
    else mark(shape,x,y-offset,colour==amber?amber:0x83bde1);
    return fit(x+39,y,font,colour,std::max(0,space),label);
}
int rowLabel(Mark shape,int y,int font,unsigned colour,const char* fmt,...){
    char label[128];
    va_list args;va_start(args,fmt);vsnprintf(label,sizeof label,fmt,args);va_end(args);
    return legend(y,shape,label,393,font,colour);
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
void backCue(int x,int y,const char* label){
    screen.stroke(x+6,y-6,x,y,2.2,blue);
    screen.stroke(x,y,x+6,y+6,2.2,blue);
    text(x+16,y+6,12,blue,"%s",label);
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
        if(!small){icon(icons[i],x-21,19,on?blue:dim);x+=19;}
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
        text(left,59,12,blue,"Control guide");
        cue(small?180:260,46,Control::Up,"Top menu",small?1:2);
        cue(small?358:474,46,Control::Press,small?"Close":"Close guide",small?1:2);
        if(!small)text(710,46,1,dim,"Try a turn or a tilt");
    }else{
        if(t.inShortcuts()){
            // The left end of the strip is a portal into the full list.
            const bool next=t.quick==0;
            const unsigned color=next?blue:dim;
            int x=left+(small?2:4);
            if(next)halo(x+38,37,105,43,0x1476ff,84);
            glyph(Control::Turn,x+7,37,color,false);
            text(x+28,46,small?1:2,next?white:dim,"All pages");
            rect(small?144:180,21,1,32,0x2f4a68);
        }else{
            fit(left,34,small?3:5,white,small?136:161,page);
            const char* hint=t.page==Options&&(t.editing||t.resetArmed)?"Cancel":
                 t.page==Efficiency&&t.plot!=State::Contours?"Contours":"Back";
            if(t.directory)text(left,59,12,dim,t.minimiseFocus?"Press to leave":"BACK returns");
            else if(t.rootNotice>t.now)text(left,59,12,blue,"MENU for pages");
            else{
                bool actions=t.choices()&&!t.choosingAction();
                if(actions){
                    glyph(Control::Turn,left+9,52,blue,false);
                    text(left+25,59,12,blue,"Actions");
                }else if(t.canStepBack())backCue(left+2,53,hint);
                else text(left,59,12,blue,"MENU");
                int x=left+width(actions?"Actions":hint,12)+(small?28:34)+(actions?7:0);
                if(x+46<(small?172:192)){
                    for(int i:{-1,1})screen.stroke(x,50,x+i*6,56,2.2,blue);
                    text(x+10,59,12,blue,"Tabs");
                }
            }
        }
        quickBar(t,small);
    }
    // Leave dedicated space for outside air and charge. Never make the
    // sharing indicator, an active demo or a phone source hide the temperature.
    const int clockEdge=end-(small?85:117),airEdge=clockEdge-(small?14:22);
    rect(clockEdge,25,1,24,0x365572);
    clockText(end-(small?13:31),46,small?1:3,t.clock());
    const double air=t.air(),level=t.shownLevel();
    const int smallFont=small?12:1;
    if(std::isfinite(air))text(-airEdge,46,smallFont,white,"%.1f\177C",air);
    else text(-airEdge,46,smallFont,dim,"--\177C");
    int batteryEdge=airEdge-(small?86:105),statusEdge=batteryEdge-(small?81:107);
    bool unverified=t.cdsOnly()&&!t.verifiedCDS;
    if(!small)icon(Cell,batteryEdge-95,18,t.charging()?mint:unverified?amber:blue);
    if(std::isfinite(level)){
        text(-batteryEdge,46,smallFont,unverified?amber:t.charging()?mint:white,
             unverified?"%.0f%%*":"%.0f%%",level);
    }else text(-batteryEdge,46,smallFont,dim,"--%%");
    if(t.demo)text(-statusEdge,46,12,blue,small?"DEMO":t.active().paused?"DEMO   II":"DEMO");
    else if(t.sharing())text(-statusEdge,46,12,mint,"EV LINK");
    else if(t.fromPhone())text(-statusEdge,46,12,blue,small?"OBD":"Phone OBD");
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
        rect(0,y,edge,1,blend(0x102c49,0x041121,unsigned(255*ease((y-y0)/60.))));
    if(!t.inShortcuts())return;
    rect(0,y0,edge,1,0x2a5376);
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
    if(!t.enabled())text(910,506,1,dim,t.page==Plan?"Choose a route in Places":"OPTION   /   Car readings");
    else if(!t.sample.any)text(910,506,1,amber,"%s",t.diagText());
}
