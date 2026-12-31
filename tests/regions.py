"""Keep phone and native map coordinates, handedness and bundled editions identical."""
from pathlib import Path
import re

pattern = r'"([A-Z]{2})","([^"]+)",(-?\d+),(-?\d+),(-?\d+),(-?\d+),(true|false)'
native = re.findall(pattern, Path("src/regions.hpp").read_text())
android = Path("android-auto/app/src/main")
phone = re.findall(pattern, (android / "java/dev/wayline/MapRegion.java").read_text())
assert native == phone and len(native) >= 5
profiles = {row[0]: row[1:] for row in native}
assert len(profiles) == len(native) and native[0][0] == "UK"
for area, (_, west, north, east, south, _) in profiles.items():
    assert -180 <= int(west) < int(east) <= 180 and -90 <= int(south) < int(north) <= 90, area
assert {code for code, profile in profiles.items() if profile[-1] == "true"} == {"UK","IE","CY","MT"}
source = Path("maps/catalogue-v2.txt").read_bytes()
pinned = (android / "res/raw/map_catalogue.txt").read_bytes()
assert source.splitlines()[0].split()[2] >= pinned.splitlines()[0].split()[2]
for content in (pinned, source, Path("maps/catalogue.txt").read_bytes()):
    lines = content.decode("ascii").splitlines()
    v2 = lines[0].startswith("WAYLINE-MAPS 2 ")
    assert (v2 or lines[0].startswith("WAYLINE-MAPS 1 ")) and lines[-1].startswith("SIG ")
    assert len({line.split()[0] for line in lines[1:-1]}) == len(lines)-2
    for row in lines[1:-1]:
        code, date, revision, zid, zb, zh, rid, rb, rh, stations, postal, tiles, height = row.split() + ([] if v2 else ["0"])
        assert code in profiles and (code == "UK" or int(postal) == 0)
        assert int(rb) <= 1024*1024*1024 and int(zb) <= 512*1024*1024
        assert int(height) <= 256*1024*1024
        assert sum(map(int, (stations,postal,tiles,rb,height))) <= 1536*1024*1024
print("PASS", len(native), "shared regions, circulation, catalogue and update limits")
