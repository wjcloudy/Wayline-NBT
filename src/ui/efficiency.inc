// Efficiency is distance divided by net pack energy, never the arithmetic
// mean of individual mi/kWh values. All charts inspect the same ambient and speed bins.
namespace learned {
const char* labels[]={"<0","0-4","5-9","10-14","15-19","20-24","25-29","30+"};
const char* speeds[]={"5-29","30-49","50-64","65-100"};
const char* names[]={"Bars","Contours","3D surface","Curves","Training","Cells"};
constexpr int rows=Climate::Temps,cols=Climate::Speeds,ref=Climate::Reference;
struct Field {
    const Climate& c;
    int temp,speed,currentTemp,currentSpeed,filled=0;
    double e[rows][cols],minimum=8,maximum=0;
    unsigned colours[257];
    Field(const State& t):c(t.climate),temp(t.graphTemp()),speed(t.graphSpeed()),
        currentTemp(Climate::temp(t.air())),currentSpeed(Climate::band(t.kph()/1.609344)){
        for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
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
    void speedLabel(int x,int y,int s)const{
        const bool on=speed==s;
        centre(x,y,1,on?white:dim,speeds[s]);
        if(on)activeLine(x-32,y+12,64);
    }
    void node(double x,double y,int i,int j,bool light=false)const{
        bool has=std::isfinite(e[i][j]);
        const bool focus=i==temp&&j==speed;
        if(has){
            screen.disc(x,y,light?2.4:3.8,0x011829,light?136:236);
            screen.disc(x,y,light?1.5:2.6,light?white:colour(e[i][j]),light?133:255);
        }else screen.disc(x,y,2.8,0x3c5871);
        if(i==currentTemp&&j==currentSpeed&&!focus){
            screen.disc(x,y,6,0x001525);screen.disc(x,y,4,mint);
        }
        if(focus){
            halo(int(x),int(y),23,23,blue,151);
            screen.disc(x,y,10,0x021624);
            screen.disc(x,y,8.2,white);screen.disc(x,y,5.4,0x021624);
            if(has)screen.disc(x,y,3.1,colour(e[i][j]));
        }
    }
};

// A light-catching bevel over a translucent, tinted core. The grid remains
// visible through the foot. Measurements use the same baseline and cap.
void column(int x,int base,int height,unsigned tone,bool focus){
    if(height<2)return;
    const int y=base-height,half=28;
    const double r=std::min(11,height/2);
    halo(x,y+5,58,31,tone,focus?135:59);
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
    screen.stroke(x-half+9,y+1,x+half-9,y+1,1.4,white,215);
}
void bars(const Field& f,uint64_t now){
    text(55,168,1,dim,"mi/kWh   /   Outside \177C");
    text(385,168,1,dim,"Miles sampled");
    text(-572,168,12,dim,"5");
    for(int i=0;i<142;i++)rect(583+i,156,1,9,trainedColour(5+195.*i/141));
    text(734,168,12,dim,"200+");
    const int base=409;
    const double peak=ceil(f.maximum);
    for(int i=0;i<=4;i++)rect(57,base-47*i,738,1,i?0x1e3a54:0x48647e);
    for(int i=0;i<rows;i++){
        double v=f.e[i][f.speed];
        int x=103+91*i;
        bool selected=i==f.temp;
        if(std::isfinite(v)){
            int h=int(lround(v/peak*191));
            column(x,base,h,trainedColour(f.c.bins[i][f.speed].miles),selected);
            char label[24];snprintf(label,sizeof label,"%.2f",v);
            centre(x,base-h-14,selected?3:2,selected?white:0xd7eaf9,label);
        }else centre(x,379,3,dim,"--");
        centre(x,447,1,selected?white:dim,labels[i]);
        if(i==f.currentTemp)screen.disc(x,422,3.1,mint);
    }
    activeLine(76+int(lround(91*motion.thermal.value(now))),459,54);
}
// The colour field is static between samples. Cache the shaded patch,
// keeping the focus reticle and the live readings on a separate pass.
struct Sheet {
    enum {X=181,Y=414,DX=183,DY=31,Width=(cols-1)*DX+1,Height=(rows-1)*DY+1};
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
        for(int y=-13;y<Height+14;++y){
            int row=std::max(0,std::min(int(Height)-1,y));
            double a=ease((y+14.)/31)*ease((Height+13.-y)/31.);
            for(int x=-50;x<Width+51;++x){
                int col=std::max(0,std::min(int(Width)-1,x));
                unsigned v=glass[row][col];
                if(!v)continue;
                double e=ease((x+50.)/88.)*ease((Width+50.-x)/88.);
                screen.pixel(X+x,Y-y,v&0xffffff,unsigned((v>>24)*a*e));
            }
        }
    }
};
void contours(const Field& f){
    f.legend();
    constexpr int x=Sheet::X,base=Sheet::Y,dx=Sheet::DX,dy=Sheet::DY;
    static Sheet layer{};
    for(int i=0;i<rows;i++){
        int y=base-dy*i;
        text(-110,y+6,12,f.temp==i?white:dim,"%s",labels[i]);
        rect(x-53,y,dx*3+108,1,0x203c56);
    }
    for(int j=0;j<cols;j++){
        rect(x+dx*j,186,1,239,0x284461);
        f.speedLabel(x+dx*j,453,j);
    }
    text(-110,453,12,dim,"mph");
    layer.paint(f);
    int cx=x+f.speed*dx,cy=base-f.temp*dy;
    for(int k=x-55;k<=x+3*dx+55;k++){
        const double falloff=ease(1.-fabs(k-cx)/568.);
        screen.pixel(k,cy,0xaff4ff,unsigned(183*falloff));
        screen.pixel(k,cy-1,0x77e7ff,unsigned(43*falloff));
    }
    for(int k=185;k<=426;k++){
        const double falloff=ease(1.-fabs(k-cy)/236.);
        screen.pixel(cx,k,0xdeffff,unsigned(187*falloff));
        screen.pixel(cx+1,k,0x7ffcff,unsigned(72*falloff));
    }
    for(int i=0;i<rows;i++)for(int j=0;j<cols;j++){
        int px=x+j*dx,py=base-i*dy;
        const bool live=i==f.currentTemp&&j==f.currentSpeed;
        bool has=std::isfinite(f.e[i][j]);
        if(has){
            unsigned tone=f.colour(f.e[i][j]);
            halo(px,py,20,14,tone,116);
            screen.disc(px,py,3.6,tone);screen.disc(px,py,2.2,white,221);
        }else screen.disc(px,py,2.6,0x537394);
        if(live)screen.disc(px,py,4.7,mint);
    }
    // The centre remains hollow for an unsampled speed / temperature pair.
    halo(cx,cy,42,42,0x12beff,144);
    screen.disc(cx,cy,14,0x021434,162);
    screen.disc(cx,cy,11.5,blue);
    screen.disc(cx,cy,10.4,white);
    screen.disc(cx,cy,8.,0x041936);
    if(std::isfinite(f.e[f.temp][f.speed])){
        screen.disc(cx,cy,5.4,0x119ffe);
        screen.disc(cx,cy-1,3.3,white);
    }
    if(f.temp==f.currentTemp&&f.speed==f.currentSpeed)screen.disc(118,cy,3.4,mint);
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
    constexpr int x=126,base=417,dx=158;
    const double scale=128./(f.maximum-f.minimum);
    auto floorAt=[&](double i,double j){return Corner{x+j*dx+25*i,base-14.6*i-3*j,f.minimum};};
    auto project=[&](double i,double j,double e){
        Corner v=floorAt(i,j);v.y-=scale*(e-f.minimum);v.e=e;return v;
    };
    auto line3=[](Corner a,Corner b,unsigned col,unsigned alpha,double w){
        screen.stroke(a.x,a.y,b.x,b.y,w,col,alpha);
    };
    halo(402,342,401,111,0x1057bb,51);
    for(int j=0;j<cols;++j){
        line3(floorAt(0,j),floorAt(rows-1,j),0x739bc0,131,1.4);
        f.speedLabel(x+dx*j,453,j);
    }
    text(692,453,1,dim,"mph");
    for(int i=0;i<rows;++i){
        Corner a=floorAt(i,0);
        line3(a,floorAt(i,cols-1),0x789cbe,116,1.2);
        // Keep the ruler on screen, outside the silhouette. Projecting the
        // labels onto the floor hides the warm rows behind the cold ones.
        int y=406-i*29;
        text(-94,y+6,12,i==f.temp?white:dim,"%s",labels[i]);
        Corner anchor=std::isfinite(f.e[i][0])?project(i,0,f.e[i][0]):a;
        screen.stroke(103,y,anchor.x,anchor.y,1.3,i==f.temp?blue:dim,i==f.temp?209:75);
        if(i==f.temp)screen.disc(103,y,3,blue);
    }
    // Draw the far rows first. Within each measured quadrilateral, sample
    // its shape-preserving patch with a 16 by 4 mesh. Empty quads stay transparent.
    for(int i=rows-1;i>=0;--i){
        if(i<rows-1)for(int j=0;j<cols-1;++j)if(f.patch(i,j)){
            auto at=[&](int a,int b){
                double u=a/16.,v=b*.25;
                return project(i+v,j+u,f.interpolate(i,j,u,v));
            };
            for(int b=3;b>=0;--b)for(int a=0;a<16;++a){
                Corner p=at(a,b),q=at(a+1,b),r=at(a,b+1),s=at(a+1,b+1);
                unsigned light=unsigned(limit(21.-(p.y-r.y)*2-(p.y-q.y)*1.3,2.,76.));
                facet(p,q,s,f,light);facet(p,s,r,f,light);
                if(b==2)line3(p,q,0x053550,58,1.);
                if(a==8)line3(p,r,0x053550,69,1.);
                if(a==0||a==15)line3(a?p:q,a?r:s,0x052943,42,1.);
                if(b==0)line3(p,q,0xe2fcff,152,1.3);
                if(b==3)line3(r,s,0xe2fcff,99,1.2);
            }
        }
        for(int j=0;j<cols;++j){
            double e=f.e[i][j];
            if(!std::isfinite(e))continue;
            Corner a=floorAt(i,j),b=project(i,j,e);
            if(!i||!j||j==cols-1||!std::isfinite(f.e[i-1][j]))
                line3(a,b,f.colour(e),133,1.3);
            if(j&&std::isfinite(f.e[i][j-1])){
                Corner last=project(i,j-1,f.e[i][j-1]);
                for(int k=1;k<=16;k++){
                    double u=k/16.;
                    auto next=project(i,j-1+u,f.lineAt(i,j-1,u));
                    bool selected=i==f.temp;
                    line3(last,next,f.colour(e),selected?98:43,selected?10.:6.);
                    line3(last,next,selected?white:0xbef4ff,selected?239:144,selected?2.4:1.25);
                    last=next;
                }
            }
            if(i<rows-1&&std::isfinite(f.e[i+1][j])){
                auto y=[&](int k){return k>=0&&k<rows?f.e[k][j]:double(NAN);};
                Corner last=b;
                for(int k=1;k<=4;k++){
                    double v=k*.25;
                    auto next=project(i+v,j,Field::smooth(y(i-1),e,y(i+1),y(i+2),v));
                    line3(last,next,0xe4ffff,128,1.1);
                    last=next;
                }
            }
            screen.disc(b.x,b.y,1.9,white,160);
        }
    }
    // Markers are drawn last so the next strip cannot hide them.
    if(f.currentTemp>=0&&f.currentSpeed>=0){
        int a=f.currentTemp,b=f.currentSpeed;
        double v=f.e[a][b];
        Corner live=std::isfinite(v)?project(a,b,v):floorAt(a,b);
        f.node(live.x,live.y,a,b,true);
    }
    double value=f.e[f.temp][f.speed];
    Corner chosen=floorAt(f.temp,f.speed);
    if(std::isfinite(value)){
        auto pin=project(f.temp,f.speed,value);
        for(int y=int(chosen.y);y>pin.y+7;y-=7)screen.stroke(pin.x,y,pin.x,y-3,1.4,white,169);
        chosen=pin;
    }
    f.node(chosen.x,chosen.y,f.temp,f.speed);
}
void curves(const Field& f,uint64_t now){
    constexpr int x=160,dx=188,base=409,top=205;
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
        rect(121,int(y(v)),659,1,0x244561);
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
            if(s){
                char buf[15];snprintf(buf,sizeof buf,"%.2f",next);
                double otherY=std::isfinite(f.e[other][j])?y(f.e[other][j]):NAN;
                bool below=otherY<v&&v-otherY<48&&v<base-18;
                // Place the figure on the side of the solid curve facing
                // away from the dashed reference, with its own dark halo.
                int baseline=int(v)+(below?31:-15);
                if(otherY<v&&v-otherY<48&&!below)baseline=int(otherY)-14;
                halo(int(a),baseline-7,43,18,0x041327,204);
                centre(int(a),baseline,1,white,buf);
                if(j==f.speed)f.node(a,v,i,j);
            }
        }
    }
}
void coverage(const Field& f){
    constexpr int x=208,base=414,dx=166,dy=31;
    text(52,167,1,dim,"Outside   \177C");
    text(280,167,1,white,"Miles sampled");
    text(-493,167,12,dim,"0");
    for(int i=0;i<203;i++){
        rect(502+i,156,1,8,trainedColour(200.*i/202));
        screen.pixel(502+i,156,white,118);
    }
    text(717,167,12,dim,"200+");
    for(int j=0;j<cols;++j)f.speedLabel(x+j*dx,453,j);
    text(-109,453,12,dim,"mph");
    for(int i=0;i<rows;++i){
        int y=base-i*dy;
        text(-109,y+6,12,f.temp==i?white:dim,"%s",labels[i]);
        for(int j=0;j<cols;++j){
            const int cx=x+j*dx;
            bool on=i==f.temp&&j==f.speed;
            const double miles=f.c.bins[i][j].miles;
            const unsigned c=trainedColour(miles);
            optic::pane(cx-79,y-13,158,26,13,c,1,on?1.:miles>0?.85:.24);
            if(miles>0)halo(cx+15,y+7,59,9,c,on?127:69);
            if(on){
                halo(cx-64,y,42,24,blue,126);
                screen.disc(cx-66,y,4.2,white);
                activeLine(cx-57,y+12,114,white);
            }
            char row[18];
            if(miles<=0)snprintf(row,sizeof row,"-");
            else if(miles<1)snprintf(row,sizeof row,"<1");
            else snprintf(row,sizeof row,"%.0f",floor(miles));
            centre(cx,y+6,on?1:12,on?white:miles?0xe3f5ff:0x6984a1,row);
            if(f.currentTemp==i&&f.currentSpeed==j)screen.disc(cx+60,y,4,mint);
        }
    }
}
void learningDetail(const Field& f,double distance,double ratio){
    const int i=f.temp,j=f.speed;
    int at=text(907,224,distance>999?7:9,white,"%.1f",distance);
    text(at+14,224,5,dim,"mi");
    const bool valid=std::isfinite(f.e[i][j]);
    const unsigned tint=!valid?dim:i==ref?blue:std::isfinite(ratio)?mint:amber;
    text(910,269,2,tint,"%s",!distance?"No history in this band":distance<5?
        "Learning   /   First reading at 5 mi":!valid?"Waiting for valid net energy":
        i==ref?"Reference temperature":std::isfinite(ratio)?"Used for range estimates":"More miles needed");
    rule(294);
    stat(340,"At 15-19\177C",f.c.bins[ref][j].miles,1," mi");
    if(i==ref)statusLine(388,"Adjustment","Baseline",blue);
    else stat(388,"Model weight",100*f.c.strength(i,j),0,"%",tint);
    text(910,425,1,dim,"20 mi in both bands to compare.");
    text(910,455,1,dim,"100 mi in both for full weight.");
    rule(473);
    text(910,511,1,white,"%d / 32 bands sampled",f.filled);
    text(-1335,511,1,blue,"%.1f mi",f.c.total());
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
    if(t.plot==State::Coverage){learningDetail(f,distance,ratio);return;}
    bool enabled=t.demo||t.enabled();
    if(std::isfinite(v)){
        int at=text(907,238,9,white,"%.2f",v);
        text(at+16,237,5,dim,"mi/kWh");
    }else{
        text(908,211,6,white,!enabled?"No history here":distance<5?"Not enough data":"No net reading");
        text(910,254,2,dim,!enabled?"OPTION   /   Car readings":distance<5?"5 mi needed for a reading":"Needs valid net energy use");
    }
    rule(275);
    stat(324,"Sampled",distance,1," mi",trainedColour(distance));
    if(i==ref)statusLine(375,"15-19\177C","Reference",mint);
    else if(std::isfinite(ratio)){
        text(910,375,2,dim,"vs 15-19\177C");text(-1335,375,4,ratio<.99?amber:mint,"%+.0f%%",100*(ratio-1));
    }else stat(375,"At 15-19\177C",f.c.bins[ref][j].miles,1," mi");
    if(i!=ref&&!std::isfinite(ratio))
        text(910,415,1,dim,distance<20||f.c.bins[ref][j].miles<20?"Compare at 20 mi in both bands":"Needs valid readings in both bands");
    else if(i==ref)text(910,415,1,dim,"Turn to compare another temperature");
    else text(910,415,1,dim,"Same speed band   /   Net pack energy");
    rule(442);
    bool validPower=std::isfinite(t.sample.pack.kw());
    const char* state=t.saveFailed?"Could not save history":t.demo?"Sample history":
        !enabled?"Learning paused":f.currentTemp<0?"Waiting for outside air":
        !validPower?"Waiting for pack power":!std::isfinite(t.kph())?"Waiting for speed":
        t.charging()?"Paused while charging":f.currentSpeed<0?"Learns at 5-100 mph":
        t.service.attached&&t.service.alive?"Learning in background":"Learning on screen";
    bool collecting=enabled&&validPower&&f.currentSpeed>=0&&f.currentTemp>=0&&!t.charging();
    text(910,481,2,t.saveFailed?amber:collecting?mint:white,"%s",state);
    if(f.currentTemp>=0&&f.currentSpeed>=0)
        text(910,516,1,dim,"Now   %s\177C    /    %s",labels[f.currentTemp],bands[f.currentSpeed]);
    else if(!enabled&&std::isfinite(v))text(910,516,1,blue,"OPTION   /   Car readings");
    else text(910,516,1,dim,"%.1f mi sampled in total",f.c.total());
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
    cue(252,511,Control::Vertical,t.speedAxis()?"Outside air":"Speed");
    if(t.plot!=State::Bars)cue(469,511,Control::Left,"Previous");
    cue(653,511,Control::Press,"Next chart");
    learned::detail(field,t);
}
