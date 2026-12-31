"""Run the real service and display against a simulated read-only i3."""
import os, shlex, signal, sys, subprocess as sp, tempfile, socket, threading, time, struct, zlib
from pathlib import Path
from PIL import ImageGrab

def wait_for(check, seconds=7):
    limit=time.monotonic()+seconds
    while time.monotonic()<limit:
        if check(): return
        time.sleep(.07)
    raise AssertionError("condition timed out")

with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    store=root/'data'
    store.mkdir()
    events=root/'events'
    packets=[]
    scans=[]
    power_times=[]
    cluster_times=[]
    combined=[]
    reject_pair=False
    outside=8
    hill_started=0
    inject=[];transient=[]
    problems=[]
    charging=False
    moving=True
    brake=False
    open_doors=False
    freeze_speed=True
    drive_current=None
    stop=threading.Event()
    bus,child=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
    page=(root/'page').open('w+b')
    os.dup2(child.fileno(),10)
    os.dup2(page.fileno(),11)
    env=dict(os.environ,NBT_DATA_DIR=str(store),NBT_CDS_DIR=str(root),WAYLINE_DEMO='0',NBT_LAUNCH='user')
    arm='--arm-service' in sys.argv
    settings=store/'settings'
    def background(on):
        tmp=store/'new-settings'
        tmp.write_text('NBTVALUES1\nbackground=%s\n'%('on' if on else 'off'))
        tmp.chmod(0o600)
        tmp.replace(settings)
    background(True)
    env['NBT_SETTINGS_FILE']=str(settings)
    def hill_fixture():
        # A small, synthetic terrain block for a constant eastbound climb.
        files=root/'maps'
        files.mkdir()
        env['NBT_FILES_DIR']=str(files)
        tile=struct.pack('<BBh',40,1,20)+bytes(2*x for y in range(60) for x in range(40))
        entry=struct.pack('<IIII',764*7200+3574,1064,len(tile),zlib.crc32(tile))
        (files/'uk.wlh').write_bytes(struct.pack('<8sIIII',b'WLUKH002',20261227,1,
            zlib.crc32(entry),1064+len(tile))+bytes(1024)+entry+tile)
    def start_server():
        cmd=['./build/wayline']
        if arm:
            cmd=shlex.split(os.environ.get('WAYLINE_ARM_EXEC',''))+[
                str(Path('deps/sdk/build/nbt-runner-linux').resolve()),'--nbt-payload',str(Path('build/wayline.so').resolve())]
        return sp.Popen(cmd,env=dict(env,NBT_ROLE='service',NBT_APP_ID='wayline',
            NBT_ASSETS_DIR=str(Path('build/resources').resolve()),NBT_RUNNER_FAKE_GL='1',NBT_RUNNER_FAKE_AUDIO='1',
            NBT_BRIDGE_CAPS='service,diag,car-data,companion,runner,live-settings'+(',files' if hill_started else ''),NBT_DIAG_FD='10',NBT_COMPANION_FD='11',
            NBT_COMPANION_EVENTS=str(events)),pass_fds=(10,11))
    def response(did):
        q={0xddbc:struct.pack('>HHH',673,965,80),0xdd68:struct.pack('>H',36924),
           0xdd69:struct.pack('>i',11125 if charging else drive_current if drive_current is not None else -4095),
           0xdea7:struct.pack('>HhhB',18620,95,96,5),0xdea6:struct.pack('>hh',3200,3300),
           0xde8c:struct.pack('>hhhhh20x',2350,2450,2400,2500,2100),
           0xde86:struct.pack('>HHHBBHH',231,42,3710,137,0,0,0),
           0x6335:bytes([0,0,0,94]),
           0xd10d:struct.pack('>II',48123,48123),0xd107:struct.pack('>H',884 if moving else 0),
           0xd111:struct.pack('>6H',1560,2170,0,65535,16700,96),
           0xdcdd:bytes([int(open_doors),0,0,0,0,int(open_doors),2,1,0,0,0,0]),
           0xddc0:struct.pack('>hhh',1925,2115,2020),0xddbf:struct.pack('>HH',3836,3851)}
        if did in q:return q[did]
        wheel=did-0xdc98
        assert 0<=wheel<=3
        return struct.pack('<4xBHbH5xH12x',wheel,2250+wheel*120,14+wheel,2400,45+wheel)
    def emulate():
        bus.settimeout(.25)
        try:
            while not stop.is_set():
                try:q=bus.recv(4096)
                except socket.timeout:continue
                op,ecu,seq,timeout=struct.unpack_from('<BBHH',q)
                if q[6:]==bytes.fromhex('19 02 0d'):
                    assert op==1 and timeout==1800 and not moving and enabled()
                    scans.append(ecu)
                    result={0x07:'59 02 ff e0 ab 01 08 e0 ab 02 05',0x15:'7f 19 31'}.get(ecu,'59 02 ff')
                    bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+bytes.fromhex(result))
                    continue
                if q[6:]==bytes.fromhex('22 DD 68 DD 69'):
                    assert op==1 and timeout==800 and ecu==7
                    combined.append(time.monotonic())
                    if reject_pair:
                        bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+b'\x7f\x22\x31')
                    else:
                        power_times.append(combined[-1])
                        answer=b'\x62\xdd\x68'+response(0xdd68)+b'\xdd\x69'+response(0xdd69)
                        bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+answer)
                    continue
                assert op==1 and timeout==800 and len(q)==9 and q[6]==0x22
                did=int.from_bytes(q[7:9],'big')
                assert ecu==(0x56 if did==0xdcdd else 0x60 if did in (0xd10d,0xd111,0xd107)
                             else 0x1a if did in (0xdea7,0xdea6,0xde8c) else 0x15 if did==0xde86
                             else 0x29 if 0xdc98<=did<=0xdc9b else 0x07)
                answer=response(did)
                packets.append(did)
                if did==0xd107:cluster_times.append(time.monotonic())
                if did==0xdd69:power_times.append(time.monotonic())
                if inject and did==inject[0][0]:
                    _,failure=inject.pop(0)
                    transient.append((did,failure,time.monotonic(),len(power_times)))
                    if failure==0x78:
                        bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+b'\x7f\x22\x78')
                    else:
                        bus.send(struct.pack('<BBHBB',0x81,ecu,seq,failure,0))
                    continue
                bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+b'\x62'+q[7:]+answer)
        except BaseException as e:problems.append(e)
    def report(live=True):
        seq=0
        while not stop.is_set():
            seq+=1
            for name,value in [('sensors.temperatureExterior',outside),('driving.speedActual',88 if moving else 0),
                               ('driving.acceleration','{"lateral":1.22,"longitudinal":-0.81}'),('sensors.temperatureInterior',20),
                               ('driving.acceleratorPedal','{"position":%d,"ecoPosition":0}'%(23 if moving and not brake else 0)),
                               ('driving.brakeContact',int(brake)),
                               ('climate.seatHeatDriver',2),
                               ('climate.driverSettings','{"desiredTemperature":21.5,"program":0,"automaticBlower":1}')]:
                if freeze_speed and seq>1 and name=='driving.speedActual':continue
                tmp=root/'scratch'
                tmp.write_text('%d {"%s":%s}\n'%(seq,name.split('.')[1],value))
                tmp.replace(root/('nbt-bridge1-cds-'+name))
            if hill_started:
                lon=-1.298+(time.monotonic()-hill_started)*.000355
                tmp=root/'fix'
                tmp.write_text('%d {"GPSPosition":{"latitude":51.7700,"longitude":%.6f}}\n'%(seq,lon))
                tmp.replace(root/'nbt-bridge1-cds-navigation.GPSPosition')
            stop.wait(.4)
    def viewer():
        v=sp.Popen(['./build/wayline'],env=dict(env,NBT_ROLE='app',NBT_BRIDGE_CAPS='show,service,car-data'))
        wid=sp.check_output(['xdotool','search','--sync','--name','Wayline'],timeout=7).splitlines()[0]
        sp.check_call(['xdotool','windowfocus',wid])
        wait_for(lambda:(store/'readings.wlb').exists())
        time.sleep(.6)
        return v
    def key(button):sp.check_call(['xdotool','key',button])
    def close(v):
        key('Escape')
        assert v.wait(4)==0
        wait_for(lambda:not (store/'readings.wlb').exists())
    def interrupt_viewer(v,collect):
        # Same pause/show sequence as Manager when BMW takes the screen.
        # A frozen viewer cannot send a disconnect to the service.
        v.send_signal(signal.SIGSTOP)
        try:
            wait_for(lambda:not (store/'readings.wlb').exists(),5)
            assert server.poll() is None and not (store/'session.wlb').exists()
            time.sleep(.65)
            before=len(packets)
            if collect:
                wait_for(lambda:len(packets)>before)
                assert 0xd107 not in packets[before:] and 0xdea7 not in packets[before:]
            else:
                time.sleep(2.5)
                assert len(packets)==before,packets[before:]
        finally:
            v.send_signal(signal.SIGCONT)
            v.send_signal(signal.SIGUSR1)
        wait_for(lambda:(store/'readings.wlb').exists(),3)
        wait_for(enabled,3)
        assert v.poll() is None and server.poll() is None
        print("PASS paused viewer gave up screen requests, background",collect,"and fresh service on return")
    def expire_viewer(v):
        # Exercise the signal order used when Manager retires a suspended
        # viewer. The host owns the two-minute timer, not the application.
        v.send_signal(signal.SIGSTOP)
        try:
            wait_for(lambda:not (store/'readings.wlb').exists(),5)
            v.terminate()
        finally:
            v.send_signal(signal.SIGCONT)
        assert v.wait(4)==0 and (store/'resume.wlb').exists()
        assert server.poll() is None
        fresh=viewer()
        assert capture('reopened-drive').getpixel((385,67))==(105,214,255)
        assert enabled() and not (store/'resume.wlb').exists()
        print("PASS Manager retired the frozen viewer, fresh Drive on the original service")
        return fresh
    def snapshot():
        p=(store/'readings.wlb').read_bytes()
        assert p[:4]==b'WLB2' and int.from_bytes(p[4:8],'little')==zlib.crc32(p[8:])
        return p
    def latest():
        raw=(root/'page').read_bytes()
        return raw[raw.rfind(b'title\tWayline'):].decode('ascii','replace') if raw else ''
    # Negative detents wrap at the end of the live Settings list. Keep the
    # route to each setting tied to its name when more rows are introduced.
    setting_rows=Path("src/state.hpp").read_text().split("enum Setting {",1)[1].split("SettingCount",1)[0]
    setting_rows=[s.strip() for s in setting_rows.split(',') if s.strip()]
    share_steps=len(setting_rows)-setting_rows.index('ShareEV')
    power_steps=len(setting_rows)-setting_rows.index('PowerRate')
    def share_menu():
        for _ in range(share_steps):key('Left')
        time.sleep(.25)
    def enabled():return struct.unpack_from('<I',snapshot(),44)[0]
    def capture(name):
        time.sleep(.39)
        frame=ImageGrab.grab(xdisplay=os.environ['DISPLAY']).crop((0,0,1440,540))
        assert frame.getcolors(300) is None
        frame.save(('build/arm-' if arm else os.environ.get('WAYLINE_PREVIEWS','previews')+'/')+name+'.png')
        return frame
    threads=[threading.Thread(target=fn,daemon=True) for fn in (emulate,report)]
    for th in threads:th.start()
    app=server=None
    try:
        server=start_server()
        wait_for(lambda:(root/'page').stat().st_size>0)
        app=viewer()
        assert not packets and not enabled()
        event='73450411%08x000064'%int(time.time())
        events.write_text('1\tprogress\t'+event+'\n')
        wait_for(lambda:event.encode() in snapshot())
        assert not enabled() and not packets
        key('o')
        time.sleep(.3)
        assert 'Wayline EV1' not in latest()
        share_menu()
        time.sleep(.65)
        assert 'Wayline EV1' not in latest() and not enabled() and not packets
        # Cached speed is insufficient. No stop or press on Car readings
        # is needed once the BMW speed sequence moves.
        freeze_speed=False
        wait_for(enabled)
        assert not (store/'learn-local.wlb').exists() and 'Wayline EV1' not in latest()
        print('PASS first launch starts local BMW reads on fresh moving speed, no phone sharing')
        moving=True
        wait_for(lambda:{0xddbc,0xdd68,0xdd69,0xddc0,0xd111}.issubset(packets))
        assert not set(packets)&{0xdea7,0xdea6,0xde8c,0xde86,0x6335}
        wait_for(lambda:packets.count(0xdd69)>=2)
        key('Return')
        wait_for(lambda:'Wayline EV1' in latest())
        time.sleep(.5)
        key('Return')
        wait_for(lambda:'Wayline EV1' not in latest())
        assert moving and enabled()
        print('PASS sharing explicitly enabled and revoked at road speed')
        for _ in range(share_steps):key('Right')
        time.sleep(1)
        capture('monitor')
        key('o')
        time.sleep(.3)
        wait_for(lambda:{0xd10d,0xdcdd}.issubset(packets))
        capture('vehicle-bridge')
        wait_for(lambda:(store/'climate.bin').is_file(),10)
        def moving_distance():
            raw=(store/'climate.bin').read_bytes()
            assert raw[:8]==b'WLCLIM04' and zlib.crc32(raw[12:])==int.from_bytes(raw[8:12],'little')
            # 8 C and 88 km/h = 54.7 mph. Read the 8-9 C, 50-54 mph cell.
            return struct.unpack_from('<d',raw,12+32*176+(8*19+9)*16)[0]
        assert moving_distance()>0
        def training(on):
            f=store/'training.wlb'
            return f.exists() and (int.from_bytes(f.read_bytes()[8:],'little')!=0)==on
        for k in ('u','d','d','Right','Right','Right','Return','o'):key(k)
        capture('learning-on')
        key('Return')
        wait_for(lambda:training(False))
        time.sleep(.7)
        capture('learning-paused')
        frozen=moving_distance()
        n=len(power_times)
        wait_for(lambda:len(power_times)>n+1,10)
        assert moving and enabled() and moving_distance()==frozen
        key('Return')
        wait_for(lambda:training(True))
        wait_for(lambda:moving_distance()>frozen,12)
        assert moving and enabled() and 'Wayline EV1' not in latest()
        key('o')
        capture('learning-live')
        for k in ('Up','Left','Left','Left','Return'):key(k)
        assert capture('vehicle-return').getpixel((254,67))==(105,214,255)
        print('PASS learn, pause, resume and read back a new fine cell without stopping')
        wait_for(lambda:0xdcdd in packets)
        # Enter the read-only fault reader while moving. No scan may be sent.
        for k in ('u','d','d','d','Right','Right','Right','Return','Return'):key(k)
        capture('diag-moving')
        assert not scans
        for k in ('Up','Left','Left','Left','Left','Left','Return'):key(k)
        # A listener receives time-limited YouTube Music metadata on the
        # existing Companion channel without granting car-data sharing.
        key('m')
        stamp=int(time.time())
        log=events.read_text()
        for j,(name,value) in enumerate([('desk','%08x0000000001'%stamp),
                 ('yms2a509b88','%08x200001b0000d6'%stamp),
                 ('ymt2a509b88','The road to the coast'),
                 ('yma2a509b88','Wayline test player')],2):
            log+='%d\t%s\t%s\n'%(j,name,value)
        events.write_text(log)
        wait_for(lambda:b'Wayline test player' in snapshot())
        capture('music-bridge')
        assert b'The road to the coast' in snapshot() and 'Wayline EV1' not in latest()
        events.write_text(log+'6\tyms2a509b88\t%08x0000000000000\n'%int(time.time()))
        wait_for(lambda:b'Wayline test player' not in snapshot())
        print('PASS music metadata and release on stop, no EV export')
        for k in ('u','d','Left','Return'):key(k) # Music 13 -> Vehicle 0
        time.sleep(.3)
        assert not cluster_times
        if arm:
            # The ARM module sees diagnostics over the runner. It has no
            # raw MOST socket. Verify both optional fast paths end to end.
            for k in ('u','Right','Right','Right','Return'):key(k)
            for k in ('o','Return','Right','Right','Return','o'):key(k)
            wait_for(lambda:len(combined)>=8 and len(cluster_times)>=4,12)
            wait_for(lambda:{0xdea7,0xdea6,0xde8c}.issubset(packets),12)
            print('PASS ARM combined pack reads, D107 speed and Drive torque, motor and inverter temperatures')
            n=len(cluster_times)
            key('o')
            wait_for(lambda:len(cluster_times)>n+2)
            capture('arm-cluster-speed')
            interrupt_viewer(app,True)
            app=expire_viewer(app)
            key('o')
            for k in ('Return','Left','Left','Return','o'):key(k)
            for k in ('u','Left','Left','Left','Return'):key(k)
            time.sleep(1)
            n=len(cluster_times)
            time.sleep(1.1)
            assert n==len(cluster_times)
        if not arm:
            # Enter Battery from Vehicle. Time genuinely distinct current
            # replies, independent of the 20 fps drawing target.
            for k in ('u','d','d','Return'):key(k)
            def measure(mode,count):
                initial=len(power_times)
                wait_for(lambda:len(power_times)>=initial+count+1,18)
                samples=power_times[-(count+1):]
                span=(samples[-1]-samples[0])/count
                print('Power cadence %s: %.3f s / %.2f Hz, simulated ECU, %d pairs'%
                      (mode,span,1/span,count))
                return span
            normal=measure('Normal',3)
            assert 1.8<=normal<3.2
            for index,name in enumerate(['Faster','Live']):
                # From Battery, OPTION starts at Diagnostics. Wrap backwards
                # to Power graph, edit, save, and return to Battery.
                for k in ('o',)+('Left',)*power_steps+('Return','Right','Return','o'):key(k)
                time.sleep(.9)
                cadence=measure(name,6)
                assert (.9<=cadence<1.55 if not index else .24<=cadence<.54),cadence
                capture('power-'+name.lower())
            assert len(combined)>=6
            assert not cluster_times, 'Battery must not ask for speed assistance'
            reject_pair=True
            count=len(combined)
            wait_for(lambda:len(combined)>count)
            count=len(combined)
            assert .32<=measure('Live fallback',6)<.58
            assert len(combined)==count
            print('PASS accepted combined reads, rejected combination falls back once to paired DIDs')
            key('d');time.sleep(.7)
            capture('power-pack')
            key('BackSpace')
            for k in ('u','d','d','Return'):key(k)
            time.sleep(1.3)
            assert measure('Vehicle',2)>=1.8
            print('PASS foreground rate, actual cadence and automatic quiet return')
            for k in ('u','Right','Right','Right','Return'):key(k) # Vehicle -> Drive
            for raw in (-19800,-9800,-5330):
                drive_current=raw
                before=len(power_times)
                wait_for(lambda:len(power_times)>before)
            wait_for(lambda:len(cluster_times)>=3)
            capture('driving-bridge')
            brake=True
            drive_current=8100
            time.sleep(1.6)
            brakeFrame=capture('braking-bridge')
            assert brakeFrame.getpixel((385,67))==(105,214,255)
            # All three displays need torque, motor and inverter. No picker
            # or separate page visit should be needed for those readings.
            motor_ids={0xdea7,0xdea6,0xde8c}
            wait_for(lambda:motor_ids.issubset(packets),13)
            assert .32<=measure('Road',7)<.66
            capture('motor-bridge')
            key('d');time.sleep(1.25)
            capture('map-bridge')
            before=packets.count(0xdea7)
            wait_for(lambda:packets.count(0xdea7)>before)
            # Return to Instruments and save Panorama using the same keys
            # as the physical controller. A trip page releases motor reads.
            for k in ('a','Down'):key(k)
            time.sleep(.65)
            pref=(store/'cockpit.bin').read_bytes()
            assert pref[:4]==b'WLC5' and pref[4]&16 and pref[6]==2 and not pref[8]&4, pref
            assert .32<=measure('Panorama',7)<.66
            capture('panorama-bridge')
            key('Return')
            time.sleep(1.1);start=len(packets);time.sleep(2.4)
            assert not set(packets[start:])&motor_ids
            key('BackSpace')
            wait_for(lambda:0xdea7 in packets[start:])
            print('PASS Drive sensor requests on Road, map and Panorama, released for trip totals')
            # Exercise real worker timing, including the Live rate, not just
            # the sample parser. A single fault must not sleep a whole minute.
            for identifier,failure in ((0xdd69,1),(0xdd68,5),(0xdea7,5),(0xdd68,0x78),(0xdd69,3)):
                inject.append((identifier,failure))
                wait_for(lambda:not inject,9)
                _,_,at,initial=transient[-1]
                wait_for(lambda:len(power_times)>initial,9)
                elapsed=power_times[initial]-at
                assert 1.7<=elapsed<9,(identifier,failure,elapsed)
                assert app.poll() is None and enabled()
                print('PASS recovered after %04x status %d in %.2f s'%(identifier,failure,elapsed))
            # Retain the last failure even when the current feed is healthy.
            key('o');time.sleep(.6);capture('power-health');key('o')
            # Transport errors force the monitor back to normal for 12 s,
            # regardless of the visible layout. Verify both the cool-down
            # and the return to Live before leaving the moving state.
            wait_for(lambda:time.monotonic()>=transient[-1][2]+12.5,14)
            quiet=[t for t in power_times if transient[-1][2]+.5<t<transient[-1][2]+11.9]
            assert 3<=len(quiet)<=6 and min(b-a for a,b in zip(quiet,quiet[1:]))>=1.7,quiet
            assert .32<=measure('Live after recovery',7)<.66
            drive_current=-4095
            brake=False
            moving=False;charging=False
            time.sleep(2.2)
            assert capture('drive-halt').getpixel((385,67))==(105,214,255)
            n=len(cluster_times)
            time.sleep(1)
            assert len(cluster_times)==n
            print("PASS Live moving speed requested only on a speed dial and released at rest")
            charging=True
            time.sleep(6)
            assert capture('drive-before-charge').getpixel((385,67))==(105,214,255)
            time.sleep(11.5)
            wait_for(lambda:0xde86 in packets)
            assert 0x6335 not in packets  # Health is on the summary, not the live curve.
            assert capture('auto-charging').getpixel((647,67))==(105,214,255)
            charging=False;moving=True
            time.sleep(3.9)
            assert capture('auto-driving').getpixel((385,67))==(105,214,255)
            print('PASS Drive at a stop, auto Charging on sustained current, Drive on departure')
            # Deliberately leave the screen using the new bottom row.
            for k in ('u','Down'):key(k)
            capture('minimise-bridge')
            key('Return')
            assert app.wait(4)==0
            wait_for(lambda:not (store/'readings.wlb').exists())
            assert (store/'resume.wlb').exists() and server.poll() is None
            app=viewer()
            resumed=capture('resumed-drive')
            assert resumed.getpixel((385,67))==(105,214,255)
            assert enabled() and not (store/'resume.wlb').exists()
            print('PASS Minimise returned to the active Drive page on the same service')
            interrupt_viewer(app,True)
            wait_for(lambda:(store/'session.wlb').exists())
            assert capture('unfrozen-drive').getpixel((385,67))==(105,214,255)
            app=expire_viewer(app)
            drive_current=-4095
            brake=False
            moving=False
            open_doors=True
            before=packets.count(0xdcdd)
            for k in ('u','Left','Return'):key(k) # Drive -> Cabin
            wait_for(lambda:packets.count(0xdcdd)>before)
            time.sleep(.6)
            capture('cabin-bridge')
            key('Return');key('Down')
            time.sleep(.5)
            capture('doors-bridge')
            key('BackSpace')
            for k in ('Up','Return'):key(k)
            time.sleep(.4)
            open_doors=False
            moving=True
        key('Return')
        wait_for(lambda:{0xdc98,0xdc99,0xdc9a,0xdc9b}.issubset(packets))
        capture('wheels-bridge')
        close(app)
        before=len(packets)
        # Only the unseen service ever gets this combination. A global
        # distance counter alone cannot prove the background learnt it.
        outside=22
        time.sleep(10)
        assert server.poll() is None and len(packets)>before+3
        extra=packets[before+1:]
        assert set(extra)<={0xdd68,0xdd69,0xddc0,0xd111},extra
        assert not (store/'readings.wlb').exists()
        print('PASS background reads while the display process is absent, no snapshot churn')
        moving=False
        outside=8
        charging=True
        time.sleep(15)
        app=viewer()
        assert enabled()
        wait_for(lambda:(store/'session.wlb').exists())
        for k in ('u','d','d','d','Right','Right','Right','Return','Return'):key(k)
        wait_for(lambda:len(scans)>=1)
        key('BackSpace')
        time.sleep(1.25)
        assert scans==[0x07],scans
        key('Return')
        wait_for(lambda:len(scans)==10,30)
        assert scans[1:]==[7,20,21,26,18,41,48,64,120],scans
        time.sleep(.75)
        capture('diag-read')
        for k in ('Right','Return','Right'):key(k)
        capture('diag-codes')
        for k in ('BackSpace','Up','Left','Left','Left','Left','Left','Return'):key(k)
        print('PASS stationary DTC scan, prescribed units, interrupted scan stops and no writes')
        key('o')
        share_menu()
        capture('send-data')
        key('Return')
        wait_for(lambda:' S 673 ' in latest() and '2250 14' in latest(),9)
        assert '1560 80 36924 1113' in latest() and 'Wayline LS1' not in latest(),latest()
        assert ' 15 ' in latest() and '48123' not in latest() and 'GPS' not in latest()
        capture('sharing')
        close(app)
        t=latest()
        wait_for(lambda:' S 673 ' in latest() and latest()!=t)
        assert not (store/'readings.wlb').exists()
        print('PASS HU to phone page continues with the native screen closed')
        if not arm:
            Path('build/link').mkdir(exist_ok=True)
            Path('build/link/head-unit.txt').write_text('COMPANION\tready\n'+latest())
        app=viewer()
        key('o')
        share_menu()
        key('Return')
        wait_for(lambda:'Wayline EV1' not in latest())
        assert 'Wayline TY1' not in latest() and 'Wayline LS1' not in latest() and enabled()
        key('o')
        assert (store/'session.wlb').stat().st_size>32
        for k in ('u','d','d','Down','Return'):key(k)  # All pages > Energy > Charging
        wait_for(lambda:0xde86 in packets)
        assert 0x6335 not in packets
        charge=capture('session-bridge')
        key('Return')
        wait_for(lambda:0x6335 in packets)
        time.sleep(.6);capture('summary-bridge')
        key('Return')
        time.sleep(.3)
        print("PASS charger supply only on Charging and battery health on the session summary")
        key('o')
        key('Left');key('Left')  # Charging opens on Target, two detents to Diagnostics
        time.sleep(.4)
        key('Return')
        wait_for(lambda:not enabled())
        wait_for(lambda:(store/'climate.bin').exists())
        blob=(store/'climate.bin').read_bytes()
        miles=sum(struct.unpack_from('<d',blob,12+i*16)[0] for i in range(32))
        assert miles>.085, miles
        assert blob[:8]==b'WLCLIM04' and zlib.crc32(blob[12:])==int.from_bytes(blob[8:12],'little')
        hidden,net=struct.unpack_from('<dd',blob,12+(5*4+2)*16)
        assert hidden>.025 and net>0,(hidden,net)
        fine,used=struct.unpack_from('<dd',blob,12+32*176+(15*19+9)*16)
        assert abs(hidden-fine)<.0001 and abs(net-used)<.0001,(hidden,fine,net,used)
        paired=struct.unpack_from('<dddd',blob,12+32*16+((5*4+2)*5+2)*32)
        assert abs(paired[0]-hidden)<.0001 and paired[2]>0 and abs(paired[3]/paired[2]-.96)<.0001,paired
        print("PASS %.3f mi / %.4f kWh learned at 22-23 C, 50-54 mph only while the window was closed"%(hidden,net))
        n=len(packets)
        time.sleep(2.3)
        assert len(packets)==n
        key('Return')
        wait_for(enabled)
        wait_for(lambda:len(packets)>n)
        print("PASS profile %.3f mi, charging history retained, pause, resume and Companion relay"%miles)
        close(app)
        server.terminate()
        assert server.wait(4)==0
        assert not (store/'readings.wlb').exists() and not (store/'session.wlb').exists()
        n=len(packets)
        server=start_server()
        app=viewer()
        wait_for(enabled)
        wait_for(lambda:len(packets)>n)
        assert 'Wayline EV1' not in latest()
        print("PASS On persisted across a Manager restart without enabling phone sharing")
        def status_row():
            for k in ('o','Down','Down','Down','Down'):key(k)
            time.sleep(.35)
        status_row()
        wait_for(lambda:len(packets)>n+10,10)
        capture('data-status')
        key('Return')
        time.sleep(.5)
        assert enabled()
        capture('auto-on')
        assert (store/'learn-local.wlb').exists()
        close(app)
        server.terminate()
        assert server.wait(4)==0
        freeze_speed=True
        hill_fixture()
        outside=27
        drive_current=-5552  # 20.5 kW, about 9.5 kW of it spent climbing
        hill_started=time.monotonic()
        n=len(packets)
        server=start_server()
        time.sleep(2.9)
        assert server.poll() is None and len(packets)==n,(server.poll(),packets[n:])
        moving=True
        charging=False
        freeze_speed=False
        wait_for(lambda:len(packets)>n)
        assert moving
        time.sleep(15)
        assert 0xdcdd not in packets[n:] and 'Wayline EV1' not in latest()
        assert not (store/'readings.wlb').exists()
        print("PASS background boot, fresh moving heartbeat, no display, doors or phone sharing")
        # An orderly service restart saves the fit without opening the viewer.
        # The simulated hill consumes part of the measured 20.5 kW. Without
        # an elevation read, the fitted multiplier would instead exceed one.
        server.terminate()
        assert server.wait(5)==0
        saved=(store/'climate.bin').read_bytes()
        idx=17*19+9  # 26–27 C, 50–54 mph
        mi,kwh=struct.unpack_from('<dd',saved,12+32*176+idx*16)
        weighted,fitted=struct.unpack_from('<dd',saved,12+(32+22*19)*176+idx*16)
        assert mi>.12 and .37<kwh/mi<.38 and weighted>.07 and .55<fitted/weighted<.995,(mi,kwh,weighted,fitted)
        print("PASS background slope correction with the viewer closed, %.3f mi, %.3f kWh/mi raw, %.3f residual"%
              (mi,kwh/mi,fitted/weighted))
        n=len(packets)
        server=start_server()
        wait_for(lambda:len(packets)>n)
        background(False);time.sleep(2.1)
        n=len(packets);time.sleep(2.5)
        assert len(packets)==n
        app=viewer();wait_for(enabled);wait_for(lambda:len(packets)>n)
        interrupt_viewer(app,False)
        close(app)
        time.sleep(.9);n=len(packets);time.sleep(2.5)
        assert len(packets)==n
        background(True);wait_for(lambda:len(packets)>n)
        print("PASS Manager background override, foreground reads and live return to automatic collection")
        if not arm:
            freeze_speed=True
            time.sleep(22)
            n=len(packets)
            time.sleep(3)
            assert len(packets)==n
            moving=True
            freeze_speed=False
            wait_for(lambda:len(packets)>n)
            assert moving
            print("PASS speed loss suspends reads and recovery in motion restarts them")
        app=viewer()
        wait_for(enabled)
        status_row()
        key('Return')  # Data status jumps to the single Car readings switch
        time.sleep(.4)
        assert enabled()
        key('Return')
        wait_for(lambda:not enabled())
        capture('readings-off')
        close(app)
        server.terminate()
        assert server.wait(4)==0
        n=len(packets)
        server=start_server()
        time.sleep(3)
        assert len(packets)==n and 'Wayline EV1' not in latest()
        server.terminate()
        assert server.wait(4)==0
        # A malformed saved Off must not fall back to the missing-file default.
        (store/'learn-local.wlb').write_bytes(b'WLB2')
        server=start_server()
        time.sleep(2.5)
        assert server.poll() is None and len(packets)==n and 'Wayline EV1' not in latest()
        print("PASS saved Off and damaged preference both prevent background reads")
        assert not problems,problems
        expected={0xd111,0xd10d,0xdcdd,0xddbc,0xdd68,0xdd69,0xddc0,0xddbf,0xdc98,0xdc99,0xdc9a,0xdc9b}
        expected.update([0xde86,0x6335,0xd107])
        expected.update([0xdea7,0xdea6,0xde8c])
        assert set(packets)==expected,(set(packets)-expected,expected-set(packets))
        if arm:print("PASS ARM service and x86 desktop viewer")
        print("PASS %d read-only identifiers, manual diagnostic scans only, no writes"%len(expected))
    finally:
        stop.set()
        for p in (app,server):
            if p and p.poll() is None:p.terminate();p.wait(4)
        for th in threads:th.join(1)
        page.close();bus.close();child.close();os.close(10);os.close(11)
