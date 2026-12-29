"""Manually refresh five road-limit examples on Wayline's public Oxford fixture.
These small OSM-derived records are replay-only, never a source of live limits.
Run once when updating the sample. Runtime and tests do not invoke this tool.
"""
from datetime import date
from pathlib import Path
import bisect
import hashlib
import json
import math
import time
import urllib.parse
import urllib.request

root = Path(__file__).resolve().parents[2]
fixture = root / "tests/data/london-oxford.json"
raw = fixture.read_bytes().replace(b"\r\n", b"\n")
route = json.loads(raw)["routes"][0]
coords = route["geometry"]["coordinates"]
if hashlib.sha256(raw).hexdigest() != "afd7a6f4cc0bacadb80cf8f8b0f8a37166e59019e9b7c9a130ac934c2f021296":
    raise ValueError("Expected the public London to Oxford example only")


def encode(points):
    def delta(v):
        n = (v << 1) ^ (v >> 31)
        result = ""
        while n >= 32:
            result += chr(95+(n & 31))
            n >>= 5
        return result+chr(63+n)

    x = y = 0
    out = ""
    for lon,lat in points:
        xx, yy = round(lon*1e6), round(lat*1e6)
        out += delta(yy-y)+delta(xx-x)
        x,y = xx,yy
    return out

def extract(start, end):
    first = max(0, bisect.bisect_right(at, start)-1)
    last = min(len(at)-1, bisect.bisect_left(at, end))
    points = coords[first:last+1]
    assert 2 <= len(points) <= 201
    attributes = ["edge.speed_limit", "edge.begin_shape_index", "edge.end_shape_index",
                  "edge.use", "shape", "admin.country_code", "node.admin_index", "edge.conditional_speed_limits"]
    data = dict(encoded_polyline=encode(points), costing="auto", shape_match="map_snap", units="kilometers",
                filters={"action":"include", "attributes":attributes})
    url = "https://valhalla1.openstreetmap.de/trace_attributes?" + urllib.parse.urlencode(
        {"json":json.dumps(data,separators=(",",":"))})
    req = urllib.request.Request(url,headers={"User-Agent":"WaylineEV/1.0 (dev.wayline Android personal route planner)",
                                              "X-Client-Id":"dev.wayline"})
    with urllib.request.urlopen(req, timeout=25) as response:
        reply = json.loads(response.read(1024*1024))
    assert reply["units"] == "kilometers" and len(reply["admins"]) == 1 and reply["admins"][0]["country_code"] == "GB"
    edges = []
    for e in reply["edges"]:
        if e.get("end_node",{}).get("admin_index") != 0:
            continue
        v = e.get("speed_limit")
        if not isinstance(v,int) or e["use"] not in ("road","ramp") or e.get("conditional_speed_limits"):
            v = 0
        edges.append([e["begin_shape_index"],e["end_shape_index"],v])
    print(start,end,len(points),"points",len(edges),"edges",sorted({e[-1] for e in edges}))
    return {"first": first, "last": last, "shape":reply["shape"],"edges":edges}


if __name__ == "__main__":
    at = [0.]
    for (x,y),(a,b) in zip(coords,coords[1:]):
        at.append(at[-1]+math.hypot((a-x)*math.cos(math.radians((y+b)*.5)),b-y))
    at = [v*route["distance"]/at[-1] for v in at]
    result = {"source":"© OpenStreetMap contributors, ODbL 1.0, via Valhalla (FOSSGIS)",
              "date":date.today().isoformat(), "fixture":hashlib.sha256(raw).hexdigest(),"sections":[]}
    for start,end in ((0,2310),(31400,36750),(64500,68600),(74000,78400),(82900,87288)):
        if result["sections"]:
            time.sleep(4)
        result["sections"].append(extract(start,end))
    (root/"tools/dhu/oxford-limits.json").write_text(json.dumps(result,separators=(",",":"))+"\n",encoding="utf-8")
