#pragma once
#include "wire.hpp"
#include "live.hpp"
#include "history.hpp"
#include <time.h>

namespace wayline {
inline int64_t utcNow(){
    struct timespec ts={};
    return clock_gettime(CLOCK_REALTIME,&ts)==0?ts.tv_sec:0;
}
inline bool current(uint32_t stamp,int64_t now,int ttl){
    return stamp>=1700000000 && now>=stamp && now-stamp<ttl;
}
struct Geo {
    int32_t lon,lat;
    bool valid()const{
        return lon>=-180000000&&lon<=180000000&&lat>=-85000000&&lat<=85000000;
    }
    static Geo read(Buffer& b){return {b.i32(),b.i32()};}
    static Geo degrees(double x,double y){return {int32_t(lround(x*1e6)),int32_t(lround(y*1e6))};}
    double scale()const{return cos(lat*.000000017453292519943295);}
    double metres(Geo p)const{
        return hypot((p.lon-lon)*scale(),double(p.lat-lat))*.111195;
    }
};
struct Vertex {Geo p;uint32_t m;};
struct Turn {
    enum Action {Forward,SlightLeft,Left,SharpLeft,SlightRight,Right,SharpRight,UTurn,
                 Roundabout,Arrive,Plug,Transport};
    unsigned at,remain;
    uint8_t action,exit;
    char instruction[57],road[29],sign[45];
    // Bit 7 of the wire action is independent of the physical turn direction.
    // Older packets all describe left-hand traffic. A journey may cross borders.
    bool rightTraffic;
};
struct LaneGroup {
    uint32_t at;
    uint8_t lanes,mask,arrows[8];
    bool rightTraffic;
};
struct Envelope {
    uint32_t id,stamp;
    bool parse(Buffer& b,const char* magic){
        auto m=b.take(8);
        if(!m||memcmp(m,magic,8))return false;
        uint32_t c=b.u32();
        if(!b.ok||crc(b.p,b.left)!=c)return false;
        id=b.u32();stamp=b.u32();
        return b.ok&&id&&stamp>=1700000000;
    }
};
struct Route:Envelope {
    enum {MaxPoints=50000,MaxTurns=1500,MaxLanes=2048,FileLimit=1024*1024};
    unsigned count,nTurns,nLanes,length,seconds,reserve,target;
    double capacity,efficiency;
    char name[53];
    Geo sw,ne;
    Vertex line[MaxPoints];
    Turn turns[MaxTurns];
    LaneGroup junctions[MaxLanes];
    const LaneGroup* lanesAhead(double m)const{
        for(unsigned i=0;i<nLanes;i++){
            if(junctions[i].at<=m)continue;
            return junctions[i].at<=m+950?&junctions[i]:nullptr;
        }
        return nullptr;
    }
    bool parse(const uint8_t* data,size_t n){
        Buffer b(data,n);
        if(n>FileLimit||!Envelope::parse(b,"WLROUTE1"))return false;
        count=b.u32();nTurns=b.u16();nLanes=b.u16();length=b.u32();seconds=b.u32();
        capacity=b.u16()*.001;efficiency=b.u16()*.001;
        reserve=b.u8();target=b.u8();
        if(!b.string(name,sizeof name,b.u8())||!name[0]||
           count<2||count>MaxPoints||nTurns<1||nTurns>MaxTurns||nLanes>MaxLanes||
           !length||length>5000000||!seconds||seconds>604800||
           capacity<10||capacity>50||efficiency<1||efficiency>8||
           reserve>100||target<5||target>100)return false;
        for(unsigned i=0;i<count;i++){
            Vertex& v=line[i];
            v.p=Geo::read(b);v.m=b.u32();
            if(!b.ok||!v.p.valid()||v.m>length||(!i&&v.m)||(i&&v.m<line[i-1].m))return false;
            if(!i)sw=ne=v.p;
            sw={std::min(sw.lon,v.p.lon),std::min(sw.lat,v.p.lat)};
            ne={std::max(ne.lon,v.p.lon),std::max(ne.lat,v.p.lat)};
            if(i){
                Geo prev=line[i-1].p;
                double d=hypot((prev.lon-v.p.lon)*v.p.scale(),double(prev.lat-v.p.lat))*.111195;
                if(d>2000.+2.*(v.m-line[i-1].m))return false;
            }
        }
        if(line[count-1].m!=length)return false;
        for(unsigned i=0;i<nTurns;i++){
            Turn& t=turns[i];
            t.at=b.u32();t.remain=b.u32();t.action=b.u8();t.exit=b.u8();
            t.rightTraffic=t.action&128;t.action&=127;
            if(t.at>length||t.remain>seconds||t.action>Turn::Transport||
               (i&&(t.at<turns[i-1].at||t.remain>turns[i-1].remain)))return false;
            if(!b.string(t.instruction,sizeof t.instruction,b.u8())||!t.instruction[0]||
               !b.string(t.road,sizeof t.road,b.u8())||!b.string(t.sign,sizeof t.sign,b.u8()))return false;
        }
        for(unsigned i=0;i<nLanes;i++){
            LaneGroup& l=junctions[i];
            l.at=b.u32();l.lanes=b.u8();l.mask=b.u8();
            l.rightTraffic=l.lanes&128;l.lanes&=127;
            if(l.at>length||(i&&l.at<junctions[i-1].at)||l.lanes<2||l.lanes>8||
               !l.mask||l.mask>=(1u<<l.lanes))return false;
            for(int j=0;j<l.lanes;j++)l.arrows[j]=b.u8();
        }
        const Turn& end=turns[nTurns-1];
        return b.finished()&&end.action==Turn::Arrive&&end.at==length&&end.remain==0;
    }
    unsigned index(double m)const{
        unsigned a=0,z=count-1;
        while(z-a>1){unsigned j=(a+z)/2;if(line[j].m<=m)a=j;else z=j;}
        return a;
    }
    Geo point(double m)const{
        if(m>=length)return line[count-1].p;
        unsigned i=index(m);
        const Vertex& a=line[i]; const Vertex& b=line[i+1];
        double f=limit((m-a.m)/std::max(1u,b.m-a.m),0,1);
        return {int32_t(lround(a.p.lon+f*(b.p.lon-a.p.lon))),int32_t(lround(a.p.lat+f*(b.p.lat-a.p.lat)))};
    }
    int next(double m)const{
        unsigned i=0;
        while(i+1<nTurns&&turns[i].at<=m+6)i++;
        return int(i);
    }
    double duration(double m)const{
        unsigned pos=0,time=seconds;
        for(unsigned i=0;i<nTurns;i++){
            const Turn& t=turns[i];
            if(m<t.at)return time+(double(t.remain)-time)*limit((m-pos)/(t.at-pos),0,1);
            pos=t.at;time=t.remain;
        }
        return 0;
    }
    double match(Geo here,double from,double to,double& away)const{
        double scale=here.scale(),progress=0,best=1e30;
        for(unsigned i=index(from);i+1<count&&line[i].m<=to;i++){
            const Vertex& a=line[i]; const Vertex& b=line[i+1];
            double x=(here.lon-a.p.lon)*scale, y=here.lat-a.p.lat;
            double dx=(b.p.lon-a.p.lon)*scale,dy=b.p.lat-a.p.lat;
            if(!dx&&!dy)continue;
            double u=limit((x*dx+y*dy)/(dx*dx+dy*dy),0,1);
            double m=a.m+(b.m-a.m)*u;
            if(m<from||m>to)continue;
            x-=u*dx;y-=u*dy;
            double d=x*x+y*y;
            if(d<best){progress=m;best=d;}
        }
        away=sqrt(best)*.111195;
        return progress;
    }
};
struct Incident {unsigned start,end,delay;char label[49];};
struct Station {
    Geo p;
    unsigned at,kw,total,free,seen,flags,minutes,target;
    char name[45];
    bool partial()const{return flags&1;}
    bool planned()const{return flags&2;}
    bool known(int64_t now)const{return total&&free<=total&&current(seen,now,900);}
};
struct Section {
    uint32_t end;
    int32_t net,low,high,span; // Hundredths of Wh from previous edge
    unsigned band;
};
struct Feed:Envelope {
    enum {MaxIncidents=64,MaxStops=64,MaxSections=224};
    unsigned traffic,nReports,nStops;
    unsigned sections,profile;
    Section road[MaxSections];
    Incident reports[MaxIncidents];
    Station stops[MaxStops];
    bool parse(const uint8_t* data,size_t n,const Route& r){
        Buffer b(data,n);
        if(n>32768||!Envelope::parse(b,"WLFEEDS1")||id!=r.id)return false;
        traffic=b.u32();nReports=b.u8();nStops=b.u8();
        if(nReports>MaxIncidents||nStops>MaxStops||traffic>stamp||(!traffic&&nReports))return false;
        for(unsigned i=0;i<nReports;i++){
            Incident& t=reports[i];
            t.start=b.u32();t.end=b.u32();t.delay=b.u16();
            if(t.start>=t.end||t.end>r.length||t.delay>43200||(i&&t.start<reports[i-1].start)||
                !b.string(t.label,sizeof t.label,b.u8()))return false;
        }
        for(unsigned i=0;i<nStops;i++){
            Station& s=stops[i];s.p=Geo::read(b);s.at=b.u32();
            s.kw=b.u16();s.total=b.u16();s.free=b.u16();s.seen=b.u32();
            s.flags=b.u8();s.minutes=b.u16();s.target=b.u8();
            if(!s.p.valid()||s.at>r.length||s.kw>1000||s.total>10000||
               (s.free!=65535&&(s.free>s.total||!s.seen||!s.total))||s.seen>stamp||
               s.flags>3||s.minutes>1440||s.target>100||(i&&s.at<stops[i-1].at)||
               !b.string(s.name,sizeof s.name,b.u8())||!s.name[0])return false;
        }
        sections=profile=0;
        if(b.left){
            auto magic=b.take(4);
            if(!magic||memcmp(magic,"WLE1",4))return false;
            sections=b.u16();profile=b.u8();
            if(!sections||sections>MaxSections||profile>3)return false;
            unsigned before=0;
            for(unsigned i=0;i<sections;i++){
                Section& a=road[i];
                a.end=b.u32();a.net=b.i32();a.low=b.i32();a.high=b.i32();a.span=b.i32();a.band=b.u8();
                // Quantisation permits one unit of error at a span boundary.
                if(a.end<=before||a.end>r.length||a.band>4||a.low< -100000000||a.low>0||
                   a.high<0||a.high>100000000||a.net<a.low||a.net>a.high||
                   a.span<a.high||a.span>a.high-a.low+1||int64_t(a.span)>int64_t(a.end-before)*600+50000)return false;
                before=a.end;
            }
            if(before!=r.length)return false;
        }
        return b.finished();
    }
    bool forecastCurrent(int64_t now)const{return sections&&current(stamp,now,profile&1?7200:43200);}
    bool trafficFresh(int64_t now)const{return current(stamp,now,330)&&current(traffic,now,330);}
    double delay(double m,int64_t now)const{
        if(!trafficFresh(now))return 0;
        double seconds=0,last=m;
        for(unsigned i=0;i<nReports;i++){
            const Incident& r=reports[i];
            if(r.end<=last)continue;
            seconds+=r.delay*(r.end-std::max(last,double(r.start)))/(r.end-r.start);
            last=r.end;
        }
        return seconds;
    }
    const Station* upcoming(double m)const{
        for(unsigned i=0;i<nStops;i++)if(stops[i].planned()&&stops[i].at+30>=m)return &stops[i];
        return nullptr;
    }
    unsigned dwell(double m)const{
        unsigned mins=0;
        for(unsigned i=0;i<nStops;i++)if(stops[i].planned()&&stops[i].at+30>=m)mins+=stops[i].minutes;
        return mins;
    }
};
// The route and its dynamic updates are distinct files. Manager publishes each
// by atomic rename. A corrupt replacement cannot overwrite an accepted record.
struct RouteBook {
    enum {Slots=3};
    struct Entry {
        uint32_t crc,id,stamp;
        bool valid;
        char name[53];
    };
    Entry entries[Slots]={};
    uint8_t bytes[Route::FileLimit];
    Route routes[2];
    Feed feeds[2];
    int selected=-1,front=0,feedFront=0;
    bool preview=false,onboard=false,manual=false,problem=false,feedProblem=false,waiting=false;
    uint32_t seenFeed=0,rev=0,dismissedThrough=0;
    void freeDrive(){
        // Leave every file selectable, but suppress the same old phone trip
        // on each rescan. A newer transfer can still become the active trip.
        for(const auto& entry:entries)
            if(entry.valid)dismissedThrough=std::max(dismissedThrough,entry.stamp);
        preview=onboard=manual=false;selected=-1;feedProblem=false;reset();
    }
    double progress=0;
    int64_t utc=0;
    uint64_t fixAt=0,lastGPS=0,reacquireAt=0;
    double reacquireAtMetres=0;
    uint32_t phoneStamp=0;
    unsigned levelCode=255;
    double phoneLevel()const{
        if(levelCode>201||!current(phoneStamp,utc,10)||waiting)return NAN;
        return levelCode>100?levelCode-101:levelCode;
    }
    bool off=false,phone=false,matched=false;
    const Route* active()const{return preview||selected>=0?&routes[front]:nullptr;}
    const Feed* feed()const{
        return !onboard&&active()&&feeds[feedFront].id==active()->id?&feeds[feedFront]:nullptr;
    }
    bool ready(uint64_t now)const{
        return active()&&matched&&!off&&!waiting&&fixAt&&now>=fixAt&&now-fixAt<8000;
    }
    void reset(){
        progress=0;fixAt=0;lastGPS=0;reacquireAt=0;phoneStamp=0;levelCode=255;off=phone=matched=waiting=false;
        seenFeed=0;feeds[feedFront].id=0;++rev;
    }
    static const char* name(int slot){
        static const char* names[]={"route0.wlr","route1.wlr","route2.wlr"};
        return names[slot];
    }
    void scan(const char* dir,int64_t now){
        utc=now;problem=false;
        int newest=-1;
        for(int i=0;i<Slots;i++){
            Entry& entry=entries[i];
            uint8_t header[20];
            FILE* f=fileAt(dir,name(i));
            if(!f){entry={};continue;}
            bool ok=fread(header,1,sizeof header,f)==sizeof header;
            fclose(f);
            if(!ok||memcmp(header,"WLROUTE1",8)){problem=true;entry={};continue;}
            uint32_t c=le32(header+8),id=le32(header+12),stamp=le32(header+16);
            if(entry.crc!=c||entry.id!=id||entry.stamp!=stamp||!entry.valid){
                size_t n=readFile(dir,name(i),bytes,sizeof bytes);
                Route& candidate=routes[1-front];
                if(!candidate.parse(bytes,n)||candidate.id!=id||candidate.stamp!=stamp||
                   le32(bytes+8)!=c){
                    problem=true;entry={};continue;
                }
                entry={c,id,stamp,true,{}};
                memcpy(entry.name,candidate.name,sizeof entry.name);
            }
            if(newest<0||stamp>entries[newest].stamp)newest=i;
        }
        if(preview){
            if(!onboard)scanFeed(dir,"preview.wlf");
            return;
        }
        if(!manual&&newest>=0&&dismissedThrough){
            if(entries[newest].stamp<=dismissedThrough)return;
            dismissedThrough=0;
        }
        if(selected>=0&&!entries[selected].valid){
            if(problem)return;
            manual=false;
        }
        int want=manual?selected:newest;
        if(want<0){
            if(selected>=0){selected=-1;reset();}
            return;
        }
        if(!active()||active()->id!=entries[want].id||active()->stamp!=entries[want].stamp||
           selected!=want||activeCrc!=entries[want].crc){
            size_t n=readFile(dir,name(want),bytes,sizeof bytes);
            Route& candidate=routes[1-front];
            if(!candidate.parse(bytes,n)||le32(bytes+8)!=entries[want].crc){problem=true;return;}
            selected=want;front=1-front;activeCrc=entries[want].crc;reset();
        }
        scanFeed(dir,"updates.wlf");
    }
    void scanFeed(const char* dir,const char* path){
        feedProblem=false;
        if(!active()||onboard)return;
        FILE* uf=fileAt(dir,path);
        if(!uf){
            if(feed()){feeds[feedFront].id=0;seenFeed=0;++rev;}
            return;
        }
        uint8_t h[20];
        bool ok=fread(h,1,sizeof h,uf)==sizeof h;
        fclose(uf);
        if(!ok||memcmp(h,"WLFEEDS1",8)){feedProblem=true;return;}
        if(le32(h+12)!=active()->id)return;
        if(seenFeed==le32(h+8)&&feed())return;
        size_t n=readFile(dir,path,bytes,32768);
        Feed& candidate=feeds[1-feedFront];
        if(!candidate.parse(bytes,n,*active())||le32(bytes+8)!=le32(h+8)||
           (preview&&(candidate.nStops||candidate.sections||candidate.stamp<active()->stamp||
                      !candidate.traffic||candidate.traffic<active()->stamp))||
           (feed()&&candidate.stamp<feed()->stamp)){
            feedProblem=true;return;
        }
        seenFeed=le32(h+8);feedFront=1-feedFront;++rev;
    }
    uint32_t activeCrc=0;
    // A requested route is staged separately. The viewer checks the current
    // GPS fix before accepting it for an explicit Navigate or Use route action.
    bool loadOffer(const char* dir,Route& r,uint32_t id,unsigned requested,Geo from,Geo to,int64_t now){
        uint8_t h[20];
        FILE* file=fileAt(dir,"preview.wlr");
        if(!file)return false;
        bool valid=fread(h,1,sizeof h,file)==sizeof h&&!memcmp(h,"WLROUTE1",8)&&le32(h+12)==id;
        fclose(file);
        if(!valid)return false;
        size_t n=readFile(dir,"preview.wlr",bytes,sizeof bytes);
        return r.parse(bytes,n)&&r.id==id&&r.stamp+2>=requested&&current(r.stamp,now+2,60)&&
               from.metres(r.line[0].p)<=150&&to.metres(r.line[r.count-1].p)<=500;
    }
    // A local calculation has no preview file on the phone. Save only its
    // accepted geometry to private app storage for a one-use viewer return.
    // Reuse the existing WLROUTE1 reader, limits, and checksum on restore.
    bool cacheLocal(const char* dir,uint32_t& checksum){
        if(!onboard||!preview||!active())return false;
        const Route& r=*active();
        if(r.nLanes||r.count>Route::MaxPoints||r.nTurns>Route::MaxTurns)return false;
        size_t pos=12;
        memcpy(bytes,"WLROUTE1",8);
        auto put=[&](uint32_t n,int width=4){
            for(int k=0;k<width;++k){
                if(pos<sizeof bytes)bytes[pos]=uint8_t(n);
                ++pos;n>>=8;
            }
        };
        auto label=[&](const char* value){
            size_t n=strlen(value);
            put(uint32_t(n),1);
            if(n<=sizeof bytes&&pos<=sizeof bytes-n)memcpy(bytes+pos,value,n);
            pos+=n;
        };
        put(r.id);put(r.stamp);put(r.count);put(r.nTurns,2);put(0,2);put(r.length);put(r.seconds);
        put(uint32_t(lround(r.capacity*1000)),2);put(uint32_t(lround(r.efficiency*1000)),2);
        put(r.reserve,1);put(r.target,1);label(r.name);
        for(unsigned i=0;i<r.count;i++){
            auto& p=r.line[i];put(p.p.lon);put(p.p.lat);put(p.m);
        }
        for(unsigned i=0;i<r.nTurns;i++){
            auto& t=r.turns[i];put(t.at);put(t.remain);put(t.action|(t.rightTraffic?128:0),1);put(t.exit,1);
            label(t.instruction);label(t.road);label(t.sign);
        }
        if(pos>sizeof bytes)return false;
        checksum=crc(bytes+12,pos-12);
        for(int k=0;k<4;++k)bytes[8+k]=uint8_t(checksum>>(8*k));
        return storeFile(dir,"offline.wlb",bytes,pos);
    }
    // A one-use return from the same Manager service can only reopen the
    // exact bytes the driver accepted. No pins, searches or requests are
    // replayed, and a newer phone trip keeps priority.
    bool restoreOffer(const char* dir,uint32_t id,uint32_t stamp,uint32_t checksum,bool local=false){
        if(!id||!stamp||preview||(active()&&active()->stamp>stamp))return false;
        Route& candidate=routes[1-front];
        size_t n=readFile(dir,local?"offline.wlb":"preview.wlr",bytes,sizeof bytes);
        if(n<20||le32(bytes+8)!=checksum||!candidate.parse(bytes,n)||
           candidate.id!=id||candidate.stamp!=stamp)return false;
        activeCrc=checksum;front=1-front;
        preview=true;onboard=local;manual=false;selected=-1;reset();
        return true;
    }
    void accept(const Route& offer,uint32_t checksum=0,bool local=false){
        activeCrc=checksum;
        routes[1-front]=offer;front=1-front;
        preview=true;onboard=local;manual=false;selected=-1;reset();
    }
    void choose(int slot,const char* dir){
        if(slot>=Slots||slot< -1||(slot>=0&&!entries[slot].valid))return;
        dismissedThrough=0;preview=onboard=false;manual=slot>=0;
        // Force revalidation from disk, even after a change in the file list.
        selected=-1;reset();
        if(manual){selected=slot;activeCrc=~entries[slot].crc;}
        scan(dir,utc);
        if(slot>=0&&manual&&(selected<0||activeCrc!=entries[slot].crc)){
            selected=-1;manual=false;
        }
    }
    void locate(const Fix& f,uint64_t now,double initialLimit=INFINITY){
        if(!active()||!f.valid(now)||f.at<=lastGPS||(matched&&f.at<fixAt))return;
        lastGPS=f.at;
        Geo point=Geo::degrees(f.lon,f.lat);
        const Route& r=*active();
        const bool known=matched&&fixAt;
        uint64_t elapsed=known?f.at-fixAt:0;
        // Prefer continuity after a tunnel. A parallel carriageway is often
        // closer than the correct part of an out-and-back itinerary.
        double from=known?std::max(0.,progress-55):0.;
        double to=known?progress+90+std::min<uint64_t>(20000,elapsed)*.055:std::min(double(r.length),initialLimit);
        if(!known&&!manual&&point.metres(r.line[0].p)<75)
            to=std::min(to,240.);
        double away=0,m=r.match(point,from,to,away);
        if(known&&away>65&&elapsed>20000){
            // A genuine long outage can end well outside the local window.
            // Confirm a plausible new position on two distinct fixes.
            m=r.match(point,from,progress+90+elapsed*.055,away);
            if(away<=65){
                if(!reacquireAt||f.at-reacquireAt>6500||fabs(m-reacquireAtMetres)>85+.055*(f.at-reacquireAt)){
                    reacquireAt=f.at;reacquireAtMetres=m;off=true;phone=false;return;
                }
                if(f.at-reacquireAt<700)return;
            }
        }
        reacquireAt=0;
        if(away>65||(known&&m<progress-25)){off=true;phone=false;return;}
        progress=known?std::max(progress,m):m;
        matched=true;off=false;phone=false;fixAt=f.at;
        if(!current(phoneStamp,utc,10))waiting=false;
    }
    // Optional signed companion event. A route ID and progress in metres
    // replace sending GPS coordinates or writing a file every few seconds.
    bool event(const char* v,int64_t wall,uint64_t now){
        if(onboard||!active()||!v)return false;
        int n=int(strlen(v));
        if(n!=22&&n!=24)return false;
        uint32_t parts[4]={};
        for(int i=0;i<n;i++){
            char c=v[i];
            int digit=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;
            if(digit<0)return false;
            int field=i<22?i/8:3;
            parts[field]=parts[field]*16+digit;
        }
        uint32_t stamp=parts[1],m=parts[2];
        if(parts[0]!=active()->id||stamp<=phoneStamp||stamp<active()->stamp||
           !current(stamp,wall,8)||(m>active()->length&&m!=0xffffff))return false;
        if(n==24&&parts[3]>201&&parts[3]!=255)return false;
        phoneStamp=stamp;levelCode=n==24?parts[3]:255;
        if(m==0xffffff){waiting=true;levelCode=255;return true;}
        waiting=false;
        if(lastGPS && now>=lastGPS && now-lastGPS<5000)return false;
        // The event clock is the GPS acquisition, not its delivery. Never
        // give a delayed sample a new eight-second guidance lifetime.
        uint64_t age=uint64_t(wall-stamp)*1000,measured=now>age?now-age:1;
        if(matched&&(measured<fixAt||m<progress-50||m>progress+150+.055*(measured-fixAt)))return false;
        progress=matched?std::max(progress,double(m)):double(m);
        matched=phone=true;off=false;fixAt=measured;reacquireAt=0;return true;
    }
};
}
