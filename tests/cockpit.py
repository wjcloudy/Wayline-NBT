"""Replay a controller-only visit through both native display sizes."""
from pathlib import Path
import struct, tempfile, time
from window import run

with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    for flags in [(),('--compact',)]:
        with run(root,'--lane',*flags) as d:
            pre='split-' if flags else 'wide-'
            d.push(2);d.turn(-1);d.shot(pre+'picker',delay=.50)
            d.push(8);d.push(2048);d.shot(pre+'controls-menu',delay=.54)
            d.push(4);d.push()
            d.shot(pre+'power-drive',15,.85)
            d.choose(3,11)
            for n in ['ambient-bars','contours','surface','curves','coverage','cells']:
                d.shot(pre+n,8,.47)
                d.push()
            d.choose(11,0)
            d.shot(pre+'showroom',0,.75)
            d.push(2048);d.turn(-3);d.shot(pre+'rear',0,.87)
            d.push();d.turn(4);d.shot(pre+'skate',0,.80)
            d.push(4);d.choose(0,2)
            d.push(512);d.shot(pre+'top-seat',10,.75)
            d.push(512);d.shot(pre+'open-seat',10,.82)
            d.push(2);d.turn(2);d.push(256);d.shot(pre+'shortcut',delay=.55)
            d.push();d.shot(pre+'lane',2,.78)
            d.choose(4,12);d.shot(pre+'phone',13,.48)
            d.push(2);d.turn(4);d.shot(pre+'minimise',delay=.45)
            d.push(4);d.push(4);d.shot(page=13,delay=.39)
            # A held OPTION opens the guide. Neither releasing it nor pressing
            # the dial there must start pairing or change a setting.
            d.seq+=1
            d.dial.send(struct.pack("<4BIIi",67,1,1,0,d.seq,8,d.rotation))
            time.sleep(.9);d.turn()
            d.shot(pre+'held-guide',delay=.40)
            d.push();d.shot(page=13,delay=.41)
            d.push(2);d.push(2)
            assert d.proc.wait(4)==0
    print('PASS mode changes on simulated iDrive events, full and split')
