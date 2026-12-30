"""Render the same phone itinerary before verification, after consent and offline."""
from pathlib import Path
import struct
import tempfile
import time
import zlib
from window import run


def write_trip(folder,age):
    # Re-date the Android test fixture, including the occupancy timestamps.
    stamp=int(time.time())-age
    for name in ("route0.wlr","updates.wlf"):
        data=bytearray(Path("build/link",name).read_bytes())
        def shift(offset):
            value,=struct.unpack_from("<I",data,offset)
            if value:struct.pack_into("<I",data,offset,value+change)
        change=stamp-struct.unpack_from("<I",data,16)[0]
        shift(16)
        if name.endswith(".wlf"):
            shift(20)
            cursor=26
            for _ in range(data[24]):
                cursor+=11+data[cursor+10]
            for _ in range(data[25]):
                shift(cursor+18)
                cursor+=27+data[cursor+26]
            assert data[cursor:cursor+4]==b"WLE1"
        struct.pack_into("<I",data,8,zlib.crc32(data[12:]))
        (folder/name).write_bytes(data)


def exercise(folder,age):
    write_trip(folder,age)
    # Older WLS1 routes can carry the optional CDS battery confirmation.
    # The production service + actual SME source is tested in service.py.
    with run(folder,"--legacy-cds",demo=False,files=folder) as dial:
        def car(seq):
            dial.report(folder,"driving.speedActual",0,seq)
            dial.report(folder,"navigation.GPSPosition",'{"latitude":51.509122,"longitude":-0.261426}',seq)
            dial.report(folder,"sensors.SOCBatteryHybrid",44,seq)
        car(1)
        dial.push(128)
        first=dial.shot("saved-charge" if age else "unverified-route",2,1.4)
        if not age:
            dial.push(8)
            dial.turn(6)  # Map marker to Verify CDS
            car(2)
            time.sleep(.69)
            dial.push();dial.push();dial.push(4)
            assert (folder/"settings.bin").read_bytes()[7]&16
            second=dial.shot("via-charge",2,.92)
            assert first.crop((910,330,1320,390)).tobytes()!=second.crop((910,330,1320,390)).tobytes()
        dial.choose(4,10)
        return dial.shot("saved-plan" if age else "charge-plan",5,.65)


with tempfile.TemporaryDirectory() as tmp:
    folder=Path(tmp)
    (folder/"uk.wlv").symlink_to(Path("build/pack/uk.wlv").resolve(strict=True))
    live=exercise(folder,0)
    cached=exercise(folder,86400)
    assert (folder/"settings.bin").read_bytes()[7]&16
    chart=(80,184,762,435)
    assert live.crop(chart).tobytes()!=cached.crop(chart).tobytes()
    print("PASS native verified source, fresh plan, retained consent and expired top-up on a saved trip")
