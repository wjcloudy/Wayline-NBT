"""Build a streamable Wayline UK update in small-files-first order."""
from argparse import ArgumentParser
from pathlib import Path
import struct
import zipfile


def bundle(folder, dest):
    releases = []
    tmp = dest.with_suffix(".partial")
    with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=4) as out:
        for name, magic in [("uk.wlc", b"WLPOI001"), ("gb.wlx", b"WLPOST01"), ("uk.wlv", b"WLUKV001")]:
            src = folder / name
            if name == "gb.wlx" and not src.exists():
                continue
            with src.open("rb") as f:
                tag, date = struct.unpack("<8sI", f.read(12))
            if tag != magic:
                raise ValueError(src)
            if name.startswith("uk."):
                releases.append(date)
            out.write(src, name)
            print(name, date, src.stat().st_size)
    if releases[0] != releases[1]:
        raise ValueError("Map and charger dates differ")
    with zipfile.ZipFile(tmp) as z:
        if z.testzip():
            raise ValueError("Archive did not verify")
    tmp.replace(dest)
    print(dest, dest.stat().st_size)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("dest", type=Path)
    args = p.parse_args()
    bundle(args.folder, args.dest)
