"""Native app, physical controller packets and the real UK data. No phone."""
from pathlib import Path
import os,struct,tempfile,time,zlib
from window import run,BLUE

def fixture(root,name,data):
    (root/name).write_bytes(data)

def setup(root):
    for name in ('uk.wlv','gb.wlx','uk.wlg'):
        p=Path(os.environ.get('WAYLINE_GRAPH','build/pack/uk.wlg')) if name=='uk.wlg' else Path('build/pack')/name
        (root/name).symlink_to(p.resolve(strict=True))
    label=b'Oxford CCS test'
    poi=struct.pack('<iiHBB',-1257621,51751980,120,1,len(label))+label
    fixture(root,'uk.wlc',struct.pack('<8sIII',b'WLPOI001',20261201,1,zlib.crc32(poi))+poi)
    settings=root/'settings'
    def mode(value):
        temp=root/'new-settings'
        temp.write_text('NBTVALUES1\nrouting='+value+'\n')
        temp.chmod(0o600)
        temp.replace(settings)
    mode('auto')
    return settings,mode

for label,flags in [('wide-',()),('split-',('--compact',))]:
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        settings,mode=setup(root)
        with run(root,*flags,files=root,demo=False,settings=settings) as d:
            def fix(seq,lat=51.509122,lon=-.261426):
                d.report(root,'navigation.GPSPosition','{"latitude":%.6f,"longitude":%.6f}'%(lat,lon),seq)
                d.report(root,'driving.speedActual',32,seq)
                d.report(root,'sensors.temperatureExterior',8,seq)
            fix(1)
            d.report(root,'navigation.finalDestination','{"latitude":51.751980,"longitude":-1.257621}',1)
            time.sleep(1.25)
            d.push(64);d.turn(-1);d.push()
            before=d.shot(label+'native-site',7)
            d.push()
            guided=d.shot(label+'native-guidance',2,1.55)
            # Journey and Chargers share a tab. Verify that the road canvas,
            # title, and distance each changed, not just the tab underscore.
            def region(pic,x,y,r,b):
                scale=.67 if flags else 1.
                return pic.crop((int(x*scale),y,int(r*scale),b)).tobytes()
            for box in [(36,97,350,178),(920,100,1350,160),(930,175,1260,277)]:
                assert region(before,*box)!=region(guided,*box)
            assert not any(root.glob('*.wl?r')) and not (root/'preview.wlr').exists()
            fix(2,51.50931,-.259977)
            d.shot(label+'native-moving',2,.99)
            d.push(64);d.turn(1);d.push() # Nearby -> End guidance
            d.shot(label+'native-ended',2,.75)
            fix(3)
            d.push(64);d.turn(2)
            d.shot(label+'native-bmw-pin',9,.99)
            d.push()
            offered=d.shot(label+'native-preview',9,1.49)
            d.push(1024)
            pin=d.shot(label+'native-return',9)
            assert region(pin,900,96,1370,380)!=region(offered,900,96,1370,380)
            fix(4);d.push();time.sleep(1.35);d.push()
            d.shot(label+'native-bmw-route',2,.85)
            mode('phone')
            time.sleep(1.35)
            d.push(64);d.turn(2);d.push()
            fix(5)
            blocked=d.shot(label+'native-phone-only',7,.89)
            d.push()
            check=d.shot(page=7,delay=.65)
            assert region(check,910,106,1350,180)==region(blocked,910,106,1350,180)
            mode('offline');time.sleep(1.33)
            fix(6)
            d.push();d.push(1024)
            d.shot(label+'native-cancel',7)
            d.push(8);d.turn(8)
            capacity=d.shot(label+'native-pack',12,.78)
            if not flags:
                # Separator below the five map rows. A shared 394px divider
                # used to cross both the capacity text and its icon.
                divider=capacity.getpixel((913,420))
                assert all(capacity.getpixel((x,420))==divider for x in range(910,1337))
                assert any(min(capacity.getpixel((x,394))[:3])>156 for x in range(948,1337))
            print('PASS',label,'real UK graph, charger, BMW destination, settings, Left and BACK with no handset')
