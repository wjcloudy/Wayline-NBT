#!/usr/bin/env python3
"""Check tracked Wayline sources locally, in CI or across rewritten history.

No network requests. Errors name files and categories only. Never print matches.
"""
from argparse import ArgumentParser
from hashlib import sha256
from io import BytesIO
from pathlib import Path, PurePosixPath
from zipfile import ZipFile
from urllib.parse import unquote, urlsplit
import json
import posixpath
import re
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[2]
APP = "android-auto/app/src/main/assets/"
BASE = "tools/ci/public-data.json"
HISTORY = "tools/ci/public-history.json"
OPAQUE = (".ttf", ".wl3", ".wli", ".wlvoice", ".jar", ".pdf")
DB = (".wlh", ".wlx", ".wlv", ".wlr", ".wlf", ".wlc", ".wlg", ".osm", ".jsonl")
OFFLINE = {"assets/example.js", APP+"example.js", APP+"demomap.js", APP+"services.json",
           APP+"irve-ports.json", "tests/data/london-oxford.json", "tools/dhu/oxford-limits.json"}
BLOCKED = ("previews/dhu/", "release/dhu/wayline-i3-screens.html", "design-picker/",
           "concepts/", "hybrid/", APP+"marks/", APP+"gridserve.json", APP+"tesla.jsonl")
BAD = (".p12", ".pfx", ".jks", ".key", ".keystore", ".hprof", ".log", ".kml", ".kmz", ".gpx",
       ".har", ".pcap", ".pcapng", ".sqlite", ".db", ".wltrace", ".adb", ".apk", ".aab", ".nbt")
PUBLIC_KEYS = {"release/wayline-public.pem", "android-auto/app/src/main/res/raw/map_key.pem"}
CREDITS = [
    "LICENSE.md", "NOTICE.md", "release/ICON-LICENSE.md", "android-auto/NETWORKS.md",
    "assets/Readings-NOTICE.txt", "assets/Wayline-NOTICE.txt", "assets/i3-NOTICE.txt",
    "assets/Runtime-NOTICE.txt", "assets/Map-NOTICE.txt", "assets/Height-NOTICE.txt", "assets/Tabler-LICENSE.txt",
    "assets/NBTFoundry-NOTICE.txt", "assets/Lato.txt", "assets/MPL-2.0.txt",
    APP+"credits/checker-mit.txt", APP+"credits/lato-ofl.txt", APP+"credits/apache-2.0.txt",
    APP+"offline/credits.txt",
]
# The two patterns catch a labelled VIN of any make and a standalone BMW VIN.
VIN = re.compile(rb"(?i)(?<![a-z0-9])(?:(?:WBY|WBA|WBS|WBX|WMW|5UX|3MW|7MW|4US)[A-HJ-NPR-Z0-9]{14}"
                 rb"|(?:VIN|vehicle[_ -]?identification[_ -]?number|chassis[_ -]?number)[\x22\x27\s:=_-]{1,12}"
                 rb"[A-HJ-NPR-Z0-9]{17})(?![a-z0-9])")
LOCAL = re.compile(rb"(?i)(?:[A-Z]:[\\/]+users[\\/]+|/mnt/[a-z]/[u]sers/|/[U]sers/|/[h]ome/(?!runner/|user/|developer/|wayline/)[^ /\\]+/)")
PRIVATE = re.compile(rb"-----BEGIN (?:OPENSSH |RSA |EC |DSA |ENCRYPTED |PGP )?PRIVATE KEY-----"
                     rb"|(?:github_pat_|gh[pousr]_)[A-Za-z0-9_]{28,}|AIza[0-9A-Za-z_-]{35}|AKIA[0-9A-Z]{16}")
DATA = re.compile(rb"(?i)(?<![0-9.])[-+]?\d{1,3}\.\d{4,}\s*[\];, |]\s*\[?[-+]?\d{1,3}\.\d{4,}(?![0-9])"
                  rb"|\b(?:latitude|longitude|lat|lon|lng|lat_e[67]|lon_e[67])\b[\x22\x27]?\s*[:=]\s*[\x22\x27]?-?\d{1,9}(?:\.\d{3,})?"
                  rb"|(?:[0-9a-f]{2}:){5}[0-9a-f]{2}")
MARKERS = {"assets/i3-markers.zip", "assets/i3s-markers.zip"}
LINK = re.compile(r'(?:\]\(|(?:src|href)=")([^")\n]+)')


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def check_path(name):
    file = PurePosixPath(name)
    if (name.lower().startswith(BLOCKED) or name.lower().endswith(BAD)
            or file.name.lower() in (".env", "local.properties")
            or file.name.lower().startswith(".env.")):
        raise ValueError("local file or provider asset")
    if file.suffix.lower() == ".pem" and name not in PUBLIC_KEYS:
        raise ValueError("unrecognised key")
    if file.is_absolute() or ".." in file.parts or "\\" in name or any(ord(c) < 32 for c in name):
        raise ValueError("invalid path")


def png(data):
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("invalid PNG")
    at = 8
    while at+12 <= len(data):
        size, kind = struct.unpack_from(">I4s", data, at)
        end = at+8+size
        if end+4 > len(data) or zlib.crc32(data[at+4:end]) != struct.unpack_from(">I", data, end)[0]:
            raise ValueError("bad PNG chunk")
        if kind in (b"tEXt", b"zTXt", b"iTXt", b"eXIf"):
            raise ValueError("PNG text or EXIF metadata")
        at = end+4
        if kind == b"IEND" and at == len(data):
            return
    raise ValueError("missing PNG terminator or trailing payload")


def check_text(data):
    if PRIVATE.search(data):
        raise ValueError("possible credential")
    if VIN.search(data):
        raise ValueError("possible VIN")
    if LOCAL.search(data):
        raise ValueError("local account path")


def inspect(name, data):
    """Return a fingerprint for opaque assets, geodata or synthetic test literals."""
    if name.lower().endswith(".png"):
        png(data)
        return
    if name in MARKERS:
        with ZipFile(BytesIO(data)) as archive:
            names = set()
            for item in archive.infolist():
                check_path(item.filename)
                if item.file_size > 8*1024*1024 or item.filename in names or len(names) > 100:
                    raise ValueError("unexpected marker entry")
                names.add(item.filename)
                if item.filename.endswith(".png"):
                    png(archive.read(item))
                elif item.filename == "index.json":
                    check_text(archive.read(item))
                else:
                    raise ValueError("unrecognised archive member")
        return sha256(data).hexdigest()
    if name.lower().endswith((".jpeg", ".jpg", ".heic", ".webp", ".zip", ".mov", ".mp4")):
        raise ValueError("review and strip media metadata before adding a new format")
    if name in PUBLIC_KEYS and not re.fullmatch(rb"-----BEGIN PUBLIC KEY-----\s+[A-Za-z0-9+/=\r\n]+-----END PUBLIC KEY-----\s*", data):
        raise ValueError("expected public verification key")
    if name.lower().endswith(OPAQUE):
        return sha256(data).hexdigest()
    geodata = name.lower().endswith(DB) or name in OFFLINE
    if b"\0" in data[:2000]:
        if not geodata:
            raise ValueError("unclassified binary")
    else:
        check_text(data)
    if geodata:
        return sha256(data).hexdigest()
    values = sorted(set(DATA.findall(data)))
    if values:
        return sha256(b"\n".join(values)).hexdigest()


def check_links(name, data, names):
    if not name.endswith(".md") and name not in ("release/PARKED.html", "release/START.html"):
        return
    for link in LINK.findall(data.decode("utf-8")):
        url = urlsplit(link)
        if url.scheme or url.netloc or not url.path:
            continue
        target = posixpath.normpath(posixpath.join(posixpath.dirname(name), unquote(url.path)))
        if target not in names and not any(path.startswith(target+"/") for path in names):
            raise ValueError("unresolved local documentation link")


def index():
    for entry in git("ls-files", "-s", "-z").split(b"\0"):
        if entry:
            meta, name = entry.split(b"\t", 1)
            mode, oid, stage = meta.split()
            if stage != b"0" or mode not in (b"100644", b"100755"):
                raise ValueError("unexpected index entry")
            yield name.decode(), oid


def history():
    for entry in git("rev-list", "--objects", "--all").splitlines():
        oid, _, name = entry.partition(b" ")
        if name:
            yield name.decode(), oid


def history_marks(current, previous):
    # Also cover files introduced and deleted before the tip of a branch.
    return {name: sorted(marks - {current.get(name)})
            for name, marks in previous.items() if marks - {current.get(name)}}


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--history", action="store_true", help="also scan all reachable Git blobs")
    parser.add_argument("--report", action="store_true", help="print only paths and hashes for manual review")
    args = parser.parse_args()
    entries = dict(index())
    # Use exactly the approvals in the index, even with an edited working copy.
    reviewed = {} if args.report else json.loads(git("show", ":"+BASE))
    fingerprints, previous, problems, seen = {}, {}, set(), set()
    if not args.report:
        for f in CREDITS:
            if f not in entries:
                problems.add((f, "missing attribution"))
    proc = subprocess.Popen(["git", "cat-file", "--batch"], cwd=ROOT, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    def scan(name, oid, current):
        if oid in seen and not current:
            return
        proc.stdin.write(oid+b"\n")
        proc.stdin.flush()
        meta = proc.stdout.readline().split()
        size = int(meta[2])
        data = proc.stdout.read(size)
        if len(data) != size or proc.stdout.read(1) != b"\n":
            raise RuntimeError("incomplete Git object")
        if meta[1] != b"blob":
            return
        seen.add(oid)
        try:
            check_path(name)
            mark = inspect(name, data)
            if current:
                check_links(name, data, entries)
                if mark:
                    fingerprints[name] = mark
                    if not args.report and reviewed.get(name) != mark:
                        raise ValueError("unreviewed location, binary asset or device fixture")
            elif mark:
                previous.setdefault(name, set()).add(mark)
        except ValueError as ex:
            problems.add((name, str(ex)))
    for name, oid in entries.items():
        scan(name, oid, True)
    if args.history:
        for name, oid in history():
            scan(name, oid, False)
        meta = git("log", "--all", "--format=%an %ae %cn %ce %B")
        if VIN.search(meta) or PRIVATE.search(meta) or LOCAL.search(meta) or DATA.search(meta):
            problems.add(("history", "check commit metadata"))
    proc.stdin.close()
    if proc.wait():
        raise RuntimeError("git cat-file failed")
    older = history_marks(fingerprints, previous)
    if args.report:
        print(json.dumps(older if args.history else fingerprints, indent=2, sort_keys=True))
    else:
        if args.history:
            approved = json.loads(git("show", ":"+HISTORY))
            for name, marks in older.items():
                if set(marks) - set(approved.get(name, [])):
                    problems.add((name, "unreviewed historical data or binary asset"))
        for name in reviewed.keys()-fingerprints.keys():
            problems.add((name, "obsolete location review"))
    for name, reason in sorted(problems):
        print(f"{name!r}  {reason}", file=sys.stderr)
    if problems:
        return 1
    if not args.report:
        print(f"PASS {len(entries)} tracked files, {len(seen)} unique blobs, "
              f"{len(fingerprints)} current and {sum(map(len, older.values()))} historical fingerprints")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
