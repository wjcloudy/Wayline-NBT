"""Drive the actual host build in an isolated X server with the SDK's controller wire format."""
from PIL import ImageGrab
from pathlib import Path
import sys
sys.path.insert(0,"tools")
from traffic import encode
import subprocess as sp, socket, time, struct, os, tempfile, select
files=Path("build/test-files").resolve()
files.mkdir(exist_ok=True)
mp=files/"m40.wlmap"
tr=files/"m40.wltraf"
mp.write_bytes(b"WLM40V01bad size")
tr.write_bytes(b"truncated")
cds=Path('build/cds').resolve()
cds.mkdir(exist_ok=True)
Path('previews').mkdir(exist_ok=True)
def start(mode):
    a,b=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
    r,w=os.pipe()
    with tempfile.TemporaryFile() as lease:
        proc=sp.Popen(['./build/wayline','--ready-fd',str(w),'--lease-fd',str(lease.fileno())],
            pass_fds=(b.fileno(),w,lease.fileno()),env=dict(os.environ,NBT_LAUNCH=mode,NBT_FILES_DIR=str(files),NBT_CDS_DIR=str(cds),NBT_ASSETS_DIR=str(Path('build/resources').resolve()),
            NBT_CONTROLLER_FD=str(b.fileno()),NBT_BRIDGE_CAPS='controller'))
    os.close(w);b.close()
    assert select.select([r],[],[],5)[0] and os.read(r,1)==b'R'
    return proc,a,r

proc,s,r=start('check')
proc.terminate()
assert proc.wait(3)==0
s.close();os.close(r)
print('PASS headless lifecycle')
proc,s,r=start('user')
seq=0
def dial(rot,key=0):
    global seq
    seq+=1
    s.send(struct.pack('<4BIIi',67,1,1,0,seq,key,rot))
    if key:dial(rot)
def shot(name):
    time.sleep(.35)
    img=ImageGrab.grab(xdisplay=os.environ['DISPLAY']).crop((0,0,1280,480))
    assert img.getcolors(300) is None
    img.save('previews/'+name+'.png')
    return img
def key(k):
    sp.check_call(['xdotool','key',k])
def has_pack(img):
    return sum(n for n,c in img.crop((414,390,500,414)).getcolors(86*24) if c==(99,197,255))>8
try:
    wid=sp.check_output(['xdotool','search','--sync','--name','Wayline'],timeout=4).splitlines()[0]
    sp.check_call(['xdotool','windowfocus',wid])
    dial(0)

    def report(name,v,seq=1):
        f=cds/('nbt-bridge1-cds-'+name)
        f.write_text('%d {"%s":%s}\n'%(seq,name.split('.')[1],v))
    def selected(page,img):
        assert img.getpixel((1,80+72*page))==(121,215,255),page
    missing=shot("waiting")
    selected(0,missing)
    report("driving.displayRangeElectricVehicle",163)
    report("sensors.temperatureExterior",7.5)
    report("sensors.SOCBatteryHybrid",74.2)
    report("sensors.temperatureInterior",21.0)
    report("driving.odometer",48019)
    time.sleep(1.2)
    live=shot('vehicle')
    for y in (204,251,298,345,392):
        box=(1085,y-32,1250,y+5)
        assert live.crop(box).tobytes()!=missing.crop(box).tobytes()
    report("sensors.SOCBatteryHybrid",255,2)
    time.sleep(1.1)
    invalid=shot("partial")
    box=(1085,219,1250,256)
    assert invalid.crop(box).tobytes()==missing.crop(box).tobytes()
    dial(1)
    journey=shot('journey')
    selected(1,journey)
    assert not has_pack(journey)
    time.sleep(4.2)
    assert select.select([r],[],[],2)[0] and b'R' in os.read(r,100)
    dial(2);dial(2,1)
    battery=shot('battery')
    selected(2,battery)
    time.sleep(.35)
    assert ImageGrab.grab(xdisplay=os.environ['DISPLAY']).crop((0,0,1280,480)).tobytes()==battery.tobytes()
    dial(3);dial(3,8)
    settings=shot('options')
    selected(4,settings)
    dial(3,1);dial(4);dial(4,1);dial(4,2**2)
    winter=shot('winter')
    selected(3,winter)
    assert any(rgb==(255,190,100) for _,rgb in winter.getcolors(1280*480))
    dial(4,256)
    assert shot('reserve').tobytes()!=winter.tobytes()
    key('Tab');key('Return')
    charge=shot('charging')
    assert charge.tobytes()!=winter.tobytes()
    key('Left');time.sleep(4.2);shot('charge-pack')
    key('Right');key('Tab');lost=shot('offline')
    assert any(rgb==(255,190,100) for _,rgb in lost.getcolors(1280*480))
    key('Tab');key('Left')
    selected(2,shot('recovered'))
    key('Right');shot('plan')
    key('BackSpace');time.sleep(.25)
    key('BackSpace')
    assert proc.wait(3)==0
    print('PASS GL, heartbeat, dial, pause, menu, reserve, offline, recovery and exit')
    print('PASS vehicle bridge fixtures, unavailable fields, invalid charge removal')
finally:
    if proc.poll() is None:proc.kill();proc.wait()
    s.close();os.close(r)
    for f in cds.glob("nbt-bridge1-cds-*"):f.unlink()
# A second launch mounts an external map and a fresh delay.
mp.write_bytes(Path("build/m40.wlmap").read_bytes())
tr.write_bytes(encode(12,24,17,int(time.time())))
proc,s,r=start("user")
try:
    wid=sp.check_output(['xdotool','search','--sync','--name','Wayline'],timeout=4).splitlines()[0]
    sp.check_call(['xdotool','windowfocus',wid])
    key('Right')
    time.sleep(.35)
    key('Return')
    traffic=shot("traffic")
    selected(1,traffic)
    assert has_pack(traffic)
    def orange(img):
        return sum(n for n,c in img.crop((82,60,754,380)).getcolors(672*320) if c==(255,190,100))
    assert orange(traffic)>100
    tr.write_bytes(encode(12,24,17,int(time.time())-905))
    time.sleep(3.1)
    no_delay=shot("map-pack")
    assert has_pack(no_delay)
    assert orange(no_delay)==0
    tr.write_bytes(encode(18,38,10,int(time.time())))
    time.sleep(3.1)
    assert orange(shot("traffic-refresh"))>100
    tr.write_bytes(b"truncated")
    time.sleep(3.1)
    assert orange(ImageGrab.grab(xdisplay=os.environ['DISPLAY']))==0
    key('Escape')
    assert proc.wait(3)==0
    print('PASS fallback map, imported M40 pack, traffic overlay, expiry, refresh and malformed file')
finally:
    if proc.poll() is None:proc.kill();proc.wait()
    s.close();os.close(r)
    mp.unlink();tr.unlink()
