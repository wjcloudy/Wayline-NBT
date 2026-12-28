"""Compile Wayline's offline demo tiles and route into a 1280x480 dashboard resource."""
from PIL import Image, ImageDraw, ImageFont
import math, json
from pathlib import Path
import glass

tiles, points = Path('assets/example.js').read_text().strip().rstrip(';').split(',sample=')
tiles = json.loads(tiles.split('=', 1)[1])
points = json.loads(points)
def project(lon, lat):
    return ((lon+180)/360*512, (1-math.asinh(math.tan(math.radians(lat)))/math.pi)*256)

x0,y0=project(-1.25762,51.75198)
def xy(x,y):
    return (round(63+(x-x0)*376),round(79+(y-y0)*376))
def geo(x,y):
    return xy(*project(x,y))
def font(size,bold=False):
    return glass.face(size,'Bold' if bold else 'Regular')

scale=3
im=Image.new('RGB',(672*scale,363*scale),'#12212d')
d=ImageDraw.Draw(im)
col=['#203442','#122e32','#16405a','#216588','#263a48','#324954','#415969']
for i in range(7):
    for key,layers in tiles.items():
        z,tx,ty=map(int,key.split('/'))
        if i>=len(layers): continue
        for path in layers[i]:
            ps=[tuple(v*scale for v in xy(tx+u/4096,ty+v/4096)) for u,v in zip(path[::2],path[1::2])]
            if len(ps)<2:continue
            if i<3:d.polygon(ps,col[i])
            else:d.line(ps,col[i],width=[0,0,0,5,3,5,8][i],joint='curve')
route=[(*geo(x,y),mi) for x,y,mi in points]
for width,color in [(13,'#081728'),(8,'#68baff'),(5,'#0b97ff')]:
    d.line([(x*scale,y*scale) for x,y,_ in route],color,width*scale,joint='curve')
for x,y,name,size in [(84,35,'Oxford',22),(681,234,'London',22),(390,149,'High Wycombe',16),(243,296,'Reading',17),(444,286,'Slough',16),(625,117,'Watford',16),(222,67,'Thame',15),(433,34,'Aylesbury',15)]:
    d.text((round(x*.868*scale),y*scale),name,anchor='mm',font=font((size+2)*scale,size>20),fill='#f5faff' if size>20 else '#aec3d3',stroke_width=2*scale,stroke_fill='#12212d')
d.text((15*scale,344*scale),'© OpenStreetMap contributors',anchor='lm',font=font(15*scale),fill='#b6c9d6',stroke_width=4,stroke_fill='#12212d')
im=im.resize((672,363),Image.Resampling.LANCZOS)

# The replaceable map layer has the same extent and route alignment as the bundled fallback.
Path('build/m40.wlmap').write_bytes(b'WLM40V01'+im.tobytes('raw','BGRX'))
glass.icon()
with open('build/atlas.h','w') as h, open('build/resources/wayline.bin','wb') as out:
    print('struct Point {int x,y; double mi;};\nstatic const Point track[]={',file=h)
    for x,y,m in route:print('{%d,%d,%.5f},'%(x,y,m),file=h)
    print('};\nstruct Sprite {int offset,w,h;};',file=h)
    def pack(name,image):
        print('static const Sprite %s={%d,%d,%d};'%(name,out.tell(),*image.size),file=h)
        out.write(image.convert('RGB').tobytes('raw','BGRX'))
    pack('roadMap',im)
    pack('chrome',glass.base())
    pack('vehicle',glass.carstage())
    pack('selection',glass.slab(610,58))
    for i in range(5):pack('rail%d'%i,glass.select(i))
    print('struct Glyph {int pos,x,y,w,h,advance;};\nstatic const Glyph glyphs[][96]={',file=h)
    for size,weight in [(18,'Regular'),(20,'Regular'),(22,'Bold'),(24,'Regular'),(26,'Bold'),(30,'Regular'),(35,'Bold'),(44,'Regular'),(58,'Regular'),(68,'Regular'),(78,'Light')]:
        f=glass.face(size,weight)
        print('{',file=h)
        for ch in [chr(c) for c in range(32,127)]+['°']:
            x,y,r,b=f.getbbox(ch,anchor='ls')
            g=Image.new('L',(r-x,b-y))
            ImageDraw.Draw(g).text((-x,-y),ch,font=f,fill=255,anchor='ls')
            print('{%d,%d,%d,%d,%d,%d},'%(out.tell(),x,y,r-x,b-y,round(f.getlength(ch))),file=h)
            out.write(g.tobytes())
        print('},',file=h)
    print('};\nstatic const int asset_size=%d;'%out.tell(),file=h)
