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
        # Only the fixture below may compete for the nearest stop.
        assets=root/'assets'
        assets.mkdir()
        for path in Path('build/resources').iterdir():
            if not path.name.startswith("ccs-"):
                (assets/path.name).symlink_to(path.resolve())
        env=dict(os.environ,NBT_ASSETS_DIR=str(assets),NBT_DATA_DIR=folder,NBT_FILES_DIR=folder,NBT_CDS_DIR=folder,
            NBT_LAUNCH='user',WAYLINE_DEMO='0')
        os.dup2(fp.fileno(),11)
        for name in ('gb.wlx','uk.wlv'):
            (root/name).symlink_to(Path('build/pack', name).resolve(strict=True))
        # Deterministic charger at the Android route fixture's endpoint.
        label=b'Oxford CCS test'
        poi=struct.pack('<iiHBB',-1257621,51751980,120,1,len(label))+label
        (root/'uk.wlc').write_bytes(struct.pack('<8sIII',b'WLPOI001',20261201,1,zlib.crc32(poi))+poi)
        transport=dict(NBT_COMPANION_FD='11',NBT_COMPANION_EVENTS=str(ev))
        server=None
        if service:
            server=sp.Popen(['./build/wayline'],env=dict(env,**transport,NBT_ROLE='service',
                NBT_BRIDGE_CAPS="service,companion"),pass_fds=(11,))
            wait(lambda:page.stat().st_size)
        else: env.update(transport)
        def start_window():
            return sp.Popen(['./build/wayline'],env=dict(env,NBT_ROLE='app',
                NBT_BRIDGE_CAPS="show,controller,files,car-data,number-keys,"+('service' if service else 'companion'),
                NBT_CONTROLLER_FD=str(knob.fileno())),pass_fds=(11,knob.fileno()))
        viewer=start_window()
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
            enter(-13);enter(10);enter(-1);enter(-1) # O Y, delete on number dial, X
            shot("numbers")
            enter(2);enter();enter(4) # 1 1 A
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
            # Free text has an explicit space at the end of both rings.
            enter(-14);enter(9);btn(512);enter(1);enter(-3);enter(3);btn(512);enter(5);enter(1)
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
            # The legacy phone review remains a separately labelled action
            # for places only. A requested preview works without zero speed.
            tell(mode=3)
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
            report('driving.speedActual',speed,4)
            report('navigation.GPSPosition','{"latitude":51.509310,"longitude":-0.259977}',2)
            reply(rid)
            tell(rid,1,3)
            time.sleep(1.18)
            candidate=shot('route-preview')
            assert candidate.crop((100,113,760,472)).tobytes()!=before.crop((100,113,760,472)).tobytes()
            assert candidate.getpixel((516,67))==BLUE
            enter()
            report('driving.speedActual',speed,5)
            time.sleep(.8)
            accepted=shot('route-accepted')
            assert accepted.getpixel((516,67))==BLUE
            assert candidate.crop((102,6,256,39)).tobytes()!=accepted.crop((102,6,256,39)).tobytes()
            assert not list(root.glob('route?.wlr'))
            # No progress is returned just because a route was accepted.
            # A signed traffic capability must first arrive from the phone.
            assert ' I ' not in page.read_text()
            report('navigation.GPSPosition','{"latitude":51.509310,"longitude":-0.259977}',31)
            tell(mode=5)
            poll=task('I','%08X,100'%rid)
            assert poll!=rid
            traffic=bytearray(Path('build/link/preview.wlf').read_bytes())
            stamp=int(time.time())
            struct.pack_into('<III',traffic,12,rid,stamp,stamp)
            struct.pack_into('<I',traffic,8,zlib.crc32(traffic[12:]))
            (root/'preview.wlf').write_bytes(traffic)
            tell(poll,1,5)
            wait(lambda:'Wayline link' not in page.read_text())
            report('navigation.GPSPosition','{"latitude":51.509310,"longitude":-0.259977}',32)
            time.sleep(3.3)
            live=shot('dial-traffic')
            assert ' I ' not in page.read_text()
            box=(900,476,1355,521)
            assert live.crop(box).tobytes()!=accepted.crop(box).tobytes()
            pixels=live.convert('RGB').crop(box)
            data=pixels.get_flattened_data() if hasattr(pixels,'get_flattened_data') else pixels.getdata()
            assert any(r>213 and 114<g<222 and b<160 for r,g,b in data)
            print('PASS accepted phone route, optional 100 m progress, real Android incident bytes and delay display')
            # A charger is never sent as a phone-review G. One press is
            # enough, except when capabilities or the returned path fail.
            btn(64);enter(2);tell(mode=2)
            def fix(index,lat=51.509122,lon=-0.261426):
                report('navigation.GPSPosition','{"latitude":%.6f,"longitude":%.6f}'%(lat,lon),index)
                report('driving.speedActual',speed,300+index)
            fix(3);time.sleep(1.2);enter()
            need=shot('charger-link-needed')
            assert 'Wayline link' not in page.read_text()
            tell(mode=3);time.sleep(1.12)
            ready=shot('charger-navigate')
            assert ready.crop((880,425,1370,530)).tobytes()!=need.crop((880,425,1370,530)).tobytes()
            coordinates='51509122,-261426,51751980,-1257621'
            enter();first=task('R',coordinates)
            shot('charger-calculating')
            btn(4);reply(first);tell(first,1,3);time.sleep(1.15)
            label=(6,5,156,40)
            assert shot('charger-cancel').crop(label).tobytes()==ready.crop(label).tobytes()
            fix(4);time.sleep(.72)
            enter();second=task('R',coordinates)
            assert second!=first
            fix(5,51.513,-.263);time.sleep(.9)
            reply(second);tell(second,1,3);time.sleep(1.2)
            assert shot('charger-offroute').crop(label).tobytes()==ready.crop(label).tobytes()
            tell(mode=4);fix(6);time.sleep(1.15)
            enter();third=task('R',coordinates)
            assert third!=second
            fix(7,51.509310,-.259977);time.sleep(.8)
            reply(third);tell(third,1,4);time.sleep(1.24)
            navigating=shot('charger-guidance')
            assert navigating.crop(label).tobytes()==accepted.crop(label).tobytes()
            assert navigating.crop((883,88,1395,170)).tobytes()!=accepted.crop((883,88,1395,170)).tobytes()
            print('PASS charger requirements, one press, BACK, late reply, off-route and moving start over 100 m')
            fix(8,51.513,-.263);tell(mode=4);time.sleep(.86)
            shot('dial-off-route')
            enter()
            again=task('R','51513000,-263000,51751980,-1257621')
            assert again!=third
            btn(4);tell(again,1,4)
            fix(9,51.509310,-.259977);time.sleep(1.21)
            assert shot('dial-rejoined').crop(label).tobytes()==navigating.crop(label).tobytes()
            if service:
                # Simulate handing iDrive over to another foreground app.
                viewer.terminate()
                assert viewer.wait(4)==0
                wait(lambda:(root/'resume.wlb').exists() and not (root/'readings.wlb').exists())
                viewer=start_window()
                wait(lambda:(root/'readings.wlb').exists())
                turn(0);time.sleep(1.1)
                resumed=shot('dial-resume')
                assert not (root/'resume.wlb').exists()
                assert resumed.crop(label).tobytes()==navigating.crop(label).tobytes()
                # Compare every visible turn glyph, ignoring the moving map
                # behind the translucent card. The site title is opaque.
                def turn_card(image):
                    return image.crop((23,101,505,184)).getchannel('G').point(lambda g:255 if g>128 else 0)
                banner=turn_card(navigating)
                assert banner.histogram()[255]>2000
                assert turn_card(resumed).tobytes()==banner.tobytes()
                site=(883,88,1395,170)
                assert resumed.crop(site).tobytes()==navigating.crop(site).tobytes()
                print('PASS Manager foreground handover with accepted guidance and fresh GPS position')
            btn(64);turn(-1 if service else 1);shot('end-guidance');enter();fix(10)
            time.sleep(1.2)
            following=shot('end-free-map')
            assert following.crop(label).tobytes()==accepted.crop(label).tobytes()
            assert following.crop((883,88,1395,475)).tobytes()!=navigating.crop((883,88,1395,475)).tobytes()
            print('PASS dedicated navigation link and End guidance return to free driving')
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
            print('PASS', 'service' if service else 'foreground', 'dial only, GB prefix match, corrections, map pin, address search, BMW pin, moving guidance, wrong ID discarded, explicit route acceptance, three media keys, revoked link and MENU')
        finally:
            for p in (viewer,server):
                if p and p.poll() is None:p.terminate();p.wait(5)
            for obj in (fp,dial,knob):obj.close()
            os.close(11)
for service in (False,True):run(service)
