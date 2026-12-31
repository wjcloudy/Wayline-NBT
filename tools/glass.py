"""Fonts for the native resource compiler."""
from functools import lru_cache

from PIL import ImageFont


@lru_cache(None)
def face(sz,weight='Regular'):
    return ImageFont.truetype('/usr/share/fonts/truetype/lato/Lato-'+weight+'.ttf',sz)
