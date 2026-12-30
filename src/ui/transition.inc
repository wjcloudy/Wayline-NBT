// Keep only a single outgoing body, allocated by the foreground viewer. The
// service has no frame buffers for animation. Never read back the GL surface.
class Transition {
    uint32_t* before=nullptr;
    bool lastGl=false;
public:
    ~Transition(){free(before);}
    void capture(bool small){
        if(!before)before=static_cast<uint32_t*>(malloc(sizeof pixels));
        if(!before){motion.duration=0;return;}
        // The GLES presenter stores a straight-alpha HUD, not the rendered
        // road. Rebuild the last plane once before requesting a new map.
        // The worker only swaps its front bitmap on a foreground request.
        if(lastGl&&road::background){
            road::plane.software(before,W,road::background);
            if(small){
                for(int j=0;j<348;j++){
                    const unsigned* r=before+(75+j*4/3)*W+8;
                    for(int i=0;i<612;i++){
                        int u=i*4/3,a=(i%3+1)*64;
                        before[(75+j)*W+i]=blend(blend(r[u],r[u+1],a),
                            blend(r[u+W],r[u+W+1],a),(j%3+1)*64);
                    }
                }
            }
        }
        for(int y=75;y<H;y++){
            const int n=lastGl&&road::background&&y<(small?423:H)?(small?612:880):0;
            unsigned* dest=before+W*y;
            for(int x=0;x<n;x++){
                unsigned hud=pixels[y][x];
                dest[x]=blend(dest[x],hud&0xffffff,hud>>24);
            }
            for(int x=n;x<(small?CW:W);x++)dest[x]=pixels[y][x]&0xffffff;
        }
    }
    void layer(bool small){
        lastGl=road::background!=nullptr;
        if(!before||!motion.changing())return;
        const int cols=small?CW:W;
        // Enter and return move in opposite directions. Read a row from
        // the far edge first, so the incoming pixels survive in-place.
        const double f=double(motion.now-motion.start)/motion.duration;
        const int travel=lastGl?0:int(lround((1.-Glide::curve(f))*(small?20:29)));
        const unsigned mix=unsigned(lround(255*ease(f)));
        for(int y=75;y<H;y++){
            auto* dst=pixels[y];
            const auto* prev=before+y*W;
            // A returning inspector and Vehicle share the same frame.
            // Do not cross-fade a still over the moving camera.
            int begin=motion.joinedBody&&y<(small?360:453)?(small?612:821):0;
            if(motion.direction>0){
                for(int x=begin;x<cols;++x)dst[x]=blend(prev[x],dst[std::min(cols-1,x+travel)],mix);
            }else{
                for(int x=cols-1;x>=begin;--x)dst[x]=blend(prev[x],dst[std::max(0,x-travel)],mix);
            }
        }
    }
    void fallback(){lastGl=false;motion.duration=0;}
};
Transition transition;
