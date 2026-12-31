"""Rebuild the phone's open-data CCS indexes. See android-auto/NETWORKS.md."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
import csv
import json
import math
import re

ASSETS = Path(__file__).resolve().parents[2] / "android-auto/app/src/main/assets"


def overpass(path):
    page = json.loads(path.read_bytes())
    if page.get("remark") or not page.get("elements") or not page["osm3s"]["timestamp_osm_base"]:
        raise ValueError(f"Incomplete Overpass export {path.name}")
    print(path.name, page["osm3s"]["timestamp_osm_base"])
    return page["elements"]


def clean(s):
    return " ".join("".join(c if c.isprintable() else " " for c in s).split()).replace("<", "").replace(">", "")[:180]


def distance(a, b):
    dx = (a[0]-b[0])*math.cos(math.radians(b[1]))
    return math.hypot(dx, a[1]-b[1])*111320


def osm_sites(path, socket="socket:type2_combo"):
    out = []
    ionity = []
    for feature in overpass(path):
        point = feature.get("center", feature)
        tags = feature["tags"]
        count = tags.get(socket, "")
        if tags.get("access", "") not in ("", "yes", "permissive", "public"):
            continue
        if (not re.fullmatch(r"([1-9][0-9]{0,2}|yes)", count) or
                tags.get("motorcar") == "no" or tags.get("access:conditional") or
                tags.get("disused") == "yes" or tags.get("construction") == "yes"):
            continue
        if not all(k in point for k in ("lon", "lat")):
            continue
        if any(re.search("tesla|supercharger", tags.get(k, ""), re.I)
               for k in ("operator", "name", "brand", "network")):
            continue
        network = ("brand", "operator", "network")
        name = next((tags[k] for k in ("name", "ref_name", "addr:city", *network) if tags.get(k)), "CCS station")
        brand = next((tags[k] for k in network if tags.get(k)), "")
        row = [round(point["lon"], 6), round(point["lat"], 6), clean(name),
               clean(tags.get(socket+":output", "")), clean(brand),
               int(count) if count.isdigit() else 0, []]
        if "ionity" in (name+" "+brand).lower():
            row[4] = "IONITY"
            # Some OSM features describe a bank, others a single stall.
            # Preserve the largest explicit count without adding overlapping records.
            other = next((r for r in ionity if distance(row, r) < 60), None)
            if other:
                if row[5] > other[5]:
                    other[:] = row
                continue
            ionity.append(row)
        out.append(row)
    return out


def restricted_record(r):
    codes = {"IONITY": ("838436145", "FRIOY"), "Electra": ("891624884", "FRELC")}
    if r["nom_operateur"] not in codes:
        return False
    siren, code = codes[r["nom_operateur"]]
    return (r["condition_acces"] == "Accès réservé"
            and r.get("datagouv_organization_or_owner") == "QualiCharge"
            and r.get("siren_amenageur") == siren
            and r["id_station_itinerance"].startswith(code+"P")
            and r["id_pdc_itinerance"].startswith(code+"E")
            and r.get("horaires") == "24/7" and r.get("reservation") == "false"
            and r.get("paiement_acte") == "true" and not r.get("observations", "").strip())


def irve(path):
    sites, ports = {}, defaultdict(list)
    seen, check = set(), set()
    with path.open(encoding="utf-8-sig", newline="") as src:
        for r in csv.DictReader(src):
            if r["prise_type_combo_ccs"] != "true" or r["station_deux_roues"] == "true":
                continue
            if "clientèle" in r["implantation_station"]:
                continue
            try:
                x, y = float(r["consolidated_longitude"]), float(r["consolidated_latitude"])
                kw = float(r["puissance_nominale"])
            except ValueError:
                continue
            if not (-6 < x < 10 and 41 < y < 51.3 and 0 < kw <= 1000):
                continue
            pid = r["id_pdc_itinerance"].upper().replace("*", "").strip()
            sid = r["id_station_itinerance"]
            public = r["condition_acces"] == "Accès libre"
            if r["nom_operateur"] in ("Tesla", "TESLA France SARL"):
                if public and re.fullmatch("FRTSLE[A-Z0-9]+", pid) and re.fullmatch("FRTSLP[0-9]+", sid):
                    ports[sid].append([pid, x, y])
                continue
            brand = r["nom_enseigne"] or r["nom_operateur"]
            if "tesla" in (brand+r["nom_operateur"]+r["nom_station"]).lower():
                continue
            if not public and not restricted_record(r):
                continue
            if not pid.startswith("FR") or pid in seen or pid.startswith("FRIONE"):
                continue
            if brand.lower().startswith("ionity"):
                brand = "IONITY"
            if not public:
                brand = r["nom_operateur"]
            key = (sid, brand) if sid.startswith("FR") else (brand, r["nom_station"], round(x, 3), round(y, 3))
            if not public:
                check.add(key)
            name = r["nom_station"] or brand
            if brand == "IONITY":
                name = re.sub(r"^IONITY GmbH (?=IONITY )", "", name)
            seen.add(pid)
            row = sites.setdefault(key, [x, y, clean(name), 0, clean(brand), 0, []])
            row[3] = max(row[3], kw)
            row[5] += 1
            row[6].append(pid)
    for key, row in sites.items():
        row[3] = f"{row[3]:g} kW"
        # A pooled record on opposite carriageways cannot identify free stalls.
        if row[2] == "IONITY Pech Montat Ouest" and row[5] == 14:
            row[5:7] = [0, []]
            check.add(key)
        if key in check:
            row.append("checkAccess")
    return list(sites.values()), ports


def inside(x, y, ring):
    hit = False
    a, b = ring[-1]
    for c, d in ring:
        if (b > y) != (d > y) and x < a + (c-a)*(y-b)/(d-b):
            hit = not hit
        a, b = c, d
    return hit


def services(paths, rows):
    tiles = defaultdict(list)
    out = {}
    for path in paths:
        for way in overpass(path):
            if way.get("tags", {}).get("highway") != "services":
                continue
            ring = [(p["lon"], p["lat"]) for p in way["geometry"]]
            if len(ring) < 4 or ring[0] != ring[-1]:
                continue
            xs, ys = zip(*ring)
            for i in range(int(min(xs)*100)-1, int(max(xs)*100)+2):
                for k in range(int(min(ys)*100)-1, int(max(ys)*100)+2):
                    tiles[i, k].append((ring, clean(way["tags"].get("name") or "Service area")))
    for x, y, *_ in rows:
        for ring, name in tiles[int(x*100), int(y*100)]:
            if inside(x, y, ring):
                out[f"{x:.6f},{y:.6f}"] = name
                break
    return out


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("ccs", type=Path, help="Overpass UK charging_station export with centres")
    parser.add_argument("irve", type=Path, help="France IRVE consolidated CSV")
    parser.add_argument("areas", nargs="+", type=Path, help="Overpass service areas with geometry")
    parser.add_argument("--output", type=Path, default=ASSETS)
    args = parser.parse_args()
    uk = osm_sites(args.ccs)
    france, ports = irve(args.irve)
    border = [r for r in france if r[4].lower() in ("electra", "ionity")]
    uk = [r for r in uk if r[4].lower() not in ("electra", "ionity")
          or not any(distance(r, other) < 75 for other in border)]
    areas = services(args.areas, uk + france)
    if not all((uk, france, areas, ports)):
        raise ValueError("Incomplete input. Existing assets left in place.")
    args.output.mkdir(parents=True, exist_ok=True)
    for name, data in [("ccs.jsonl", uk), ("fr.jsonl", france),
                       ("services.json", areas), ("irve-ports.json", ports)]:
        if name.endswith("jsonl"):
            text = "\n".join(json.dumps(r, ensure_ascii=False, separators=(",", ":")) for r in data)
        else:
            text = json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":"))
        (args.output/name).write_bytes((text+"\n").encode())
        print(name, len(data))


if __name__ == "__main__":
    main()
