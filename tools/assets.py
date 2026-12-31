"""Pack the 1440 × 540 dashboard layers and a bounded native font atlas."""
from PIL import Image, ImageDraw
import math, json
import numpy as np
from pathlib import Path
from zipfile import ZipFile
import glass

_, points = Path('assets/example.js').read_text().strip().rstrip(';').split(',sample=')
points = json.loads(points)
def project(lon, lat):
    return ((lon+180)/360*512, (1-math.asinh(math.tan(math.radians(lat)))/math.pi)*256)

# Keep the route overlay aligned with the camera in render.cjs.
x0,y0=project(-1.25762,51.75198)
def geo(lon,lat):
    x,y=project(lon,lat)
    return round(86+(x-x0)*458),round(164+(y-y0)*458)
route=[(*geo(x,y),mi) for x,y,mi in points]
def layer(name,dimensions):
    im=Image.open('assets/'+name+'.png')
    assert im.size==dimensions,(name,im.size)
    return im

# RGB565 retains the existing one MiB transfer policy at the new resolution.
road=layer('road',(920,540))
r,g,b=np.asarray(road.convert('RGB'),dtype=np.uint16).transpose(2,0,1)
packed=((r>>3)<<11)|((g>>2)<<5)|(b>>3)
Path('build/m40.wlmap').write_bytes(b'WLM40V02'+packed.astype('<u2').tobytes())
glass.icon()
with open('build/atlas.h','w') as h, open('build/resources/wayline.bin','wb') as out:
    print('struct Point {int x,y; double mi;};\nstatic const Point track[]={',file=h)
    for x,y,m in route:print('{%d,%d,%.5f},'%(x,y,m),file=h)
    print('};\nstruct Sprite {int offset,w,h;};',file=h)
    def pack(name,image):
        print('static const Sprite %s={%d,%d,%d};'%(name,out.tell(),*image.size),file=h)
        out.write(image.convert('RGB').tobytes('raw','BGRX'))
    pack('roadMap',road)
    pack('chrome',layer('base',(1440,540)))
    def illustration(name,source,bound):
        image=Image.open('assets/i3-'+source+'.png').convert('RGBA')
        # Trim transparent padding before uniform scaling. Never scale either
        # axis independently, even for the small on-road guidance illustration.
        box=image.getchannel('A').point(lambda a:255 if a>18 else 0).getbbox()
        image=image.crop(box)
        image.thumbnail(bound,Image.Resampling.LANCZOS)
        print('static const Sprite %s={%d,%d,%d};'%(name,out.tell(),*image.size),file=h)
        out.write(image.tobytes('raw','BGRA'))
    illustration('sideCar','side',(718,306))
    illustration('frontCar','front',(694,330))
    illustration('topCar','top',(231,373))
    # The origin is the ground contact below the rear axle in perspective
    # and the centre of the car on a flat map. The same scale applies to
    # both axes, including the small symbols for outer motorway lanes.
    print('struct RoadCar { Sprite image; int x,y; };',file=h)
    print('static const RoadCar roadCars[2][37]={',file=h)
    for model in ('i3','i3s'):
        with ZipFile('assets/'+model+'-markers.zip') as archive:
            meta=json.loads(archive.read('index.json'))
            print('{',file=h)
            views=['chase','plan']+[f'lane-{n}-{i}' for n in range(2,9) for i in range(n)]
            for key in views:
                x,y,w,ht=meta[key]['box']
                if not (0<w<=110 and 0<ht<=120 and -w<x<=0 and -ht<y<=0):
                    raise ValueError('Bad marker anchor '+model+' '+key)
                if key!='plan':
                    dx,dy=meta[key]['front']
                    vanishing=meta[key]['offset']/meta[key]['reach']
                    if max(map(abs,meta[key]['rear']))>.01 or dy>=0 or abs(dx-dy*vanishing)>.01:
                        raise ValueError('Misaligned marker '+model+' '+key)
                with archive.open(key+'.png') as stream, Image.open(stream) as image:
                    if image.mode!='RGBA' or image.size!=(4*w,4*ht):
                        raise ValueError('Incorrect camera render '+key)
                    bounds=image.getchannel('A').getbbox()
                    if not bounds or min(bounds[:2])<1 or bounds[2]>=4*w or bounds[3]>=4*ht:
                        raise ValueError('Clipped marker '+key)
                    scaled=image.resize((w,ht),Image.Resampling.LANCZOS)
                    print('{{%d,%d,%d},%d,%d},'%(out.tell(),w,ht,x,y),file=h)
                    out.write(scaled.tobytes('raw','BGRA'))
            print('},',file=h)
    print('};',file=h)
    symbols=layer('symbols',(504,36)).getchannel('A')
    print('static const int icon_offset=%d;'%out.tell(),file=h)
    out.write(symbols.tobytes())
    # Pre-rasterised Tabler outline masks. No SVG engine in the car.
    names,marks=Path('assets/instruments.wli').read_bytes().split(b'\n',1)
    labels=names.decode('ascii').split(',')
    if (not all(s.isalpha() for s in labels) or len(set(labels))!=len(labels)
            or len(marks)!=len(labels)*(28*28+36*36)):
        raise ValueError('Invalid instrument mask atlas')
    print('enum class Mark { '+','.join(labels)+' };',file=h)
    print('static const int mark_offset=%d;'%out.tell(),file=h)
    out.write(marks)
    print('struct Glyph {int pos,x,y,w,h,advance;};\nstatic const Glyph glyphs[][96]={',file=h)
    fonts=[(16,'Regular'),(20,'Regular'),(23,'Regular'),(24,'Semibold'),
           (26,'Regular'),(28,'Bold'),(30,'Semibold'),(34,'Semibold'),
           (40,'Regular'),(79,'Medium'),(100,'Medium'),(132,'Medium'),
           (18,'Semibold'),(43,'Semibold'),(53,'Semibold'),(62,'Medium')]
    for size,weight in fonts:
        f=glass.face(size,weight)
        print('{',file=h)
        for ch in [chr(c) for c in range(32,127)]+['°']:
            if size>=79 and ch not in '0123456789.-:':
                print('{},',file=h)
                continue
            if ch=="~":ch="©"
            x,y,r,b=f.getbbox(ch,anchor='ls')
            glyph=Image.new('L',(r-x,b-y))
            ImageDraw.Draw(glyph).text((-x,-y),ch,font=f,fill=255,anchor='ls')
            advance=round(f.getlength(ch))-(3 if size>=79 else 0)
            print('{%d,%d,%d,%d,%d,%d},'%(out.tell(),x,y,r-x,b-y,advance),file=h)
            out.write(glyph.tobytes())
        print('},',file=h)
    print('};\nstatic const int asset_size=%d;'%out.tell(),file=h)
