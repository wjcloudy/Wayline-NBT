void mapView(const Trip& t){
    sprite(roadMap);
    const int count=int(sizeof track/sizeof *track);
    int k=0;
    while(k+1<count && track[k+1].mi<=t.miles()){
        line(track[k].x,track[k].y,track[k+1].x,track[k+1].y,3,0x627e99);
        ++k;
    }
    text(24,519,0,white,"~ OpenStreetMap contributors");
    const bool delayed=updates.delay && t.miles()*100<updates.to;
    if(updates.external || delayed){
        wash(304,489,487,46,bg,212);
        if(updates.external)text(324,519,1,blue,"M40 pack");
        if(delayed){
            text(-770,519,1,amber,"Delay +%d min   %02d:%02d UTC",updates.delay,
                int(updates.stamp/3600%24),int(updates.stamp/60%60));
            for(int i=k;i+1<count;i++){
                if(track[i].mi*100>=updates.to || track[i+1].mi*100<=updates.from)continue;
                line(track[i].x,track[i].y,track[i+1].x,track[i+1].y,3,amber);
            }
        }
    }
    int tx=track[count-1].x,ty=track[count-1].y;
    marker(tx,ty,16,0x058af6);dot(tx,ty,4,white);
    int x=track[k].x,y=track[k].y;
    marker(x,y,26,0x036ccc);
    int n=k;
    while(n<count-1 && track[n].mi-track[k].mi<.75)n++;
    double angle=atan2(track[n].y-track[k].y,track[n].x-track[k].x);
    if(n==k || t.scenario==Charging)dot(x,y,6,white);
    else {
        double dx=cos(angle),dy=sin(angle);
        for(int j=-16;j<=16;j++)for(int i=-16;i<=16;i++){
            double u=i*dx+j*dy,v=std::abs(j*dx-i*dy);
            double edge=std::min((14-u)*.5-v,u+6-.42*v);
            if(edge<=-.5)continue;
            unsigned& pixel=pixels[y+j][x+i];
            pixel=blend(pixel,white,unsigned(255*std::min(edge+.5,1.)));
        }
    }
}

namespace road {
using atlas::Camera;
GroundGL ground;
bool accelerated=false;
Chase plane;
const atlas::Backdrop* background=nullptr;
// Convert the translucent premultiplied HUD into the SDK's straight-alpha
// format once per road frame. The rest of the interface stays opaque.
void opacity(bool compact,int cols){
    for(int y=0;y<H;y++){
        const int n=(y>=75&&y<(compact?423:H))?(compact?612:880):0;
        unsigned* row=pixels[y];
        for(int x=0;x<n;x++){
            unsigned c=row[x],a=255-(c>>24);
            if(a==255){row[x]=c|0xff000000;continue;}
            if(!a){row[x]=0;continue;}
            auto up=[=](unsigned ch){return std::min(255u,((ch&255)*255+a/2)/a);};
            row[x]=(a<<24)|(up(c>>16)<<16)|(up(c>>8)<<8)|up(c);
        }
        for(int x=n;x<cols;x++)row[x]|=0xff000000;
    }
}
// A two-facet arrow drawn in screen space. Its direction is the route
// tangent on a north-up view, and straight up when the camera follows it.
// The marker has no heading when the fix cannot be matched to the route.
void arrowMarker(Ink& pen,int cx,int cy,double dx,double dy,double scale){
    const int radius=int(51*scale)+2;
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        const double v=(i*dx+j*dy)/scale,u=(j*dx-i*dy)/scale;
        auto edge=[&](double f){
            double side=(40.-f-2.04*fabs(u))*.44;
            return std::min(side,(f+10.+.52*fabs(u))*.88);
        };
        auto cover=[](double v){return unsigned(255*limit(v+.5,0.,1.));};
        const double e=edge(v)*scale,depth=edge(v+4)*scale;
        if(e< -6&&depth< -5)continue;
        unsigned light=unsigned(limit(2.48*(v+30.),0.,195.));
        unsigned blueFace=u<0?blend(0x0889ff,0x66dcff,light):blend(0x0047cc,0x149efa,light);
        if(fabs(u)*scale<1.12)blueFace=blend(blueFace,0xb5efff,164);
        int x=cx+i,y=cy+j;
        pen.pixel(x,y,0x000f23,cover(depth+4)*4/5);
        pen.pixel(x,y,0x03182c,cover(e+4.5));
        pen.pixel(x,y,white,cover(e+2.4));
        pen.pixel(x,y,blueFace,cover(e));
    }
}
// North-up cameras can face any bearing. Map screen offsets back to the
// original portrait sprite and sample both axes at the same scale.
void overhead(Ink& pen,int cx,int cy,double dx,double dy){
    const int w=rearCar.w,h=rearCar.h;
    const unsigned char* tex=data+rearCar.offset;
    const int radius=int(.39*sqrt(w*w+h*h))+2;
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        double a=(w-1)*.5+(j*dx-i*dy)/.78,b=(h-1)*.5-(i*dx+j*dy)/.78;
        if(a<0||b<0||a>=w-1||b>=h-1)continue;
        int x=int(a),y=int(b);
        const unsigned char* p=tex+4*(y*w+x);
        unsigned u=unsigned(255*(a-x)),v=unsigned(255*(b-y));
        unsigned rgb=blend(blend(le32(p),le32(p+4),u),blend(le32(p+4*w),le32(p+4*w+4),u),v);
        pen.pixel(cx+i,cy+j,rgb&0xffffff,rgb>>24);
    }
}
struct View {
    Camera proj;
    int x,y;
    Ink pen;
    int budget=120000;
    View(const Camera& projection,int cx,int cy):proj(projection),x(cx),y(cy),pen(screen){
        pen.x1=880;pen.y0=75;
    }
    Chase::Ground ground(Geo p)const{
        return plane.ground(proj.dx(p)+atlas::Backdrop::Width/2,proj.dy(p)+atlas::Backdrop::Height/2);
    }
    double u(Geo p)const{return plane.active?plane.project(ground(p)).x:x+proj.dx(p);}
    double v(Geo p)const{return plane.active?plane.project(ground(p)).y:y+proj.dy(p);}
    bool visible(Geo p)const{
        if(!plane.active)return true;
        double f=ground(p).forward;
        return f>-39&&f<470;
    }
    void path(const Route& r,double start,double end,double thickness,unsigned colour){
        if(end<=start||budget<1)return;
        Geo a=r.point(start);
        for(unsigned i=r.index(start)+1;i<r.count;++i){
            bool done=r.line[i].m>=end;
            Geo b=done?r.point(end):r.line[i].p;
            double ax,ay,bx,by,weight=thickness;
            if(plane.active){
                auto p=ground(a),q=ground(b);
                if(!Chase::clip(p,q)){
                    a=b;if(done)break;
                    continue;
                }
                auto A=plane.project(p),B=plane.project(q);
                ax=A.x;ay=A.y;bx=B.x;by=B.y;
                weight*=limit(((ay+by)*.5-Chase::horizon())*.0055,.40,2.2);
            }else{ax=u(a);ay=v(a);bx=u(b);by=v(b);}
            if(std::min(ax,bx)<893 && std::max(ax,bx)>-12 &&
               std::min(ay,by)<553 && std::max(ay,by)>62){
                double span=std::max(fabs(ax-bx),fabs(ay-by));
                if(span>=.35){
                    budget-=int(std::min(span,900.)+1);
                    if(budget<=0)return;
                    pen.stroke(ax,ay,bx,by,weight,colour);
                    pen.disc(bx,by,weight*.5,colour);
                }else if(!done)continue;
            }
            a=b;
            if(done)break;
        }
    }
    void car(Geo here,const Route* r,double distance,bool matched,bool arrow){
        int cx=int(lround(u(here))),cy=int(lround(v(here)));
        if(plane.active){
            // The contact patch is the current matched position.
            halo(cx,cy,82,22,0x010611,244);
            halo(cx,cy,61,15,blue,115);
            if(arrow)arrowMarker(pen,cx,cy-8,0,-1,1.03);
            else paint(rearCar,cx-rearCar.w/2,cy-rearCar.h+5);
            return;
        }
        if(r&&matched&&distance+8<r->length){
            Geo next=r->point(distance+30);
            double angle=atan2(v(next)-v(here),u(next)-u(here));
            if(arrow)arrowMarker(pen,cx,cy,cos(angle),sin(angle),.72);
            else overhead(pen,cx,cy,cos(angle),sin(angle));
            return;
        }
        pen.disc(cx,cy,32,0x32a9ff,80);pen.disc(cx,cy,25,0x062743);
        pen.disc(cx,cy,23,white);pen.disc(cx,cy,20,0x0878e8);
        pen.disc(cx,cy,7,white);
    }
};
void labels(const atlas::Backdrop& frame,int ox,int oy,bool guidance,bool compact){
    struct Box {int x,y,w;const char* label;};
    Box placed[26];
    unsigned count=0;
    for(unsigned i=0;i<frame.n&&count<26;i++){
        const atlas::Label& l=frame.labels[i];
        bool town=l.kind>=atlas::Village;
        if(!town&&l.kind<atlas::Primary&&frame.camera.metres>=4)continue;
        int font=l.kind==atlas::City?3:l.kind==atlas::Town?1:town?12:0;
        int w=width(l.value,font);
        int cx=l.x-ox,cy=l.y-oy;
        if(plane.active){
            auto g=plane.ground(l.x,l.y);
            if(g.forward< -36||g.forward>340)continue;
            auto pt=plane.project(g);
            cx=int(pt.x);cy=int(pt.y);
            if(cy<218||(!town&&cy<254)||(abs(cx-414)<w/2+70&&cy>333&&cy<460))continue;
        }
        if(cx-w/2<15||cx+w/2>(compact?750:791)||cy<115||cy>476)continue;
        // Reserve the route stroke, vehicle, pins and the guidance panel.
        // A label may move a little vertically. Omit it if nowhere is clear.
        int origin=cy;
        bool clear=false;
        for(int move:{0,-29,29,-46,46}){
            if(!town&&abs(move)>30)break;
            cy=origin+move;
            if(plane.active&&(cy<216||(abs(cx-414)<w/2+73&&cy>323&&cy<467)))continue;
            if(cy<115||cy>476||(guidance&&cy<256&&cx-w/2<545))continue;
            bool ok=true;
            for(unsigned j=0;j<count&&ok;j++){
                const Box& k=placed[j];
                if((abs(cy-k.y)<43 && abs(cx-k.x)<(w+k.w)/2+35)||!strcmp(k.label,l.value))ok=false;
            }
            for(int y=cy-24;y<=cy+16&&ok;y+=3)for(int x=cx-w/2-10;x<=cx+w/2+10;x+=3){
                unsigned c=pixels[y][x]&0xffffff;
                if(c==0x0585ff||c==0x8ae7ff||c==amber||c==mint||c==0x0878e8||c==0x03182c||
                    c==0x0d88ff||c==white||c==0x7093aa){ok=false;break;}
            }
            if(ok){clear=true;break;}
        }
        if(!clear)continue;
        placed[count++]={cx,cy,w,l.value};
        if(!town&&l.kind>=atlas::Primary&&w<=95)
            glass(cx-w/2-9,cy-20,w+18,30,6);
        int px=cx-w/2;
        for(int j=-2;j<=2;j+=2)for(int k=-2;k<=2;k+=2)
            if(j||k)text(px+j,cy+k,font,0x091c30,"%s",l.value);
        text(px,cy,font,l.kind==atlas::City?white:town?0xc4dbee:0xa4c7df,"%s",l.value);
    }
}
Camera camera(const State& t,Geo here,bool valid){
    bool offer=t.page==Places&&t.remote.mode==Controls::Offer;
    const Route* r=offer?&t.offer:t.book.active();
    if(r&&(offer||t.page==Overview||!valid||t.book.off)){
        Geo center={(r->sw.lon+r->ne.lon)/2,(r->sw.lat+r->ne.lat)/2};
        if(!offer&&t.book.off&&valid)return Camera(here,5.);
        double dx=(r->ne.lon-r->sw.lon)*.111195*center.scale();
        double dy=(r->ne.lat-r->sw.lat)*.111195;
        return Camera(center,std::max(2.,std::max(dx/650,dy/291)));
    }
    if(!valid)return Camera(Geo::degrees(-3.04,55.45),3250.);
    const double scales[]={1.50,3.,6.,15.,50.};
    const double follow[]={.9,1.8,3.25,7.,15.};
    return Camera(here,t.chase&&t.page==Journey?follow[t.zoom]:scales[t.zoom]);
}
void waitingMap(State& t){
    bool invalid=false;
    unsigned date=t.painter.date(invalid);
    constexpr int x=415,y=233;
    halo(x,y,350,157,0x074b94,164);
    halo(x,y,181,149,0x0e73cb,115);
    // A locator reticle, deliberately without a position or compass heading.
    for(int r:{93,66,40})for(int i=0;i<144;i++){
        const double a=i*(6.28318530718/144.),b=(i+1)*(6.28318530718/144.);
        screen.stroke(x+r*cos(a),y+r*sin(a),x+r*cos(b),y+r*sin(b),1.6,
                      r==40?0x75d9ff:r==66?0x318ac6:0x16518b);
    }
    for(int d:{-1,1}){
        screen.stroke(x+28*d,y,x+51*d,y,3,white);
        screen.stroke(x,y+28*d,x,y+51*d,3,white);
    }
    screen.disc(x,y,12,white);screen.disc(x,y,9,0x0086ff);
    centre(x,386,7,white,"Waiting for position");
    centre(x,427,2,dim,"Wayline can use the car or your phone for GPS.");
    centre(x,495,1,invalid?amber:blue,invalid?"UK map rejected   /   Check Map files":
           date?"UK map installed":"Add the UK map in Manager for offline roads");
}
void draw(State& t){
    const RouteBook& book=t.book;
    bool preview=t.page==Places&&t.remote.mode==Controls::Preview&&unsigned(t.remote.row)<t.remote.hits.count;
    bool offer=t.page==Places&&t.remote.mode==Controls::Offer;
    const Route* route=offer?&t.offer:preview?nullptr:book.active();
    const Feed* feed=offer?nullptr:book.feed();
    bool matched=!preview&&!offer&&book.ready(t.now);
    Geo here{};
    bool valid=t.position(here);
    if(matched)here=route->point(book.progress);
    bool guide=matched&&t.page==Journey;
    Camera desired=camera(t,here,valid);
    if(preview){
        const double scales[]={1.5,3.,6.,15.,50.};
        desired=Camera(t.remote.hits.items[t.remote.row].p,scales[t.zoom]);
        valid=false;
    }
    plane=Chase();
    if(guide&&t.chase&&plane.follow(*route,book.progress,desired)){
        desired=Camera(desired.offset(plane.fx*178,plane.fy*178),desired.metres);
    }else if(guide){
        Geo p=route->point(book.progress+125*desired.metres);
        desired=Camera(desired.offset(limit(desired.dx(p)*.54,-70,70),
                       limit(desired.dy(p)*.54,-58,58)-18),desired.metres);
    }
    const atlas::Backdrop* frame=t.painter.request(desired);
    int cx=415,cy=302;
    Camera view=desired;
    if(frame){
        view=frame->camera;
        cx-=int(lround(view.dx(desired.centre)));
        cy-=int(lround(view.dy(desired.centre)));
    }
    bool roads=frame&&frame->tiles;
    if(!route&&!preview&&!valid&&!roads){
        waitingMap(t);
        return;
    }
    const int ox=atlas::Backdrop::Width/2-cx,oy=atlas::Backdrop::Height/2-cy;
    if(plane.active){
        plane.anchor(view,here);
        if(roads&&accelerated){
            background=frame;
            rect(0,75,880,H-75,0xff000000);
        }else plane.software(pixels[0],W,roads?frame:nullptr);
    }else if(roads&&ox>=0&&oy+75>=0&&ox+880<=frame->Width&&oy+H<=frame->Height){
        for(int j=75;j<H;j++)
            memcpy(pixels[j],frame->pixels+(j+oy)*frame->Width+ox,880*4);
    }else{
        rect(0,75,880,H-75,0x071a2b);
        for(int i=0;i<880;i+=83)rect(i,75,1,H-75,0x10283b);
        for(int i=100;i<H;i+=83)rect(0,i,880,1,0x10283b);
    }
    View map(view,cx,cy);
    if(route){
        double m=matched?book.progress:0.;
        map.path(*route,0,route->length,15,0x04142b);
        map.path(*route,0,m,6,0x7093aa);
        map.path(*route,m,route->length,11,0x8ae7ff);
        map.path(*route,m,route->length,7,0x0585ff);
        if(feed){
            if(feed->trafficFresh(book.utc))for(unsigned i=0;i<feed->nReports;i++){
                auto& a=feed->reports[i];
                map.path(*route,std::max(m,double(a.start)),a.end,7,amber);
            }
            for(unsigned i=0;i<feed->nStops;i++){
                const Station& s=feed->stops[i];
                if(!s.planned()||s.at+30<m||!map.visible(s.p))continue;
                int x=int(map.u(s.p)),y=int(map.v(s.p));
                map.pen.disc(x,y,13,bg);map.pen.disc(x,y,10,mint);
                map.pen.disc(x,y,4,0x0b4360);
            }
        }
        Geo dest=route->line[route->count-1].p;
        if(map.visible(dest)){
            int x=int(map.u(dest)),y=int(map.v(dest));
            map.pen.disc(x,y,17,bg);map.pen.disc(x,y,14,white);
            map.pen.disc(x,y,11,0x0d88ff);map.pen.disc(x,y,5,white);
        }
    }
    if(plane.active)for(int j=-52;j<74;j++)wash(0,149+j,880,1,0x143556,
        unsigned(244*ease(1.-fabs(j)/(j<0?52.:74.))));
    if(valid)map.car(here,route,book.progress,matched,t.arrow);
    if(roads)labels(*frame,ox,oy,guide,t.compact());
    if(preview){
        marker(415,302,21,0x008ef8);screen.disc(415,302,5,white);
        glass(83,103,651,66);
        icon(Pin,101,117);fit(151,146,5,white,563,t.remote.hits.items[t.remote.row].label);
    }
    // Fade into the actual adjacent surface. Compact mode drops x=824..889
    // before downsampling, so a transition tied to x=880 gets cut in half.
    const int edge=t.compact()?824:880,source=t.compact()?890:881;
    for(int j=0;j<66;j++){
        unsigned a=unsigned(255*ease(1.-j/65.));
        for(int x=0;x<edge;x++)screen.pixel(x,75+j,pixels[74][x],a);
    }
    for(int j=0;j<82;j++)wash(0,H-82+j,edge,1,bg,unsigned(216*ease(j/81.)));
    unsigned ramp[140];
    for(int i=0;i<140;i++)ramp[i]=unsigned(255*ease(i/138.));
    for(int y=75;y<H;y++){
        unsigned c=pixels[y][source];
        for(int i=0;i<140;i++)screen.pixel(edge-140+i,y,c,ramp[i]);
    }
    text(26,519,0,white,"~ OpenStreetMap contributors");
    if(!roads)text(295,519,12,amber,!frame?"Loading view":"Road map unavailable");
    else if(frame->bad)text(295,519,12,amber,"Partial coverage");
    else if(offer)text(295,519,12,blue,"Route preview");
    else if(preview)text(295,519,12,blue,"Turn to zoom");
    else if(!valid)text(295,519,12,dim,"Preview   /   No position");
    else if(t.demo)text(295,519,12,blue,"Route replay");
    else if(t.phoneBattery()&&matched)text(295,519,12,blue,"Charge   /   %s",t.batterySource());
    else if(matched&&t.cdsOnly()&&t.verifiedCDS)text(295,519,12,blue,book.phone?"Phone GPS   /   BMW CDS":"Vehicle GPS   /   BMW CDS");
    else text(295,519,12,blue,matched&&book.phone?"Phone position":"Vehicle GPS");
    if(guide){
        glass(602,482,195,48,12);
        text(622,514,3,blue,plane.active?"3D":"2D");
        text(675,513,1,white,plane.active?"Press for 2D":"Press for 3D");
        return;
    }
    // Two discrete units, no stretch when zooming or resizing the viewport.
    const double yards[]={50,100,200,440,880,1760,3520,8800,17600,44000,88000,176000,352000};
    double s=yards[0];for(double v:yards)if(v*.9144/desired.metres<118)s=v;
    int len=std::max(1,int(s*.9144/desired.metres));
    rect(801-len,512,len,2,white);rect(801-len,506,2,7,white);rect(799,506,2,7,white);
    if(s<880)text(-(784-len),518,0,white,"%.0f yd",s);
    else text(-(784-len),518,0,white,"%.*f mi",s<1760, s/1760);
}
}
