#pragma once
#include "routes.hpp"
#include <cstdlib>
#include <climits>

namespace wayline {
namespace atlas {
// Read only the validated pack's identifying header and current file length.
// A 380 MB base map stays open between replacements. Files is atomic on EVO.
struct Signature {
    uint8_t header[24]={};
    long bytes=0;
    bool changed(const char* dir,const char* name){
        Signature newer;
        int fd=openRead(dir,name);
        if(fd>=0){
            newer.bytes=lseek(fd,0,SEEK_END);
            if(lseek(fd,0,SEEK_SET)<0||!readExact(fd,newer.header,
                  std::min(size_t(std::max(0L,newer.bytes)),sizeof newer.header)))
                newer.bytes=-1;
            ::close(fd);
        }
        if(newer.bytes==bytes&&!memcmp(header,newer.header,sizeof header))return false;
        *this=newer;return true;
    }
};
struct Box {
    int x0,y0,x1,y1;
    static Box around(Geo centre,int dx,int dy,int z){
        int size=1<<shift(z),x=centre.lon-west,y=north-centre.lat;
        return {std::max(0,x-dx)/size,std::max(0,y-dy)/size,
                std::min(409,(x+dx)/size),std::min(409,(y+dy)/size)};
    }
};
inline bool validDate(unsigned date){return date>=20200101&&date<=21001231;}
struct TileView {
    unsigned k,offset,bytes,hash;
    static TileView read(const uint8_t* p){return {le32(p),le32(p+4),le32(p+8),le32(p+12)};}
};
class Tiles {
    int file_=-1;
    uint8_t* index_=nullptr;
    uint8_t* tile_=nullptr;
    unsigned count_=0;
    Tiles(const Tiles&)=delete;
    Tiles& operator=(const Tiles&)=delete;
public:
    unsigned date=0,fingerprint=0;
    bool rejected=false;
    Tiles()=default;
    ~Tiles(){close();}
    void close(){
        if(file_>=0)::close(file_);
        file_=-1;
        free(index_);free(tile_);index_=tile_=nullptr;
        count_=date=fingerprint=0;
    }
    // A replacement pack is accepted only after validating the complete
    // directory and bounds. Each accessed tile has a separate checksum.
    bool open(const char* dir){
        int f=openRead(dir,"uk.wlv");
        if(f<0){close();rejected=false;return false;}
        uint8_t h[24];
        bool ok=readExact(f,h,sizeof h)&&!memcmp(h,"WLUKV001",8);
        unsigned n=ok?le32(h+12):0;
        if(!ok||!validDate(le32(h+8))||!n||n>maxTiles||le32(h+20)>maxPackBytes||
           lseek(f,0,SEEK_END)!=long(le32(h+20))||lseek(f,24,SEEK_SET)!=24){
            ::close(f);rejected=true;return false;
        }
        uint8_t* idx=(uint8_t*)malloc(n*16);
        ok=idx&&readExact(f,idx,n*16)&&crc(idx,n*16)==le32(h+16);
        unsigned before=0,end=24+n*16,max=0;
        for(unsigned i=0;i<n&&ok;i++){
            TileView t=TileView::read(idx+i*16);
            ok=validKey(t.k)&&(!i||t.k>before)&&t.offset==end&&t.bytes>=8&&
               t.bytes<=maxTileBytes&&t.offset<=maxPackBytes-t.bytes;
            before=t.k;end=t.offset+t.bytes;max=std::max(max,t.bytes);
        }
        uint8_t* buf=(ok&&end==le32(h+20))?(uint8_t*)malloc(max):nullptr;
        if(!buf){free(idx);::close(f);rejected=true;return false;}
        close();
        index_=idx;count_=n;tile_=buf;file_=f;date=le32(h+8);fingerprint=le32(h+16);
        rejected=false;return true;
    }
    unsigned count()const{return count_;}
    TileView entry(unsigned i)const{return i<count_?TileView::read(index_+i*16):TileView{};}
    TileView find(uint32_t k)const{
        unsigned a=0,b=count_;
        while(a<b){
            unsigned i=(a+b)/2;
            TileView t=entry(i);
            if(t.k==k)return t;
            if(k<t.k)b=i;else a=i+1;
        }
        return {};
    }
    unsigned weight(Box box,int z)const{
        unsigned bytes=0;
        for(int x=box.x0;x<=box.x1;x++)for(int y=box.y0;y<=box.y1;y++)
            bytes+=find(key(z,x,y)).bytes;
        return bytes;
    }
    template<class Render> bool draw(TileView tile,Render& out){
        if(!tile.bytes||file_<0||tile.bytes>maxTileBytes||lseek(file_,long(tile.offset),SEEK_SET)!=long(tile.offset)||
           !readExact(file_,tile_,tile.bytes)||crc(tile_,tile.bytes)!=tile.hash)return false;
        Buffer b(tile_,tile.bytes);
        int z=tile.k>>24,step=1<<(z*2);
        int x=int(tile.k>>12&4095)*tileMax*step+west,y=north-int(tile.k&4095)*tileMax*step;
        while(b.left){
            unsigned type=b.u8(),len=b.u8(),count=b.u16();
            const uint8_t* points=b.take(count*4);
            char text[33];
            if(!points||!count||type>=Count||!type||!b.string(text,sizeof text,len))return false;
            if(type>=Village?(count!=1||!len):count<(type<=Built?3u:2u))return false;
            for(unsigned j=0;j<count*4;j+=2)if(le16(points+j)>tileMax)return false;
            out.feature(type,text,x,y,step,points,count);
        }
        return b.finished();
    }
};
struct Place {
    Geo p;
    unsigned kw,flags;
    char name[45];
};
struct Nearby {
    double dist;
    Place place;
    unsigned pins;
};
class Chargers {
    Place* sites_=nullptr;
    Chargers(const Chargers&)=delete;
    Chargers& operator=(const Chargers&)=delete;
public:
    unsigned count=0,date=0;
    bool rejected=false;
    Chargers()=default;
    ~Chargers(){free(sites_);}
    bool open(const char* dir){
        int f=openRead(dir,"uk.wlc");
        if(f<0){free(sites_);sites_=nullptr;count=date=0;rejected=false;return false;}
        rejected=true;
        uint8_t h[20];
        bool ok=readExact(f,h,20)&&!memcmp(h,"WLPOI001",8)&&validDate(le32(h+8));
        unsigned n=ok?le32(h+12):0;
        long bytes;
        if(!ok||!n||n>maxPlugs||(bytes=lseek(f,0,SEEK_END))<long(20+n*13)||
           bytes>long(20+n*56)||lseek(f,20,SEEK_SET)!=20){
            ::close(f);return false;
        }
        bytes-=20;
        uint8_t* raw=(uint8_t*)malloc(bytes);
        ok=raw&&readExact(f,raw,size_t(bytes))&&crc(raw,bytes)==le32(h+16);
        ::close(f);
        // Construct Place objects with ordinary new only for a checked count.
        if(!ok){free(raw);return false;}
        Place* next=static_cast<Place*>(calloc(n,sizeof(Place)));
        if(!next){free(raw);return false;}
        Buffer b(raw,bytes);
        for(unsigned i=0;i<n&&ok;i++){
            Place& p=next[i];
            p.p=Geo::read(b);p.kw=b.u16();p.flags=b.u8();
            ok=p.p.lon>=west&&p.p.lon<=3000000&&p.p.lat<=north&&p.p.lat>=49000000&&p.kw<=1000&&
               p.flags<=7&&b.string(p.name,sizeof p.name,b.u8())&&p.name[0];
        }
        free(raw);
        if(!ok||!b.finished()){free(next);return false;}
        free(sites_);sites_=next;count=n;date=le32(h+8);rejected=false;return true;
    }
    // Straight-line proximity for browsing, never treated as road distance.
    int nearby(Geo p,Nearby* list,int size,bool ccsOnly)const{
        int n=0;
        double scale=p.scale();
        if(size<=0)return 0;
        for(unsigned i=0;i<count;i++){
            const Place& s=sites_[i];
            if(ccsOnly&&!(s.flags&1))continue;
            double dx=(s.p.lon-p.lon)*scale,dy=s.p.lat-p.lat,dsq=(dx*dx+dy*dy)*.111195*.111195;
            if(n==size&&dsq>(list[n-1].dist+38)*(list[n-1].dist+38))continue;
            // An operator may list individual pedestals within one forecourt.
            // Group close, otherwise identical pins, keeping a real, nearest
            // coordinate. Never combine different plug, rating or access data.
            double d=sqrt(dsq);
            unsigned pins=1;
            for(int j=0;j<n;++j){
                const auto& a=list[j].place;
                if(fabs(list[j].dist-d)>38||s.kw!=a.kw||a.flags!=s.flags||
                   strcmp(a.name,s.name)||s.p.metres(a.p)>38)continue;
                if(d>=list[j].dist){
                    ++list[j].pins;
                    pins=0;
                }else{
                    pins=list[j].pins+1;
                    for(int k=j;k<n-1;k++)list[k]=list[k+1];
                    --n;
                }
                break;
            }
            if(!pins)continue;
            int pos=0;while(pos<n&&list[pos].dist<=d)pos++;
            if(pos>=size)continue;
            if(n<size)++n;
            for(int k=n-1;k>pos;--k)list[k]=list[k-1];
            list[pos]={d,s,pins};
        }
        return n;
    }
};
}
}
