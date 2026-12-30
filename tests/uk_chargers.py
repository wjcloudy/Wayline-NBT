"""Offline coverage of UK charger pins. No network or vehicle information."""
from collections import Counter
from math import cos, hypot, radians
from pathlib import Path
import os
import struct
import subprocess
import zlib


def load_sites(path):
    data = path.read_bytes()
    magic, date, n, checksum = struct.unpack_from("<8sIII", data)
    assert magic == b"WLPOI001" and zlib.crc32(data[20:]) == checksum
    assert n > 1
    offset = 20
    sites = []
    for _ in range(n):
        x, y, kw, flags, length = struct.unpack_from("<iiHBB", data, offset)
        assert -10_000_000 <= x <= 3_000_000 and 49_000_000 <= y <= 62_000_000
        assert flags < 8 and length > 0 and kw <= 1000
        sites.append((x, y, bool(flags & 1)))
        offset += 12 + length
    assert offset == len(data)
    return date, sites


def distance(a, b):
    dx = (a[0] - b[0]) * cos(radians((a[1] + b[1]) / 2e6))
    return hypot(dx, a[1] - b[1]) * .111195


pack = Path("build/pack")
date, sites = load_sites(Path(os.environ.get("WAYLINE_CHARGERS", pack / "uk.wlc")))
graph = Path(os.environ.get("WAYLINE_GRAPH", pack / "uk.wlg"))
with graph.open("rb") as f:
    assert f.read(8) == b"WLRNET01" and int.from_bytes(f.read(4), "little") == date
requests = [f"D {x} {y}" for x, y, _ in sites]
ccs = [p for p in sites if p[2]]
assert len(ccs) > 1
# Use actual map pins. Discard stops within 2 km to avoid testing a short
# hop between stalls on one forecourt. Never nudge a failed origin.
for end in ccs:
    _, start = min((d, p) for p in ccs if (d := distance(p, end)) >= 2000)
    requests.append(f"R {start[0]} {start[1]} {end[0]} {end[1]}")
report = subprocess.run(
    ["build/endpoint-probe", str(graph)], text=True,
    input="\n".join(requests) + "\n", stdout=subprocess.PIPE, check=True
).stdout.splitlines()
assert len(report) == len(requests)
offsets = [float(row.split()[1]) for row in report[:len(sites)]]
assert all(d == -1 or 0 <= d <= 120 for d in offsets)
near = sum(d >= 0 for d in offsets)
fast = sum(d >= 0 and p[2] for d, p in zip(offsets, sites))
routes = Counter(report[len(sites):])
print(f"Road within 120 m: {near}/{len(sites)} overall, {fast}/{len(ccs)} CCS")
print(f"Calculated {routes['route']}/{len(ccs)} CCS pairs. "
      f"No path {routes['no-path']}, origin too far {routes['start-distance']}, "
      f"destination too far {routes['end-distance']}.")
if date == 20261227:
    # Keep regressions visible. More connections still need a review of access.
    assert len(sites) == 8013 and len(ccs) == 992
    assert near >= 7962 and fast >= 987 and routes["route"] >= 852
print("PASS endpoint bounds and route structure. No claim of site access.")
