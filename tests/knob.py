"""Blind usability trial using an isolated Linux simulator and controller feed.

Run the host from the repository root under xvfb-run with profile NAME and
--host [--route] [--compact]. In another shell run python3 tests/knob.py NAME
[press|left|right|up|down|+N|-N|map|nav|media|com|back|option|hold-option|menu] ...
Each request saves the actual display to build/knob/NAME/screen.png.
'start' reopens after exit. 'stop' ends the test. All readings are fixtures.
"""
import contextlib
import os
from pathlib import Path
import re
import socket
import struct
import sys
import tempfile
import time

name = sys.argv[1]
assert re.fullmatch('[a-z0-9-]{1,22}',name)
out = Path('build/knob')/name
address = '\0wayline-knob-%s-%s'%(os.getuid(),name)
buttons = dict(press=1,menu=2,back=4,option=8,com=16,media=32,nav=64,
               map=128,up=256,down=512,left=1024,right=2048)

def host():
    from window import run
    out.mkdir(parents=True,exist_ok=True)
    route='--route' in sys.argv
    flags=(['--lane'] if route else [])+(['--compact'] if '--compact' in sys.argv else [])
    with socket.socket(socket.AF_UNIX) as sock, tempfile.TemporaryDirectory() as store:
        sock.bind(address)
        sock.listen(1)
        sock.settimeout(.45)
        folder=Path(store)
        files=Path('build/pack').resolve() if not route else None
        seq=0
        frame=0
        prompt='start'
        client=None
        stop=False
        last=time.monotonic()
        with (out/'trial.txt').open('w', buffering=1) as log:
            while not stop:
                with contextlib.ExitStack() as stack:
                    d=stack.enter_context(run(folder,*flags,demo=route,files=files))
                    while True:
                        if not route:
                            seq+=1
                            for key,value in [('driving.speedActual',0),('driving.displayRangeElectricVehicle',163),
                                              ('sensors.temperatureExterior',7.5),('climate.seatHeatDriver',2),
                                              ('climate.driverSettings','{"desiredTemperature":21.5,"program":1,"automaticBlower":0}'),
                                              ('sensors.temperatureInterior',20.0)]:
                                d.report(folder,key,value,seq)
                        if time.monotonic()-last>1600:
                            return
                        if not prompt:
                            try:
                                client=sock.accept()[0]
                            except socket.timeout:
                                continue
                            client.settimeout(3)
                            prompt=client.recv(400).decode().strip().lower() or 'look'
                        last=time.monotonic()
                        frame+=1
                        actions=prompt.split()
                        status='OK'
                        if prompt=='stop':
                            stop=True
                            client.sendall(b'stopped')
                            client.close()
                            break
                        for action in actions:
                            if d.proc.poll() is not None:
                                break
                            if action=='hold-option':
                                d.seq+=1
                                d.dial.send(struct.pack('<4BIIi',67,1,1,0,d.seq,8,d.rotation))
                                time.sleep(.76)
                                d.turn()
                            elif action in buttons:
                                d.push(buttons[action])
                            elif re.fullmatch('[+-]?[0-9]{1,2}', action):
                                d.turn(int(action))
                            elif action not in ('start','look'):
                                status='unrecognised input'
                                break
                        time.sleep(.53)
                        if d.proc.poll() is None:
                            im=d.shot(delay=.04)
                            filename='%03d.png'%frame
                            im.save(out/filename)
                            (out/'screen.png').write_bytes((out/filename).read_bytes())
                            response=f'{status}  {out/filename}'
                        else:
                            response='Wayline closed. Run start to reopen.'
                        print(frame,prompt,response,file=log)
                        if client:
                            client.sendall(response.encode())
                            client.close()
                        client=None
                        prompt=''
                        if d.proc.poll() is not None:
                            # The normal SDK context releases MENU on shutdown.
                            # If the UI has already quit there is no recipient.
                            d.push=lambda *_: None
                            break

if __name__=='__main__':
    if '--host' in sys.argv:
        host()
    else:
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(12)
            sock.connect(address)
            sock.sendall((' '.join(sys.argv[2:]) or 'look').encode())
            print(sock.recv(1024).decode())
