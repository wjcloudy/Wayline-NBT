"""Launcher icon and local Lato fonts for the native resource compiler."""
from PIL import Image,ImageDraw,ImageFont
import numpy as np
from functools import lru_cache
@lru_cache(None)
def face(sz,weight='Regular'):
    return ImageFont.truetype('/usr/share/fonts/truetype/lato/Lato-'+weight+'.ttf',sz)
def ramp(y,stops):
    return np.stack([np.interp(y,[s[0] for s in stops],[s[1][c] for s in stops]) for c in range(3)],-1)
def to_img(a):
    return Image.fromarray(np.clip(a,0,255).astype('uint8'))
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
