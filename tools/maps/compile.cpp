// Offline regional basemap compiler. Runs on the build machine only.
// Read a sorted OSM PBF once. Keep a compact index of nodes in RAM, tile ways
// as they arrive, and emit a separate, small charging POI database.
#include "wire.hpp"
#include <osmium/io/pbf_input.hpp>
#include <osmium/handler.hpp>
#include <osmium/visitor.hpp>
#include <osmium/osm/way.hpp>
#include <osmium/osm/node.hpp>
#include <osmium/io/reader.hpp>
#include <vector>
#include <map>
#include <unordered_map>
#include <string>
#include <utility>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <ctime>
#include <cstdlib>
#include <cctype>
using namespace std;
using namespace wayline;
using namespace wayline::atlas;
using Tags=osmium::TagList;
using Bytes=vector<uint8_t>;
struct Pt {int x,y;};
using Path=vector<Pt>;
static void u16(Bytes& b,unsigned x){b.push_back(x);b.push_back(x>>8);}
static void u32(Bytes& b,unsigned x){u16(b,x);u16(b,x>>16);}
static void block(ofstream& out,const Bytes& b){out.write(reinterpret_cast<const char*>(b.data()),b.size());}
static string plain(const char* p,size_t limit=32){
    // The head unit's fixed atlas covers ASCII. Preserve Latin place names.
    string s;
    while(p&&*p&&s.size()<limit){
        unsigned a=(uint8_t)*p++;
        if(a>=32 && a<=126){s.push_back(a=='~'?'-':a);continue;}
        if((a&0xc0)==0x80)continue;
        if(a==0xc3 && *p){
            const char* latin="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
            s.push_back(latin[(uint8_t)*p++&63]);
        }else if(a==0xc5 && ((uint8_t)*p==0xb5 || (uint8_t)*p==0xb4)){
            s.push_back((uint8_t)*p++==0xb5?'w':'W');
        }else if(!s.empty() && s.back()!=' ')s.push_back(' ');
    }
    while(!s.empty()&&s.back()==' ')s.pop_back();
    return s;
}
static const char* get(const Tags& t,const char* k){return t.get_value_by_key(k,"");}
static bool is(const char* v,const char* k){return strcmp(v,k)==0;}
static const Region* mapRegion=&home();
static bool in(Pt p){
    if(mapRegion->uk())return p.x>800000&&p.x<13000000&&p.y>700000&&p.y<12800000;
    return p.x>0&&p.y>0&&p.x<=(mapRegion->east-mapRegion->west)*1000000&&p.y<=(mapRegion->north-mapRegion->south)*1000000;
}
static Pt location(osmium::Location l){
    return {int(lround(l.lon_without_check()*1e6))-mapRegion->west*1000000,mapRegion->north*1000000-int(lround(l.lat_without_check()*1e6))};
}
struct NodeRef {uint32_t low; Pt p;};
struct LocationTable {
    vector<NodeRef> nodes;
    vector<uint32_t> ranges;
    uint64_t last=0;
    explicit LocationTable(int reserve){nodes.reserve(reserve);}
    void add(uint64_t id,Pt p){
        if(id<=last||id>(uint64_t(1)<<36))throw runtime_error("Use an ID-sorted OSM extract");
        last=id;
        uint32_t idx=id>>12;
        if(idx>=ranges.size())ranges.resize(idx+1,nodes.size());
        nodes.push_back({unsigned(id&4095),p});
    }
    Pt find(uint64_t id)const{
        uint64_t ix=id>>12;
        if(ix>=ranges.size())return {};
        auto a=nodes.begin()+ranges[ix];
        auto b=ix+1<ranges.size()?nodes.begin()+ranges[ix+1]:nodes.end();
        auto it=lower_bound(a,b,unsigned(id&4095),[](const NodeRef& n,unsigned x){return n.low<x;});
        return it==b||it->low!=(id&4095)?Pt{}:it->p;
    }
};
static int kind(const Tags& t,bool closed){
    const char* h=get(t,"highway");
    if(*h && !is(get(t,"area"),"yes")){
        if(is(h,"motorway")||is(h,"motorway_link"))return Motorway;
        if(is(h,"trunk")||is(h,"trunk_link"))return Trunk;
        if(is(h,"primary")||is(h,"primary_link"))return Primary;
        if(is(h,"secondary")||is(h,"secondary_link"))return Secondary;
        if(is(h,"tertiary")||is(h,"tertiary_link"))return Tertiary;
        if(is(h,"unclassified")||is(h,"residential")||is(h,"living_street")||is(h,"road"))return Local;
        if(is(h,"service")&&!is(get(t,"service"),"driveway")&&!is(get(t,"access"),"private"))return Service;
        return Unknown;
    }
    const char* n=get(t,"natural"),*l=get(t,"landuse"),*w=get(t,"waterway");
    if(is(n,"coastline"))return Coast;
    if(is(w,"river")||is(w,"canal"))return River;
    if(is(get(t,"railway"),"rail"))return Rail;
    if(!closed)return Unknown;
    if(is(n,"water")||is(w,"riverbank")||is(l,"reservoir"))return Water;
    if(is(l,"forest")||is(n,"wood")||is(n,"heath")||is(get(t,"leisure"),"park")||
       is(get(t,"leisure"),"golf_course")||is(n,"grassland"))return Green;
    if(is(l,"residential")||is(l,"industrial")||is(l,"retail")||is(l,"commercial"))return Built;
    return Unknown;
}
// Douglas-Peucker with a limited stack, in approximate local metres.
static void thin(Path& dst,const Path& src,int i,int j,double eps,int depth=0){
    if(j<=i+1){dst.push_back(src[j]);return;}
    double ax=src[i].x,ay=src[i].y,dx=(src[j].x-ax)*.6,dy=src[j].y-ay;
    const double tolerance=eps;
    double len=dx*dx+dy*dy;
    int keep=-1;
    for(int k=i+1;k<j;k++){
        double x=(src[k].x-ax)*.6,y=src[k].y-ay;
        double t=len>0?clamp((x*dx+y*dy)/len,0.,1.):0.;
        x-=t*dx;y-=t*dy;
        double d=x*x+y*y;
        if(d>eps){eps=d;keep=k;}
    }
    if(keep>=0 && depth<24){
        thin(dst,src,i,keep,tolerance,depth+1);
        thin(dst,src,keep,j,tolerance,depth+1);
    }else dst.push_back(src[j]);
}
static int edge(Pt p,int axis){return axis?p.y:p.x;}
static Pt cut(Pt a,Pt b,int axis,int limit){
    double f=double(limit-edge(a,axis))/(edge(b,axis)-edge(a,axis));
    return {int(lround(a.x+f*(b.x-a.x))),int(lround(a.y+f*(b.y-a.y)))};
}
static bool clipLine(Pt& a,Pt& b,int x,int y,int size){
    for(int k=0;k<4;k++){
        int axis=k/2,limit=(axis?y:x)+(k%2?size:0);
        bool badA=k%2?edge(a,axis)>limit:edge(a,axis)<limit;
        bool badB=k%2?edge(b,axis)>limit:edge(b,axis)<limit;
        if(badA&&badB)return false;
        if(badA)a=cut(a,b,axis,limit);
        if(badB)b=cut(b,a,axis,limit);
    }
    return true;
}
static Path clipArea(Path a,int x,int y,int size){
    Path b;
    for(int k=0;k<4 && !a.empty();k++){
        b.clear();
        int axis=k/2,limit=(axis?y:x)+(k%2?size:0);
        auto inside=[=](Pt p){return k%2?edge(p,axis)<=limit:edge(p,axis)>=limit;};
        Pt prev=a.back();
        for(Pt p:a){
            if(inside(prev)!=inside(p))b.push_back(cut(prev,p,axis,limit));
            if(inside(p))b.push_back(p);
            prev=p;
        }
        swap(a,b);
    }
    return a;
}
struct Plug {Pt p;unsigned flags,kw;string name;};
static unsigned power(const char* text){
    char* end=nullptr;
    double x=strtod(text,&end);
    if(!end||!isfinite(x)||x<=0)return 0;
    while(*end==' ')end++;
    if(*end=='W'||*end=='w')x/=1000;
    else if(!((*end=='k'||*end=='K')&&(end[1]=='W'||end[1]=='w')))return 0;
    return x>=1 && x<=1000?unsigned(lround(x)):0;
}
static bool present(const char* v){return *v&& !is(v,"no")&&!is(v,"0");}

struct Compiler:osmium::handler::Handler {
    LocationTable table;
    map<uint32_t,Bytes> tiles;
    vector<Plug> plugs;
    uint64_t objects=0,missing=0,drawn=0;
    explicit Compiler(int reserve):table(reserve){}
    void charger(const Tags& t,Pt p){
        if(!in(p)||!is(get(t,"amenity"),"charging_station"))return;
        const char* access=get(t,"access");
        if(is(access,"private")||is(access,"no")||is(get(t,"motorcar"),"no")||
           is(get(t,"disused"),"yes")||is(get(t,"bicycle"),"designated"))return;
        unsigned flags=0,kw=0;
        for(auto s:{"socket:type2_combo","socket:ccs","socket:type2","socket:type2_cable"}){
            unsigned connector=(is(s,"socket:type2")||is(s,"socket:type2_cable"))?2:1;
            if(present(get(t,s))){
                flags|=connector;
                unsigned k=power(get(t,(string(s)+":output").c_str()));
                if(connector==1||!(flags&1))kw=max(kw,k);
            }
        }
        if(!flags && (present(get(t,"socket:chademo"))||present(get(t,"socket:schuko"))||
            is(get(t,"bicycle"),"yes")||is(get(t,"motorcar"),"no")))return;
        if(is(access,"customers")||is(access,"permissive")||is(access,"destination"))flags|=4;
        string name;
        for(auto k:{"name","brand","operator","network"})if((name=plain(get(t,k),44)).size())break;
        if(name.empty())name="Charging station";
        plugs.push_back({p,flags,kw,name});
    }
    void emit(int z,int x,int y,int type,const Path& line,const string& label){
        if(line.empty()||line.size()>65535)return;
        Bytes& out=tiles[key(z,x,y)];
        out.push_back(type);out.push_back(label.size());u16(out,line.size());
        int unit=1<<(2*z);
        for(auto p:line){
            u16(out,(p.x+unit/2)/unit-x*tileMax);
            u16(out,(p.y+unit/2)/unit-y*tileMax);
        }
        out.insert(out.end(),label.begin(),label.end());
    }
    void node(const osmium::Node& n){
        if(!n.location().valid())return;
        Pt p=location(n.location());
        if(!in(p))return;
        table.add(n.positive_id(),p);
        if(table.nodes.size()%50000000==0)cerr<<table.nodes.size()<<" nodes\n";
        if(n.tags().empty())return;
        charger(n.tags(),p);
        const char* place=get(n.tags(),"place");
        int type=is(place,"city")?City:is(place,"town")?Town:
            (is(place,"village")||is(place,"suburb")||is(place,"hamlet"))?Village:Unknown;
        if(!type)return;
        auto label=plain(get(n.tags(),"name"));
        if(label.empty())return;
        for(int z=0;z<=(type==City?3:type==Town?2:1);++z)
            emit(z,p.x>>shift(z),p.y>>shift(z),type,{p},label);
    }
    void tileLine(int z,int x,int y,int type,const Path& pts,const string& label){
        int size=1<<shift(z);
        if(type<=Built){
            auto line=clipArea(pts,x*size,y*size,size);
            if(line.size()>=3)emit(z,x,y,type,line,label);
            return;
        }
        Path line;
        for(size_t i=1;i<pts.size();i++){
            Pt a=pts[i-1],b=pts[i];
            if(!clipLine(a,b,x*size,y*size,size))continue;
            if(!line.empty() && (line.back().x!=a.x||line.back().y!=a.y)){
                emit(z,x,y,type,line,label);
                line.clear();
            }
            if(a.x==b.x&&a.y==b.y)continue;
            if(line.empty())line.push_back(a);
            line.push_back(b);
        }
        if(!line.empty())emit(z,x,y,type,line,label);
    }
    void way(const osmium::Way& w){
        if(++objects%5000000==0)cerr<<objects<<" ways, "<<drawn<<" included\n";
        if(w.nodes().size()<2)return;
        auto& t=w.tags();
        int type=kind(t,w.is_closed());
        bool plug=is(get(t,"amenity"),"charging_station");
        if(!type&&!plug)return;
        Pt a={INT32_MAX,INT32_MAX},b={0,0};
        Path pts;
        pts.reserve(w.nodes().size());
        for(auto& n:w.nodes()){
            Pt p=table.find(n.positive_ref());
            if(!in(p)){missing++;return;}
            a.x=min(a.x,p.x);a.y=min(a.y,p.y);b.x=max(b.x,p.x);b.y=max(b.y,p.y);
            pts.push_back(p);
        }
        if(plug)charger(t,{(a.x+b.x)/2,(a.y+b.y)/2});
        if(!type)return;
        drawn++;
        string name,ref;
        if(type>=Local){name=plain(get(t,"name"));ref=plain(get(t,"ref"),12);}
        int maxLayer=type<=Coast?3:type==River?2:type==Rail?1:type<=Local?0:type==Tertiary?1:type<=Primary?2:3;
        int extent=max(b.x-a.x,b.y-a.y);
        for(int z=0;z<=maxLayer;z++){
            const int minSize[]={160,1200,6200,24000};
            if(type<=Built && extent<minSize[z])break;
            const double tol[]={8,58,330,1500};
            Path simplified{pts.front()};
            thin(simplified,pts,0,int(pts.size())-1,tol[z]*tol[z]);
            int x0=a.x>>shift(z),x1=b.x>>shift(z),y0=a.y>>shift(z),y1=b.y>>shift(z);
            if((x1-x0+1)*(y1-y0+1)>4000)continue;
            const string label=(z==0&&type<Primary)?name:ref;
            for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)
                tileLine(z,x,y,type,simplified,label);
        }
    }
    void finish(const string& folder,unsigned date){
        if(!drawn||tiles.size()>maxTiles||plugs.size()>maxPlugs)throw runtime_error("Bad extract size");
        uint64_t bytes=24+tiles.size()*16;
        unsigned maxSize=0;
        Bytes index;
        for(auto& t:tiles){
            Bytes& v=t.second;
            maxSize=max(maxSize,unsigned(v.size()));
            u32(index,t.first);u32(index,bytes);u32(index,v.size());u32(index,crc(v.data(),v.size()));
            bytes+=v.size();
        }
        cerr<<table.nodes.size()<<" nodes, "<<drawn<<" ways, "<<missing<<" outside extent, "
            <<tiles.size()<<" tiles, max "<<maxSize<<", "<<bytes<<" bytes, "<<plugs.size()<<" charge POIs\n";
        if(bytes>maxPackBytes||maxSize>maxTileBytes)throw runtime_error("Pack exceeds reader limits");
        Bytes header;
        u32(header,date);u32(header,tiles.size());u32(header,crc(index.data(),index.size()));u32(header,bytes);
        ofstream out(folder+"/uk.wlv",ios::binary);
        out.exceptions(ios::badbit|ios::failbit);
        char magic[9];mapRegion->tag('V',magic);out<<magic;block(out,header);block(out,index);
        for(auto& t:tiles)block(out,t.second);
        out.close();
        Bytes data;
        for(auto& s:plugs){
            u32(data,s.p.x+mapRegion->west*1000000);u32(data,mapRegion->north*1000000-s.p.y);u16(data,s.kw);
            data.push_back(s.flags);data.push_back(s.name.size());
            data.insert(data.end(),s.name.begin(),s.name.end());
        }
        header.clear();u32(header,date);u32(header,plugs.size());u32(header,crc(data.data(),data.size()));
        ofstream po(folder+"/uk.wlc",ios::binary);
        po.exceptions(ios::badbit|ios::failbit);
        mapRegion->tag('C',magic);po<<magic;block(po,header);block(po,data);po.close();
    }
};
int main(int argc,char** argv){
    if(argc<4||argc>5){cerr<<"Usage: compile source.osm.pbf output_directory YYYYMMDD|auto [region]\n";return 2;}
    try{
        mapRegion=profile(argc==5?argv[4]:"UK");
        if(!mapRegion)throw runtime_error("Unknown map region");
        osmium::io::Reader r(argv[1],osmium::osm_entity_bits::node|osmium::osm_entity_bits::way);
        const string stamp=r.header().get("osmosis_replication_timestamp");
        unsigned source=0;
        if(stamp.size()>=10&&stamp[4]=='-'&&stamp[7]=='-')
            source=stoul(stamp.substr(0,4)+stamp.substr(5,2)+stamp.substr(8,2));
        unsigned date=string(argv[3])=="auto"?source:stoul(argv[3]);
        if(date<20200101||date>21001231)throw runtime_error("Supply an extract date, YYYYMMDD");
        if(source&&source!=date)throw runtime_error("Date does not match OSM replication timestamp");
        cerr<<mapRegion->name<<" "<<stamp<<"\n";
        Compiler c(r.file_size()>1000000000ULL?310000000:1000000);
        osmium::apply(r,c);r.close();c.finish(argv[2],date);
    }catch(const exception& e){cerr<<e.what()<<"\n";return 1;}
}
