// Headless, simulated desktop demonstration using the actual NBT drawing path.
// Write 1440 x 540 BGRA frames on stdout. No HUD mock-ups or vehicle connection.
#define main waylineDesktopMain
#include "../src/main.cpp"
#undef main

namespace {
void sequence(int frameNo){
    using namespace view;
    switch(frameNo){
    case  40: input(trip,'d');break;                      // Vehicle > studio
    case  62: case 72: case 82: case 92: case 102: case 112: trip.dial(1);break;
    case 135: trip.press();break;                         // Battery cutaway
    case 154: case 164: case 174: case 184: case 194: trip.dial(-1);break;
    case 214: trip.go(Drive);break;
    case 317: input(trip,'d');break;                      // Drive > energy flow
    case 425: trip.go(Cabin);break;
    case 449: trip.tilt(-1);break;
    case 484: trip.tilt(1);break;
    case 521: trip.go(Efficiency);break;
    case 562: case 610: case 669: case 712: trip.press();break;
    case 768: input(trip,'u');break;
    case 790: trip.dial(1);break;
    case 804: trip.dial(1);break;
    case 822: trip.optionAction();break;                  // Guide from menu
    case 843: input(trip,'d');break;
    case 870: input(trip,kHostKeyBackspace);break;
    case 874: input(trip,kHostKeyBackspace);break;
    case 875: input(trip,'l');break;                      // Replayed M40 lane scene
    }
}
}

int main(){
    const char* dir="build/resources";
    if(readFile(dir,"wayline.bin",data,sizeof data)!=sizeof data)return 1;
    prepareChrome();
    trip.car.inputs.enabled=true;
    trip.start("assets/replay",nullptr,true,false);
    if(!trip.replay){fprintf(stderr,"Missing replay in assets/replay\n");trip.shutdown();return 2;}
    trip.seconds=689.;
    trip.go(Vehicle);
    for(int f=0;f<954;f++){
        trip.active().step(1./30.);
        sequence(f);
        atlas::FileAccess access;
        trip.tick(10000+f*1000/30);
        if(trip.wantStudio())bodyModel.open(dir,trip.prefs.sport,trip.page==Cabin&&!trip.carView.open);
        else bodyModel.release();
        access.release();
        if(motion.begin(trip))transition.capture(trip.compact());
        draw(trip);
        transition.layer(trip.compact());
        if(fwrite(pixels,1,sizeof pixels,stdout)!=sizeof pixels){trip.shutdown();return 3;}
    }
    trip.shutdown();
    bodyModel.release();
    return 0;
}
