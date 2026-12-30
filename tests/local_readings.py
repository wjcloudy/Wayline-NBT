"""No Manager service. Check the fallback on two real desktop controller sessions."""
from pathlib import Path
import os, socket, select, tempfile, time, zlib
from window import run


def report(folder,seq,speed):
    temporary=folder/'speed.tmp'
    temporary.write_text('%d {"speedActual":%d}\n'%(seq,speed))
    temporary.replace(folder/'nbt-bridge1-cds-driving.speedActual')


def available(bus,seconds=1.3):
    return bool(select.select([bus],[],[],seconds)[0])


def preference(path,enabled):
    limit=time.monotonic()+4
    while time.monotonic()<limit:
        data=path.read_bytes() if path.exists() else b''
        if len(data)==12 and data[:4]==b'WLB2' and int.from_bytes(data[4:8],'little')==zlib.crc32(data[8:]):
            if int.from_bytes(data[8:],'little')==(0x314c5752 if enabled else 0):return
        time.sleep(.05)
    raise AssertionError("Car readings preference was not saved")


with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    pref=root/'learn-local.wlb'
    report(root,1,0)
    for launch in range(2):
        bus,child=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
        # The SDK accepts NBT_DIAG_FD only on the Manager's reserved fd 10.
        os.dup2(child.fileno(),10)
        with bus,child,socket.socket(fileno=10) as channel,run(root,'--compact',demo=False,diag=channel) as d:
            assert not available(bus), "Cached speed snapshot cannot start a poll"
            report(root,launch*10+2,45)
            # A moving heartbeat is sufficient. Keep the speed nonzero
            # across both switch presses, including an explicit re-enable.
            time.sleep(.8)
            report(root,launch*10+3,45)
            if launch:
                assert not available(bus), "Explicit Off lost after foreground restart"
            else:
                assert available(bus,4), "No local poll on first launch with fresh speed"
                q=bus.recv(128)
                assert q[0]==1 and q[6]==0x22, q
            d.key('o')
            d.shot('compact-readings-'+str(launch))
            report(root,launch*10+5,45)
            time.sleep(.65)
            d.push()
            preference(pref,launch==1)
            if launch:
                report(root,launch*10+6,45)
                assert available(bus,4)
            d.key('o')
    print("PASS foreground-only Manager, first launch, cached speed, movement, persistent Off and re-enable")
