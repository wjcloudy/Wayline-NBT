"""Sign a release index after comparing GitHub assets with the local map files.

No GitHub write is performed here. The private map key stays off-repository.
"""
from argparse import ArgumentParser
from base64 import b64encode, b64decode
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile

from bundle import ROOT, PROFILES, credit, header

PUBLIC = ROOT / "android-auto/app/src/main/res/raw/map_key.pem"
LATEST = ROOT / "maps/catalogue-v2.txt"
APP = ROOT / "android-auto/app/src/main/res/raw/map_catalogue.txt"
REPO = "wjcloudy/Wayline-NBT"
MAX_DOWNLOAD = 1024 * 1024 * 1024


def verify(data):
    body, _, signature = data.rpartition(b"SIG ")
    with tempfile.TemporaryDirectory() as tmp:
        file = Path(tmp) / "signature.bin"
        file.write_bytes(b64decode(signature.strip(), validate=True))
        subprocess.run(["openssl", "dgst", "-sha256", "-verify", PUBLIC,
                        "-signature", file], input=body, check=True)
    return body


def asset(path, metadata):
    if not 0 < path.stat().st_size <= MAX_DOWNLOAD:
        raise ValueError(f"Phone transfer limit exceeded by {path.name}")
    digest = sha256()
    with path.open("rb") as raw:
        while block := raw.read(1 << 20):
            digest.update(block)
    m = metadata[path.name]
    if m["size"] != path.stat().st_size or m["digest"] != "sha256:" + digest.hexdigest():
        raise ValueError("Size or digest mismatch for " + path.name)
    match = re.fullmatch(rf"https://api.github.com/repos/{REPO}/releases/assets/([1-9][0-9]*)", m["apiUrl"])
    if not match:
        raise ValueError("Unexpected release host or asset")
    return f'{match[1]} {m["size"]} {digest.hexdigest()}'


def check_pair(zipped, code, day, revision):
    graph = zipped.with_suffix(".wlg")
    with zipfile.ZipFile(zipped) as z:
        names = z.namelist()
        required = {"uk.wlv", "uk.wlc"}
        if code == "UK" and "gb.wlx" in names:
            required.add("gb.wlx")
        if "uk.wlh" in names:
            required.add("uk.wlh")
        if len(names) != len(required) or set(names) != required:
            raise ValueError("Unexpected map components")
        sizes = " ".join(str(z.getinfo(n).file_size if n in names else 0) for n in ("uk.wlc", "gb.wlx", "uk.wlv", "uk.wlh"))
        post = 0
        for name in names:
            with z.open(name) as part:
                k, d = header(part.read(12), name[-1].upper())
            if name == "gb.wlx":
                post = d
            elif (k, d) != (code, day):
                raise ValueError("Map and charger mismatch")
        if z.comment != credit(code, day, revision, post, "uk.wlh" in names).encode("utf-8") or z.testzip():
            raise ValueError("Damaged archive or missing credits")
    with graph.open("rb") as raw:
        if header(raw.read(12), "R") != (code, day):
            raise ValueError("Mismatched offline road network")
    if sum(map(int, sizes.split()))+graph.stat().st_size > 1536 << 20:
        raise ValueError("Pack exceeds Manager quota")
    return graph, sizes


def publish_index(args):
    if not (1 <= args.serial <= 999999999999):
        raise ValueError("Use an increasing YYYYMMDDnn serial")
    previous = {}
    if LATEST.exists():
        lines = verify(LATEST.read_bytes()).decode("ascii").splitlines()
        if args.serial <= int(lines[0].split()[-1]):
            raise ValueError("Increment the signed catalogue serial")
        previous = {row.split()[0]: row for row in lines[1:]}
    result = json.loads(subprocess.check_output([
        "gh", "release", "view", args.tag, "--repo", REPO, "--json", "assets"
    ])) if not args.metadata else json.loads(args.metadata.read_text(encoding="utf-8-sig"))
    meta = {item["name"]: item for item in result["assets"]}
    rows = dict(previous)
    count = 0
    seen = set()
    for path in sorted(args.folder.glob("Wayline-*.zip")):
        m = re.fullmatch(r"Wayline-([A-Z]{2})-([0-9]{8})-r([1-9][0-9]{0,3})\.zip", path.name)
        if not m or m[1] not in PROFILES or m[1] in seen:
            raise ValueError(f"Unknown or duplicate pack {path.name}")
        code, day, rev = m[1], int(m[2]), int(m[3])
        seen.add(code)
        graph, expanded = check_pair(path, code, day, rev)
        row = f"{code} {day} {rev} {asset(path,meta)} {asset(graph,meta)} {expanded}"
        if code in previous:
            old = previous[code].split()
            if (day, rev) <= (int(old[1]), int(old[2])) and row != previous[code]:
                raise ValueError(f"Increment the revision of {code} before replacing an asset")
        rows[code] = row
        count += 1
    if not count:
        raise ValueError("No versioned ZIPs")
    message = ("WAYLINE-MAPS 2 " + str(args.serial) + "\n" +
               "".join(rows[code] + "\n" for code in PROFILES if code in rows)).encode("ascii")
    key = args.key.resolve(strict=True)
    if ROOT in key.parents:
        raise ValueError("Keep the map key outside the repository")
    signature = subprocess.check_output(["openssl", "dgst", "-sha256", "-sign", key], input=message)
    signed = message + b"SIG " + b64encode(signature) + b"\n"
    verify(signed)
    LATEST.write_bytes(signed)
    if args.refresh_apk or not APP.exists():
        APP.write_bytes(signed)
    print(f"Signed {len(rows)} regions, catalogue {args.serial}")


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("tag")
    p.add_argument("serial", type=int)
    p.add_argument("--key", required=True, type=Path)
    p.add_argument("--metadata", type=Path, help="Saved gh release view --json assets output")
    p.add_argument("--refresh-apk", action="store_true", help="Also update the built-in catalogue")
    publish_index(p.parse_args())
