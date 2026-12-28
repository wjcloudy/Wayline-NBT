#include "handset.hpp"
#include <cassert>
#include <vector>
using namespace wayline;

int main(int argc,char** argv){
    const char* path=argc>1?argv[1]:"assets/replay";
    Postcodes db;
    assert(db.open(path)&&db.count&&db.date);
    assert(db.find("").count==0&&db.find("O").count==0&&db.find("OX1 ").count==0);
    assert(db.find("OX1!").count==0&&db.find("BT11AA").count==0);
    auto prefix=db.find("OX");
    assert(prefix.count==5&&prefix.more);
    auto full=db.find("OX11AB");
    assert(full.count==1&&!full.more&&full.first[0].p.metres(Geo::degrees(-1.25884,51.75102))<15);
    auto london=db.find("SW1A1AA");
    assert(london.count==1&&london.first[0].p.metres(Geo::degrees(-.1418,51.501))<800);
    Controls c;
    c.edit(true);
    auto add=[&](int d){c.rotate(d);c.type(db,c.alphabet()[c.cursor]);};
    add(-12);add(10);
    assert(!strcmp(c.query,"OY")&&c.digits);
    c.type(db,0);assert(!c.digits&&c.alphabet()[c.cursor]=='Y');
    add(-1);assert(!strcmp(c.query,"OX")&&c.digits);
    add(1);add(0);assert(!c.digits);
    add(3);assert(!strcmp(c.query,"OX11A")&&c.suggestions.count==5);
    assert(c.shortlist()&&!strcmp(c.hits.items[1].label,"OX1 1AB"));
    c.mode=Controls::Keyboard;add(1);
    char buf[49];
    c.displayQuery(buf,sizeof buf);assert(!strcmp(buf,"OX1 1AB"));
    assert(c.shortlist()&&c.hits.count==1);
    c.edit(false);assert(!*c.query&&!c.suggestions.count);
    for(char ch:"NEW STREET 12")if(ch)c.type(db,ch);
    assert(!strcmp(c.query,"NEW STREET 12"));
    // Check every page transition, including a partial last page.
    int fd=openRead(path,"gb.wlx");
    assert(fd>=0);
    unsigned pages=(db.count+127)/128;
    assert(lseek(fd,20+pages*12,SEEK_SET)==long(20+pages*12));
    uint8_t raw[2048];
    for(unsigned i=0;i<pages;i++){
        unsigned rows=std::min(128u,db.count-i*128);
        assert(readExact(fd,raw,rows*16));
        for(unsigned j:{0u,rows-1}){
            const char* key=reinterpret_cast<char*>(raw+16*j);
            auto found=db.find(key);
            assert(found.count==1&&!strcmp(found.first[0].code,key));
        }
    }
    ::close(fd);
    printf("PASS %u verified GB locations, %u page boundaries, local search, rotary edits and address mode\n",db.count,pages);
    // Damage a row after its directory was accepted. No lookup on that
    // page may leak a result, and an invalid replacement keeps the old file.
    fd=openRead("assets/replay","gb.wlx");
    assert(fd>=0);
    std::vector<uint8_t> damaged(lseek(fd,0,SEEK_END));
    assert(lseek(fd,0,SEEK_SET)==0&&readExact(fd,damaged.data(),damaged.size()));
    ::close(fd);
    damaged.back()^=1;
    const char* dir="build/test-postcodes";
    assert(storeFile(dir,"gb.wlx",damaged.data(),damaged.size()));
    assert(db.open(dir));
    auto key=reinterpret_cast<char*>(damaged.data()+damaged.size()-16);
    assert(!db.find(key).count&&db.rejected);
    damaged[16]^=1;assert(storeFile(dir,"gb.wlx",damaged.data(),damaged.size()));
    assert(!db.open(dir)&&db.count&&db.rejected);
    puts("PASS invalid GB page and index discarded");
}
