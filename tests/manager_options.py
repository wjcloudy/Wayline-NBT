"""Exercise SDK live settings without clobbering local cockpit choices."""
import tempfile, time
from pathlib import Path
from window import run, BLUE

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    file=root/'settings'
    def publish(values):
        p=root/'incoming'
        p.write_text('NBTVALUES1\n'+values)
        p.chmod(0o600)
        p.replace(file)
        time.sleep(1.18)  # Lifecycle reloads settings on its one-second heartbeat.
    publish('music=off\nauto_views=off\nstart_page=drive\non_return=start-page\n')
    with run(root,demo=False,settings=file) as d:
        d.push(32)
        assert d.shot('manager-start').getpixel((417,67))==BLUE
        d.push(8)
        d.turn(10)  # Car readings to Music
        d.push()
        assert d.shot('manager-music').getpixel((906,67))==BLUE
        d.push(4)
        d.push(256)
        d.turn(8)
        publish('music=on\nstart_page=map\n')
        d.push()
        d.shot(page=12)
        d.push(4)
        d.push(32)
        d.shot('manager-on',page=11)
        publish('music=off\n')
        d.shot(page=0)
        publish('music=on\ninvalid data\n')
        d.push(32)
        d.shot(page=0)
        publish('music=app\n')
        d.push(32)
        d.shot(page=11)
        publish('music=off\nstart_page=charge\n')
        d.shot(page=0)
    with run(root,demo=False,settings=file) as d:
        assert d.shot().getpixel((743,67))==BLUE
    with run(root,demo=False) as d:
        d.shot(page=0)
        d.push(32)
        d.shot(page=11)
    print('PASS Manager startup and live changes, invalid input, local preferences and fallback')
