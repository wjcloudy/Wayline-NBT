#include "router.hpp"
#include <new>

namespace wayline {
namespace offline {
const char* reason(Result r){
    switch(r){
    case Idle:return "Offline route";
    case Searching:return "Finding an offline route";
    case Ready:return "Offline guidance";
    case Missing:return "No routing file";
    case Bad:return "Check uk.wlg";
    case OriginFar:return "No road near GPS fix";
    case DestinationFar:return "Check the entrance";
    case NoPath:return "No connecting road";
    case TooLarge:return "Try a closer stop";
    case Cancelled:return "Cancelled";
    case TooClose:return "Already nearby";
    }
    return "No offline route";
}
namespace {
typedef uint32_t U;
constexpr U none=~0u,reverse=1u<<31,page=8192;
constexpr U maxVisit=32768,maxLegs=12000;
constexpr int grid=5000;
struct Header {
    const atlas::Region* region=nullptr;
    U date=0,endRows=0,endShapes=0,endNames=0,endIndex=0,size=0;
    Result load(int fd){
        if(fd<0)return Missing;
        uint8_t h[64];
        if(lseek(fd,0,SEEK_SET)!=0||!readExact(fd,h,sizeof h)||
           !(region=atlas::identify(h,'R'))||
           crc(h,60)!=le32(h+60))return Bad;
        date=le32(h+8);
        endRows=le32(h+24);endShapes=le32(h+28);endNames=le32(h+32);
        endIndex=le32(h+36);size=le32(h+40);
        const U nodes=le32(h+12),arcs=le32(h+20);
        if(date<20200101||date>21001231||!nodes||!le32(h+16)||
           uint64_t(nodes)*8+uint64_t(arcs)*12!=endRows||
           endRows>=endShapes||endShapes>=endNames||endNames>=endIndex||endIndex>=size||
           size>2040u*1024*1024||(endIndex-endNames)%8||(endIndex-endNames)<16||
           (size-endIndex)%4)return Bad;
        U expected=64+((size+page-1)/page)*(page+4);
        return lseek(fd,0,SEEK_END)==off_t(expected)?Ready:Bad;
    }
};
struct Record {U id,dist,parent,mid,position;};
struct Search {
    U table[maxVisit*2],queue[maxVisit],size,count;
    Record nodes[maxVisit];
    void clear(){memset(table,255,sizeof table);size=count=0;}
    U find(U node,bool add){
        U pos=((node>>2)*2654435761u)>>(32-16);
        while(table[pos]!=none&&nodes[table[pos]].id!=node)pos=(pos+1)&(maxVisit*2-1);
        if(table[pos]==none&&add&&count<maxVisit){
            nodes[count]={node,none,none,none,none};
            table[pos]=count++;
        }
        return table[pos];
    }
    void set(U pos,U k){queue[pos]=k;nodes[k].position=pos;}
    bool relax(U node,U cost,U via=none,U mid=none){
        U k=find(node,true);
        if(k==none)return false;
        auto& n=nodes[k];
        if(cost>=n.dist)return true;
        if(n.dist!=none&&n.position==none)return false;
        n.parent=via;n.dist=cost;n.mid=mid;
        U p=n.position==none?size++:n.position;
        while(p){
            U up=(p-1)/2;
            if(nodes[queue[up]].dist<=cost)break;
            set(p,queue[up]);p=up;
        }
        set(p,k);
        return true;
    }
    U minimum()const{return size?nodes[queue[0]].dist:none;}
    U pop(){
        U result=queue[0],last=queue[--size],p=0;
        while(2*p+1<size){
            U child=p*2+1;
            if(child+1<size&&nodes[queue[child+1]].dist<nodes[queue[child]].dist)++child;
            if(nodes[last].dist<=nodes[queue[child]].dist)break;
            set(p,queue[child]);p=child;
        }
        if(size)set(p,last);
        nodes[result].position=none;
        return result;
    }
};
struct Shape {
    U ref[2],name,seconds10,count,flags,choices[2],exits[2];
    Geo p[98];
    double length;
};
struct Snap {
    double distance=1e10,along=0,length=0,angle=0;
    U ref[2]={none,none},id=none,ds=0,part=0;
    Geo p={};
};
struct Row {U token,first,n,back;};
struct Arc {U dest,weight,via;};
double bearing(Geo a,Geo b){return atan2((b.lon-a.lon)*a.scale(),double(b.lat-a.lat));}
double angleBetween(double a,double b){return atan2(sin(b-a),cos(b-a));}
struct Engine {
    Header h;
    bool inArea(Geo p)const{return h.region->roadBounds(p.lon,p.lat);}
    struct Block{U index;uint8_t bytes[page+4];};
    Block cache[256];
    Search fw,bw;
    Snap start,end,nearby[12];
    U candidates=0;
    // Keep the best point on each distinct road, without duplicating a
    // section indexed by two adjacent grid squares.
    void consider(Snap candidate){
        U i=0;
        while(i<candidates&&nearby[i].id!=candidate.id)++i;
        if(i<candidates&&nearby[i].distance<=candidate.distance)return;
        if(i==candidates){
            if(candidates<12)++candidates;
            else if(nearby[--i].distance<=candidate.distance)return;
        }
        while(i>0&&nearby[i-1].distance>candidate.distance){
            nearby[i]=nearby[i-1];--i;
        }
        nearby[i]=candidate;
    }
    U chain[maxVisit],path[maxLegs],length;
    int fd;
    Stats* stats;
    Stop stopped;
    void* user;
    Result error;
    bool fail(Result result=Bad){error=result;return false;}
    bool read(U offset,uint8_t* out,U bytes){
        if(offset>h.size||bytes>h.size-offset)return fail();
        while(bytes){
            const U index=offset/page,local=offset%page;
            Block& b=cache[index%256];
            if(b.index!=index){
                if(stopped&&stopped(user))return fail(Cancelled);
                if(++stats->pages>18000)return fail(TooLarge);
                off_t pos=off_t(64+index*(page+4));
                if(lseek(fd,pos,SEEK_SET)!=pos||!readExact(fd,b.bytes,page+4)||
                   crc(b.bytes,page)!=le32(b.bytes+page))return fail();
                b.index=index;
            }
            U n=std::min(page-local,bytes);
            memcpy(out,b.bytes+local,n);offset+=n;out+=n;bytes-=n;
        }
        return true;
    }
    bool row(U id,Row& r){
        uint8_t v[8];
        if(id%4||id>h.endRows-8||!read(id,v,8))return fail(error);
        r={le32(v),id+8,le16(v+4),le16(v+6)};
        if(r.n>4096||r.back>4096||r.n+r.back>(h.endRows-r.first)/12||
           (r.token&~reverse)>=h.endShapes-h.endRows)return fail();
        return true;
    }
    bool arc(U id,const Row& r,U j,Arc& a){
        uint8_t v[12];
        if(!read(r.first+12*j,v,12))return false;
        a={le32(v),le32(v+4),le32(v+8)};
        if(a.dest<r.first+12*(r.n+r.back)||a.dest>h.endRows-8||a.dest%4||
           (a.via!=none&&(a.via>=id||a.via%4))||!a.weight||a.weight>100000000)return fail();
        return true;
    }
    bool var(U& pos,int& out){
        U n=0;
        for(U i=0;i<4;++i){
            uint8_t v;
            if(pos>=h.endShapes||!read(pos++,&v,1))return fail(error);
            n|=U(v&127)<<(i*7);
            if(!(v&128)){
                if(n>220000)return fail();
                out=n&1?-int(n>>1)-1:int(n>>1);return true;
            }
        }
        return fail();
    }
    bool shape(U id,Shape& s){
        U pos=h.endRows+id;
        uint8_t b[28];
        if(id>=h.endShapes-h.endRows||h.endShapes-pos<28||!read(pos,b,28))return fail(error);
        pos+=28;
        s.ref[0]=le32(b);s.ref[1]=le32(b+4);s.name=le32(b+8);s.seconds10=le16(b+12);
        s.count=b[14];s.flags=b[15];s.length=0;
        if(s.count<2||s.count>97||!s.seconds10||s.flags>31||s.name>=h.endNames-h.endShapes||
           (s.ref[0]==none&&s.ref[1]==none))return fail();
        for(U i=0;i<2;++i){
            s.choices[i]=b[16+2*i];s.exits[i]=b[17+2*i];
            if((s.ref[i]!=none&&(s.ref[i]>h.endRows-8||s.ref[i]%4))||s.exits[i]>15||(s.exits[i]&6)==6)return fail();
        }
        Buffer reader(b+20,8);s.p[0]=Geo::read(reader);
        if(!inArea(s.p[0]))return fail();
        for(U j=1;j<s.count;++j){
            int x,y;
            if(!var(pos,x)||!var(pos,y))return false;
            Geo prev=s.p[j-1];
            s.p[j]={prev.lon+x,prev.lat+y};
            if(!inArea(s.p[j]))return fail();
            s.length+=prev.metres(s.p[j]);
        }
        return (s.length>0&&s.length<=5001)||fail();
    }
    bool name(U offset,char* road){
        uint8_t n=0;
        if(!read(h.endShapes+offset,&n,1))return false;
        if(n>28||n>=h.endNames-h.endShapes-offset)return fail();
        if(!read(h.endShapes+offset+1,reinterpret_cast<uint8_t*>(road),n))return false;
        for(U i=0;i<n;i++)if(road[i]<32||road[i]>126)return fail();
        road[n]=0;return true;
    }
    bool locate(Geo p,Snap& snap,bool origin){
        if(!inArea(p))return fail(origin?OriginFar:DestinationFar);
        const double scale=p.scale();
        const int x=p.lon-h.region->gridWest(),y=p.lat-h.region->gridSouth();
        U visited=0;
        double priority=1e9;
        // Conservatively bound the cells within 125 metres at this latitude.
        const int pad=origin?660:1150,dx=int(ceil(pad/scale));
        for(int ix=std::max(0,(x-dx)/grid);ix<=(x+dx)/grid;ix++)
        for(int iy=std::max(0,(y-pad)/grid);iy<=(y+pad)/grid;iy++){
            U k=U(ix)*4096+U(iy),lo=0,hi=(h.endIndex-h.endNames)/8-1;
            uint8_t data[16];
            while(lo<hi){
                U mid=(lo+hi)/2;
                if(!read(h.endNames+mid*8,data,8))return false;
                if(le32(data)<k)lo=mid+1;
                else hi=mid;
            }
            if(lo+1>=(h.endIndex-h.endNames)/8)continue;
            if(!read(h.endNames+lo*8,data,16))return false;
            if(le32(data)!=k)continue;
            const U low=le32(data+4),high=le32(data+12);
            if(low%4||high%4||low>high||high>h.size-h.endIndex||le32(data+8)<=k)return fail();
            for(U i=low;i<high;i+=4){
                uint8_t buf[4];
                if(++visited>50000)return fail(TooLarge);
                if(!read(h.endIndex+i,buf,4))return false;
                U id=le32(buf);Shape s;
                if(!shape(id,s))return false;
                if(!origin&&(s.flags&(4|8)))continue; // never end at a motorway or slip road
                double along=0;
                for(U j=1;j<s.count;j++){
                    Geo a=s.p[j-1],b=s.p[j];
                    double u=(b.lon-a.lon)*scale,v=b.lat-a.lat,L=u*u+v*v;
                    if(L==0)continue;
                    double t=limit(((p.lon-a.lon)*scale*u+(p.lat-a.lat)*v)/L,0.,1.);
                    double dist=hypot((p.lon-a.lon)*scale-u*t,p.lat-a.lat-v*t)*.111195;
                    double piece=a.metres(b);
                    double bias=0;
                    const double direction=atan2(u,v);
                    if(origin&&std::isfinite(heading)){
                        double dot=cos(direction-heading);
                        if(s.ref[0]==none)dot=-dot;
                        else if(s.ref[1]!=none)dot=fabs(dot);
                        bias=12.*(1.-dot);
                    }
                    if(dist<=(origin?65:120)&&(origin?dist+bias<priority:
                       candidates<12||dist<nearby[11].distance)){
                        Snap candidate;
                        candidate.distance=dist;candidate.along=along+t*piece;
                        candidate.length=s.length;candidate.part=j;candidate.angle=direction;candidate.id=id;
                        candidate.ref[0]=s.ref[0];candidate.ref[1]=s.ref[1];candidate.ds=s.seconds10;
                        candidate.p={int32_t(lround(a.lon+t*(b.lon-a.lon))),int32_t(lround(a.lat+t*(b.lat-a.lat)))};
                        if(origin){snap=candidate;priority=dist+bias;}
                        else consider(candidate);
                    }
                    along+=piece;
                }
            }
        }
        if(!origin&&candidates)snap=nearby[0];
        return snap.id!=none||fail(origin?OriginFar:DestinationFar);
    }
    double heading;
    bool branch(U id,bool back,U target,Arc& out){
        Row r;
        if(!row(id,r))return false;
        U low=back?r.n:0,high=back?r.n+r.back:r.n;
        for(U i=low;i<high;i++){
            if(!arc(id,r,i,out))return false;
            if(out.dest==target)return true;
        }
        return fail();
    }
    bool emit(U src,U to,U mid,unsigned depth=0){
        if(depth>128||length>=maxLegs)return fail(TooLarge);
        if(mid==none){path[length++]=to;return true;}
        if(mid>=std::min(src,to))return fail();
        Arc up,down;
        if(!branch(mid,true,src,down)||!branch(mid,false,to,up))return false;
        return emit(src,mid,down.via,depth+1)&&emit(mid,to,up.via,depth+1);
    }
    bool solve(bool retry=false){
        length=0;
        if(start.id==end.id){
            U dir=start.along>end.along;
            if(start.ref[dir]==none)return fail(NoPath);
            path[length++]=start.ref[dir];return true;
        }
        fw.clear();bw.clear();
        for(int d=0;d<2;d++){
            if(start.ref[d]!=none){
                double fraction=start.along/start.length;
                U cost=U(lround((d?fraction:1.-fraction)*start.ds));
                if(std::isfinite(heading)&&cos(start.angle-heading)*(d?-1:1)<-.35)cost+=130;
                fw.relax(start.ref[d],cost);
            }
            // The last arc is paid in full by CH, so subtract its untravelled
            // part. A non-negative common offset keeps Dijkstra valid. Only
            // use other endpoints if there is no path to the nearest road.
            for(U i=retry?1:0;i<(retry?candidates:1);++i){
                const Snap& goal=nearby[i];
                if(goal.ref[d]==none||goal.id==start.id)continue;
                double fraction=goal.along/goal.length;
                U tail=U(lround((d?fraction:1.-fraction)*goal.ds));
                U penalty=retry?U(lround(100.*goal.distance)):0;
                bw.relax(goal.ref[d],(retry?65535:goal.ds)-tail+penalty);
            }
        }
        U best=none,join=none;
        while(fw.minimum()<best||bw.minimum()<best){
            bool backwards=bw.minimum()<fw.minimum();
            Search& s=backwards?bw:fw;
            Search& other=backwards?fw:bw;
            U k=s.pop();
            const auto& top=s.nodes[k];
            U match=other.find(top.id,false);
            if(match!=none&&other.nodes[match].dist<best-top.dist){
                best=other.nodes[match].dist+top.dist;
                join=top.id;
            }
            Row r;
            if(!row(top.id,r))return false;
            U lo=backwards?r.n:0,hi=backwards?r.n+r.back:r.n;
            for(U i=lo;i<hi;i++){
                Arc a;
                if(!arc(top.id,r,i,a))return false;
                if(top.dist>200000000||a.weight>best-top.dist)continue;
                if(!s.relax(a.dest,top.dist+a.weight,k,a.via))return fail(TooLarge);
            }
            if(!(++stats->visited%128)&&stopped&&stopped(user))return fail(Cancelled);
        }
        if(join==none){
            if(!retry&&candidates>1)return solve(true);
            return fail(NoPath);
        }
        U m=0;
        for(U k=fw.find(join,false);k!=none;k=fw.nodes[k].parent)chain[m++]=k;
        if(!m)return fail();
        path[length++]=fw.nodes[chain[--m]].id;
        while(m){
            const auto& part=fw.nodes[chain[--m]];
            if(!emit(path[length-1],part.id,part.mid))return false;
        }
        for(U k=bw.find(join,false);k!=none&&bw.nodes[k].parent!=none;k=bw.nodes[k].parent){
            const auto& part=bw.nodes[k];
            if(!emit(part.id,bw.nodes[part.parent].id,part.mid))return false;
        }
        if(!length)return fail();
        if(retry){
            for(U i=1;i<candidates;i++){
                if(path[length-1]==nearby[i].ref[0]||path[length-1]==nearby[i].ref[1]){
                    end=nearby[i];return true;
                }
            }
            return fail();
        }
        return true;
    }
    bool turn(Route& r,U offset,U ds,int type,const char* text,U nameID){
        if(r.nTurns>=Route::MaxTurns)return fail(TooLarge);
        Turn& t=r.turns[r.nTurns++];
        t.at=offset;t.remain=ds/10;t.action=uint8_t(type);t.exit=0;t.rightTraffic=!h.region->left;
        snprintf(t.instruction,sizeof t.instruction,"%s",text);t.sign[0]=0;
        return name(nameID,t.road);
    }
    bool trace(Route& r){
        r.count=r.nTurns=r.nLanes=0;
        double total=0;
        U duration=0,prevFlags=0,prevName=0,prevChoices=0,exitCount=0;
        double inbound=0;
        int round=-1;
        auto add=[&](Geo p){
            if(r.count){
                auto a=r.line[r.count-1].p;
                const double d=a.metres(p);
                if(d<.05)return true;
                total+=d;
                if(total>5000000||r.count>=Route::MaxPoints)return fail(TooLarge);
                r.sw={std::min(r.sw.lon,p.lon),std::min(r.sw.lat,p.lat)};
                r.ne={std::max(r.ne.lon,p.lon),std::max(r.ne.lat,p.lat)};
            }else r.sw=r.ne=p;
            r.line[r.count++]={p,U(lround(total))};return true;
        };
        for(U i=0;i<length;i++){
            Row rowData;Shape s;
            if(!row(path[i],rowData)||!shape(rowData.token&~reverse,s))return false;
            bool rev=rowData.token&reverse;
            if(s.ref[rev]!=path[i])return fail();
            if((i==0&&(rowData.token&~reverse)!=start.id)||
               (i+1==length&&(rowData.token&~reverse)!=end.id))return fail();
            auto at=[&](U j){return s.p[rev?s.count-1-j:j];};
            U a=i?0:rev?s.count-start.part-1:start.part-1;
            U b=i+1<length?s.count-1:rev?s.count-end.part:end.part;
            if(a>=b||b>=s.count)return fail();
            Geo begin=i?at(a):start.p;
            Geo finish=i+1==length?end.p:at(b);
            if(i&&(r.line[r.count-1].p.lon!=begin.lon||r.line[r.count-1].p.lat!=begin.lat))return fail();
            if(!add(begin))return false;
            U from=r.count-1;
            double old=total;
            for(U j=a+1;j<b;++j)if(!add(at(j)))return false;
            if(!add(finish))return false;
            if(total==old)continue;
            U z=from+1;
            while(z+1<r.count&&begin.metres(r.line[z].p)<12)++z;
            const double out=bearing(begin,r.line[z].p);
            const U offset=U(lround(old));
            const bool circle=s.flags&1;
#ifdef WAYLINE_ROUTER_TRACE
            char debugRoad[29];
            if(!name(s.name,debugRoad))return false;
            fprintf(stderr,"%5um %9.6f,%9.6f %4.0fdeg -> %4.0fdeg / %4.0fdeg %3u forks %2u flags %5.1fm %s\n",offset,begin.lat*1e-6,begin.lon*1e-6,inbound*57.29578,out*57.29578,angleBetween(inbound,out)*57.29578,prevChoices,s.flags,total-old,debugRoad);
#endif
            if(circle&&!(prevFlags&1)){
                round=int(r.nTurns);exitCount=0;
                if(!turn(r,offset,duration,Turn::Roundabout,"Enter roundabout",0))return false;
            }
            if(circle)exitCount+=s.exits[rev]&1;
            if(!circle&&(prevFlags&1)&&round>=0){
                auto& t=r.turns[round];
                if(exitCount&&exitCount<=30){
                    t.exit=uint8_t(exitCount);
                    snprintf(t.instruction,sizeof t.instruction,"Take exit %u",exitCount);
                }else snprintf(t.instruction,sizeof t.instruction,"Leave roundabout");
                if(!name(s.name,t.road))return false;
                round=-1;
            }
            if(old>0&&!circle&&!(prevFlags&1)){
                double aDeg=angleBetween(inbound,out)*57.29577951308232;
                double bend=fabs(aDeg);
                const bool left=aDeg<0;
                const bool fork=prevChoices>=2;
                const bool change=s.name!=prevName;
                const bool slip=(s.flags&4)&&!(prevFlags&4);
                const unsigned side=s.exits[rev]&6;
                const bool split=(s.exits[rev]&8)&&side;
                if(fork&&bend<42&&(slip||(split&&((s.flags&12)||change)))){
                    bool keepLeft=side?side==2:left;
                    const bool known=side||bend>4.;
                    int type=known?(keepLeft?Turn::SlightLeft:Turn::SlightRight):Turn::Forward;
                    const char* direction=known?(keepLeft?"Keep left":"Keep right"):"Take slip road";
                    if(!turn(r,offset,duration,type,direction,s.name))return false;
                }else if(bend>=145||(bend>=42&&(fork||change))||
                   (bend>=16&&fork&&(change||bool(s.flags&4)))){
                    int type=bend>=160?Turn::UTurn:bend>=115?(left?Turn::SharpLeft:Turn::SharpRight):
                        bend>=42?(left?Turn::Left:Turn::Right):(left?Turn::SlightLeft:Turn::SlightRight);
                    const char* instruction=bend>=160?"Turn around":bend>=115?
                        (left?"Sharp left":"Sharp right"):bend>=42?(left?"Turn left":"Turn right"):
                        (left?"Keep left":"Keep right");
                    if(!turn(r,offset,duration,type,instruction,s.name))return false;
                }else if(change&&s.name&&((fork&&bend<16)||((s.flags&16)&&!(prevFlags&16))||
                         ((prevFlags&12)&&!(s.flags&12)))){
                    const char* prompt=(prevFlags&4)||!(prevFlags&16)?"Join road":"Continue ahead";
                    if(!turn(r,offset,duration,Turn::Forward,prompt,s.name))return false;
                }
            }
            U last=r.count-2;
            while(last>from&&r.line[last].p.metres(finish)<12)--last;
            inbound=bearing(r.line[last].p,finish);
            prevFlags=s.flags;prevName=s.name;prevChoices=s.choices[rev];
            duration+=U(lround((total-old)*s.seconds10/s.length));
            if(duration>6048000)return fail(TooLarge);
        }
        if(r.count<2||total<15)return fail(TooClose);
        r.length=U(lround(total));r.seconds=std::max(1u,(duration+9)/10);
        if(!turn(r,r.length,duration,Turn::Arrive,"Destination nearby",0))return false;
        if(end.distance>=25){
            auto& arrival=r.turns[r.nTurns-1];
            snprintf(arrival.road,sizeof arrival.road,"%u m to pin",unsigned(lround(end.distance)));
            snprintf(arrival.instruction,sizeof arrival.instruction,"End of driving route");
        }
        for(U i=0;i<r.nTurns;i++)r.turns[i].remain=r.seconds-std::min(r.seconds,r.turns[i].remain);
        r.turns[r.nTurns-1].remain=0;
        stats->segments=length;return true;
    }
    Result run(int file,const Query& query,Route& output,Stats& s,Stop cb,void* context){
        fd=file;stats=&s;stopped=cb;user=context;heading=query.heading;
        error=h.load(fd);
        if(error!=Ready)return error;
        s.date=h.date;s.region=h.region;
        error=Bad;
        for(auto& b:cache)b.index=none;
        if(!locate(query.start,start,true)||!locate(query.end,end,false))return error;
        if(!solve()||!trace(output))return error;
        s.from=start.distance;s.to=end.distance;
        output.id=query.id;output.stamp=query.stamp;
        output.capacity=query.capacity;output.efficiency=query.efficiency;
        output.reserve=query.reserve;output.target=query.target;
        snprintf(output.name,sizeof output.name,"%.52s",query.name);
        return Ready;
    }
};
}
Result inspect(int fd,Stats& out){
    Header h;Result r=h.load(fd);out.date=r==Ready?h.date:0;
    out.region=r==Ready?h.region:nullptr;return r;
}
Result calculate(int fd,const Query& query,Route& out,Stats& stats,Stop stop,void* user){
    stats=Stats();
    Engine* work=new(std::nothrow) Engine;
    if(!work)return TooLarge;
    Result r=work->run(fd,query,out,stats,stop,user);
    delete work;
    return r;
}
}
}
