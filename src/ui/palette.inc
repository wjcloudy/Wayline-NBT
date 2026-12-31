// Native theme colours. Draw with the selected material at the source.
// Never recolour a finished framebuffer. That would change the i3 paint,
// road network, traffic, live energy colours and GL transmission channel.
namespace palette {
bool warm=false;
inline unsigned ember(unsigned c){
    // Keep the dark glass close to charcoal. The middle values carry
    // the red-orange reflection and the brightest strokes approach ivory.
    const int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
    if(b<=r||g>b)return c;
    const int d=b-r;
    const int light=std::min(255,std::max(0,(b-35)*2));
    const int red=r+(d*(201+54*light/255)+127)/255;
    const int green=r+((g-r)*(74+108*r/255)+d*(20+41*light/255)+127)/255;
    const int blue=r+(d*(105-100*light/255)+127)/255;
    return (c&0xff000000)|unsigned(red<<16|green<<8|blue);
}
}
inline unsigned skin(unsigned cool){return palette::warm?palette::ember(cool):cool;}
constexpr unsigned white=0xf8fcff,mint=0x65edc3;
unsigned bg=0x030e1b,dim=0xaec5db,accent=0x69d6ff,amber=0xffbe64;
void selectPalette(bool warm){
    palette::warm=warm;
    bg=warm?0x160e10:0x030e1b;
    dim=warm?0xd6beb6:0xaec5db;
    accent=warm?0xffa463:0x69d6ff;
    amber=warm?0xffde6b:0xffbe64;
}
