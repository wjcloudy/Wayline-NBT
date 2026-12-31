"""Round-trip the reviewed phone assets and native editions without network access."""
import datetime as dt
import json
from pathlib import Path
import struct
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/maps"))
from charge_directory import ASSETS, COUNTRIES, META, compile_all, make_poi

root = Path(sys.argv[1]) if len(sys.argv) > 1 else None
folder = root / "phone" if root else ASSETS
if root:
    assert all((root/name).is_file() for name in ("INSTALL.txt","Map-NOTICE.txt"))
native = root / "iDrive" if root else Path("build/resources")
meta = json.loads((folder/META).read_bytes())
assert set(meta) == set(COUNTRIES)
with tempfile.TemporaryDirectory() as temporary:
    compile_all(folder, Path(temporary))
    for code, (name, (w,s,e,n), floor) in COUNTRIES.items():
        filename = f"ccs-{code.lower()}.wlc"
        data = (native/filename).read_bytes()
        assert data == (Path(temporary)/filename).read_bytes()
        tag,date,count,crc = struct.unpack_from("<8sIII",data)
        assert tag == (b"WLPOI001" if code == "UK" else f"WL{code}C002".encode())
        assert date == int(meta[code]["date"].replace("-",""))
        assert "IRVE" in meta[code]["source"] if code == "FR" else "OpenStreetMap" in meta[code]["source"]
        assert crc == zlib.crc32(data[20:]) and floor <= count <= 60000
        offset = 20
        for i in range(count):
            x,y,kw,flags,size = struct.unpack_from("<iiHBB",data,offset)
            assert w*10**6 <= x <= e*10**6 and s*10**6 <= y <= n*10**6
            label = data[offset+12:offset+12+size]
            assert flags == 1 and kw <= 1000 and 0 < size <= 44
            assert all(32 <= c <= 126 for c in label)
            offset += 12+size
        assert offset == len(data)
        public = sum(len(json.loads(line)) == 7 for line in (folder/name).read_bytes().splitlines())
        assert public == count

sample = [-1,52,"Sample", "50 kW","",1,[]]
for bad in (sample+["checkAccess"], [190]+sample[1:], sample[:2]+["<html>"]+sample[3:]):
    try:
        make_poi("UK",[bad],dt.date.today())
        raise AssertionError("Invalid or access-restricted record exported")
    except ValueError:
        pass
print("PASS CCS source dates, counts, country bounds, restrictions, CRC and names")
