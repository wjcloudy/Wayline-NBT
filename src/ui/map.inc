void mapView(const Trip& t){
    sprite(roadMap);
    // Old replay-only bitmap. Live maps use the worker palette below.
    if(palette::warm)for(int y=75;y<roadMap.h;y++)for(int x=0;x<roadMap.w;x++)
        pixels[y][x]=palette::ember(pixels[y][x]);
    const int count=int(sizeof track/sizeof *track);
    int k=0;
    while(k+1<count && track[k+1].mi<=t.miles()){
        line(track[k].x,track[k].y,track[k+1].x,track[k+1].y,3,skin(0x627e99));
        ++k;
    }
    text(24,519,0,white,"~ OpenStreetMap contributors");
    const bool delayed=updates.delay && t.miles()*100<updates.to;
    if(updates.external || delayed){
        wash(304,489,487,46,bg,212);
        if(updates.external)text(324,519,1,accent,"M40 pack");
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
    marker(tx,ty,16,skin(0x058af6));dot(tx,ty,4,white);
    int x=track[k].x,y=track[k].y;
    marker(x,y,26,skin(0x036ccc));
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
void arrowMarker(Ink& pen,int cx,int cy,double dx,double dy,double scale){
    navart::pointer(pen,{double(cx),double(cy),dx,dy,scale,0,0,0});
}
// In a perspective view the marker origin is at the rear tyre contacts.
// The vehicle itself stays upright, including in an off-centre lane.
void projectedCar(const RoadCar& car,int x,int y){
    const int w=car.image.w;
    halo(x,y-3,w*3/4,std::max(6,w/5),0x010611,222);
    halo(x,y,w/2,std::max(3,w/12),0x00050c,205);
    paint(car.image,x+car.x,y+car.y);
}
// A flat map uses an actual plan view centred on the vehicle. Only this
// camera can rotate with a changing bearing around the screen normal.
void overhead(Ink& pen,const Sprite& plan,int cx,int cy,double dx,double dy){
    const int w=plan.w,h=plan.h;
    const unsigned char* tex=data+plan.offset;
    const double scale=.86;
    const int radius=int(scale*.5*sqrt(w*w+h*h))+5;
    // A narrow luminous contour follows the projected silhouette. The
    // outline rotates with the plan view, including at fractional bearings.
    halo(cx,cy,radius+9,radius+9,skin(0x137fff),99);
    auto alpha=[&](int x,int y)->unsigned{
        return unsigned(x)<unsigned(w)&&unsigned(y)<unsigned(h)?tex[4*(y*w+x)+3]:0;
    };
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        double a=(w-1)*.5+(j*dx-i*dy)/scale,b=(h-1)*.5-(i*dx+j*dy)/scale;
        int u=int(floor(a+.5)),v=int(floor(b+.5));
        if(alpha(u,v)>245)continue;
        unsigned edge=std::max(std::max(alpha(u-2,v),alpha(u+2,v)),std::max(alpha(u,v-2),alpha(u,v+2)));
        if(edge)pen.pixel(cx+i,cy+j,skin(0x94e9ff),edge);
    }
    for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
        double a=(w-1)*.5+(j*dx-i*dy)/scale,b=(h-1)*.5-(i*dx+j*dy)/scale;
        if(a<0||b<0||a>=w-1||b>=h-1)continue;
        int x=int(a),y=int(b);
        const unsigned char* p=tex+4*(y*w+x);
        unsigned u=unsigned(255*(a-x)),v=unsigned(255*(b-y));
        unsigned rgb=blend(blend(le32(p),le32(p+4),u),blend(le32(p+4*w),le32(p+4*w+4),u),v);
        pen.pixel(cx+i,cy+j,rgb&0xffffff,rgb>>24);
    }
}
// Use the same exact route colours when testing label collisions.
inline unsigned activeRoute(){return palette::warm?0xff512e:0x0585ff;}
inline unsigned routeEdge(){return palette::warm?0xffc598:0x8ae7ff;}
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
            double ax,ay,bx,by,ra=thickness*.5,rb=ra;
            if(plane.active){
                auto p=ground(a),q=ground(b);
                if(!Chase::clip(p,q)){
                    a=b;if(done)break;
                    continue;
                }
                auto A=plane.project(p),B=plane.project(q);
                ax=A.x;ay=A.y;bx=B.x;by=B.y;
                ra*=limit((ay-Chase::horizon())*.0055,.40,2.2);
                rb*=limit((by-Chase::horizon())*.0055,.40,2.2);
            }else{ax=u(a);ay=v(a);bx=u(b);by=v(b);}
            if(std::min(ax,bx)<893 && std::max(ax,bx)>-12 &&
               std::min(ay,by)<553 && std::max(ay,by)>62){
                double span=std::max(fabs(ax-bx),fabs(ay-by));
                if(span>=.35){
                    budget-=int(std::min(span,900.)+1);
                    if(budget<=0)return;
                    pen.ribbon(ax,ay,bx,by,ra,rb,colour);
                }else if(!done)continue;
            }
            a=b;
            if(done)break;
        }
    }
    void car(Geo here,const Route* r,double distance,bool matched,bool arrow,bool sport,double bearing){
        int cx=int(lround(u(here))),cy=int(lround(v(here)));
        if(plane.active&&(matched||std::isfinite(bearing))){
            // The contact patch is the current matched position.
            if(arrow){
                halo(cx,cy+4,65,17,0x010611,220);
                halo(cx,cy,49,14,skin(0x248cff),98);
                const double delta=std::isfinite(bearing)?bearing-atan2(plane.fx,-plane.fy):0;
                const double dx=sin(delta),dy=-cos(delta),center=cy+15*dy;
                navart::pointer(pen,{cx+15*dx,center,dx,dy,1.05,Chase::mid(),center-Chase::horizon(),0});
            }else projectedCar(roadCars[sport][0],cx,cy);
            return;
        }
        if((r&&matched&&distance+8<r->length)||std::isfinite(bearing)){
            double angle=bearing-1.5707963267948966;
            if(r&&matched&&!std::isfinite(bearing)){
                Geo next=r->point(distance+30);
                angle=atan2(v(next)-v(here),u(next)-u(here));
            }
            if(arrow)arrowMarker(pen,cx,cy,cos(angle),sin(angle),.72);
            else overhead(pen,roadCars[sport][1].image,cx,cy,cos(angle),sin(angle));
            return;
        }
        pen.disc(cx,cy,32,skin(0x32a9ff),80);pen.disc(cx,cy,25,skin(0x062743));
        pen.disc(cx,cy,23,white);pen.disc(cx,cy,20,skin(0x0878e8));
        pen.disc(cx,cy,7,white);
    }
};
void labels(const atlas::Backdrop& frame,int ox,int oy,bool guidance,bool compact,bool preview){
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
        if(cx-w/2<15||cx+w/2>(compact?750:791)||cy<115||cy>471)continue;
        // Reserve the route stroke, vehicle, pins and the guidance panel.
        // A label may move a little vertically. Omit it if nowhere is clear.
        int origin=cy;
        bool clear=false;
        for(int move:{0,-29,29,-46,46}){
            if(!town&&abs(move)>30)break;
            cy=origin+move;
            if(!plane.active&&guidance&&abs(cx-415)<w/2+54&&abs(cy-302)<47)continue;
            if(plane.active&&(cy<216||(abs(cx-414)<w/2+73&&cy>323&&cy<467)))continue;
            // Keep the zoom-limit notice, source line, pin title and pin free.
            if(cy<121||cy>465||(guidance&&cy<266&&cx-w/2<551)||
               (cy>445&&cx-w/2<425)||(preview&&(cy<202||(abs(cx-415)<w/2+33&&abs(cy-302)<44))))continue;
            bool ok=true;
            for(unsigned j=0;j<count&&ok;j++){
                const Box& k=placed[j];
                if((abs(cy-k.y)<43 && abs(cx-k.x)<(w+k.w)/2+35)||!strcmp(k.label,l.value))ok=false;
            }
            for(int y=cy-24;y<=cy+16&&ok;y+=3)for(int x=cx-w/2-10;x<=cx+w/2+10;x+=3){
                unsigned c=pixels[y][x]&0xffffff;
                if(c==activeRoute()||c==routeEdge()||c==amber||c==mint||c==skin(0x0878e8)||c==skin(0x03182c)||
                    c==skin(0x0d88ff)||c==white||c==skin(0x7093aa)){ok=false;break;}
            }
            if(ok){clear=true;break;}
        }
        if(!clear)continue;
        placed[count++]={cx,cy,w,l.value};
        if(!town&&l.kind>=atlas::Primary&&w<=95)
            glass(cx-w/2-9,cy-20,w+18,30,6);
        int px=cx-w/2;
        for(int j=-2;j<=2;j+=2)for(int k=-2;k<=2;k+=2)
            if(j||k)text(px+j,cy+k,font,skin(0x091c30),"%s",l.value);
        text(px,cy,font,l.kind==atlas::City?white:town?skin(0xc4dbee):skin(0xa4c7df),"%s",l.value);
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
    return Camera(here,t.perspective()&&(t.mapZoomable()||t.driveMap())?follow[t.zoom]:scales[t.zoom]);
}
void zoomMeter(int level,int start,int baseline){
    for(int k=0;k<5;k++){
        const bool selected=k==4-level;
        const int x=start+17*k,h=6+k*3;
        if(selected)halo(x,baseline-h/2,18,20,skin(0x228dff),145);
        screen.stroke(x,baseline,x,baseline-h,selected?4:2.5,selected?accent:dim);
    }
}
void waitingMap(State& t){
    bool invalid=false;
    unsigned date=t.painter.date(invalid);
    constexpr int x=415,y=233;
    halo(x,y,350,157,skin(0x074b94),164);
    halo(x,y,181,149,skin(0x0e73cb),115);
    // A locator reticle, deliberately without a position or compass heading.
    for(int r:{93,66,40})for(int i=0;i<144;i++){
        const double a=i*(6.28318530718/144.),b=(i+1)*(6.28318530718/144.);
        screen.stroke(x+r*cos(a),y+r*sin(a),x+r*cos(b),y+r*sin(b),1.6,
                      r==40?skin(0x75d9ff):r==66?skin(0x318ac6):skin(0x16518b));
    }
    for(int d:{-1,1}){
        screen.stroke(x+28*d,y,x+51*d,y,3,white);
        screen.stroke(x,y+28*d,x,y+51*d,3,white);
    }
    screen.disc(x,y,12,white);screen.disc(x,y,9,skin(0x0086ff));
    centre(x,386,7,white,"Waiting for position");
    centre(x,427,2,dim,"Wayline can use the car or your phone for GPS.");
    centre(x,t.driveMap()?462:495,1,invalid?amber:accent,invalid?"Map rejected   /   Check Map files":
           date?"Outside the installed map":"Add a map in Manager for offline roads");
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
    const bool follow=t.page==Journey||t.driveMap();
    bool guide=matched&&follow;
    const bool freeDrive=!route&&!preview&&valid&&follow;
    // Camera, route stroke, labels, marker and both backends use the
    // same pose. Guidance text and speech keep the actual matched fix.
    double progress=book.progress;
    if(t.demo&&guide){
        // Replay already advances continuously. Still ease the camera yaw.
        t.mapTrack.step(t.now,t.now,book.rev,true,progress,0,1,1,t.kph());
    }else if(guide)progress=t.mapTrack.route(t.now,book,t.kph());
    else if(!t.demo&&freeDrive)here=t.mapTrack.free(t.now,t.car.gps,here,t.kph());
    else t.mapTrack=MapTrack();
    if(matched)here=route->point(progress);
    double bearing=NAN;
    Camera desired=camera(t,here,valid);
    if(preview){
        const double scales[]={1.5,3.,6.,15.,50.};
        desired=Camera(t.remote.hits.items[t.remote.row].p,scales[t.pinZoom]);
        valid=false;
    }
    plane=Chase();
    if(freeDrive){
        plane.active=t.freeChase;
        if(!t.course.known()){
            // With no fresh course, keep the last camera orientation. A
            // stationary or temporarily uncertain fix needn't face north.
            double yaw=t.mapTrack.yaw;
            t.mapTrack.steer(NAN,std::isfinite(yaw)?yaw:0.);
        }else{
            t.mapTrack.steer(t.course.radians,t.course.radians);
            bearing=t.mapTrack.pointer;
        }
        plane.fx=sin(t.mapTrack.yaw);plane.fy=-cos(t.mapTrack.yaw);
    }
    if(guide){
        double measured=!t.demo&&t.course.known()&&t.now>=t.course.at&&t.now-t.course.at<3000?t.course.radians:NAN;
        t.mapTrack.followRoad(*route,progress,t.kph(),measured,book.progress);
        bearing=t.mapTrack.pointer;
        plane.fx=sin(t.mapTrack.yaw);plane.fy=-cos(t.mapTrack.yaw);
        plane.active=t.chase;
    }
    if(plane.active){
        desired=Camera(desired.offset(plane.fx*152,plane.fy*152),desired.metres/Chase::density());
        desired.perspective=true;
    }else if(guide){
        Geo p=route->point(progress+125*desired.metres);
        desired=Camera(desired.offset(limit(desired.dx(p)*.54,-70,70),
                       limit(desired.dy(p)*.54,-58,58)-18),desired.metres);
    }
    desired.ember=plane.ember=t.prefs.ember;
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
        rect(0,75,880,H-75,skin(0x071a2b));
        for(int i=0;i<880;i+=83)rect(i,75,1,H-75,skin(0x10283b));
        for(int i=100;i<H;i+=83)rect(0,i,880,1,skin(0x10283b));
    }
    View map(view,cx,cy);
    if(route){
        double m=matched?progress:0.;
        map.path(*route,0,route->length,15,skin(0x04142b));
        map.path(*route,0,m,6,skin(0x7093aa));
        map.path(*route,m,route->length,11,routeEdge());
        map.path(*route,m,route->length,7,activeRoute());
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
                map.pen.disc(x,y,4,skin(0x0b4360));
            }
        }
        Geo dest=route->line[route->count-1].p;
        if(map.visible(dest)){
            int x=int(map.u(dest)),y=int(map.v(dest));
            map.pen.disc(x,y,17,bg);map.pen.disc(x,y,14,white);
            map.pen.disc(x,y,11,skin(0x0d88ff));map.pen.disc(x,y,5,white);
        }
    }
    if(plane.active)for(int j=-52;j<74;j++)wash(0,149+j,880,1,palette::warm?0x6a141c:0x143556,
        unsigned(244*ease(1.-fabs(j)/(j<0?52.:74.))));
    if(valid)map.car(here,route,progress,matched,t.arrow,t.prefs.sport,bearing);
    if(roads)labels(*frame,ox,oy,guide||freeDrive,t.compact(),preview);
    if(preview){
        marker(415,302,21,skin(0x008ef8));screen.disc(415,302,5,white);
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
    const char* issue=!roads?(!frame?"Loading map":"Map unavailable"):frame->bad?"Partial coverage":nullptr;
    if(freeDrive&&std::isfinite(t.incline.slope)){
        glass(38,103,272,78,14);
        slopeMark(78,140,t.incline.slope,41);
        text(120,132,1,dim,"Estimated slope");
        slopeValues(t.incline,290,165,6);
    }
    if(t.driveMap()){
        for(int j=0;j<100;j++)screen.span(0,edge,H-100+j,bg,unsigned(211*ease(j/85.)));
        text(36,473,0,white,"~ OpenStreetMap contributors");
        if(issue||book.off||book.waiting)
            text(-778,473,1,amber,"%s",issue?issue:book.off?"Off route":"Guidance paused");
        else if(guide&&book.onboard)text(-778,473,12,dim,"Offline");
        return;
    }
    text(26,519,0,white,"~ OpenStreetMap contributors");
    if(guide||preview||t.mapZoomable()){
        const int level=preview?t.pinZoom:t.zoom;
        cue(288,518,Control::Turn,"Zoom");
        zoomMeter(level,402,516);
        if(t.zoomNotice>t.now){
            const char* label=level==0?"Closest":level==4?"Widest":nullptr;
            if(label)text(281,481,12,accent,"%s",label);
        }
        if(issue)text(26,486,1,amber,"%s",issue);
        else if(guide&&(book.feedProblem||book.problem))text(26,486,1,amber,"Using cached route");
        else if(guide&&!t.demo&&book.phone)text(26,486,12,dim,"Phone position");
        if(guide||freeDrive){
            cue(547,518,Control::Press,"View");
            centre(696,518,3,plane.active?white:dim,"3D");
            centre(768,518,3,plane.active?dim:white,"2D");
            activeLine(plane.active?671:743,529,50);
            return;
        }
    }else if(issue)text(295,519,12,amber,"%s",issue);
    else if(offer)text(295,519,12,accent,"Route preview");
    else if(!valid)text(295,519,12,dim,"No position");
    else if(t.demo)text(295,519,12,accent,"Route replay");
    else text(295,519,12,accent,matched&&book.phone?"Phone position":"Vehicle GPS");
    // Two discrete units, no stretch when zooming or resizing the viewport.
    const double yards[]={50,100,200,440,880,1760,3520,8800,17600,44000,88000,176000,352000};
    double s=yards[0];for(double v:yards)if(v*.9144/desired.metres<118)s=v;
    int len=std::max(1,int(s*.9144/desired.metres));
    rect(801-len,512,len,2,white);rect(801-len,506,2,7,white);rect(799,506,2,7,white);
    if(s<880)text(-(784-len),518,0,white,"%.0f yd",s);
    else text(-(784-len),518,0,white,"%.*f mi",s<1760, s/1760);
}
}
