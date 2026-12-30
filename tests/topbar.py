"""Follow the visible tabs with real controller packets on both layouts."""
import tempfile
from pathlib import Path
from window import run, BLUE

for compact in [False, True]:
    flags = ('--compact',) if compact else ()
    prefix = 'split-' if compact else 'wide-'
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        with run(root, '--lane', *flags) as d:
            # Turn to a different tab without changing the page underneath.
            d.shot(page=2)
            d.push(256)
            d.turn(1)
            focus = d.shot(prefix+'tabs')
            d.turn(6)
            end = d.shot(prefix+'tabs-setup')
            assert end.crop((165, 3, 587, 69)).tobytes()!=focus.crop((165, 3, 587, 69)).tobytes()
            d.push(512)
            d.shot(page=2)
            d.push(256)
            d.turn(-2)
            d.shot(prefix+'tabs-car')
            d.turn(-1)
            d.shot(prefix+'tabs-all')
            d.turn(10)
            d.push()
            d.shot(page=5)
            # Enter the tabs over postcode input and back out.
            d.push(64)
            d.push()
            d.push(256)
            d.turn(2)
            d.push(4)
            d.shot(page=9)
            d.push(256)
            d.turn(-1)
            d.push()
            d.shot(page=15)
        with run(root, *flags, demo=False) as d:
            d.push(32)
            d.shot(page=11)
            d.push(8)
            d.push()
            d.shot(prefix+'music-off')
            d.push(4)
            d.push(32)
            d.shot(page=0)
            d.push(256)
            d.turn(4)
            d.shot(prefix+'tabs-quiet')
            d.push()
            x = 196+98*4 if compact else 254+163*4
            assert d.shot().getpixel((x,67))==BLUE
        with run(root, *flags, demo=False) as d:
            d.push(32)
            d.shot(page=0)
            d.push(2)
            d.turn(13)
            d.shot(prefix+'picker-quiet')
            d.push()
            assert d.shot().getpixel((x,67))==BLUE
        print('PASS top row, left to all pages, text input, saved hidden Music, ignored MEDIA',prefix)
