from window import run
from pathlib import Path
import tempfile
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
