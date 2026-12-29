"""Build the private Android Auto parked-test kit from the already signed APK."""
from hashlib import sha256
from html.parser import HTMLParser
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlsplit
from zipfile import ZipFile, ZIP_STORED

from archives import bundle
from stage_auto import ROTARY as NAME, VERSION

RELEASE = Path("release")
ROOT = RELEASE / "dhu"
KIT = Path(f"Wayline-Auto-{VERSION}-Live-i3.zip")
APK = ROOT / NAME
GUIDE = RELEASE / "Wayline-Auto-Live.html"


def digest(path):
    h = sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.external_files = set()
        self.anchors = set()
        self.ids = set()

    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if key == "id":
                self.ids.add(value)
            if key not in ("href", "src") or not value:
                continue
            if value.startswith("#"):
                self.anchors.add(value[1:])
            elif not urlsplit(value).scheme:
                self.external_files.add(value)
            elif not value.startswith("https://"):
                raise ValueError(value)


def build():
    checks = {p: h for h,p in (row.split("  ",1) for row in (ROOT/"SHA256SUMS.txt").read_text().splitlines())}
    if checks[NAME] != digest(APK):
        raise ValueError("The phone APK differs from the verified build")
    with ZipFile(APK) as app:
        if app.testzip() is not None:
            raise ValueError("Phone APK failed its CRC check")
        for file in ("gb.wlx", "uk.wlv", "uk.wlc"):
            if app.getinfo("assets/offline/" + file).compress_type != ZIP_STORED:
                raise ValueError("Map must support direct asset access")
    html = Path("tools/dhu/live.html").read_text(encoding="utf-8")
    links = Links()
    links.feed(html)
    if not links.anchors <= links.ids or any(not (GUIDE.parent / f).is_file() for f in links.external_files):
        raise ValueError("Broken local link in the Android Auto instructions")
    GUIDE.write_text(html, encoding="utf-8")
    with TemporaryDirectory(dir="build") as folder:
        work = Path(folder)
        guide = work / "START.html"
        guide.write_text(html.replace('href="dhu/', 'href="').replace('src="../previews/dhu/', 'src="screens/').replace('src="../previews/auto/media/', 'src="screens/'),
                         encoding="utf-8")
        items = [(guide, "START.html"), (APK, NAME), (Path("android-auto/app/src/main/assets/offline/credits.txt"),"Map credits.txt"),
                 (Path("previews/dhu/aa-hubhigh.png"),"screens/aa-hubhigh.png"),
                 (Path("previews/auto/media/navigation-1440.png"),"screens/navigation-1440.png")]
        items.extend((Path(p),p) for p in ("Start Wayline Auto Live.cmd","tools/dhu/live_car.py","tools/dhu/i3.ini"))
        sums = work / "SHA256SUMS.txt"
        sums.write_text("".join(digest(src)+"  "+name+"\n" for src,name in items),encoding="utf-8")
        items.append((sums,"SHA256SUMS.txt"))
        bundle(KIT,items)
    with ZipFile(KIT) as archive:
        names=set(archive.namelist())
        assert {name for name in names if name.lower().endswith((".apk",".nbt",".exe",".aab"))} == {NAME}
        links=Links()
        links.feed(archive.read("START.html").decode())
        assert links.anchors <= links.ids and links.external_files <= names
        lines = archive.read("SHA256SUMS.txt").decode().splitlines()
        assert {s.split("  ",1)[1] for s in lines} == names - {"SHA256SUMS.txt"}
        for line in lines:
            h,name=line.split("  ",1)
            if sha256(archive.read(name)).hexdigest()!=h:
                raise ValueError("Failed verification of "+name)
        for f in ("START.html","screens/aa-hubhigh.png","screens/navigation-1440.png"):
            archive.extract(f,"build/aa/live-kit")
    hash_file=RELEASE/"Wayline-Auto-Live-SHA256.txt"
    hash_file.write_text("".join(digest(x)+"  "+x.as_posix()+"\n" for x in (KIT,APK,GUIDE)),encoding="utf-8")
    print("PASS regular APK only, map files, local links and all checksums",flush=True)
    print(digest(KIT),KIT.stat().st_size,flush=True)


if __name__ == "__main__":
    build()
