from window import run
from pathlib import Path
import struct, tempfile
with tempfile.TemporaryDirectory() as tmp:
    for opts in [(),('--compact',)]:
        with run(Path(tmp),'--lane',*opts) as d:
            pre='split-' if opts else 'wide-'
            d.choose(4,0)
            d.shot(pre+'car-actions',0,.72)
            d.turn(1)
            d.shot(pre+'choose-3d',0,.42)
            d.turn(4)
            d.shot(pre+'choose-side',0,.35)
            d.push(256)
            d.shot(pre+'actions-up')
            d.push(512)
            d.push()
            d.shot(pre+'side',0,.78)
            d.turn(1);d.push()
            d.shot(pre+'opened-3d',0,.75)
            d.push(1024)
            d.choose(0,9)
            d.turn(1);d.shot(pre+'charge-actions',4,.65)
            d.push(4);d.choose(9,5)
            d.turn(-1);d.shot(pre+'nav-actions',1,.65)
            d.push(4);d.choose(5,3);d.push()
            d.turn(1);d.shot(pre+'trip-actions',15,.61)
            d.push();d.shot(page=8)
            print('PASS info screens keep turns local, select details, cancel and enter Efficiency',pre)


def settings_gestures(folder, flags):
    prefix = 'split-' if flags else 'wide-'
    with run(folder, *flags, demo=False) as d:
        def held(keys, connected=1):
            d.seq += 1
            d.dial.send(struct.pack('<4BIIi', 67, 1, connected, 0, d.seq, keys, d.rotation))

        # Releasing OPTION and pressing the wheel in a single packet used to
        # open Music settings and immediately switch Music off.
        d.push(32)
        held(8)
        d.push()
        d.shot(page=11, delay=.55)
        held(8)
        held(0, connected=0)
        held(0)
        d.shot(page=11, delay=.5)
        d.push(8)
        d.push(1 | 2048)
        d.push(1 | 512)
        d.shot(page=12, delay=.5)
        assert not (folder / 'cockpit.bin').exists()
        d.push(4)
        d.shot(page=11, delay=.5)
        d.push(8)
        d.turn(-2)  # Music to Map files
        files = d.shot(prefix + 'map-files', 12, .55)
        # Keep both the elevation and routing rows above the reload cue.
        x, y = (637, 391) if flags else (923, 496)
        button = files.crop((x-9, y-9, x+10, y+10))
        assert sum(button.getpixel((u,v))[1] > 168 for u in range(19) for v in range(19)) > 120
        d.turn(-7)
        d.push();d.turn(6);d.push()     # Arrival reserve
        d.turn(1)
        d.push();d.turn(-9);d.push()    # Charge target
        saved = d.shot(prefix + 'charge-goals', 12, .55)
        d.push();d.turn(3);d.push(4)    # Cancel the next edit
    with run(folder, *flags, demo=False) as d:
        d.push(8);d.turn(2)
        again = d.shot(page=12, delay=.55)
        assert saved.crop((35,105,d.w-20,400)).tobytes() == again.crop((35,105,d.w-20,400)).tobytes()
    print('PASS controller chords, disconnect, map file labels and charge goals after relaunch', prefix)


for flags in [(), ('--compact',)]:
    with tempfile.TemporaryDirectory() as tmp:
        settings_gestures(Path(tmp), flags)
