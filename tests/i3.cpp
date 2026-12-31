#include "i3.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace wayline;
using namespace wayline::vehicle3d;
static const int W=840,H=540;
static unsigned surface[W*H];

static void set32(uint8_t* p,unsigned v){
    for(int i=0;i<4;i++)p[i]=uint8_t(v>>(8*i));
}
static void damaged(){
    // Sparse temporary copy with a corrupt first frame. Exercise parser
    // bounds independently of the per-frame integrity check.
    char dir[]="build/test-studio-XXXXXX";
    assert(mkdtemp(dir));
    Model model;
    Ink screen(surface,W,H);
    assert(!model.open(dir));
    model.release();
    auto source=fileAt("build/resources","i3.wl3");
    assert(source);
    uint8_t header[16+240*12];
    assert(fread(header,1,sizeof header,source)==sizeof header);
    const unsigned length=le32(header+sizeof(header)-12)+le32(header+sizeof(header)-8);
    std::vector<uint8_t> body(le32(header+20));
    assert(fread(body.data(),1,body.size(),source)==body.size());
    fclose(source);
    auto write=[&](bool complete){
        FILE* f=fileAt(dir,"i3.wl3","wb");
        assert(f);
        assert(fwrite(header,1,sizeof header,f)==sizeof header);
        assert(fwrite(body.data(),1,body.size(),f)==body.size());
        assert(!fflush(f));
        if(complete)assert(ftruncate(fileno(f),length)==0);
        assert(fclose(f)==0);
    };
    write(false);
    assert(!model.open(dir));model.release();
    header[12]^=1;write(true);
    assert(!model.open(dir));model.release();
    header[12]^=1;
    auto reject=[&](){
        write(true);
        assert(model.open(dir));
        assert(!model.draw(screen,23,90,0,0,0,0,NAN,0));
        model.release();
    };
    body[80]^=1;
    reject();
    body[80]^=1;
    // Exercise invalid stream lengths with recomputed integrity fields.
    auto original=body;
    auto rejectRepacked=[&](){
        set32(header+24,crc(body.data(),body.size()));
        set32(header+12,crc(header+16,sizeof(header)-16));
        reject();
        body=original;
    };
    const size_t streams=180+12*254*3+358*4;
    assert(body.size()>streams+8);
    set32(body.data()+streams,0xffffffffu);rejectRepacked();
    set32(body.data()+streams+4,0xffffffffu);rejectRepacked();
    // A token stream ending partway through the first escape must fail.
    set32(body.data()+streams,1);
    body.at(streams+8)=128;
    rejectRepacked();
    // Last opacity byte is an incomplete escape or a run with excess output.
    body.back()=128;
    body.at(body.size()-2)=128;
    rejectRepacked();
    // A scanline offset exceeding the image width must fail even if the
    // container CRC matches and the remainder is a valid image.
    body[180+254*3]=body[180+254*3+1]=255;
    rejectRepacked();
    char path[256];
    assert(fileName(path,sizeof path,dir,"i3.wl3"));
    assert(!remove(path));assert(!rmdir(dir));
}

int main(){
    Inspector view;
    Model model;
    Ink screen(surface,W,H);
    assert(model.open("build/resources"));
    auto draw=[&](float angle,float pack,float wheel=0,int corner=0,double power=NAN,uint64_t time=0){
        std::fill(surface,surface+W*H,0u);
        assert(model.draw(screen,23,90,angle,pack,wheel,corner,power,time));
        assert(model.bytes()<2800000);
    };
    auto hash=[](){return crc(reinterpret_cast<const uint8_t*>(surface),sizeof surface);};
    view.enter(Inspector::Wheels);
    int order[]={0,1,3,2};
    for(int i=0;i<4;i++){
        assert(view.corner()==order[i]);
        draw(view.target(),0,0,view.corner());
        unsigned original=hash();
        draw(view.target(),0,1,view.corner());
        assert(hash()!=original);
        draw(view.target(),0,1,order[(i+2)%4]);
        assert(hash()==original);
        view.rotate(1);
    }
    view.cycle(1);
    assert(view.corner()==0&&view.view==Inspector::Body);
    int start=view.angle;
    view.rotate(-1203);
    assert(view.angle==(start+360-54)%360);
    view.rotate(1203);
    assert(view.angle==start);
    int count=0;
    double elapsed=0;
    unsigned standard[2]={};
    for(int variant=0;variant<2;variant++){
      assert(model.open("build/resources",variant==1));
      for(int layer=0;layer<2;layer++)for(int angle=0;angle<360;angle+=3){
        const auto before=std::chrono::steady_clock::now();
        draw(float(angle),float(layer));
        elapsed+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-before).count();
        // Dark shadow is allowed to extend beyond the studio. Bodywork
        // and wheels must stay within the viewport through the whole turn.
        int visible=0;
        for(int y=90;y<448;y++)for(int x=23;x<807;x++){
            if((surface[y*W+x]&255)>35){
                assert(x!=23&&x!=806&&y!=90&&y!=447);
                visible++;
            }
        }
        assert(visible>8500);
        if(!angle){
            if(!variant)standard[layer]=hash();
            else assert(standard[layer]!=hash());
        }
        count++;
      }
    }
    assert(count==480);
    assert(model.open("build/resources",false));
    draw(0,0);
    assert(hash()==standard[0]);
    draw(-45,0);
    unsigned reference=hash();
    draw(315,0);
    assert(hash()==reference);
    for(int phase=0;phase<=16;phase++)draw(45,phase/16.f);
    draw(45,1);
    unsigned idle=hash();
    draw(45,1,0,0,.03,300);
    assert(hash()==idle);
    draw(45,1,0,0,25,300);
    unsigned charge=hash();
    draw(45,1,0,0,-25,300);
    assert(hash()!=charge&&hash()!=idle);
    draw(45,1,0,0,25,900);
    assert(hash()!=charge);
    assert(!model.draw(screen,23,90,NAN,1,0,0,NAN,0));
    // Exercise partial clipping and an entirely offscreen caller.
    assert(model.draw(screen,-432,-175,15,0,0,0,NAN,0));
    assert(model.draw(screen,W,H,10,1,0,0,-34,800));
    for(int i=0;i<7;i++){
        model.release();assert(model.bytes()<8192);
        assert(model.open("build/resources"));
        draw(i*15.f,i%2);
    }
    for(int variant=0;variant<2;variant++){
        assert(model.open("build/resources",variant));
        auto lights=[&](int angle,int brake){
            std::fill(surface,surface+W*H,0u);
            assert(model.draw(screen,23,90,angle,0,0,0,NAN,0,brake));return hash();
        };
        assert(lights(270,1)!=lights(270,0));
        assert(lights(54,1)==lights(54,0)); // no light through the bonnet
        assert(model.open("build/resources",variant,true));
        double doors[]={0,0,0,0,0,0};
        auto cabin=[&](double heat,bool show,unsigned tick=500){
            std::fill(surface,surface+W*H,0u);
            assert(model.cutaway(screen,23,90,heat,doors,show,tick));
            assert(model.bytes()<2800000);return hash();
        };
        const unsigned plain=cabin(0,false),low=cabin(1,false),medium=cabin(2,false),high=cabin(3,false);
        assert(plain!=low&&low!=medium&&medium!=high);
        assert(plain==cabin(4,false)&&plain==cabin(NAN,false)&&plain!=cabin(0,true));
        assert(high!=cabin(3,false,1600)); // the warm glow still breathes
        for(double& door:doors){
            door=1;assert(cabin(0,false)!=plain);door=0;
        }
    }
    puts("PASS both i3 variants, overhead cabins, three heat levels, six access markers and rear brake response");
    model.release();
    damaged();
    std::printf("Studio: %d views, %.2f ms/frame incl. file read and drawing (host), all angles and bounds passed\n",count,elapsed/count);
}
