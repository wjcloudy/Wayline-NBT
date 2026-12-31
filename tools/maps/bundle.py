"""Build deterministic Manager-compatible regional ZIPs. Keep roads separate."""
from argparse import ArgumentParser
from datetime import datetime
from pathlib import Path
import re
import shutil
import struct
import zipfile

ROOT = Path(__file__).resolve().parents[2]
PROFILES = dict(re.findall(r'\{"([A-Z]{2})","([^"]+)",', (ROOT / "src/regions.hpp").read_text()))
LEGACY = {"H": b"WLUKH002", "V": b"WLUKV001", "C": b"WLPOI001", "R": b"WLRNET01", "X": b"WLPOST01"}


def header(data, part):
    tag, number = struct.unpack("<8sI", data)
    day = datetime.strptime(str(number), "%Y%m%d")
    if not 2020 <= day.year <= 2100:
        raise ValueError("Invalid map date")
    if tag == LEGACY[part]:
        return "UK", number
    code = tag[2:4].decode("ascii")
    if part == "X" or code not in PROFILES or code == "UK" or tag != f"WL{code}{part}002".encode():
        raise ValueError(f"Unrecognised {part} file")
    return code, number


def credit(code, day, revision, postal=0, heights=False):
    note = f"""Wayline {code} {day} r{revision} · {PROFILES[code]}
Map, roads and charging locations © OpenStreetMap contributors.
https://www.openstreetmap.org/copyright
Extract via Geofabrik https://download.geofabrik.de/
Derived databases licensed under the Open Database Licence 1.0.
https://opendatacommons.org/licenses/odbl/1-0/
Compiled with https://github.com/wjcloudy/Wayline-NBT/tree/main/tools/maps
"""
    if postal:
        year = postal // 10000
        note += f"""Separate Great Britain postcode index from Code-Point Open {postal}.
Contains Ordnance Survey data © Crown copyright and database right {year}.
Contains Royal Mail data © Royal Mail copyright and database right {year}.
Contains National Statistics data © Crown copyright and database right {year}.
https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/
"""
    if heights:
        note += "\n"+(ROOT/"assets/Height-NOTICE.txt").read_text(encoding="utf-8")
    return note


def bundle(folder, dest=None, revision=1):
    if not 1 <= revision <= 9999:
        raise ValueError("Invalid revision")
    files = {"uk.wlc": "C", "gb.wlx": "X", "uk.wlh": "H", "uk.wlv": "V"}
    info = {}
    for name, part in files.items():
        source = folder / name
        if part in ("X","H") and not source.exists():
            continue
        with source.open("rb") as f:
            info[name] = header(f.read(12), part)
    code, date = info["uk.wlv"]
    postal = info.get("gb.wlx", ("", 0))[1]
    if info["uk.wlc"] != (code, date) or (code != "UK" and postal):
        raise ValueError("Mixed region or extract dates")
    if "uk.wlh" in info and info["uk.wlh"] != (code, date):
        raise ValueError("Elevation layer and map disagree")
    if (folder / "uk.wlg").is_file():
        with (folder / "uk.wlg").open("rb") as f:
            if header(f.read(12), "R") != (code, date):
                raise ValueError("Roads and map disagree")
    dest = dest or folder / f"Wayline-{code}-{date}-r{revision}.zip"
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = dest.with_suffix(".zip.partial")
    with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=4) as out:
        # Manager allows only known pack members. Use the standard archive
        # comment so copying the ZIP preserves its credits and release version.
        out.comment = credit(code, date, revision, postal, "uk.wlh" in info).encode("utf-8")
        for name, (_, day) in info.items():
            dt = datetime.strptime(str(day), "%Y%m%d")
            z = zipfile.ZipInfo(name, dt.timetuple()[:6])
            z.compress_type = zipfile.ZIP_DEFLATED
            z.external_attr = 0o100644 << 16
            with (folder / name).open("rb") as raw, out.open(z, "w") as target:
                shutil.copyfileobj(raw, target, 256 * 1024)
    with zipfile.ZipFile(tmp) as z:
        if z.testzip():
            raise ValueError("Archive did not verify")
    tmp.replace(dest)
    print(dest, dest.stat().st_size)
    return dest


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("dest", type=Path, nargs="?")
    p.add_argument("--revision", type=int, default=1)
    args = p.parse_args()
    bundle(args.folder, args.dest, args.revision)
