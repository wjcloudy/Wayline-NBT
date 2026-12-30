"""Parked input, search, review and the three media requests with the SDK.

Run under Xvfb. This never contacts a car, microphone, geocoder or player.
The response packets originate in the JVM Android codec fixture.
"""
import os, re, socket, struct, subprocess as sp, tempfile, time, zlib
from pathlib import Path
from PIL import ImageGrab

BLUE=(105,214,255)

def wait(check,timeout=6):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        value=check()
        if value:return value
        time.sleep(.05)
    raise AssertionError("Timed out waiting for interface")

def run(service):
    with tempfile.TemporaryDirectory() as folder:
        root=Path(folder)
        old_events=[]
        dial,knob=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
        page=root/'page'
        fp=page.open('w+b')
        ev=root/'events'
        env=dict(os.environ,NBT_DATA_DIR=folder,NBT_FILES_DIR=folder,NBT_CDS_DIR=folder,
            NBT_LAUNCH='user',WAYLINE_DEMO='0')
        os.dup2(fp.fileno(),11)
        for name in ('gb.wlx','uk.wlv'):
            (root/name).symlink_to(Path('build/pack', name).resolve(strict=True))
        transport=dict(NBT_COMPANION_FD='11',NBT_COMPANION_EVENTS=str(ev))
        server=None
        if service:
            server=sp.Popen(['./build/wayline'],env=dict(env,**transport,NBT_ROLE='service',
                NBT_BRIDGE_CAPS="service,companion"),pass_fds=(11,))
            wait(lambda:page.stat().st_size)
        else: env.update(transport)
        viewer=sp.Popen(['./build/wayline'],env=dict(env,NBT_ROLE='app',
            NBT_BRIDGE_CAPS="show,controller,files,car-data,number-keys,"+('service' if service else 'companion'),
            NBT_CONTROLLER_FD=str(knob.fileno())),pass_fds=(11,knob.fileno()))
        wheel=rotation=0
        def tell(id=0,result=0,mode=2,age=0):
            old_events.append('%d\tdesk\t%08x%08x%d%d\n'%(len(old_events)+1,int(time.time())-age,id,result,mode))
            (root/'tmp').write_text(''.join(old_events[-16:]))
            (root/'tmp').replace(ev)
        # Keep the Manager speed heartbeat alive during long rotary edits.
        speed=0
        speedSeq=100
        def turn(by,btn=0):
            nonlocal speedSeq
            speedSeq+=1
            report('driving.speedActual',speed,speedSeq)
            nonlocal rotation,wheel
            wheel+=1
            rotation+=by
            dial.send(struct.pack('<4BIIi',67,1,1,0,wheel,btn,rotation))
            if btn:turn(0,0)
        def btn(key):
            turn(0,key)
            time.sleep(.09)
        def enter(d=0):
            if d:turn(d)
            btn(1)
        def fresh():
            tell()
            time.sleep(.66)
        def task(kind,data):
            def read():
                match=re.search(r'text\tWayline link ([0-9a-f]{8}) ([0-9a-f]{8}) (.) (.*)',page.read_text())
                if not match or match[3]!=kind:return
                assert match[4]==data,(kind,data,match.groups())
                assert abs(int(match[2],16)-int(time.time()))<9
                return int(match[1],16)
            return wait(read)
        def done(id,result=1):
            tell(id,result)
            wait(lambda:'Wayline link' not in page.read_text())
            time.sleep(.5)
        def shot(name):
            time.sleep(.4)
            img=ImageGrab.grab(xdisplay=os.environ['DISPLAY']).crop((0,0,1440,540))
            gallery=Path(os.environ.get('WAYLINE_PREVIEWS','previews'))
            gallery.mkdir(parents=True,exist_ok=True)
            img.save(gallery/(name+'.png'))
            return img
        def report(name,value,seq):
            (root/('nbt-bridge1-cds-'+name)).write_text('%d {"%s":%s}\n'%(seq,name.split('.')[1],value))
        try:
            wid=sp.check_output(['xdotool','search','--sync','--name','Wayline'],timeout=8).splitlines()[0]
            sp.check_call(['xdotool','windowfocus',wid])
            time.sleep(.85)
            turn(0)
            wait(lambda:page.stat().st_size>0)
            report('navigation.finalDestination','{"latitude":51.52,"longitude":-1.2}',1)
            report('driving.speedActual',0,1)
            tell()
            time.sleep(1.28)
            btn(64) # NAV opens the focused Places menu
            shot("places")
            enter()
            # The shortest direction wraps at A. Correct a mistaken Y, then
            # auto-switch to numbers and back. No search while rotating.
            enter(-12);enter(10);btn(1024);enter(-1) # O X
            shot("numbers")
            enter(1);enter();enter(3) # 1 1 A
            shot("keyboard")
            assert 'Wayline link' not in page.read_text()
            btn(2048);turn(1);btn(2048) # OX1 1AB, preview map offline
            shot("pin")
            fresh()
            enter()
            req=task('G','51751023,-1258836')
            done(req,4)
            btn(4);btn(4);btn(4)
            enter(1) # Place or address
            enter(-12);enter(9);btn(256);enter(1);btn(512);enter();btn(256);enter(3);enter(1)
            shot('address')
            btn(2048)
            search=task('F','OX1 1AB')
            data=bytearray(Path('build/link/places.wlp').read_bytes())
            struct.pack_into('<II',data,12,search,int(time.time()))
            struct.pack_into('<I',data,8,zlib.crc32(data[12:]))
            (root/'places.wlp').write_bytes(data)
            done(search)
            time.sleep(.64)
            shot('results')
            enter()
            req=task('G','51752000,-1257000')
            done(req,4)
            btn(4);btn(4)
            report('navigation.finalDestination','{"latitude":51.52,"longitude":-1.2}',2)
            time.sleep(.61)
            enter(1)
            req=task('G','51520000,-1200000')
            done(req,4)
            speed=44
            report('driving.speedActual',speed,2)
            time.sleep(.65)
            enter();time.sleep(.45)
            assert 'Wayline link' not in page.read_text()
            # A fresh stationary GPS fix plus a separate, explicit permission
            # enables an Android-calculated route reviewed only with the dial.
            speed=0
            report('driving.speedActual',speed,3)
            report('navigation.GPSPosition','{"latitude":51.509122,"longitude":-0.261426}',1)
            report('navigation.finalDestination','{"latitude":51.751023,"longitude":-1.258836}',3)
            tell(mode=3)
            time.sleep(.95)
            enter()
            rid=task('R','51509122,-261426,51751023,-1258836')
            preview=bytearray(Path('build/link/preview.wlr').read_bytes())
            def reply(request):
                struct.pack_into('<II',preview,12,request,int(time.time()))
                struct.pack_into('<I',preview,8,zlib.crc32(preview[12:]))
                (root/'preview.wlr').write_bytes(preview)
            reply(rid^1)
            time.sleep(.85)
            before=shot('route-request')
            report('driving.speedActual',0,4)
            reply(rid)
            tell(rid,1,3)
            time.sleep(1.18)
            candidate=shot('route-preview')
            assert candidate.crop((100,113,760,472)).tobytes()!=before.crop((100,113,760,472)).tobytes()
            assert candidate.getpixel((516,67))==BLUE
            enter()
            report('driving.speedActual',0,5)
            time.sleep(.8)
            accepted=shot('route-accepted')
            assert accepted.getpixel((516,67))==BLUE
            assert candidate.crop((102,6,256,39)).tobytes()!=accepted.crop((102,6,256,39)).tobytes()
            assert not list(root.glob('route?.wlr'))
            btn(128);btn(32)
            fresh()
            for i,button in [(-1,'B'),(1,'T'),(1,'N')]:
                enter(i)
                req=task(button,'MEDIA')
                done(req)
            shot('music')
            tell(mode=0);time.sleep(1)
            enter(-1);time.sleep(.45)
            assert 'Wayline link' not in page.read_text()
            btn(2);btn(2)
            assert viewer.wait(4)==0
            print('PASS', 'service' if service else 'foreground', 'dial only, GB prefix match, corrections, map pin, address search, BMW pin, motion guard, wrong ID discarded, explicit route acceptance, three media keys, revoked link and MENU')
        finally:
            for p in (viewer,server):
                if p and p.poll() is None:p.terminate();p.wait(5)
            for obj in (fp,dial,knob):obj.close()
            os.close(11)
for service in (False,True):run(service)
