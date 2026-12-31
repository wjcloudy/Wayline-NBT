"""Exercise both Drive modes and the saved instrument choice via real controller events."""
from pathlib import Path
from tempfile import TemporaryDirectory
import struct
import zlib
from window import run

DRIVE, SETUP = 15, 12
BACK, UP, DOWN, LEFT, RIGHT = 4, 256, 512, 1024, 2048


def pixels(image):
    return (image.getpixel((x, y)) for x in range(image.width) for y in range(image.height))


def check(flags):
    prefix = "drive-" + ("split-" if flags else "wide-")
    with TemporaryDirectory() as folder, run(Path(folder), "--lane", *flags) as d:
        d.choose(4, 3)
        a1 = d.shot(prefix + "A1", DRIVE, .68)
        w = a1.width
        assert a1.size == (960 if flags else 1440, 540)
        # Dark glyphs on two lit Frost discs, even in the compact header.
        for x in (28 if flags else 50,102 if flags else 128):
            cue=a1.crop((x-11,42,x+12,65))
            bright=sum(b>225 and g>177 for r,g,b in pixels(cue))
            dark=sum(b<105 for r,g,b in pixels(cue.crop((6,6,17,17))))
            assert 219<bright<425 and dark>18,(x,bright,dark)
        d.push(RIGHT)
        m1 = d.shot(prefix + "M1", DRIVE, .66)
        image = (0, 90, w//2, 420)
        assert m1.crop(image).tobytes() != a1.crop(image).tobytes()
        d.turn(-1)
        remote=d.shot(prefix+"M1-zoom-out",DRIVE,.83)
        d.turn(1)
        restored=d.shot(page=DRIVE,delay=.84)
        assert remote.crop(image).tobytes()!=m1.crop(image).tobytes()
        assert restored.crop(image).tobytes()==m1.crop(image).tobytes()
        power=(690,266,924,325) if flags else (976,275,1390,340)
        assert remote.crop(power).tobytes()==m1.crop(power).tobytes()
        d.push(LEFT)
        d.push(DOWN)
        direct=d.shot(page=DRIVE,delay=.6)
        assert direct.crop(image).tobytes()!=a1.crop(image).tobytes()
        d.push(DOWN)
        d.push(8)
        d.shot(prefix + "setup-A1", SETUP, .58)
        d.push()
        d.turn(1)
        d.shot(prefix + "setup-A4", SETUP, .56)
        d.push(BACK)  # Cancel, leave the setting open on A1.
        d.shot(page=SETUP, delay=.42)
        d.push()
        d.turn(-1)
        d.push()
        d.push(BACK)
        a4 = d.shot(prefix + "A4", DRIVE, .55)
        assert a4.crop(image).tobytes() not in {a1.crop(image).tobytes(), m1.crop(image).tobytes()}
        d.push(RIGHT)
        again = d.shot(page=DRIVE, delay=.55)
        # Right again uses the very same map, no second layout picker.
        assert m1.crop(image).tobytes() == again.crop(image).tobytes()
        d.push(BACK)
        d.push(UP)
        tabs = d.shot(prefix + "tabs", delay=.56)
        d.push()
        returned = d.shot(page=DRIVE, delay=.5)
        assert tabs.crop((0, 0, w//2, 75)).tobytes() != returned.crop((0, 0, w//2, 75)).tobytes()
        print("PASS", prefix, "A1, M1, A4, Settings preview, cancel, save, Left, BACK and Up")


def saved(flags):
    prefix = "drive-" + ("split-" if flags else "wide-")
    with TemporaryDirectory() as temp:
        folder = Path(temp)
        prefs = folder / "cockpit.bin"
        # Start on Drive with the previous Orbit layout and speech enabled.
        old = b"WLC4" + bytes((12*16 + 8, 6, 2, 35, 3, 3))
        prefs.write_bytes(old + struct.pack("<I", zlib.crc32(old)))
        with run(folder, *flags, demo=False) as d:
            d.shot(page=DRIVE, delay=.57)
            d.push(8)
            d.turn(20)
            d.shot(prefix + "config-A1", SETUP, .51)
            d.push()
            d.turn(1)
            d.shot(prefix + "config-A4", SETUP, .45)
            d.push()
            d.push(BACK)
            d.shot(page=DRIVE, delay=.55)
            d.push(RIGHT)
            d.shot(page=DRIVE, delay=.5)
            data = prefs.read_bytes()
            assert data[:10] == b"WLC5" + bytes((24, 6, 2, 35, 7, 3)), data
        with run(folder, *flags, demo=False) as d:
            m1 = d.shot(page=DRIVE, delay=.66)
            d.push(BACK)
            a4 = d.shot(prefix + "no-data", DRIVE, .64)
            panel = (0, 86, m1.width//2, 411)
            assert a4.crop(panel).tobytes() != m1.crop(panel).tobytes()
            assert prefs.read_bytes()[:10] == b"WLC5" + bytes((24, 6, 2, 35, 3, 3))
            d.push(8)
            d.turn(20)
            d.push()
            d.turn(-1)
            d.push(LEFT)
            d.push(LEFT)
            again = d.shot(page=DRIVE, delay=.59)
            assert again.crop(panel).tobytes() == a4.crop(panel).tobytes()
        print("PASS", prefix, "upgrade, real settings, map relaunch, A4 with no readings and cancelled edit")


def spoken(flags):
    prefix = "split-" if flags else "wide-"
    with TemporaryDirectory() as temp:
        folder = Path(temp)
        with run(folder, *flags, demo=False) as d:
            d.report(folder, "driving.speedActual", 0, 1)
            d.push(8)
            d.turn(9)
            d.shot(prefix + "spoken-turns", 12, .9)
            # The sample must not run while moving. Persist the switch only.
            d.report(folder, "driving.speedActual", 40, 2)
            d.shot(page=12, delay=.72)
            d.push()
            d.shot(prefix + "spoken-enabled", 12, .4)
            assert (folder / "cockpit.bin").read_bytes()[4] & 8
        with run(folder, *flags, demo=False) as d:
            d.push(8)
            d.turn(9)
            d.shot(page=12, delay=.4)
            d.push()
            d.shot(page=12, delay=.31)
            assert not (folder / "cockpit.bin").read_bytes()[4] & 8
        print("PASS", prefix, "speech setting persists, controller toggles and reverts")


def appearance(flags):
    prefix = "split-" if flags else "wide-"
    with TemporaryDirectory() as temp:
        folder=Path(temp)
        saved=folder/"cockpit.bin"
        with run(folder,*flags,demo=False) as d:
            d.report(folder,"driving.speedActual",0)
            d.push(8)
            d.turn(24)  # iDrive icons
            d.push()
            d.turn(1)
            d.push()
            d.turn(1)  # Colour theme
            d.push()
            d.turn(1)
            d.push(BACK)
            assert saved.read_bytes()[9]&12 == 8
            d.push()
            d.turn(1)
            d.push()
            d.push(BACK)
            assert saved.read_bytes()[9]&12 == 12
        # This fixture injects raw reported CDS, not the normal i3 live snapshot.
        with run(folder,*flags,"--legacy-cds",demo=False) as d:
            for seq,(value,target) in enumerate(((31,"white"),(30,"orange"),(10,"red"),(30.5,"white")),1):
                d.report(folder,"sensors.SOCBatteryHybrid",value,seq)
                f=d.shot(prefix+"ember-charge-"+str(value),0,.98)
                edge=783 if flags else 1202
                zone=f.crop((edge-(85 if flags else 102),19,edge,56))
                def selected(pixel):
                    r,g,b=pixel[:3]
                    if target=="white":return min(r,g,b)>211
                    if target=="orange":return r>224 and 111<=g<=159 and b<93
                    return r>224 and g<103 and b<114
                assert sum(map(selected,pixels(zone)))>86,(value,target)
                # A half percentage must round the same way on Vehicle and
                # in the top bar, even on systems with ties-to-even printf.
                box = (871,262,938,298) if flags else (1235,322,1321,372)
                if value == 31: rounded = f.crop(box).tobytes()
                if value == 30.5: assert f.crop(box).tobytes() == rounded
            assert saved.read_bytes()[9]&12 == 12
        print("PASS",prefix,"Ember and clear rings, cancel, relaunch, 30% and 10% colours")


if __name__ == "__main__":
    for opts in [(), ("--compact",)]:
        appearance(opts)
        spoken(opts)
        check(opts)
        saved(opts)
