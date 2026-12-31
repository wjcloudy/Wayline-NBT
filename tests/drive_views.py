"""Record all native Drive layouts via iDrive input only, including map and BMW split."""
from pathlib import Path
from tempfile import TemporaryDirectory
from window import run

# L is Panorama with the map active. Flow was added as a layout later.
ORDER = "KQMNOPABCDEFGHIJ"
DRIVE = 15
DOWN, LEFT, RIGHT = 512, 1024, 2048


def check(flags):
    prefix = "drive-" + ("split-" if flags else "wide-")
    with TemporaryDirectory() as folder, run(Path(folder), "--lane", *flags) as d:
        d.choose(4, 3)
        seen = set()
        panels = set()
        for i, letter in enumerate(ORDER):
            if i:
                d.push(DOWN)
                d.turn(1)
                d.push()
            whole = d.shot(prefix + letter, DRIVE, .72 if letter == "Q" else .54)
            w = whole.width
            assert w == (960 if flags else 1440)
            seen.add(hash(whole.crop((0, 90, w, 420)).tobytes()))
            d.push(RIGHT)
            share = d.shot(prefix + letter + "-map", DRIVE, .64)
            assert share.crop((0, 90, w//2, 420)).tobytes() != whole.crop((0, 90, w//2, 420)).tobytes()
            panels.add(hash(share.crop((w*2//3, 90, w, 420)).tobytes()))
            d.push(LEFT)
        assert len(seen) == 16 and len(panels) >= 6, (seen, len(panels))
        d.push(DOWN)
        d.turn(3)
        d.shot(prefix + "picker", DRIVE, .54)
        d.push(4)
        d.push(256)
        # The focus replaces the underline while travelling along the top.
        tabs = d.shot(prefix + "tabs", delay=.56)
        d.push()
        returned = d.shot(page=DRIVE, delay=.5)
        assert tabs.crop((0, 0, w//2, 75)).tobytes() != returned.crop((0, 0, w//2, 75)).tobytes()
        print("PASS", prefix, "16 layouts and shared maps, picker, Left, BACK and Up")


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


if __name__ == "__main__":
    for opts in [(), ("--compact",)]:
        spoken(opts)
        check(opts)
