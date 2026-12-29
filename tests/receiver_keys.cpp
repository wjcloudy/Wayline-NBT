// Exercise the upstream decoder's real default key table. Bench only.
// No NBT-AAD files or compiled receiver components ship in Wayline.
#include <cassert>
#include <cstdio>
#include "car/controller_feed.hpp"
#include "nbt/controller_wire.h"

int main() {
    using nbt::car::FeedDecoder;
    nbt::car::CcsConfig defaults;
    FeedDecoder d;
    d.configure(defaults);
    struct Check {const char* label; uint32_t bit; uint32_t id;};
    const Check buttons[]={
        {"PUSH",NBT_CONTROLLER_PUSH,23},{"UP",NBT_CONTROLLER_TILT_UP,19},
        {"DOWN",NBT_CONTROLLER_TILT_DOWN,20},{"LEFT",NBT_CONTROLLER_TILT_LEFT,21},
        {"RIGHT",NBT_CONTROLLER_TILT_RIGHT,22},{"BACK",NBT_CONTROLLER_BACK,4},
        {"MENU",NBT_CONTROLLER_MENU,3},{"OPTION",NBT_CONTROLLER_OPTION,0},
        {"COM",NBT_CONTROLLER_COM,5},{"MEDIA",NBT_CONTROLLER_MEDIA,65537},
        {"NAV",NBT_CONTROLLER_NAV,65538},{"MAP",NBT_CONTROLLER_MAP,65538}
    };
    nbt::car::CcsEvent output[FeedDecoder::kMaxEvents];
    for(const Check &b : buttons) {
        auto ev=nbt::controller::Event{b.bit,0,0};
        assert(d.feed(b.bit,true,ev,output,FeedDecoder::kMaxEvents)==1);
        assert(output[0].keycode==b.id && output[0].down && !output[0].cancel);
        ev={0,b.bit,0};
        assert(d.feed(0,true,ev,output,FeedDecoder::kMaxEvents)==1);
        assert(output[0].keycode==b.id && !output[0].down && !output[0].cancel);
        printf("%s=%u ",b.label,b.id);
    }
    for (int step=-3;step<=3;++step) if(step) {
        auto ev=nbt::controller::Event{0,0,step};
        assert(d.feed(0,true,ev,output,FeedDecoder::kMaxEvents)==1);
        assert(output[0].kind==2 && output[0].keycode==65536 && output[0].delta==step);
    }
    puts("ROTARY=65536");
    puts("PASS NBT-AAD Manager feed, 12 keys and 6 signed wheel deltas");
}
