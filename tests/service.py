"""Two real SDK host processes and a read-only simulated Manager/DSC/SME."""
import os, shlex, sys, subprocess as sp, tempfile, socket, threading, time, struct, zlib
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
    problems=[]
    charging=False
    moving=True
    stop=threading.Event()
    bus,child=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
    page=(root/'page').open('w+b')
    os.dup2(child.fileno(),10)
    os.dup2(page.fileno(),11)
    env=dict(os.environ,NBT_DATA_DIR=str(store),NBT_CDS_DIR=str(root),WAYLINE_DEMO='0',NBT_LAUNCH='user')
    arm='--arm-service' in sys.argv
    def start_server():
        cmd=['./build/wayline']
        if arm:
            cmd=shlex.split(os.environ.get('WAYLINE_ARM_EXEC',''))+[
                str(Path('deps/sdk/build/nbt-runner-linux').resolve()),'--nbt-payload',str(Path('build/wayline.so').resolve())]
        return sp.Popen(cmd,env=dict(env,NBT_ROLE='service',NBT_APP_ID='wayline',
            NBT_ASSETS_DIR=str(Path('build/resources').resolve()),NBT_RUNNER_FAKE_GL='1',NBT_RUNNER_FAKE_AUDIO='1',
            NBT_BRIDGE_CAPS='service,diag,car-data,companion,runner',NBT_DIAG_FD='10',NBT_COMPANION_FD='11',
            NBT_COMPANION_EVENTS=str(events)),pass_fds=(10,11))
    def response(did):
        q={0xddbc:struct.pack('>HHH',673,965,80),0xdd68:struct.pack('>H',36924),
           0xdd69:struct.pack('>i',11125 if charging else -4095),
           0xddc0:struct.pack('>hhh',1925,2115,2020),0xddbf:struct.pack('>HH',3836,3851)}
        if did in q:return q[did]
        wheel=did-0xdc98
        assert 0<=wheel<=3
        return struct.pack('<4xBHb21x',wheel,2250+wheel*120,14+wheel)
    def emulate():
        bus.settimeout(.25)
        try:
            while not stop.is_set():
                try:q=bus.recv(4096)
                except socket.timeout:continue
                op,ecu,seq,timeout=struct.unpack_from('<BBHH',q)
                assert op==1 and timeout==800 and len(q)==9 and q[6]==0x22
                did=int.from_bytes(q[7:9],'big')
                assert ecu==(0x29 if did<0xdd00 else 0x07)
                answer=response(did)
                packets.append(did)
                bus.send(struct.pack('<BBHBB',0x81,ecu,seq,0,1)+b'\x62'+q[7:]+answer)
        except BaseException as e:problems.append(e)
    def report(live=True):
        seq=0
        while not stop.is_set():
            seq+=1
            for name,value in [('sensors.temperatureExterior',8),('driving.speedActual',88 if moving else 0),
                               ('driving.displayRangeElectricVehicle',156),('sensors.temperatureInterior',20),
                               ('driving.odometer',48123)]:
                tmp=root/'scratch'
                tmp.write_text('%d {"%s":%s}\n'%(seq,name.split('.')[1],value))
                tmp.replace(root/('nbt-bridge1-cds-'+name))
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
    def snapshot():
        p=(store/'readings.wlb').read_bytes()
        assert p[:4]==b'WLB2' and int.from_bytes(p[4:8],'little')==zlib.crc32(p[8:])
        return p
    def latest():
        raw=(root/'page').read_bytes()
        return raw[raw.rfind(b'title\tWayline'):].decode('ascii','replace') if raw else ''
    def share_menu():
        for _ in range(3):key('Up')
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
        key('Return')
        time.sleep(.65)
        assert 'Wayline EV1' not in latest() and not enabled() and not packets
        moving=False
        time.sleep(1.1)
        for _ in range(3):key('Down')
        key('Return')
        wait_for(enabled)
        moving=True
        wait_for(lambda:len(set(packets))==9)
        wait_for(lambda:packets.count(0xdd69)>=2)
        time.sleep(1)
        capture('monitor')
        key('o')
        time.sleep(.3)
        capture('vehicle-bridge')
        key('Return')
        capture('wheels-bridge')
        close(app)
        before=len(packets)
        time.sleep(6)
        assert server.poll() is None and len(packets)>before+3
        assert not (store/'readings.wlb').exists()
        print('PASS background reads while the display process is absent, no snapshot churn')
        moving=False
        charging=True
        time.sleep(15)
        app=viewer()
        assert enabled()
        wait_for(lambda:(store/'session.wlb').exists())
        key('o')
        share_menu()
        capture('send-data')
        key('Return')
        wait_for(lambda:' S 673 ' in latest() and '2250 14' in latest(),9)
        assert '1560 80 36924 1113' in latest() and 'Wayline LS1' in latest(),latest()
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
        for _ in range(4):key('Right')
        charge=capture('session-bridge')
        key('o')
        time.sleep(.4)
        key('Return')
        wait_for(lambda:not enabled())
        wait_for(lambda:(store/'climate.bin').exists())
        blob=(store/'climate.bin').read_bytes()
        miles=sum(struct.unpack_from('<d',blob,12+i*16)[0] for i in range(32))
        assert miles>.085, miles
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
        time.sleep(1)
        assert not enabled() and len(packets)==n and "Wayline EV1" not in latest()
        close(app)
        assert not problems,problems
        if arm:print("PASS ARM service and x86 desktop viewer")
        print("PASS service restart needs consent, only 9 allowed read identifiers, no commands")
    finally:
        stop.set()
        for p in (app,server):
            if p and p.poll() is None:p.terminate();p.wait(4)
        for th in threads:th.join(1)
        page.close();bus.close();child.close();os.close(10);os.close(11)
