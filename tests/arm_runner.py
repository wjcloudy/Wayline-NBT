"""Exercise the ARM payload in the SDK Linux runner under qemu-arm.

Use the SDK's fake GL and audio. This covers ABI, file access, control events
and the *submission* of a perspective scene, not GPU output or QNX.
"""
from pathlib import Path
import os, re, select, signal, socket, struct, subprocess as sp, tempfile, time

root=Path.cwd()
runner=root/'deps/sdk/build/nbt-runner-linux'
module=root/'build/wayline.so'
pack=root/'build/pack'
# Use either an ARM hard-float Linux host or a local user-mode QEMU prefix
# containing its sysroot, e.g. qemu-arm -L ... -E LD_LIBRARY_PATH=...
import shlex
command=shlex.split(os.environ.get('WAYLINE_ARM_EXEC',''))+[str(runner),'--nbt-payload',str(module)]
assert runner.is_file() and module.is_file()
for name in ('gb.wlx','uk.wlc','uk.wlv'):
    assert (pack/name).is_file()
with tempfile.TemporaryDirectory(dir=pack.parent) as d:
    folder=Path(d)
    data=folder/'private'
    data.mkdir()
    for name in ('uk.wlc','uk.wlv','gb.wlx','uk.wlh'):
        os.link(pack/name,folder/name)
    for name in ('route0.wlr','updates.wlf'):
        (folder/name).write_bytes((root/'assets/replay'/name).read_bytes())
    route=(folder/'route0.wlr').read_bytes()
    points=[struct.unpack_from('<iiI',route,43+route[42]+i*12) for i in range(struct.unpack_from('<I',route,20)[0])]
    lon,lat,at=min(points,key=lambda p:abs(p[2]-76000))
    def report(i):
        for name,value in [('navigation.GPSPosition','{"latitude":%.6f,"longitude":%.6f}'%(lat/1e6,lon/1e6)),
                           ('sensors.temperatureExterior',7.5),('driving.speedActual',0),('sensors.SOCBatteryHybrid',71)]:
            tmp=folder/'item'
            tmp.write_text('%d {"%s":%s}\n'%(i,name.split('.')[1],value))
            tmp.replace(folder/('nbt-bridge1-cds-'+name))
    report(1)
    dial,client=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
    dial.settimeout(2)
    os.dup2(client.fileno(),8)
    page=(folder/'page').open('w+b')
    os.dup2(page.fileno(),11)
    env=dict(os.environ,NBT_APP_ID='wayline',NBT_LAUNCH='user',NBT_ROLE='app',
        NBT_SURFACE='5',NBT_RUNNER_FAKE_GL='1',NBT_RUNNER_FAKE_AUDIO='1',
        NBT_DATA_DIR=str(data),NBT_FILES_DIR=str(folder),NBT_CDS_DIR=str(folder),
        NBT_ASSETS_DIR=str(root/'build/resources'),NBT_COMPANION_FD='11',
        NBT_COMPANION_EVENTS=str(folder/'events'),NBT_CONTROLLER_FD='8',
        NBT_BRIDGE_CAPS='show,controller,runner,files,car-data,companion,number-keys')
    log=root/'build/arm-runner.log'
    with log.open('wb') as stream, tempfile.TemporaryFile() as lease:
        ready,beat=os.pipe()
        proc=sp.Popen(command+['--ready-fd',str(beat),'--lease-fd',str(lease.fileno())],
                      env=env,stdout=stream,stderr=sp.STDOUT,pass_fds=(8,11,beat,lease.fileno()))
        os.close(beat)
        seq=rotation=0
        def turn(delta=0,button=0):
            global seq,rotation
            assert proc.poll() is None
            rotation+=delta
            seq+=1
            dial.send(struct.pack('<4BIIi',67,1,1,0,seq,button,rotation))
            if button:turn()
            time.sleep(.10)
        def btn(mask):turn(0,mask)
        def enter(delta=0):
            if delta:turn(delta)
            btn(1)
        try:
            deadline=time.monotonic()+12
            while 'fake-gl: swap:' not in log.read_text() and time.monotonic()<deadline and proc.poll() is None:
                time.sleep(.1)
            assert proc.poll() is None and 'fake-gl: swap:' in log.read_text()
            assert select.select([ready],[],[],3)[0] and os.read(ready,1)==b'R'
            turn()
            # The real ARM module receives SHOW via app_poll in the SDK
            # runner. Ignore a stale absolute turn and MENU from behind BMW.
            proc.send_signal(signal.SIGSTOP)
            try:
                turn(61);btn(2)
                while select.select([ready],[],[],0)[0]:assert os.read(ready,4096)
                proc.send_signal(signal.SIGUSR1)
            finally:
                proc.send_signal(signal.SIGCONT)
            assert select.select([ready],[],[],2.8)[0] and b'R' in os.read(ready,4096)
            print('PASS ARM viewer heartbeat after pause and SHOW')
            btn(512) # side preference survives the exit
            for i in range(2,5):
                report(i)
                if i==2:btn(128)
                time.sleep(1.10)
            # Toggle the new default arrow to the car and check the persisted bit.
            btn(8);enter();turn(1);enter()
            # From Map marker, pass Map files and enable UK spoken turns.
            # Use the runner's real audio callback and require playback and
            # release, even though this test has no sound card or BMW radio.
            report(50)
            turn(2);time.sleep(.55);enter()
            deadline=time.monotonic()+7
            while 'fake-audio:' not in log.read_text() and time.monotonic()<deadline:
                assert proc.poll() is None
                report(51+int(time.monotonic()*10)%6000);time.sleep(.33)
            audio=re.search(r'fake-audio: (\d+) frames pulled, (\d+) non-silent samples',log.read_text())
            assert audio and int(audio[1])>12000 and int(audio[2])>10000,log.read_text()[-850:]
            print("PASS ARM UK voice sample, %s stereo frames, %s non-silent samples and audio close"%audio.groups())
            enter();btn(4)
            # Maintain a stationary signal through text entry and the handoff.
            # Stale or missing speed is exercised separately in tests/state.cpp.
            report(5)
            btn(64);enter()
            enter(-13);enter(9);enter(1);enter();enter(4)
            report(6)
            btn(2048);turn(1);btn(2048);time.sleep(.8)
            report(7)
            tmp=folder/'message'
            tmp.write_text('1\tdesk\t%08x0000000002\n'%int(time.time()))
            tmp.replace(folder/'events')
            time.sleep(1.2)
            enter();time.sleep(1.1)
            content=(folder/'page').read_text()
            graph=Path(os.environ.get('WAYLINE_GRAPH',str(pack/'uk.wlg')))
            if graph.is_file():
                # Mount after the legacy handset test and reload through
                # Settings. Exercise a real UK query inside the ARM module.
                request=re.search(r'Wayline link ([0-9a-f]{8}) .*? G ',content)
                assert request,content
                tmp.write_text('2\tdesk\t%08x%s42\n'%(int(time.time()),request[1]))
                tmp.replace(folder/'events')
                os.link(graph,folder/'uk.wlg')
                lon,lat=-261426,51509122
                report(8)
                (folder/'nbt-bridge1-cds-navigation.finalDestination').write_text(
                    '8 {"finalDestination":{"latitude":51.75198,"longitude":-1.257621}}\n')
                btn(64);time.sleep(.8)
                btn(8);enter(8);btn(4);time.sleep(1.3)
                report(9);enter(2)
                started=time.monotonic()
                index=10
                # The ARM runner can flush the prefix, outcome and page
                # count separately. Inspect only a complete status line.
                outcome=None
                while time.monotonic()<started+50:
                    outcome=re.search(r'Offline routing: (.*)\n',log.read_text())
                    if outcome:break
                    assert proc.poll() is None
                    report(index);index+=1
                    time.sleep(.43)
                assert outcome and outcome[1].startswith('Offline guidance'),log.read_text()[-520:]
                print('PASS ARM on-device route calculation via BMW destination (%.1fs emulated)'%(time.monotonic()-started))
                enter();time.sleep(1.0)
            btn(2);btn(2)
            assert proc.wait(7)==0
            saved=(data/'settings.bin').read_bytes()
            assert len(saved)==12 and saved[:4]==b'WLS2' and saved[5]==1 and not saved[7]&8
            assert re.search(r' G 5175102[0-9],-12588[0-9][0-9]',content),content
        finally:
            if proc.poll() is None:
                proc.terminate();proc.wait(5)
            os.close(ready);os.close(8);os.close(11)
            for obj in (dial,client,page):obj.close()
    output=log.read_text()
    match=re.search(r'fake-gl: closed: (\d+) frames, (\d+) draws',output)
    assert match and 'application ended, status 0' in output,output[-800:]
    frames,draws=map(int,match.groups())
    assert draws>frames+2,(frames,draws)
    print('PASS ARMv7 module, %d frames, %d extra map draw calls, full UK pack, postal selection, Companion, side view and arrow preferences'%(frames,draws-frames))
