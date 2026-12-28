"""Render the fixed chrome of the 1280 x 480 instrument panel at build time."""
from PIL import Image,ImageDraw,ImageFont
import math
import numpy as np
from functools import lru_cache
@lru_cache(None)
def face(sz,weight='Regular'):
    return ImageFont.truetype('/usr/share/fonts/truetype/lato/Lato-'+weight+'.ttf',sz)
W,H=1280,480
y,x=np.mgrid[:H,:W]
def halo(cx,cy,w,h):
    return np.exp(-((x-cx)/w)**2-((y-cy)/h)**2)
def ramp(y,stops):
    return np.stack([np.interp(y,[s[0] for s in stops],[s[1][c] for s in stops]) for c in range(3)],-1)
def to_img(a):
    return Image.fromarray(np.clip(a,0,255).astype('uint8'))
def slab(w,h,on=True):
    yy,xx=np.mgrid[:h,:w]
    v,u=yy/(h-1),xx/(w-1)
    a=ramp(v,[(0,(183,238,255)),(.032,(55,151,232)),(.12,(12,100,187)),(.55,(1,46,107)),(.88,(1,24,57)),(.97,(10,87,155)),(1,(80,197,255))])
    edge=.52-.21*u+.10*np.sin(2.9*u)
    a+=(v<edge)[:,:,None]*[18,22,31]
    a+=np.exp(-((u-.12)/.24)**2-((v-.02)/.58)**2)[:,:,None]*[14,42,49]
    a+=np.exp(-((u-.61)/.27)**2-((v-.987)/.045)**2)[:,:,None]*[65,107,110]
    a+=np.exp(-xx/6.)[:,:,None]*[34,86,119]
    a[:,-1]=[81,161,221]
    if not on:a*=.43
    return to_img(a)
def rule(im,x0,y0,w):
    d=ImageDraw.Draw(im)
    for i in range(w):
        v=math.sin(math.pi*i/w)**.45
        d.point((x0+i,y0),fill=tuple(int(k*v) for k in [78,108,130]))
        d.point((x0+i,y0+1),fill='#010409')
def glyph(which,S=4):
    im=Image.new('RGBA',(64*S,64*S))
    d=ImageDraw.Draw(im)
    def line(*p,c='#f3f9ff',w=3):
        d.line([i*S for i in p],c,w*S,joint='curve')
    def ellipse(x,y,r,c='#f3f9ff',fill=None):
        d.ellipse(((x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S),fill,c,3*S)
    if which==0:
        line(12,42,12,29,17,25,22,17,42,17,47,25,52,29,52,42,12,42)
        line(17,25,47,25);line(17,31,25,33);line(47,31,39,33)
        line(16,42,16,48,w=5);line(48,42,48,48,w=5)
    if which==1:
        line(13,50,30,13,33,13,50,50,31,41,13,50)
        line(32,19,32,38,46,46,32,19,c='#9ddcff')
    if which==2:
        line(10,20,49,20,49,45,10,45,10,20);line(54,28,54,38,w=4)
        d.polygon([(34*S,23*S),(22*S,34*S),(30*S,34*S),(25*S,43*S),(39*S,30*S),(31*S,30*S)],fill='#f3f9ff')
    if which==3:
        ellipse(15,44,6);ellipse(48,20,6);line(21,44,41,44,44,41,44,35,41,32,23,32,20,29,20,23,23,20,42,20)
    if which==4:
        for a,b in [(18,22),(32,42),(46,28)]:
            line(11,a,b-5,a);line(b+5,a,53,a);ellipse(b,a,5)
    return im.resize((56,56),Image.Resampling.LANCZOS)
def logo(n):
    s=n*3
    im=Image.new('RGBA',(s,s))
    d=ImageDraw.Draw(im)
    for poly,col in [([(.045,.25),(.18,.25),(.35,.64),(.29,.79)],'#c9d9ea'),([(.29,.79),(.49,.265),(.56,.43),(.41,.79)],'#f3faff'),([(.49,.265),(.59,.265),(.71,.64),(.65,.79)],'#97badc'),([(.65,.79),(.855,.21),(.985,.21),(.77,.79)],'#59bfff')]:
        d.polygon([(int(a*s),int(b*s)) for a,b in poly],fill=col)
    return im.resize((n,n),Image.Resampling.LANCZOS)
def icon():
    yy,xx=np.mgrid[:256,:256]
    a=ramp(yy,[(0,(55,113,156)),(125,(9,29,55)),(127,(3,12,25)),(255,(0,51,107))])
    im=to_img(a).convert('RGBA')
    im.alpha_composite(logo(222),(17,17))
    im.save('build/icon.png')

def base(stage=False):
    a=ramp(y,[(0,(87,108,128)),(1,(44,61,81)),(14,(24,34,48)),(40,(4,9,16)),(55,(10,21,33)),(56,(1,3,7)),(58,(72,106,139)),(59,(7,12,17)),(92,(12,22,33)),(250,(6,11,18)),(415,(3,6,10)),(421,(0,0,0)),(423,(88,111,135)),(424,(26,37,52)),(450,(9,16,23)),(476,(3,6,11)),(479,(22,34,43))])
    def glow(q,c):
        a[:]+=q[:,:,None]*c
    # Polished upper and lower bezels with a curved studio reflection.
    glow((y<18+18*(1-x/1280)**2)*np.exp(-y/58),[19,25,30])
    glow(halo(268,0,303,22),[32,40,49])
    glow(halo(370,59,292,3),[47,111,162])
    glow(halo(248,58,57,.87),[159,164,165])
    glow(halo(905,423,245,1.25),[37,86,127])
    glow((y>423)&(y<446-8*np.cos(x/338)),[10,12,15])
    glow(halo(426,254,374,150),[14,35,60])
    left=(x>81)&(x<754)&(y>=60)&(y<423)
    glow(left*(y<245-.21*x)*np.exp(-(y-60)/134),[16,22,28])
    glow(left*halo(416,397,309,37),[6,13,21])

    if stage:
        glow(left*halo(397,355,316,1),[44,81,119])
        glow(halo(394,232,350,116)*left,[34,66,96])
        glow(halo(420,276,248,78)*left,[50,75,95])
        glow(halo(423,290,360,10)*left,[8,44,92])
        glow(halo(423,290,380,1.1)*left,[112,174,229])
        glow(halo(400,296,258,31)*left,[32,56,75])
        # Twin elliptical inlays on the showroom floor.
        r=np.sqrt(((x-414)/310)**2+((y-307)/39)**2)
        glow(np.exp(-((r-1)*49)**2)*left,[29,72,105])
        glow(np.exp(-((r-.96)*59)**2)*left,[19,36,52])
    # Smoked right-hand pane, bevel and a soft, swept reflection.
    m=(x>=755)&(y>59)&(y<423)
    q=(x-755)/525
    curve=176-92*q+10*np.sin(q*3.14)
    glow(m*halo(889,63,381,151),[16,32,50])
    glow(m*np.exp(-((y-curve)/96)**2)*(y<curve),[17,21,27])
    glow(m*np.exp(-((y-curve)/1.2)**2),[8,11,14])
    glow(m*halo(1266,408,279,89),[6,14,24])
    glow(m*np.exp(-np.abs(x-755)/7),[10,18,26])
    glow(m*halo(756,129,1,162),[119,148,176])
    im=to_img(a).convert('RGBA')
    d=ImageDraw.Draw(im)
    for xx in range(-2000,2500,140):
        d.line((408+(xx-408)*.08,297,xx,420),fill=(24,53,77),width=1)
    for yy in [299,303,311,325,348,384,420]:
        d.line((80,yy,754,yy),fill='#17334a')
    # Clip the floor grid to the left field, fading out towards the bezel.
    grid=np.array(im)[:,:,:3].astype(float)
    mask=(halo(411,319,382,58)*.56*(x<750)*stage)[:,:,None]
    im=to_img(a*(1-mask)+grid*mask).convert('RGBA')
    ry,rx=np.mgrid[:363,:81]
    rail=ramp(ry%72,[(0,(66,78,91)),(1,(36,48,61)),(21,(20,29,38)),(54,(6,11,17)),(71,(19,28,35))])
    rail+=((ry%72)<(39-rx*.18))[:,:,None]*[9,12,16]
    rail+=np.exp(-rx/4)[:,:,None]*[24,27,30]
    im.paste(to_img(rail),(0,60))
    d=ImageDraw.Draw(im)
    for i in range(5):
        im.alpha_composite(glyph(i),(12,68+72*i))
        rule(im,0,131+i*72,81)
    for xx in (80,754):
        d.line((xx,60,xx,421),fill='#455666');d.line((xx+1,60,xx+1,421),fill='#03060a')
    for x1 in (338,615,934):
        d.line((x1,436,x1,466),'#02050a')
        d.line((x1+1,436,x1+1,466),'#3c4855')
    # Controller with machined edge, built once as part of the footer.
    yy,xx=np.mgrid[-22:23,-22:23]
    radius=np.hypot(xx,yy)
    theta=np.arctan2(yy,xx)
    dial=ramp(radius,[(0,(42,57,71)),(12,(9,15,23)),(13,(4,7,9)),(14,(186,205,221)),(17,(58,68,83)),(18,(205,226,243)),(19,(2,6,9)),(20,(2,3,4))])
    dial+=((radius>13)&(radius<18))[:,:,None]*(np.cos(3*theta-1)*70+np.sin(theta*48)*17)[:,:,None]
    dial+=((radius<13)&(yy<-1))[:,:,None]*[15,20,23]
    dial+=np.exp(-(xx/2)**2-((yy+10)/4)**2)[:,:,None]*[106,199,250]
    im.paste(to_img(dial),(22,429),Image.fromarray(np.clip((21-radius)*255,0,255).astype('uint8')))
    im.alpha_composite(logo(55),(13,1))
    d.text((89,40),'Wayline',font=face(32,'Bold'),fill='#f5fbff',anchor='ls')
    for i in range(14):
        d.line((229+i,15+i,232+i,15+i),fill='#75c9ff')
        d.line((229+i,42-i,232+i,42-i),fill='#75c9ff')
    for p in [816,1082]:
        d.line((p,13,p,44),fill='#44505f')
        d.line((p+1,13,p+1,44),fill='#06080a')
    return im
def select(index):
    im=slab(81,72).convert('RGBA')
    im.alpha_composite(glyph(index),(12,8))
    ImageDraw.Draw(im).rectangle((0,1,3,70),fill='#79d7ff')
    return im
def carstage():
    # Lay out the supplied RGBA artwork as a UI sprite at panel resolution.
    im=base(True)
    car=Image.open('assets/i3.png').convert('RGBA')
    car.thumbnail((556,257),Image.Resampling.LANCZOS)
    cx=414-car.width//2
    soft=halo(420,305,219,30)*.86+halo(379,333,69,5)*.89+halo(604,294,60,7)*.86
    im=to_img(np.array(im)[:,:,:3]*(1-np.minimum(soft,.99))[:,:,None]).convert('RGBA')
    im.alpha_composite(car,(cx,336-car.height))
    return im.crop((82,60,754,356))
