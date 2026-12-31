"""Build an offline Wayline height grid from Copernicus GLO-90 source pixels."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import struct
import time
import urllib.request
import zlib

import numpy as np
from PIL import Image

from bundle import ROOT, header

SOURCE = "https://copernicus-dem-90m.s3.amazonaws.com/"
REGIONS = {code: tuple(map(int, bounds)) for code, *bounds in re.findall(
    r'\{"([A-Z]{2})","[^"]+",(-?\d+),(-?\d+),(-?\d+),(-?\d+),',
    (ROOT/"src/regions.hpp").read_text())}


def get(name, dest):
    tmp = dest.with_suffix(".part")
    for i in range(4):
        try:
            with urllib.request.urlopen(SOURCE+name, timeout=45) as r:
                data = r.read(16 << 20)
                if len(data) >= 16 << 20 or len(data) != int(r.headers.get("Content-Length", len(data))):
                    raise OSError("Unexpected Copernicus tile size")
                tmp.write_bytes(data)
                tmp.replace(dest)
                return
        except OSError:
            if i == 3:
                raise
            time.sleep(2**i)


def fetch(cache, bounds, offline):
    cache.mkdir(exist_ok=True, parents=True)
    inventory = cache/"tileList.txt"
    if not offline and not inventory.exists():
        get("tileList.txt", inventory)
    index = set(inventory.read_text().splitlines())
    if len(index) < 10000:
        raise ValueError("Incomplete GLO-90 index")
    west, north, east, south = bounds
    if (east-west)*(north-south) > 360:
        raise ValueError("Use a smaller bounded extract for a large region")
    result = {}
    tasks = []
    for lat in range(south, north):
        for lon in range(west, east):
            y = f"{'S' if lat < 0 else 'N'}{abs(lat):02}"
            x = f"{'W' if lon < 0 else 'E'}{abs(lon):03}"
            stem = f"Copernicus_DSM_COG_30_{y}_00_{x}_00_DEM"
            if stem not in index:
                continue  # Pure ocean cells have no TIFF.
            path = cache/f"{y}{x}.tif"
            if not path.is_file():
                if offline:
                    raise FileNotFoundError(path)
                tasks.append((stem+"/"+stem+".tif", path))
            result[(lon,lat)] = path
    if not result:
        raise ValueError("No land in extract")
    print(len(result), "land tiles,", len(tasks), "to download", flush=True)
    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(lambda t: get(*t), tasks))
    return result


def blocks(file, lon, lat):
    # PixelIsPoint on the original one-degree tile. Longitudes become
    # coarser near the poles. Preserve that variation in the block widths.
    with Image.open(file) as im:
        dx, dy, _ = im.tag_v2[33550]
        x, y = im.tag_v2[33922][3:5]
        if (im.mode != "F" or im.height != 1200 or im.width % 20 or not 60 <= im.width <= 1200
            or max(abs(im.width*dx-1), abs(dy*1200-1), abs(x-lon), abs(y-lat-1)) > 1e-8):
            raise ValueError(f"Unexpected GLO-90 registration in {file}")
        values = np.array(im)
    if not np.isfinite(values).all() or values.max() > 9100 or values.min() < -500:
        raise ValueError(f"Unexpected GLO-90 samples in {file}")
    # Suppress isolated roofs and treetops before sampling on a route.
    # A five-point median preserves a planar grade. Skip ocean blocks.
    a = np.pad(values, 1, mode="edge")
    z = np.median(np.stack((a[1:-1,1:-1], a[:-2,1:-1], a[2:,1:-1],
                             a[1:-1,:-2], a[1:-1,2:])), axis=0, overwrite_input=True)
    z = np.rint(z).astype("<i2")
    width = z.shape[1]//20
    for j in range(20):
        for i in range(20):
            part = z[j*60:j*60+60, i*width:i*width+width]
            low, high = int(part.min()), int(part.max())
            if low == high == 0 and not values[j*60:j*60+60, i*width:i*width+width].any():
                continue
            key = ((89-lat)*20+j)*7200+(lon+180)*20+i
            if high-low <= 255:
                yield key, struct.pack("<BBh", width, 1, low)+(part-low).astype("u1").tobytes()
            else:
                yield key, struct.pack("<BBh", width, 2, 0)+part.tobytes()


def write(path, code, date, chunks):
    # Keep the terms inside the file, including during separate Files imports.
    notice = (ROOT/"assets/Height-NOTICE.txt").read_bytes()
    if len(notice) > 1024:
        raise ValueError("Elevation notice too long")
    if not 0 < len(chunks) <= 120000:
        raise ValueError("Unexpected number of height blocks")
    entries = bytearray()
    size = 24+1024+16*len(chunks)
    for key in sorted(chunks):
        data = chunks[key]
        entries.extend(struct.pack("<IIII", key, size, len(data), zlib.crc32(data)))
        size += len(data)
    if size > (256 << 20):
        raise ValueError("Split the elevation extract into smaller regions")
    tmp = path.with_suffix(".partial")
    with tmp.open("wb") as f:
        tag = f"WL{code}H002".encode("ascii")
        f.write(struct.pack("<8sIIII", tag, date, len(chunks), zlib.crc32(entries),size))
        f.write(notice.ljust(1024, b"\0"))
        f.write(entries)
        for key in sorted(chunks):
            f.write(chunks[key])
    tmp.replace(path)
    print(code, date, len(chunks), "height blocks,", size, "bytes", flush=True)


def build(folder, cache, dest=None, bounds=None, offline=False):
    with (folder/"uk.wlv").open("rb") as f:
        code, day = header(f.read(12),"V")
    west,north,east,south = REGIONS[code]
    if bounds:
        left,top,right,bottom=bounds
        if not (west <= left < right <= east and south <= bottom < top <= north):
            raise ValueError("Bounds outside region")
    chunks={}
    for (lon,lat), file in fetch(cache,bounds or REGIONS[code],offline).items():
        chunks.update(blocks(file,lon,lat))
    write(dest or folder/"uk.wlh",code,day,chunks)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path, help="map folder containing uk.wlv")
    p.add_argument("--cache", type=Path, default=ROOT/"build/height-cache")
    p.add_argument("--dest", type=Path)
    p.add_argument("--offline", action="store_true", help="require an existing tile cache")
    p.add_argument("--bounds", type=int, nargs=4, metavar=("WEST","NORTH","EAST","SOUTH"))
    args = p.parse_args()
    build(args.folder,args.cache,args.dest,args.bounds,args.offline)
