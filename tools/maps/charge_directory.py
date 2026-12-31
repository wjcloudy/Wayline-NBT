"""Compile Wayline's per-country CCS directories or refresh their open sources."""
from argparse import ArgumentParser
import datetime as dt
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import tempfile
import time
import unicodedata
import urllib.parse
import urllib.request
import zlib

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "android-auto/app/src/main/assets"
META = "charger-editions.json"
OSM = "https://overpass-api.de/api/interpreter"
IRVE = "https://proxy.transport.data.gouv.fr/resource/consolidation-transport-irve-statique"
COUNTRIES = {
    "UK": ("ccs.jsonl", (-10, 49, 3, 62), 500),
    "US": ("us.jsonl", (-180, 18, -65, 73), 3000),
    "FR": ("fr.jsonl", (-6, 40, 11, 52), 8000),
}


def download(url, path, limit):
    # Use the small country queries only for explicit maintainer refreshes.
    request = urllib.request.Request(url, headers={"User-Agent": "Wayline-NBT/0.5 (+https://github.com/wjcloudy/Wayline-NBT)"})
    for attempt in range(3):
        try:
            with urllib.request.urlopen(request, timeout=210) as response, path.open("wb") as destination:
                if not response.geturl().startswith("https://"):
                    raise ValueError("insecure redirect")
                while data := response.read(262144):
                    if destination.tell()+len(data) > limit:
                        raise ValueError(f"oversized {path.name}")
                    destination.write(data)
                if int(response.headers.get("Content-Length", destination.tell())) != destination.tell():
                    raise OSError("Incomplete transfer")
            return
        except OSError:
            if attempt == 2:
                raise
            time.sleep(30*(attempt+1))


def fetch(folder):
    for area, key, name in [("GB", "type2_combo", "uk.json"), ("US", "type1_combo", "us.json")]:
        query = ('[out:json][timeout:165];area["ISO3166-1"="'+area+'"]["admin_level"="2"]->.country;'
                 'nwr["amenity"="charging_station"]["socket:'+key+'"](area.country);out tags center;')
        download(OSM+"?"+urllib.parse.urlencode({"data":query}), folder / name, 48 << 20)
    download(IRVE, folder / "FR.csv", 384 << 20)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def refresh(folder, output, retrieved):
    from phone_chargers import osm_sites, irve
    uk = osm_sites(folder/"uk.json")
    us = osm_sites(folder/"us.json", "socket:type1_combo")
    fr, ports = irve(folder/"FR.csv")
    if not ports:
        raise ValueError("Incomplete IRVE connector index")
    output.mkdir(parents=True, exist_ok=True)
    with (output/"irve-ports.json").open("w", encoding="utf-8", newline="\n") as f:
        json.dump(ports, f, ensure_ascii=False, sort_keys=True, separators=(",",":"))
        f.write("\n")
    records = {}
    for code, rows in (("UK",uk), ("US",us), ("FR",fr)):
        path = output/COUNTRIES[code][0]
        # Keep source ordering deterministic within each edition.
        rows.sort(key=lambda r:(r[0],r[1],r[2],r[4]))
        with path.open("w", encoding="utf-8", newline="\n") as f:
            for row in rows:
                json.dump(row, f, ensure_ascii=False, separators=(",",":"), allow_nan=False)
                f.write("\n")
        if code == "FR":
            date = retrieved
        else:
            info = json.loads((folder/(code.lower()+".json")).read_bytes())
            date = dt.date.fromisoformat(info["osm3s"]["timestamp_osm_base"][:10])
        if date > retrieved or (retrieved-date).days > 31:
            raise ValueError("Unexpected data date")
        records[code] = dict(date=date.isoformat(), entries=len(rows), sha256=digest(path),
                             source="IRVE · Licence Ouverte 2.0" if code=="FR" else "OpenStreetMap · ODbL 1.0")
    records["FR"]["ports"] = digest(output/"irve-ports.json")
    (output/META).write_bytes((json.dumps(records, indent=2, ensure_ascii=False)+"\n").encode())


def native_label(row):
    name, brand = row[2].strip(), row[4].strip()
    if brand and brand.casefold() not in name.casefold():
        name = brand+" / "+name
    raw = unicodedata.normalize("NFKD",name).encode("ascii","ignore")
    # The native glyph atlas accepts printable ASCII. Never export arbitrary
    # source fields such as phone numbers, access notes or contact details.
    return re.sub(rb"[^ -~]",b" ",raw).strip()[:44] or b"CCS"


def make_poi(code, rows, day):
    west, south, east, north = COUNTRIES[code][1]
    body = bytearray()
    count = 0
    for row in rows:
        if (not isinstance(row,list) or len(row) not in (7,8) or
                not west<=row[0]<=east or not south<=row[1]<=north or
                not all(isinstance(v,str) and len(v)<=180 and not re.search(r"[\x00-\x1f<>]", v) for v in row[2:5]) or
                not isinstance(row[5],int) or not 0<=row[5]<=1000 or not isinstance(row[6],list) or
                (len(row)>7 and row[7]!="checkAccess")):
            raise ValueError(f"Unexpected {code} station format")
        if len(row)>7:
            continue
        name=native_label(row)
        match = re.fullmatch(r"(\d+(?:\.\d+)?)\s*kw",row[3].strip(),re.I)
        power = round(float(match[1])) if match else 0
        if power>1000:
            power=0
        body.extend(struct.pack("<iiHBB",round(row[0]*1e6),round(row[1]*1e6),power,1,len(name)))
        body.extend(name)
        count+=1
    if not 0<count<=60000:
        raise ValueError(f"No usable stations or oversized directory for {code}")
    tag=b"WLPOI001" if code=="UK" else f"WL{code}C002".encode()
    return struct.pack("<8sIII",tag,int(day.strftime("%Y%m%d")),count,zlib.crc32(body))+body


def compile_all(folder, destination):
    meta=json.loads((folder/META).read_bytes())
    result={}
    for code,(filename,_,minimum) in COUNTRIES.items():
        path=folder/filename
        info=meta[code]
        date=dt.date.fromisoformat(info["date"])
        if digest(path)!=info["sha256"] or not 2020<=date.year<=2100:
            raise ValueError(f"Review {filename} and its edition")
        rows=[json.loads(line) for line in path.read_bytes().splitlines()]
        if len(rows)!=info["entries"] or len(rows)<minimum:
            raise ValueError(f"Incomplete directory for {code}")
        data=make_poi(code,rows,date)
        total=struct.unpack_from("<I",data,12)[0]
        if total<minimum:
            raise ValueError(f"Too few public CCS sites in {code}")
        print(code,date,len(rows),"phone records,",total,"native records,",len(data),"bytes")
        result[f"ccs-{code.lower()}.wlc"]=data
    if digest(folder/"irve-ports.json")!=meta["FR"]["ports"]:
        raise ValueError("Inconsistent IRVE IDs")
    destination.mkdir(parents=True,exist_ok=True)
    for name,data in result.items():
        (destination/name).write_bytes(data)


def main():
    p=ArgumentParser(description=__doc__)
    p.add_argument("--assets",type=Path,default=ASSETS)
    p.add_argument("--output",type=Path,required=True)
    source=p.add_mutually_exclusive_group()
    source.add_argument("--refresh",action="store_true",help="fetch open sources into a temporary directory")
    source.add_argument("--from-files",type=Path,help="read uk.json, us.json and FR.csv from a local folder")
    p.add_argument("--retrieved",type=dt.date.fromisoformat)
    a=p.parse_args()
    if not (a.refresh or a.from_files):
        compile_all(a.assets,a.output)
        return
    with tempfile.TemporaryDirectory() as scratch:
        folder=Path(scratch)
        if a.refresh:
            fetch(folder)
        phone=a.output/"phone"
        refresh(a.from_files or folder,phone,a.retrieved or dt.datetime.now(dt.timezone.utc).date())
        compile_all(phone,a.output/"iDrive")
        shutil.copyfile(ROOT/"assets/Map-NOTICE.txt",a.output/"Map-NOTICE.txt")
        (a.output/"INSTALL.txt").write_text(
            "In NBT Manager open Wayline, then Files. Upload the ccs-*.wlc for your country. "
            "Keep the exact filename. Reopen Wayline and select Chargers. No road maps change.\n"
            "The phone folder is source data for the next APK build. Do not upload these files to the car.\n"
            "Public station records can be incomplete. Check access, compatibility and status before relying on a stop.\n",
            encoding="utf-8")


if __name__=="__main__":
    main()
