"""Convert OS Code-Point Open GB CSV to Wayline's small paged index.

Contains Ordnance Survey data © Crown copyright and database right 2026.
Contains Royal Mail data © Royal Mail copyright and database right 2026.
Contains National Statistics data © Crown copyright and database right 2026.
Use the release's licence file for its year. These are postcode locations,
not individual addresses, front doors, road access points or charge bays.
"""
from argparse import ArgumentParser
from pathlib import Path
import csv
import io
import re
import struct
import zipfile
import zlib

ROWS = 128
RECORD = struct.Struct("<8sii")


def records(source):
    from pyproj import Transformer
    transform = Transformer.from_crs("EPSG:27700", "EPSG:4326", always_xy=True)
    skipped = 0
    with zipfile.ZipFile(source) as codepoint:
        meta = codepoint.read("Doc/metadata.txt")
        day = int(re.search(rb"COPYRIGHT DATE:\s*([0-9]{8})", meta)[1])
        rows = []
        for name in sorted(codepoint.namelist()):
            if not name.lower().startswith("data/csv/") or not name.endswith(".csv"):
                continue
            codes, easting, northing = [], [], []
            with codepoint.open(name) as stream:
                for r in csv.reader(io.TextIOWrapper(stream, encoding="ascii")):
                    code = r[0].replace(" ", "").encode("ascii")
                    if not re.fullmatch(rb"[A-Z][A-Z0-9]{1,3}[0-9][A-Z]{2}", code):
                        raise ValueError(f"Unexpected postcode in {name}: {code}")
                    if not r[2] or not r[3] or int(r[1]) == 90 or min(int(r[2]), int(r[3])) <= 0:
                        skipped += 1
                        continue
                    codes.append(code)
                    easting.append(int(r[2]))
                    northing.append(int(r[3]))
            lons, lats = transform.transform(easting, northing, errcheck=True)
            for code, lon, lat in zip(codes, lons, lats):
                if not (-10 <= lon <= 3 and 49 <= lat <= 62):
                    raise ValueError(f"Outside UK coverage: {code}, {lon}, {lat}")
                rows.append(RECORD.pack(code, round(lon*1e6), round(lat*1e6)))
    print(f"{day}: {len(rows):,} locations, {skipped:,} missing grid references")
    rows.sort()
    return rows, day


def write(path, rows, day):
    if not 0 < len(rows) <= 2500000 or any(rows[i][:8] >= rows[i+1][:8] for i in range(len(rows)-1)):
        raise ValueError("Empty, oversized or unsorted postcode pack")
    index = bytearray()
    for i in range(0, len(rows), ROWS):
        block = b"".join(rows[i:i+ROWS])
        index.extend(struct.pack("<8sI", rows[i][:8], zlib.crc32(block)))
    tmp = path.with_suffix(".tmp")
    with tmp.open("wb") as f:
        f.write(struct.pack("<8sIII", b"WLPOST01", day, len(rows), zlib.crc32(index)))
        f.write(index)
        f.writelines(rows)
    tmp.replace(path)
    print(f"{path}: {path.stat().st_size:,} bytes, {len(index):,} byte directory")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    write(args.output, *records(args.source))
