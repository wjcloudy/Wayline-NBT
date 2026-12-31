// Workstation compiler for Wayline's optional offline passenger-car graph.
// Build with libosmium and RoutingKit. Neither library runs on the head unit.
// The graph is edge-based. A search state means "arrived along this specific
// directed road", so a forbidden turn never becomes a path through a junction.
#include "../../src/regions.hpp"
#include <osmium/io/pbf_input.hpp>
#include <osmium/io/xml_input.hpp>
#include <osmium/io/reader.hpp>
#include <osmium/handler.hpp>
#include <osmium/visitor.hpp>
#include <routingkit/contraction_hierarchy.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <map>
#include <unordered_map>
#include <vector>
#include <limits>
#include <zlib.h>
using namespace std;
static const wayline::atlas::Region* mapRegion=&wayline::atlas::home();
using Tags=osmium::TagList;
using U=uint32_t;
using Id=uint64_t;
using Bytes=vector<uint8_t>;
constexpr U None=~0u,Reverse=1u<<31,Page=8192;
static const char* tag(const Tags& t,const char* k){return t.get_value_by_key(k,"");}
static bool eq(const char* a,const char* b){return !strcmp(a,b);}
static bool one(const char* a,initializer_list<const char*> opts){
    for(auto b:opts)if(eq(a,b))return true;
    return false;
}
static U bounded(size_t v){
    if(v>=Reverse)throw runtime_error("Routing area too large. Split the input.");
    return U(v);
}
static string plain(const char* s){
    string out;
    for(;*s&&out.size()<28;++s){
        unsigned char c=*s;
        if(c>=32&&c<=126)out+=char(c);
        else if(c==195&&s[1]){
            static const char letters[]="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
            out+=letters[uint8_t(*++s)&63];
        }
    }
    return out;
}
static const char* accessFor(const Tags& t){
    for(auto k:{"motorcar","motor_vehicle","vehicle","access"})if(*tag(t,k))return tag(t,k);
    return "";
}
static bool openToCars(const Tags& t){
    const char* a=accessFor(t);
    return (!*a||one(a,{"yes","permissive","designated","official","public"}))&&
        !*tag(t,"access:conditional")&&!*tag(t,"motorcar:conditional")&&
        !*tag(t,"vehicle:conditional")&&!*tag(t,"motor_vehicle:conditional");
}
static bool blocked(const Tags& t){
    if(!openToCars(t)||eq(tag(t,"highway"),"construction")||eq(tag(t,"ford"),"yes"))return true;
    const char* b=tag(t,"barrier");
    return *b&&!one(b,{"no","cattle_grid","toll_booth","border_control","entrance","kerb"})&&
           !one(accessFor(t),{"yes","permissive","designated","official","public"});
}
// Estimated driving speeds, never displayed as statutory speed limits.
static int speed(const Tags& t){
    const char* h=tag(t,"highway");
    if(!*h||!openToCars(t)||eq(tag(t,"area"),"yes")||eq(tag(t,"impassable"),"yes")||
       one(tag(t,"smoothness"),{"impassable","very_horrible","horrible"})||
       eq(tag(t,"ford"),"yes")||*tag(t,"oneway:conditional")||
       *tag(t,"motor_vehicle:forward")||*tag(t,"motor_vehicle:backward")||
       *tag(t,"motorcar:forward")||*tag(t,"motorcar:backward")||
       *tag(t,"vehicle:forward")||*tag(t,"vehicle:backward")||
       *tag(t,"access:forward")||*tag(t,"access:backward")||
       *tag(t,"oneway:motor_vehicle:conditional")||*tag(t,"oneway:motorcar:conditional"))return 0;
    int kph=eq(h,"motorway")?103:eq(h,"trunk")?83:eq(h,"primary")?58:
        eq(h,"secondary")?47:eq(h,"tertiary")?40:eq(h,"unclassified")?32:
        eq(h,"residential")?25:eq(h,"living_street")?12:
        one(h,{"motorway_link","trunk_link"})?49:
        one(h,{"primary_link","secondary_link","tertiary_link"})?27:
        eq(h,"service")&&!one(tag(t,"service"),{"driveway","emergency_access","drive-through"})?13:0;
    if(!kph)return 0;
    if(one(tag(t,"junction"),{"roundabout","circular"}))kph=min(25,kph);
    if(one(tag(t,"surface"),{"dirt","gravel","unpaved","earth","mud","ground"}))kph=min(12,kph);
    for(const char* key:{"maxspeed","maxspeed:forward","maxspeed:backward"}){
        const char* v=tag(t,key);
        char* end=nullptr;long n=strtol(v,&end,10);
        if(n>0&&n<200)kph=min(kph,max(1,int(n*(strstr(end,"mph")?1.609344:1))));
    }
    return kph;
}
struct XY {
    int32_t x,y;
    double metres(XY q)const{return hypot((x-q.x)*cos(y*1.7453292519943295e-8),double(y-q.y))*.111195;}
};
struct Node {
    XY p;
    uint16_t low;
    uint8_t uses,stop;
};
struct Index{
    vector<Node> nodes;
    vector<U> base;
    Id last=0;
    void add(Id id,XY p,bool stop){
        if(!id||id<=last||id>=Id(1)<<36)throw runtime_error("Input needs ID-sorted OSM nodes");
        last=id;
        if(base.size()<=id>>12)base.resize(1+(id>>12),bounded(nodes.size()));
        nodes.push_back({p,uint16_t(id&4095),0,uint8_t(stop)});
    }
    U find(Id id)const{
        U b=id>>12;
        if(b>=base.size())return None;
        auto first=nodes.begin()+base[b],lastNode=b+1<base.size()?nodes.begin()+base[b+1]:nodes.end();
        auto it=lower_bound(first,lastNode,id&4095,[](const Node& v,U low){return v.low<low;});
        return it==lastNode||it->low!=(id&4095)?None:U(it-nodes.begin());
    }
};
struct Way {
    Id id;
    U first,end,name;
    uint8_t speed,dir,flags;
};
struct Rule {U from,to,at;bool only;};
struct Input:osmium::handler::Handler {
    Index index;
    vector<Way> ways;
    vector<U> path;
    vector<Rule> rules;
    Bytes names={0};
    unordered_map<string,U> labels;
    U omitted=0;
    void node(const osmium::Node& n){
        if(!n.location().valid())return;
        index.add(n.positive_id(),{int(lround(n.location().lon_without_check()*1e6)),
                                  int(lround(n.location().lat_without_check()*1e6))},blocked(n.tags()));
    }
    U label(const Tags& t){
        const char* ref=tag(t,"ref");
        if(!*ref&&strstr(tag(t,"highway"),"_link"))ref=tag(t,"destination:ref");
        string s=plain(*ref?ref:tag(t,"name"));
        if(s.empty())return 0;
        U& result=labels[s];
        if(!result){
            result=bounded(names.size());
            names.push_back(uint8_t(s.size()));
            names.insert(names.end(),s.begin(),s.end());
        }
        return result;
    }
    void way(const osmium::Way& w){
        const auto& t=w.tags();
        int kph=speed(t);
        if(!kph||w.nodes().size()<2)return;
        const char* h=tag(t,"highway");
        const bool round=one(tag(t,"junction"),{"roundabout","circular"});
        const char* direction=tag(t,"oneway:motorcar");
        if(!*direction)direction=tag(t,"oneway:motor_vehicle");
        if(!*direction)direction=tag(t,"oneway");
        uint8_t dir=3;
        if(one(direction,{"1","yes","true"})||(!*direction&&(round||eq(h,"motorway"))))dir=1;
        else if(one(direction,{"-1","reverse"}))dir=2;
        else if(*direction&&!one(direction,{"0","no","false"}))return;
        const uint8_t flags=round|2*eq(h,"service")|4*bool(strstr(h,"_link"))|8*eq(h,"motorway")|
            16*one(h,{"motorway","motorway_link","trunk","trunk_link","primary","primary_link","secondary","secondary_link"});
        U start=bounded(path.size());
        for(const auto& ref:w.nodes()){
            U i=index.find(ref.positive_ref());
            if(i==None||index.nodes[i].stop){
                if(i==None)++omitted;
                path.push_back(None);
            }else{
                if(index.nodes[i].uses<3)++index.nodes[i].uses;
                path.push_back(i);
            }
        }
        if(!ways.empty()&&ways.back().id>=w.positive_id())throw runtime_error("OSM way order");
        ways.push_back({w.positive_id(),start,bounded(path.size()),label(t),uint8_t(kph),dir,flags});
    }
    U road(Id id)const{
        auto it=lower_bound(ways.begin(),ways.end(),id,[](const Way& w,Id k){return w.id<k;});
        return it!=ways.end()&&it->id==id?U(it-ways.begin()):None;
    }
    // Via-way and conditional restrictions need more state than a single
    // junction. Fail closed by omitting the via way or restricted movement.
    void relation(const osmium::Relation& r){
        const auto& t=r.tags();
        const char* type=tag(t,"type");
        if(!one(type,{"restriction","restriction:motorcar","restriction:motor_vehicle"}))return;
        const char* except=tag(t,"except");
        if(strstr(except,"motorcar")||strstr(except,"motor_vehicle"))return;
        const char* k="";
        for(auto key:{"restriction:motorcar","restriction:motor_vehicle","restriction","restriction:conditional",
                      "restriction:motorcar:conditional","restriction:motor_vehicle:conditional"}){
            if(*tag(t,key)){k=tag(t,key);break;}
        }
        if(!*k)return;
        bool only=!strncmp(k,"only_",5);
        vector<U> from,to,via;
        U at=None;
        for(auto& m:r.members()){
            if(m.type()==osmium::item_type::node&&eq(m.role(),"via"))at=index.find(m.positive_ref());
            if(m.type()!=osmium::item_type::way)continue;
            U i=road(m.positive_ref());
            if(i==None)continue;
            if(eq(m.role(),"from"))from.push_back(i);
            if(eq(m.role(),"to"))to.push_back(i);
            if(eq(m.role(),"via"))via.push_back(i);
        }
        if(from.empty())return;
        if(!via.empty()||at==None){
            for(U i:via)ways[i].dir=0;
            if(only)for(U i:from)ways[i].dir=0;
            ++omitted;
            return;
        }
        if(to.empty()&&only)to.push_back(None);
        if(to.empty())return;
        index.nodes[at].uses=3;
        for(U i:from)for(U j:to){
            if(i==j&&strstr(k,"no_u_turn"))continue; // reversals are never allowed
            rules.push_back({i,j,at,only});
        }
    }
};

constexpr int Grid=5000;
U cell(int x,int y){
    if(!mapRegion->roadBounds(x,y))throw runtime_error("Road outside selected region");
    return U((x-mapRegion->gridWest())/Grid)*4096+U((y-mapRegion->gridSouth())/Grid);
}
struct Shape {
    U first,way,arc,square;
    uint16_t count,cost;
    uint8_t dir,flags;
};
struct Arc {
    U shape,tail,head;
    uint8_t choices,exits;
};
static void put(Bytes& b,U v){
    for(int i=0;i<32;i+=8)b.push_back(uint8_t(v>>i));
}
static void delta(Bytes& b,int d){
    U n=d<0?U(-d*2-1):U(d*2);
    while(n>=128){b.push_back((n&127)|128);n>>=7;}
    b.push_back(uint8_t(n));
}
struct Roads{
    vector<Shape> shapes;
    vector<Arc> arcs;
    vector<XY> points;
    vector<U> names;
    Bytes text;
    vector<U> tail,head,cost;
    U barred=0,reversals=0;
    void split(Input& in){
        auto& nodes=in.index.nodes;
        for(U j=0;j<in.ways.size();++j){
            const Way& w=in.ways[j];
            names.push_back(w.name);
            if(!w.dir)continue;
            U first=None;
            double length=0;
            for(U i=w.first;i<w.end;++i){
                U k=in.path[i];
                if(k==None){first=None;continue;}
                if(first==None){first=i;length=0;continue;}
                auto p=nodes[k].p;
                length+=p.metres(nodes[in.path[i-1]].p);
                if(nodes[k].uses==1&&i+1<w.end&&in.path[i+1]!=None&&length<1100&&i-first<96)continue;
                U prev=in.path[first];
                if(length>0&&length<=5000){
                    XY mid=nodes[in.path[first+(i-first)/2]].p;
                    U shape=bounded(shapes.size()),start=bounded(points.size());
                    for(U l=first;l<=i;++l)points.push_back(nodes[in.path[l]].p);
                    int ds=max(1,int(lround(length*36/w.speed)));
                    if(ds>65535)throw runtime_error("road too long");
                    shapes.push_back({start,j,bounded(arcs.size()),cell(mid.x,mid.y),
                        uint16_t(i-first+1),uint16_t(ds),w.dir,w.flags});
                    if(w.dir&1)arcs.push_back({shape,prev,k,0,0});
                    if(w.dir&2)arcs.push_back({shape|Reverse,k,prev,0,0});
                }
                length=0;first=i;
            }
        }
        text=move(in.names);
        in.index=Index();
        vector<Way>().swap(in.ways);
        vector<U>().swap(in.path);
        unordered_map<string,U>().swap(in.labels);
        if(arcs.empty())throw runtime_error("no public roads");
        cerr<<shapes.size()<<" spans, "<<arcs.size()<<" directed, "<<points.size()<<" points, "
            <<in.rules.size()<<" restriction pairs, "<<in.omitted<<" guarded omissions\n";
    }
    // Sample the approach and departure tangents. A zero-cost turn between
    // opposing splitter arms can otherwise be faster than following the
    // roundabout around, even on a pair of one-way trunk roads.
    pair<double,double> tangent(const Arc& arc,bool arrive,double distance=11)const{
        const auto& s=shapes[arc.shape&~Reverse];
        bool back=bool(arc.shape&Reverse)^arrive;
        auto point=[&](U i){return points[s.first+(back?s.count-1-i:i)];};
        auto p=point(0);
        U i=1;
        while(i+1<s.count&&p.metres(point(i))<distance)++i;
        auto q=point(i);
        double x=(q.x-p.x)*cos(p.y*1.7453292519943295e-8),y=q.y-p.y;
        double length=hypot(x,y);
        if(arrive)length=-length;
        return length?make_pair(x/length,y/length):make_pair(0.,0.);
    }
    double cosine(const Arc& a,const Arc& b)const{
        auto u=tangent(a,true),v=tangent(b,false);
        return u.first*v.first+u.second*v.second;
    }
    // The through arm at a motorway fork can be almost dead straight.
    // Compare both outgoing roads, instead of inferring the branch solely
    // from the angle through which the car needs to turn.
    void forkHints(const vector<U>& out){
        U end=0;
        for(U first=0;first<out.size();first=end){
            end=first+1;
            while(end<out.size()&&arcs[out[first]].tail==arcs[out[end]].tail)++end;
            if(end-first<2||end-first>30)continue;
            for(U i=first;i<end;i++){
                auto& a=arcs[out[i]];
                const auto& from=shapes[a.shape&~Reverse];
                if(!(from.flags&(4|16))||(from.flags&1))continue;
                auto u=tangent(a,false,35);
                unsigned side=0;
                bool equal=false;
                for(U j=first;j<end;j++)if(i!=j){
                    const auto& b=arcs[out[j]];
                    const auto& to=shapes[b.shape&~Reverse];
                    if(!(to.flags&(4|16))||(to.flags&1))continue;
                    auto v=tangent(b,false,35);
                    if(u.first*v.first+u.second*v.second<.82)continue;
                    const double cross=u.second*v.first-u.first*v.second;
                    if(fabs(cross)<.008)continue;
                    side|=cross>0?2:4;
                    equal|=bool(from.flags&4)==bool(to.flags&4);
                }
                if(side==2||side==4)a.exits=uint8_t(side+(equal?8:0));
            }
        }
    }
    void join(const vector<Rule>& rules){
        vector<U> out(arcs.size());
        for(U i=0;i<out.size();i++)out[i]=i;
        sort(out.begin(),out.end(),[&](U a,U b){
            return arcs[a].tail==arcs[b].tail?a<b:arcs[a].tail<arcs[b].tail;
        });
        forkHints(out);
        unordered_multimap<U,Rule> turns;
        for(auto r:rules)turns.emplace(r.at,r);
        for(U i=0;i<arcs.size();i++){
            auto& a=arcs[i];
            const auto& from=shapes[a.shape&~Reverse];
            auto options=turns.equal_range(a.head);
            auto begin=lower_bound(out.begin(),out.end(),a.head,[&](U e,U k){return arcs[e].tail<k;});
            bool exit=false;
            for(auto it=begin;it!=out.end()&&arcs[*it].tail==a.head;++it){
                U j=*it;
                auto& b=arcs[j];
                if(i==j||a.shape==(b.shape^Reverse))continue;
                const auto& to=shapes[b.shape&~Reverse];
                bool restricted=false,only=false,allow=false;
                for(auto k=options.first;k!=options.second;++k){
                    const auto& r=k->second;
                    if(from.way!=r.from)continue;
                    if(r.only){only=true;allow|=to.way==r.to;}
                    else restricted|=to.way==r.to;
                }
                if(restricted||(only&&!allow)){++barred;continue;}
                double dot=1.;
                if(!((from.flags|to.flags)&1)&&from.way!=to.way){
                    dot=cosine(a,b);
                    if(dot<-.65&&(from.flags&to.flags&16)&&from.dir!=3&&to.dir!=3){
                        ++reversals;continue;
                    }
                }
                if(a.choices<255)a.choices++;
                if((from.flags&1)&&!(to.flags&1))exit=true;
                tail.push_back(i);head.push_back(j);
                // Disfavour cutting across parking aisles. Small junction
                // costs are independent of the displayed distance estimate.
                U delay=((from.flags&2)==0&&(to.flags&2))?300:0;
                if(!((from.flags|to.flags)&1)&&names[from.way]!=names[to.way])delay+=25;
                if(dot<-.7)delay+=250;
                else if(dot<-.3)delay+=70;
                else if(dot<.55)delay+=30;
                cost.push_back(to.cost+delay);
            }
            a.exits|=unsigned(exit);
        }
        cerr<<tail.size()<<" movements, "<<barred<<" forbidden turns, "<<reversals<<" splitter reversals removed\n";
    }
    using CH=RoutingKit::ContractionHierarchy;
    void write(const string& file,U date){
        const U n=bounded(arcs.size());
        CH ch=CH::build(n,move(tail),move(head),move(cost),nullptr,150);
        const auto& f=ch.forward;const auto& b=ch.backward;
        const U links=bounded(f.head.size()+b.head.size());
        vector<U> offsets(n);
        U size=0;
        for(U rank=0;rank<n;++rank){
            offsets[rank]=size;
            size=bounded(size_t(size)+8+12*(f.first_out[rank+1]-f.first_out[rank]+
                                            b.first_out[rank+1]-b.first_out[rank]));
        }
        // Pack shapes in spatial order. Their offsets link both directions.
        vector<U> order(shapes.size()),loc(shapes.size());
        vector<pair<U,U>> tiles;
        for(U i=0;i<order.size();i++)order[i]=i;
        sort(order.begin(),order.end(),[&](U a,U b){
            return shapes[a].square==shapes[b].square?a<b:shapes[a].square<shapes[b].square;
        });
        Bytes geom;
        for(U i:order){
            const auto& s=shapes[i];
            loc[i]=bounded(geom.size());
            U next=s.arc;
            for(U dir=1;dir<=2;dir*=2)put(geom,s.dir&dir?offsets[ch.rank[next++]]:None);
            put(geom,names[s.way]);
            geom.push_back(s.cost&255);geom.push_back(s.cost>>8);
            geom.push_back(uint8_t(s.count));geom.push_back(s.flags);
            for(U dir=1;dir<=2;dir*=2){
                const auto& a=arcs[s.arc+(dir==2&&s.dir==3)];
                geom.push_back(s.dir&dir?a.choices:0);geom.push_back(s.dir&dir?a.exits:0);
            }
            auto p=points[s.first];put(geom,p.x);put(geom,p.y);
            U low=cell(p.x,p.y),high=low;
            for(U j=1;j<s.count;++j){
                XY q=points[s.first+j];
                delta(geom,q.x-p.x);delta(geom,q.y-p.y);p=q;
                U cur=cell(p.x,p.y);
                low=(min(low>>12,cur>>12)<<12)|min(low&4095,cur&4095);
                high=(max(high>>12,cur>>12)<<12)|max(high&4095,cur&4095);
            }
            for(U x=low>>12;x<=high>>12;x++)
                for(U y=low&4095;y<=(high&4095);y++)tiles.emplace_back((x<<12)|y,loc[i]);
        }
        vector<XY>().swap(points);vector<U>().swap(names);vector<U>().swap(order);
        sort(tiles.begin(),tiles.end());
        Bytes lookup,refs;
        U key=None;
        for(auto p:tiles){
            if(p.first!=key){key=p.first;put(lookup,key);put(lookup,bounded(refs.size()));}
            put(refs,p.second);
        }
        put(lookup,None);put(lookup,bounded(refs.size()));
        vector<pair<U,U>>().swap(tiles);
        Bytes data;data.reserve(size);
        for(U r=0;r<n;++r){
            U tok=arcs[ch.order[r]].shape;
            put(data,loc[tok&~Reverse]|(tok&Reverse));
            if(data.size()!=offsets[r]+4)throw runtime_error("row alignment");
            U nf=f.first_out[r+1]-f.first_out[r],nb=b.first_out[r+1]-b.first_out[r];
            if(max(nf,nb)>4096)throw runtime_error("road degree");
            put(data,nf|(nb<<16));
            for(auto* side:{&f,&b}){
                for(U j=side->first_out[r];j<side->first_out[r+1];++j){
                    put(data,offsets[side->head[j]]);
                    put(data,side->weight[j]);
                    U middle=None;
                    if(!side->is_shortcut_an_original_arc.is_set(j)){
                        U a=side->shortcut_first_arc[j],d=side->shortcut_second_arc[j];
                        U mid=U(upper_bound(b.first_out.begin(),b.first_out.end(),a)-b.first_out.begin()-1);
                        if(mid>=r||d<f.first_out[mid]||d>=f.first_out[mid+1]||
                           b.head[a]!=(side==&f?r:side->head[j])||f.head[d]!=(side==&f?side->head[j]:r))
                            throw runtime_error("bad CH decomposition");
                        middle=offsets[mid];
                    }
                    put(data,middle);
                }
            }
        }
        if(size!=data.size())throw runtime_error("bad graph length");
        char magic[9];mapRegion->tag('R',magic);
        Bytes header(magic,magic+8);
        put(header,date);put(header,n);put(header,bounded(shapes.size()));put(header,links);
        size_t total=0;
        for(auto* b:{&data,&geom,&text,&lookup,&refs}){total+=b->size();put(header,bounded(total));}
        header.resize(60);put(header,crc32(0,header.data(),60));
        ofstream stream(file,ios::binary|ios::trunc);
        stream.exceptions(ios::badbit|ios::failbit);
        stream.write((char*)header.data(),header.size());
        Bytes page;
        auto emit=[&](){
            page.resize(Page);put(page,crc32(0,page.data(),Page));
            stream.write((char*)page.data(),page.size());page.clear();
        };
        for(auto* b:{&data,&geom,&text,&lookup,&refs}){
            for(size_t pos=0;pos<b->size();){
                size_t count=min(b->size()-pos,Page-page.size());
                page.insert(page.end(),b->begin()+pos,b->begin()+pos+count);
                pos+=count;
                if(page.size()==Page)emit();
            }
        }
        if(!page.empty())emit();
        cerr<<"Published "<<n<<" states, "<<links<<" CH arcs, "<<lookup.size()/8-1
            <<" grid cells, "<<stream.tellp()<<" bytes\n";
        stream.close();
    }
};
int main(int argc,char** argv){
    try{
        if(argc<4||argc>5){cerr<<"usage: route-compiler source.osm.pbf YYYYMMDD uk.wlg [region]\n";return 2;}
        mapRegion=wayline::atlas::profile(argc==5?argv[4]:"UK");
        if(!mapRegion)throw runtime_error("Unknown map region");
        U date=stoul(argv[2]);
        if(date<20200101||date>21001231)return 2;
        Input in;
        ifstream probe(argv[1],ios::binary|ios::ate);
        if(probe&&probe.tellg()>1000000000){
            in.index.nodes.reserve(285000000);
            in.ways.reserve(6500000);
            in.path.reserve(42000000);
        }
        osmium::io::Reader input(argv[1],osmium::osm_entity_bits::nwr);
        osmium::apply(input,in);
        input.close();
        cerr<<in.index.nodes.size()<<" OSM nodes, "<<in.ways.size()<<" car ways\n";
        Roads roads;
        roads.split(in);roads.join(in.rules);roads.write(argv[3],date);
    }catch(const exception& e){cerr<<e.what()<<'\n';return 1;}
}
