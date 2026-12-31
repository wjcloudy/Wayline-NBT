"""Build the Android Auto starter pack from the same verified NBT data.
Keep national overview tiles and the M40 detail tile keys. Always read the
actual bytes from the national database, never import replay routes or data.
"""
from pathlib import Path
from argparse import ArgumentParser
import struct
import shutil
import zlib

def directory(path):
    with path.open("rb") as f:
        magic, date, count, crc, size = struct.unpack("<8sIIII", f.read(24))
        if magic != b"WLUKV001" or not 1 <= count <= 100000 or size != path.stat().st_size:
            raise ValueError("Invalid Wayline vector header")
        index = f.read(count * 16)
        if zlib.crc32(index) != crc:
            raise ValueError("Damaged vector directory")
        return date, list(struct.iter_unpack("<IIII", index))

def build(root, source, dest):
    dest.mkdir(parents=True, exist_ok=True)
    date, tiles = directory(source / "uk.wlv")
    _, sample = directory(root / "assets/replay/uk.wlv")
    detail = {entry[0] for entry in sample}
    items = [entry for entry in tiles if entry[0] >> 24 >= 2 or entry[0] in detail]
    target = dest / "uk.wlv"
    with (source / "uk.wlv").open("rb") as f, target.open("wb") as out:
        out.seek(24+len(items)*16)
        index = bytearray()
        for key, pos, size, checksum in items:
            if not 8 <= size <= 1048576:
                raise ValueError("Invalid vector tile size")
            f.seek(pos)
            data = f.read(size)
            if len(data) != size or zlib.crc32(data) != checksum:
                raise ValueError("Damaged vector tile")
            index.extend(struct.pack("<IIII", key, out.tell(), size, checksum))
            out.write(data)
        size = out.tell()
        out.seek(0)
        out.write(struct.pack("<8sIIII", b"WLUKV001",date,len(items),zlib.crc32(index),size))
        out.write(index)
    if len(directory(target)[1]) != len(items):
        raise ValueError("Failed to write overview map")
    for name in ("gb.wlx", "uk.wlc"):
        shutil.copyfile(source / name, dest / name)
    credits = root / "android-auto/app/src/main/assets/offline/credits.txt"
    if credits.resolve() != (dest / "credits.txt").resolve():
        shutil.copyfile(credits, dest / "credits.txt")
    print(f"Android Auto starter kit {date}: {len(items)} tiles, {size:,} bytes, national charger and postcode files")

if __name__ == "__main__":
    p = ArgumentParser()
    p.add_argument("national",type=Path)
    p.add_argument("output",type=Path)
    args = p.parse_args()
    build(Path(__file__).resolve().parents[2],args.national,args.output)
