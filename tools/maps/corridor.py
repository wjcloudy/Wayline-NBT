"""Create the small desktop replay from public test data and a full UK pack.

Only put the non-personal London to Oxford route fixture here. This script
will refuse another route ID. The application on the car includes no replay.
"""
import shutil
import struct
import zlib
from pathlib import Path
from postcodes import write


def cut(pack, link, out):
    r = (link / "route0.wlr").read_bytes()
    if r[:8] != b"WLROUTE1" or struct.unpack_from("<I", r, 12)[0] != 0x73450411 or r[43:49] != b"Oxford":
        raise ValueError("Expected the public London to Oxford example")
    out.mkdir(exist_ok=True, parents=True)
    for name in ("route0.wlr", "updates.wlf"):
        shutil.copyfile(link / name, out / name)
    count = struct.unpack_from("<I", r, 20)[0]
    offset = 43+r[42]
    path = [struct.unpack_from("<ii", r, offset+i*12) for i in range(count)]
    keys = set()
    for z in range(4):
        for lon, lat in path:
            x = (lon+10000000) >> (15+z*2)
            y = (62000000-lat) >> (15+z*2)
            for u in range(x-1, x+2):
                for v in range(y-1, y+2):
                    keys.add((z << 24) + (u << 12) + v)
    with (pack / "uk.wlv").open("rb") as f, (out / "uk.wlv").open("wb") as dest:
        magic, date, count, checksum, size = struct.unpack("<8s4I", f.read(24))
        idx = f.read(count*16)
        if magic != b"WLUKV001" or zlib.crc32(idx) != checksum:
            raise ValueError("Bad map")
        keep = [row for row in struct.iter_unpack("<4I", idx) if row[0] in keys]
        index = bytearray()
        dest.seek(24+16*len(keep))
        for key, start, length, crc in keep:
            f.seek(start)
            block = f.read(length)
            if zlib.crc32(block) != crc:
                raise ValueError(key)
            index.extend(struct.pack("<4I", key, dest.tell(), length, crc))
            dest.write(block)
        total = dest.tell()
        dest.seek(0)
        dest.write(struct.pack("<8s4I", magic, date, len(keep), zlib.crc32(index), total))
        dest.write(index)
        print(f"{len(keep)} example tiles, {total:,} bytes")
    shutil.copyfile(pack / "uk.wlc", out / "uk.wlc")
    with (pack / "gb.wlx").open("rb") as f:
        magic, date, count, checksum = struct.unpack("<8s3I", f.read(20))
        if magic != b"WLPOST01" or zlib.crc32(f.read(((count+127)//128)*12)) != checksum:
            raise ValueError("Bad postcodes")
        rows = []
        for _ in range(count):
            row = f.read(16)
            if row.startswith((b"OX", b"SW1", b"W1", b"HP1")):
                rows.append(row)
        write(out / "gb.wlx", rows, date)


if __name__ == "__main__":
    cut(Path("build/pack"), Path("build/link"), Path("assets/replay"))
