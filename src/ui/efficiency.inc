// Efficiency is distance divided by net pack energy, never the arithmetic
// mean of individual mi/kWh values. All charts inspect the same ambient and speed bins.
namespace learned {
const char* labels[]={"<-6","-6 to -5","-4 to -3","-2 to -1","0-1","2-3","4-5","6-7","8-9","10-11",
   "12-13","14-15","16-17","18-19","20-21","22-23","24-25","26-27","28-29","30-31","32-33","34+"};
const char* names[]={"Bars","Contours","3D surface","Curves","Training","Cells"};
constexpr int rows=FineGrid::Temps,cols=FineGrid::Speeds,ref=FineGrid::Reference;
static_assert(sizeof labels/sizeof *labels==rows,"air labels");
struct Field {
    const FineGrid& c;
    int temp,speed,currentTemp,currentSpeed,filled=0,observed=0;
    double e[rows][cols],minimum=8,maximum=0;
    unsigned colours[257];
    Field(const State& t):c(t.climate.fine),temp(t.graphTemp()),speed(t.graphSpeed()),
        currentTemp(FineGrid::temp(t.air())),currentSpeed(FineGrid::band(t.kph()/1.609344)){
        for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
            if(c.bins[i][j].miles>0.)++observed;
            double v=e[i][j]=c.bins[i][j].efficiency();
            if(std::isfinite(v)){
                minimum=std::min(minimum,v);maximum=std::max(maximum,v);++filled;
            }
        }
        // The legend is shared by the surface and its overhead projection.
        // Keep a broad range when the first samples are almost identical.
        minimum=std::min(2.,floor(minimum*2.)*.5);
        maximum=std::max(4.5,ceil(maximum*2.)*.5);
        const unsigned stops[]={0x1364d6,0x1592fe,0x26ceff,0x12e5d1,0x6efaad};
        for(int k=0;k<256;++k)colours[k]=blend(stops[k/64],stops[k/64+1],4*(k%64));
        colours[256]=stops[4];
    }
    unsigned colour(double v)const{
        return colours[int(limit(256*(v-minimum)/(maximum-minimum),0.,256.))];
    }
    // Only shade a patch surrounded by four observed values. The small
    // dot in each cell is the actual observation. Never span unknown cells.
    bool patch(int i,int j)const{
        return std::isfinite(e[i][j])&&std::isfinite(e[i+1][j])&&
               std::isfinite(e[i][j+1])&&std::isfinite(e[i+1][j+1]);
    }
    // Shape-preserving Hermite interpolation for display only. A flat or
    // reversing interval has zero tangent. Use linear endpoint slopes at
    // missing neighbours. No extrapolation or fictitious peaks.
    static double slope(double a,double b){
        if(!std::isfinite(a))return b;
        return a*b>0?2*a*b/(a+b):0;
    }
    static double smooth(double a,double b,double c,double d,double x){
        double v=c-b,p=slope(b-a,v),q=slope(d-c,v);
        return b+x*(p+x*(3*v-2*p-q+x*(p+q-2*v)));
    }
    double lineAt(int i,int j,double u)const{
        if(i<0||i>=rows||!std::isfinite(e[i][j])||!std::isfinite(e[i][j+1]))return NAN;
        return smooth(j?e[i][j-1]:NAN,e[i][j],e[i][j+1],j+2<cols?e[i][j+2]:NAN,u);
    }
    double interpolate(int i,int j,double u,double v)const{
        return smooth(lineAt(i-1,j,u),lineAt(i,j,u),lineAt(i+1,j,u),lineAt(i+2,j,u),v);
    }
    void legend()const{
        text(54,167,1,dim,"Outside   \177C");
        text(363,167,1,white,"mi/kWh");
        text(-508,167,1,dim,"%.1f",minimum);
        for(int i=0;i<210;i++){
            unsigned tone=colours[i*256/209];
            rect(521+i,156,1,8,tone);
            screen.pixel(521+i,156,white,102);
        }
        text(743,167,1,dim,"%.1f",maximum);
    }
    bool live()const{return currentTemp>=0&&currentSpeed>=0;}
    bool following()const{return currentTemp==temp&&currentSpeed==speed;}
    void speedLabel(int x,int y,int s)const{
        const bool on=speed==s;
        char name[8];snprintf(name,sizeof name,"%d",FineGrid::mph(s));
        centre(x,y,12,on?white:dim,name);
        if(on)activeLine(x-12,y+10,24,white);
    }
    void node(double x,double y,int i,int j)const{
        bool has=std::isfinite(e[i][j]);
        halo(int(x),int(y),21,21,blue,139);
        screen.disc(x,y,9,0x051b32);
        screen.disc(x,y,7.7,white);
        screen.disc(x,y,5.6,0x031326);
        if(has)screen.disc(x,y,3.,colour(e[i][j]));
    }
};
// Mint always means the measured speed and outside temperature. A hollow
// white ring is the independently inspected sample, including an empty one.
void reticle(double x,double y){
    halo(int(x),int(y),31,26,0x00e7b0,164);
    for(int i:{-1,1}){
        screen.stroke(x+i*6,y,x+i*15,y,4.2,0x02172b,225);
        screen.stroke(x,y+i*6,x,y+i*15,4.2,0x02172b,225);
        screen.stroke(x+i*6,y,x+i*15,y,2.1,mint);
        screen.stroke(x,y+i*6,x,y+i*15,2.1,mint);
    }
    screen.disc(x,y,9.4,0x041124);screen.disc(x,y,7.8,0x63ffe1);
    screen.disc(x,y,5.3,0x041522);screen.disc(x,y,2.8,white);
}
void beam(double x,double y,double u,double v){
    screen.stroke(x,y,u,v,5.1,0x021528,205);
    screen.stroke(x,y,u,v,2.45,0x67ffde,248);
}

// A light-catching bevel over a translucent, tinted core. The grid remains
// visible through the foot. Measurements use the same baseline and cap.
void column(int x,int base,int height,unsigned tone,bool focus){
    if(height<2)return;
    const int y=base-height,half=13;
    const double r=std::min(7,height/2);
    halo(x,y+5,25,26,tone,focus?135:48);
    if(focus)halo(x,y+height/2,50,height*2/3,tone,40);
    for(int j=0;j<height;++j){
        double v=(j+.5)/height,d=std::max(0.,r-j-.5);
        double left=half-r+sqrt(r*r-d*d);
        for(int i=-half;i<half;i++){
            double u=(i+half+.5)/(half*2),edge=left-fabs(i+.5);
            if(edge<-.5)continue;
            const double cover=limit(edge+.5,0.,1.);
            const double spec=ease(1.-fabs(u-.17+.14*v)/.16);
            unsigned body=blend(0x071f43,tone,unsigned(80+148*ease(1.-v)));
            double lip=(j<2?(j==0?.82:.3):.0)+.27*ease(1-(edge-.4)/2.);
            const double gloss=.20*spec+.16*ease(1-v*3)+.16*ease((u-.81)*6);
            unsigned colour=blend(body,0xe9ffff,unsigned(255*limit(lip+gloss,0.,1.)));
            double alpha=(.40+.55*ease(1.-v)+.21*spec+.33*lip)*cover;
            screen.pixel(x+i,y+j,colour,unsigned(255*std::min(1.,alpha)));
        }
    }
    screen.stroke(x-half+6,y+1,x+half-6,y+1,1.4,white,215);
}
void bars(const Field& f,uint64_t now){
    text(55,169,1,white,"mi/kWh");
    text(171,169,1,dim,"Outside");
    text(256,169,1,blue,"%s\177C",labels[f.temp]);
    text(416,169,1,dim,"Sampled mi");
    text(-561,169,12,dim,"5");
    for(int i=0;i<157;i++)rect(572+i,157,1,9,trainedColour(5+195.*i/156));
    text(740,169,12,dim,"200+");
    constexpr int x=129,dx=36,base=410;
    const int peak=int(ceil(f.maximum));
    const double scale=190./peak;
    for(int i=0;i<=peak;i++){
        int y=base-int(lround(scale*i));
        rect(110,y,686,1,i?0x213b56:0x48647e);
        text(-90,y+6,12,dim,"%d",i);
    }
    text(-92,451,12,dim,"mph");
    int selected=x+int(lround(dx*motion.speed.value(now)));
    halo(selected,406,47,65,0x178fff,97);
    for(int j=0;j<cols;j++){
        const double v=f.e[f.temp][j];
        const int cx=x+dx*j;
        const bool on=j==f.speed;
        const int h=int(lround(scale*motion.columns[j].value(now)));
        if(std::isfinite(v)){
            column(cx,base,h,trainedColour(f.c.bins[f.temp][j].miles),on);
            if(on){
                char label[24];snprintf(label,sizeof label,"%.2f",v);
                halo(cx,base-h-22,49,22,0x031328,221);
                centre(cx,base-h-14,3,white,label);
            }
        }else screen.stroke(cx-6,base-7,cx+6,base-7,2.,dim,127);
        f.speedLabel(cx,449,j);
    }
    if(f.live()){
        const int sx=x+dx*f.currentSpeed;
        screen.stroke(sx-5,421,sx,416,2.8,mint);
        screen.stroke(sx,416,sx+5,421,2.8,mint);
    }
}
// The colour field is static between samples. Cache the shaded patch,
// keeping the focus reticle and the live readings on a separate pass.
struct Sheet {
    enum {X=129,Y=425,DX=36,DY=11,Width=(cols-1)*DX+1,Height=(rows-1)*DY+1};
    double values[rows][cols];
    unsigned glass[Height][Width];
    bool ready;
    void render(const Field& f){
        if(ready&&!memcmp(values,f.e,sizeof values))return;
        ready=true;memcpy(values,f.e,sizeof values);
        // Central differences of the continuous field give the true
        // distance to an isoline, including the apex at a sampled peak.
        // Only three columns are needed to calculate the glass normals.
        float samples[3][Height];
        auto evaluate=[&](int x,float* col){
            int j=std::min(cols-2,x/DX);
            double u=(x-j*DX)/double(DX);
            double r[rows+2]={};r[0]=r[rows+1]=NAN;
            for(int i=0;i<rows;++i)r[i+1]=f.lineAt(i,j,u);
            for(int y=0;y<Height;y++){
                int i=std::min(rows-2,y/DY);
                col[y]=float(Field::smooth(r[i],r[i+1],r[i+2],r[i+3],(y-i*DY)/double(DY)));
            }
        };
        evaluate(0,samples[0]);evaluate(0,samples[1]);
        for(int x=0;x<Width;x++){
            const float *before=samples[x%3],*at=samples[(x+1)%3];
            float *after=samples[(x+2)%3];
            evaluate(std::min(int(Width)-1,x+1),after);
            for(int y=0;y<Height;y++){
                double v=at[y];
                glass[y][x]=0;
                if(!std::isfinite(v))continue;
                const double gx=(after[y]-before[y])*.5;
                const double gy=(at[std::min(y+1,int(Height)-1)]-at[std::max(y-1,0)])*.5;
                const double dx=std::isfinite(gx)?gx:0,dy=std::isfinite(gy)?gy:0;
                const double length=sqrt(dx*dx+dy*dy);
                const double gap=.25;
                const double d=length>.000015?(v-gap*floor(v/gap+.5))/length:100.;
                double distance=fabs(d);
                double rim=ease(1.-distance/1.42),edge=ease(1.-distance/4.7);
                double glow=ease(1.-distance/17.);
                double facing=length>0?limit(.63+(.28*dy-.29*dx)/length,.14,1.):.5;
                const unsigned tone=f.colour(v);
                const unsigned sky=blend(tone,0xd7faff,122);
                // Inky depth, a dark underside and a narrow top-facing lip.
                // The reflected light crosses the whole sheet, not each cell.
                double w=x-.53*y;
                double reflection=.49*ease(1.-fabs(w-39.)/102.)+
                                  .23*ease(1.-fabs(w-257.)/63.)+
                                  .36*ease(1.-fabs(w-434.)/110.);
                unsigned c=blend(0x01102a,tone,unsigned(100+37*reflection+23*y/Height));
                c=blend(c,0x02132a,unsigned(64*(d<0?glow:0)));
                c=blend(c,tone,unsigned(88*glow*(d<0?.34:1.)));
                c=blend(c,sky,unsigned(51*reflection+32*glow*facing+76*edge*facing));
                c=blend(c,0xe7fdff,unsigned((112+125*facing)*rim));
                // Alpha stored only in this private cache, not the map HUD.
                glass[y][x]=c|(unsigned(179+56*edge+17*reflection)<<24);
            }
        }
    }
    void paint(const Field& f){
        render(f);
        // Fade the limits smoothly into the scene. The outermost colour
        // stays within the width of its category. Never bridge data gaps.
        for(int y=-5;y<Height+6;++y){
            int row=std::max(0,std::min(int(Height)-1,y));
            double a=ease((y+6.)/15)*ease((Height+5.-y)/15.);
            for(int x=-17;x<Width+18;++x){
                int col=std::max(0,std::min(int(Width)-1,x));
                unsigned v=glass[row][col];
                if(!v)continue;
                double e=ease((x+18.)/28.)*ease((Width+17.-x)/28.);
                screen.pixel(X+x,Y-y,v&0xffffff,unsigned((v>>24)*a*e));
            }
        }
    }
};
// Axes share exact cell centres on both charts. Label alternate temperature
// ticks and show the full bounds of the selected cell in the detail panel.
void axes(const Field& f){
    for(int i=0;i<rows;i++){
        int y=Sheet::Y-Sheet::DY*i;
        bool major=i%2==0;
        if(major)text(-91,y+6,12,dim,i?"%d":"<%d",FineGrid::degrees(i?i:1));
        rect(102,y,11,1,major?0x9bc6e7:0x42668b);
        rect(112,y,684,1,major?0x203c56:0x162f4c);
    }
    for(int j=0;j<cols;j++){
        int x=Sheet::X+Sheet::DX*j;
        rect(x,189,1,241,0x233e5e);
        f.speedLabel(x,453,j);
    }
    text(-92,453,12,dim,"mph");
}
void gridCursors(const Field& f){
    const int x=Sheet::X,base=Sheet::Y,dx=Sheet::DX,dy=Sheet::DY;
    if(f.live()){
        int px=x+f.currentSpeed*dx,py=base-f.currentTemp*dy;
        beam(109,py,797,py);
        beam(px,185,px,432);
        reticle(px,py);
    }
    if(!f.following())f.node(x+dx*f.speed,base-dy*f.temp,f.temp,f.speed);
}
void contours(const Field& f){
    f.legend();axes(f);
    static Sheet layer{};
    layer.paint(f);
    for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
        int px=Sheet::X+j*Sheet::DX,py=Sheet::Y-i*Sheet::DY;
        if(std::isfinite(f.e[i][j])){
            unsigned tone=f.colour(f.e[i][j]);
            if(!i||!j||!f.patch(i-1,j-1)){
                halo(px,py,14,7,tone,144);
                screen.disc(px,py,2.3,tone);
            }
            screen.disc(px,py,1.35,white,159);
        }else screen.disc(px,py,1.35,0x537394);
    }
    gridCursors(f);
}
struct Corner {double x,y,e;};
void facet(Corner a,Corner b,Corner c,const Field& f,unsigned light){
    // Projected plane, scan-converted in horizontal spans. Clipping the
    // scan lines keeps even steep, very sparsely observed bins bounded.
    if(a.y>b.y)std::swap(a,b);
    if(b.y>c.y)std::swap(b,c);
    if(a.y>b.y)std::swap(a,b);
    if(c.y-a.y<.01)return;
    for(int y=int(ceil(a.y));y<c.y;++y){
        Corner l=y<b.y?a:b,r=y<b.y?b:c;
        if(r.y-l.y<.001)continue;
        double u=(y-a.y)/(c.y-a.y),v=(y-l.y)/(r.y-l.y);
        double x=a.x+u*(c.x-a.x),end=l.x+v*(r.x-l.x);
        double p=a.e+u*(c.e-a.e),q=l.e+v*(r.e-l.e);
        if(x>end){std::swap(x,end);std::swap(p,q);}
        if(end-x<.001)continue;
        double delta=(q-p)/(end-x);
        for(int i=int(ceil(x));i<end;++i){
            double e=p+delta*(i-x);
            unsigned shade=blend(f.colour(e),0x062446,light);
            // A translucent layer over the grid, with a broad studio
            // reflection crossing adjacent facets and a dark lower face.
            double glint=ease(1.-fabs(i-.53*y-104.)/117.);
            double lip=ease(1.-fabs(i-.38*y-464.)/82.);
            shade=blend(shade,0xdeffff,unsigned(62*glint+42*lip));
            screen.pixel(i,y,shade,unsigned(121+27*glint+12*lip));
        }
    }
}
void surface(const Field& f){
    f.legend();
    constexpr int x=121,base=425,dx=29;
    const double scale=122./(f.maximum-f.minimum);
    auto floorAt=[&](double i,double j){return Corner{x+j*dx+7.2*i,base-4.8*i-.77*j,f.minimum};};
    auto project=[&](double i,double j,double e){
        Corner v=floorAt(i,j);v.y-=scale*(e-f.minimum);v.e=e;return v;
    };
    auto point=[&](int i,int j){
        return std::isfinite(f.e[i][j])?project(i,j,f.e[i][j]):floorAt(i,j);
    };
    auto line3=[](Corner a,Corner b,unsigned col,unsigned alpha,double w){
        screen.stroke(a.x,a.y,b.x,b.y,w,col,alpha);
    };
    halo(430,346,391,118,0x1057bb,51);
    for(int j=0;j<cols;++j){
        line3(floorAt(0,j),floorAt(rows-1,j),0x739bc0,104,1.1);
        f.speedLabel(x+dx*j,453,j);
    }
    text(683,453,1,dim,"mph");
    for(int i=0;i<rows;++i){
        line3(floorAt(i,0),floorAt(i,cols-1),0x789cbe,81,1.);
        if(i%2)continue;
        int y=417-i*11;
        text(-83,y+6,12,dim,i?"%d":"<%d",FineGrid::degrees(i?i:1));
        Corner anchor=point(i,0);
        screen.stroke(92,y,anchor.x,anchor.y,1.,dim,60);
    }
    // Render far strips first. A 4 x 2 subdivision at this resolution
    // keeps edges smooth without tessellating unsupported observations.
    for(int i=rows-1;i>=0;--i){
        if(i<rows-1)for(int j=0;j<cols-1;++j)if(f.patch(i,j)){
            auto at=[&](int a,int b){
                double u=a*.25,v=b*.5;
                return project(i+v,j+u,f.interpolate(i,j,u,v));
            };
            for(int b=1;b>=0;--b)for(int a=0;a<4;++a){
                Corner p=at(a,b),q=at(a+1,b),r=at(a,b+1),s=at(a+1,b+1);
                unsigned light=unsigned(limit(24.-(p.y-r.y)*3-(p.y-q.y)*1.5,2.,76.));
                facet(p,q,s,f,light);facet(p,s,r,f,light);
            }
        }
        for(int j=0;j<cols;++j){
            double e=f.e[i][j];
            if(!std::isfinite(e))continue;
            Corner a=floorAt(i,j),b=project(i,j,e);
            if(!i||!j||j==cols-1||!std::isfinite(f.e[i-1][j]))
                line3(a,b,f.colour(e),100,1.);
            if(j&&std::isfinite(f.e[i][j-1])){
                Corner last=point(i,j-1);
                for(int k=1;k<=4;k++){
                    double u=k*.25;
                    auto next=project(i,j-1+u,f.lineAt(i,j-1,u));
                    bool selected=i==f.temp;
                    if(selected)line3(last,next,f.colour(e),85,5.);
                    line3(last,next,selected?white:0xbef4ff,selected?222:109,selected?1.7:1.);
                    last=next;
                }
            }
            if(i<rows-1&&std::isfinite(f.e[i+1][j]))line3(b,point(i+1,j),0xe4ffff,97,.92);
            screen.disc(b.x,b.y,1.15,white,145);
        }
    }
    // A mint cross follows the curved surface. An unobserved cell is
    // marked on the floor, never assigned a synthetic height.
    if(f.live()){
        const int i=f.currentTemp,j=f.currentSpeed;
        auto trace=[&](int a,int b,int c,int d){
            const bool first=std::isfinite(f.e[a][b]),last=std::isfinite(f.e[c][d]);
            if(first!=last)return;
            auto u=point(a,b),v=point(c,d);
            line3(u,v,0x041529,218,5.2);line3(u,v,0x65ffdc,251,2.5);
        };
        for(int k=1;k<cols;k++)trace(i,k-1,i,k);
        for(int k=1;k<rows;k++)trace(k-1,j,k,j);
        auto live=point(i,j);
        line3(floorAt(i,j),live,mint,194,1.8);
        reticle(live.x,live.y);
    }
    if(!f.following()){
        auto chosen=point(f.temp,f.speed);
        for(int y=int(floorAt(f.temp,f.speed).y);y>chosen.y+7;y-=7)
            screen.stroke(chosen.x,y,chosen.x,y-3,1.4,white,169);
        f.node(chosen.x,chosen.y,f.temp,f.speed);
    }
}
void curves(const Field& f,uint64_t now){
    constexpr int x=129,dx=36,base=409,top=205;
    auto y=[&](double a){return base-(a-f.minimum)*(base-top)/(f.maximum-f.minimum);};
    const bool baseSelected=f.temp==ref;
    // When the reference is selected, compare it with the most travelled
    // other temperature at this speed and label that choice in the legend.
    int other=ref;
    if(baseSelected){
        other=0;
        for(int i=1;i<rows;i++)
            if(i!=ref&&f.c.bins[i][f.speed].miles>f.c.bins[other][f.speed].miles)other=i;
    }
    text(54,168,1,dim,"mi/kWh");
    for(int s=0;s<2;s++){
        unsigned c=s?blue:mint;
        int left=s?541:318;
        if(!s)for(int i=0;i<40;i+=13)screen.stroke(left+i,161,left+7+i,161,3,c);
        else screen.stroke(left,161,left+43,161,3,c);
        text(left+55,168,1,white,"%s\177C",labels[s?f.temp:other]);
    }
    const double ticks=(f.maximum-f.minimum)>3?1.:.5;
    for(double v=f.minimum;v<=f.maximum;v+=ticks){
        text(-105,int(y(v))+6,12,dim,"%.1f",v);
        rect(121,int(y(v)),674,1,0x244561);
    }
    int selected=x+int(lround(dx*motion.speed.value(now)));
    for(int j=top;j<base;j+=8)screen.stroke(selected,j,selected,j+3,1.6,dim,157);
    for(int j=0;j<cols;++j)f.speedLabel(x+dx*j,452,j);
    text(-95,452,12,dim,"mph");
    for(int s=0;s<2;s++){
        int i=s?f.temp:other;
        for(int j=0;j<cols;++j){
            const double next=f.e[i][j];
            if(!std::isfinite(next))continue;
            double v=y(next),a=x+j*dx;
            if(j&&std::isfinite(f.e[i][j-1])){
                double p=y(f.e[i][j-1]);
                if(s){
                    for(int k=0;k<dx;k++){
                        int h=int(p+(v-p)*k/dx);
                        for(int r=h;r<base;r++)screen.pixel(int(a-dx+k),r,0x1999ff,unsigned(97*ease((base-r)/double(base-h))));
                    }
                    screen.stroke(a-dx,p,a,v,12,0x18baff,42);
                    screen.stroke(a-dx,p,a,v,3.5,blue);
                }else for(int k=0;k<dx;k+=15){
                    int end=std::min(dx,k+9);
                    screen.stroke(a-dx+k,p+(v-p)*k/dx,a-dx+end,p+(v-p)*end/dx,3,mint);
                }
            }
            screen.disc(a,v,6,0x03182d);
            screen.disc(a,v,4.3,s?blue:mint);
            if(s&&j==f.speed){
                char buf[15];snprintf(buf,sizeof buf,"%.2f",next);
                double otherY=std::isfinite(f.e[other][j])?y(f.e[other][j]):NAN;
                bool below=otherY<v&&v-otherY<48&&v<base-18;
                // Place the figure on the side of the solid curve facing
                // away from the dashed reference, with its own dark halo.
                int baseline=int(v)+(below?31:-15);
                if(otherY<v&&v-otherY<48&&!below)baseline=int(otherY)-14;
                halo(int(a),baseline-7,43,18,0x041327,204);
                centre(int(a),baseline,1,white,buf);
                f.node(a,v,i,j);
            }
        }
    }
    if(f.live()){
        const int a=x+dx*f.currentSpeed;
        const double v=f.e[f.currentTemp][f.currentSpeed];
        if(std::isfinite(v))reticle(a,y(v));else beam(a,base-4,a,base+8);
    }
}
void coverage(const Field& f){
    text(52,167,1,dim,"Outside   \177C");
    text(280,167,1,white,"Miles sampled");
    text(-493,167,12,dim,"0");
    for(int i=0;i<203;i++){
        rect(502+i,156,1,8,trainedColour(200.*i/202));
        screen.pixel(502+i,156,white,118);
    }
    text(717,167,12,dim,"200+");
    axes(f);
    // Individual glass tiles show distance, even before a cell has enough
    // energy measurements for a value on the contour plot.
    for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
        int x=Sheet::X+j*Sheet::DX,y=Sheet::Y-i*Sheet::DY;
        const double miles=f.c.bins[i][j].miles;
        const unsigned c=miles>0.?trainedColour(miles):0x193651;
        const double light=miles<=0?0.:.38+.62*std::min(1.,miles/5.);
        for(int k=-4;k<=4;k++){
            int w=abs(k)==4?13:abs(k)==3?15:16;
            unsigned a=unsigned(85+light*(k<0?147:93));
            unsigned shade=blend(0x092440,c,unsigned(121+103*ease((4.-k)/8.)));
            screen.span(x-w,x+w,y+k,shade,a);
        }
        if(miles>0){
            screen.stroke(x-12,y-3.6,x+10,y-3.6,1.,white,unsigned(141*light));
            screen.stroke(x-12,y-2.5,x-14,y+1,1.2,white,unsigned(118*light));
            screen.stroke(x-6,y+3.7,x+11,y+3.7,1.,c,unsigned(145*light));
        }
    }
    gridCursors(f);
}
void liveCaption(const Field& f,const State& t,int y){
    if(f.live()){
        reticle(925,y-7);
        text(954,y,1,mint,"Now   %.1f mph    /    %.1f\177C",t.kph()/1.609344,t.air());
    }else if(!std::isfinite(t.air()))text(910,y,1,dim,"Waiting for outside air");
    else if(!std::isfinite(t.kph()))text(910,y,1,dim,"Waiting for speed");
    else text(910,y,1,dim,"Live cursor at 5-100 mph");
}
void learningDetail(const Field& f,const State& t,double distance,double ratio){
    const int i=f.temp,j=f.speed;
    int at=text(907,222,distance>999?7:9,white,"%.1f",distance);
    text(at+14,222,5,dim,"mi");
    const bool valid=std::isfinite(f.e[i][j]);
    const unsigned tint=!valid?dim:i==ref?blue:std::isfinite(ratio)?mint:amber;
    text(910,262,2,tint,"%s",!distance?"No miles in this cell":distance<5?
        "First reading at 5 mi":!valid?"Waiting for valid net energy":
        i==ref?"Reference temperature":std::isfinite(ratio)?"Ready for comparison":"More miles needed");
    rule(285);
    stat(325,"At 16-17\177C",f.c.bins[ref][j].miles,1," mi");
    if(i==ref)statusLine(367,"Adjustment","Baseline",blue);
    else stat(367,"Model weight",100*f.c.strength(i,j),0,"%",tint);
    text(910,406,1,dim,"20 mi in both cells to compare");
    text(910,442,1,white,"%d / %d sampled",f.observed,rows*cols);
    text(-1335,442,1,blue,"%d ready",f.filled);
    rule(460);
    liveCaption(f,t,504);
}
// Hold road speed and outside air fixed while comparing pack temperatures.
// The auxiliary column is a time-weighted indication, not a heater meter.
void cells(const Field& f,const State& t){
    const char* intervals[]={"<5","5-14","15-24","25-34","35+"};
    const int cell=Climate::cell(t.sample.pack.temp);
    const auto& samples=f.c.paired[f.temp][f.speed];
    double max=4.5;
    for(const auto& v:samples)if(v.net.efficiency()>max)max=ceil(v.net.efficiency());
    text(56,174,1,dim,"Cells \177C");
    text(186,174,1,dim,"Net mi/kWh");
    text(-631,174,1,dim,"Aux kW");
    text(-784,174,1,dim,"Miles");
    bool selected=f.temp==f.currentTemp&&f.speed==f.currentSpeed;
    for(int k=0;k<Climate::Cells;k++){
        const int y=210+k*52;
        auto& s=samples[k];
        const bool here=selected&&k==cell;
        const double v=s.net.efficiency();
        if(here){
            halo(340,y,380,43,0x1b88eb,67);
            screen.disc(44,y,4,mint);
        }
        text(61,y+7,2,here?white:dim,"%s",intervals[k]);
        screen.stroke(181,y,449,y,19,0x14314f,200);
        if(std::isfinite(v)){
            const double end=181+268.*v/max;
            unsigned tone=f.colour(v);
            screen.stroke(181,y,end,y,21,tone,33);
            for(int r=-8;r<=8;r++){
                unsigned shine=r<0?unsigned(150-100*(r+8)/8):unsigned(45+r*6);
                unsigned shade=blend(0x114aa0,tone,148+r*12);
                screen.stroke(181,y+r,end,y+r,1.6,blend(shade,0xd0f5ff,shine/3),210);
            }
            screen.stroke(182,y-8,end,y-8,1.4,0xc8f7ff,187);
            halo(int(end),y,24,16,tone,100);
            screen.disc(end,y,5,tone);
            screen.disc(end,y,2.75,white);
        }
        value(-529,y+8,3,white,v,2);
        value(-631,y+8,2,blue,s.meanAux(),2);
        value(-784,y+8,s.net.miles>=10000?12:2,trainedColour(s.net.miles),s.net.miles,s.net.miles<1000?1:0);
    }
    text(56,468,1,dim,"Same air and speed   /   5 mi for net efficiency");
}
void cellDetail(const Field& f,const State& t){
    const int k=Climate::cell(t.sample.pack.temp);
    const double weight=f.c.cellWeight(f.temp,f.speed,k);
    const auto& slice=f.c.paired[f.temp][f.speed];
    double total=0;
    for(const auto& p:slice)total+=p.net.miles;
    text(910,185,2,dim,"Cell average now");
    if(k>=0){
        int x=text(907,265,9,white,"%.1f",t.sample.pack.temp);
        text(x+12,263,5,dim,"\177C");
    }else text(910,251,6,dim,"No reading");
    rule(289);
    stat(335,"Paired distance",total,1," mi",blue);
    if(k>=0)stat(384,"At this cell temp",slice[k].net.miles,1," mi");
    else statusLine(384,"Cell correction","Off",dim);
    if(weight>0)stat(431,"Available weight",100*weight,0,"%",mint);
    else text(910,431,1,dim,"20 mi in two bands to compare");
    rule(453);
    text(910,486,1,white,"Aux includes other loads.");
    text(910,518,1,dim,"Already included in net power");
}
void detail(const Field& f,const State& t){
    int i=f.temp,j=f.speed;
    icon(Thermo,909,101,blue);
    text(961,131,5,white,"%s\177C",labels[i]);
    text(-1339,131,3,blue,"%s",bands[j]);
    double v=f.e[i][j],distance=f.c.bins[i][j].miles;
    double ratio=f.c.ratio(i,j);
    if(t.plot==State::CellTemp){cellDetail(f,t);return;}
    if(t.plot==State::Coverage){learningDetail(f,t,distance,ratio);return;}
    bool enabled=t.demo||(t.enabled()&&t.learning().enabled);
    if(std::isfinite(v)){
        int at=text(907,238,9,white,"%.2f",v);
        text(at+16,237,5,dim,"mi/kWh");
    }else{
        text(908,211,6,white,!enabled?"No history here":distance<5?"Not enough data":"No net reading");
        text(910,254,2,dim,!enabled?t.learning().enabled?"Settings   /   Car readings":"OPTION   /   Learn and save":distance<5?"5 mi needed for a reading":"Needs valid net energy use");
    }
    rule(275);
    stat(324,"Sampled",distance,1," mi",trainedColour(distance));
    if(i==ref)statusLine(375,"16-17\177C","Reference",mint);
    else if(std::isfinite(ratio)){
        text(910,375,2,dim,"vs 16-17\177C");text(-1335,375,4,ratio<.99?amber:mint,"%+.0f%%",100*(ratio-1));
    }else stat(375,"At 16-17\177C",f.c.bins[ref][j].miles,1," mi");
    if(i!=ref&&!std::isfinite(ratio))
        text(910,415,1,dim,distance<20||f.c.bins[ref][j].miles<20?"Compare at 20 mi in both bands":"Needs valid readings in both bands");
    else if(i==ref)text(910,415,1,dim,"Compare at another temperature");
    else text(910,415,1,dim,"Same speed band   /   Net pack energy");
    rule(442);
    bool validPower=std::isfinite(t.sample.pack.kw());
    const bool error=t.saveFailed||t.learning().saveError||t.learning().settingError;
    const char* state=error?"Could not save history":t.demo?"Sample history":
        !t.learning().enabled?"Learning paused":!t.enabled()?t.automatic()?"Waiting for speed":"Car readings off":
        f.currentTemp<0?"Waiting for outside air":!validPower?"Waiting for pack power":
        !std::isfinite(t.kph())?"Waiting for speed":t.charging()?"Paused while charging":
        f.currentSpeed<0?"Learns at 5-100 mph":t.service.attached?"Learning in background":"Learning on screen";
    bool collecting=enabled&&validPower&&f.live()&&!t.charging();
    text(910,480,2,error?amber:collecting?mint:white,"%s",state);
    if(f.live()||enabled)liveCaption(f,t,516);
    else text(910,516,1,blue,t.learning().enabled?"Settings   /   Car readings":"OPTION   /   Learn and save");
}
}
void efficiency(const State& t){
    const learned::Field field(t);
    const int mid[]={84,210,359,505,636,760};
    for(int i=0;i<State::PlotCount;++i){
        centre(mid[i],122,2,i==t.plot?white:dim,learned::names[i]);
        if(i==t.plot)activeLine(mid[i]-48,136,96);
    }
    switch(t.plot){
        case State::Bars:learned::bars(field,t.now);break;
        case State::Contours:learned::contours(field);break;
        case State::Surface:learned::surface(field);break;
        case State::Curves:learned::curves(field,t.now);break;
        case State::Coverage:learned::coverage(field);break;
        case State::CellTemp:learned::cells(field,t);break;
        default:break;
    }
    cue(53,511,Control::Turn,t.speedAxis()?"Speed":"Outside air");
    cue(242,511,Control::Down,t.speedAxis()?"Dial air":"Dial speed");
    if(t.plot!=State::Bars)cue(469,511,Control::Left,"Bars");
    cue(653,511,Control::Press,"Next chart");
    learned::detail(field,t);
}
