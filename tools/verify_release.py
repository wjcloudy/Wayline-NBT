"""Read back the local beta release, then refresh release/SHA256SUMS.txt."""
from hashlib import file_digest, sha256
from html.parser import HTMLParser
from io import BytesIO
import tarfile
from pathlib import Path, PurePosixPath
from posixpath import dirname, join, normpath
import re
from tempfile import NamedTemporaryFile
from urllib.parse import unquote, urlsplit
from zipfile import ZipFile

from stage_auto import VERSION as ANDROID, ROTARY, REPLAY, expected_builds, digest as sha_file
from package_auto import source_files, support_files

ROOT = Path("release")
NATIVE = next(line.split()[-1] for line in Path("Makefile").read_text().splitlines() if line.startswith("VER := "))
LIVE = f"Wayline-Auto-{ANDROID}-Live-i3.zip"
PARKED = f"Wayline-i3-{NATIVE}-Auto-{ANDROID}-Parked.zip"
UK_DIGEST = "89639c41120d62e0e0d8032ea7447d2df67fd09f45881ea8c6832623762a1de1"
KIT = f"Wayline-Auto-{ANDROID}.zip"
SOURCE = f"Wayline-Android-{ANDROID}-Auto-Source.zip"
DESKTOP = f"Wayline-{NATIVE}-Desktop-Source.zip"
SCREENS = f"Wayline-{NATIVE}-Screens.zip"
UK = "Wayline-UK-20261227-r2.zip"
PHONE = f"Wayline-{ANDROID}-Auto-debug"
PHONE_DRIVE = f"phone/Wayline-Auto-{ANDROID}.apk"
HTML = ROOT / f"Wayline-Auto-{ANDROID}.html"
NATIVE_KITS = {
    f"Wayline-EVO-{NATIVE}.zip": f"wayline-{NATIVE}.nbt",
}


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.refs = []

    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if key in ("href", "src") and value:
                self.refs.append(value)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def relative_links(archive, member, names):
    refs = []
    if member.endswith(".html") and "/assets/" not in member and "/tools/" not in member:
        parser = Links()
        parser.feed(archive.read(member).decode("utf-8"))
        refs = parser.refs
    elif member.endswith(".md"):
        refs = re.findall(r"\]\(([^)]*)\)", archive.read(member).decode("utf-8"))
    for ref in refs:
        parsed = urlsplit(ref)
        if parsed.scheme or not parsed.path:
            continue
        target = normpath(join(dirname(member), unquote(parsed.path)))
        require(target in names, f"{archive.filename} has a broken link from {member} to {target}")


STUDIO = ("i3-NOTICE.txt", "i3.wl3", "i3s.wl3", "cabin.wl3", "cabins.wl3", "english.wlvoice",
          "Tabler-LICENSE.txt", "Readings-NOTICE.txt", "Runtime-NOTICE.txt", "Lato.txt", "NBTFoundry-NOTICE.txt",
          "MPL-2.0.txt", "Map-NOTICE.txt", "Wayline-NOTICE.txt")


def native_assets_digest():
    """Recreate Manager's USTAR order and permissions from the installed resources."""
    base = Path("build/resources")
    names = sorted((*STUDIO, "wayline.bin", "ccs-uk.wlc", "ccs-us.wlc", "ccs-fr.wlc"))
    require(sorted(p.name for p in base.iterdir()) == names, "Unexpected native resources")
    for name in STUDIO:
        require(sha_file(base / name) == sha_file(Path("assets") / name), "Stale studio file " + name)
    icon = Path("release/icon.png").read_bytes()
    digest = sha256()
    class Sink:
        def write(self, block):
            digest.update(block)
            return len(block)
    # Stream all four model files instead of allocating an entire tar in memory.
    with tarfile.open(fileobj=Sink(), mode="w|", format=tarfile.USTAR_FORMAT) as tar:
        for path, data in (("nbt/icon.png", icon), ("nbt/name.txt", b"Wayline\n")):
            info = tarfile.TarInfo(path)
            info.mode, info.size = 0o644, len(data)
            tar.addfile(info, BytesIO(data))
        for name in names:
            path = base / name
            info = tarfile.TarInfo(name)
            info.size = path.stat().st_size
            info.mode = 0o755 if path.stat().st_mode & 0o100 else 0o644
            with path.open("rb") as resource:
                tar.addfile(info, resource)
    return digest.hexdigest().encode()


def verify_native_build():
    """Cross-check Manager's already verified manifests against this compilation."""
    makefile = Path("Makefile").read_text()
    binary = sha_file(Path("build/wayline.so"))
    assets = native_assets_digest()
    record = (ROOT / "results.txt").read_text(encoding="utf-8")
    require(sha_file(ROOT / (PHONE + ".apk")) in record, "Stale phone digest in test record")
    for file in NATIVE_KITS.values():
        sequence = re.search(r"^SEQ := (\d+)$", makefile, re.MULTILINE)[1]
        raw = (ROOT / file).read_bytes()
        require(raw.startswith(b"NBTMGR2\n"), file)
        length = int.from_bytes(raw[8:12], "big")
        require(0 < length <= len(raw) - 24, "Bad manifest length " + file)
        header = raw[24:24 + length].splitlines()
        fields = dict(line.split(b"=", 1) for line in header if b"=" in line)
        for k, v in {"app": "wayline", "version": NATIVE, "sequence": sequence,
                     "bridge": "1.26", "sha256": binary}.items():
            require(fields.get(k.encode()) == v.encode(), f"{file} does not match build {k}")
        require(fields.get(b"assets_sha256") == assets, file + " artwork mismatch")
        require(sha256(raw).hexdigest() in record, "Stale native digest in test record")
    print("PASS native module, UI assets, versions and test record fingerprints", flush=True)


def verify_kit(name):
    with ZipFile(name) as z:
        names = set(z.namelist())
        require(z.testzip() is None and len(names) == len(z.infolist()), f"Damaged or duplicate in {name}")
        for f in names:
            parts = PurePosixPath(f).parts
            require(f and not f.startswith("/") and ":" not in f and "\\" not in f
                    and not {"..", ".gradle", ".git", ".idea", "local.properties"}.intersection(parts)
                    and not f.lower().endswith((".keystore", ".key", ".jks", ".p12", ".pyc")),
                    f"Unexpected member {name}/{f}")
            relative_links(z, f, names)
        if name in NATIVE_KITS:
            module = NATIVE_KITS[name]
            require({f for f in names if f.endswith(".nbt")} == {module}, name)
            for f in (module, "wayline-public.pem", "INSTALL.txt"):
                require(z.read(f) == (ROOT / f).read_bytes(), f"{name}/{f}")
            for doc in ("AndroidAuto", "ParkedTest", "Receiver", "Hybrid"):
                guide = Path("docs") / (doc + ".md")
                require(z.read(guide.as_posix()) == guide.read_bytes(), f"{name}/{guide}")
            require(not any(n.startswith("previews/dhu/") for n in names), name)
            require(sha256(z.read(module)).hexdigest() in z.read("INSTALL.txt").decode(), name)
        if name == LIVE:
            only = {n for n in names if n.lower().endswith((".apk", ".aab", ".nbt", ".exe"))}
            require(only == {ROTARY}, "Live i3 kit must contain exactly the real Auto APK")
            require(z.read(ROTARY) == (ROOT / (PHONE + ".apk")).read_bytes(), "Live and regular APKs differ")
            guide = Path("tools/dhu/live.html").read_text(encoding="utf-8")
            require((ROOT / "Wayline-Auto-Live.html").read_text(encoding="utf-8") == guide, "Stale install guide")
            guide = guide.replace('href="dhu/', 'href="')
            guide = guide.replace('src="../previews/auto/media/', 'src="screens/')
            require(z.read("START.html").decode() == guide, "Live guide differs")
            for item in ("Start Wayline Auto Live.cmd", "tools/dhu/live_car.py", "tools/dhu/i3.ini"):
                require(z.read(item) == Path(item).read_bytes(), item)
        if name == KIT:
            for suffix in (".apk", ".aab"):
                f = PHONE + suffix
                require(z.read(f) == (ROOT / f).read_bytes(), name)
            require(z.read("START.html") == HTML.read_bytes(), name)
            for path, arc in support_files():
                require(z.read(arc) == path.read_bytes(), f"{name}/{arc}")
        if name == PARKED:
            full = f"wayline-{NATIVE}.nbt"
            install = {p for p in names if p.lower().endswith((".apk", ".aab", ".nbt", ".exe", ".pem"))}
            from archives import payload
            require(install == {PHONE_DRIVE, full, "wayline-public.pem"}, "Wrong installers in parked kit")
            inputs = [(ROOT / "PARKED.html", "START.html"), (ROOT / "START.html", "NBT.html"),
                      (ROOT / (PHONE + ".apk"), PHONE_DRIVE), (ROOT / full, full),
                      (ROOT / "wayline-public.pem", "wayline-public.pem"),
                      (ROOT / "INSTALL.txt", "INSTALL.txt"), (ROOT / "results.txt", "results.txt"),
                      (Path("docs/Drive.md"), "docs/Drive.md"), (Path("docs/Maps.md"), "docs/Maps.md"),
                      (Path("docs/Efficiency.md"), "docs/Efficiency.md"),
                      (Path("docs/Settings.md"), "docs/Settings.md"),
                      (Path("docs/screens/settings.png"), "docs/screens/settings.png"),
                      (Path("android-auto/NETWORKS.md"), "android-auto/NETWORKS.md")]
            for file in ("NOTICE.md", "LICENSE.md", "release/ICON-LICENSE.md", "release/icon.png", "release/icon.svg"):
                inputs.append((Path(file), file))
            for file in ("Wayline-NOTICE.txt", "Map-NOTICE.txt", "Height-NOTICE.txt", "Readings-NOTICE.txt", "i3-NOTICE.txt",
                         "NBTFoundry-NOTICE.txt", "Tabler-LICENSE.txt", "Runtime-NOTICE.txt", "Lato.txt", "MPL-2.0.txt"):
                inputs.append((Path("assets") / file, "licences/" + file))
            inputs.append((Path("android-auto/app/src/main/assets/credits/checker-mit.txt"),
                           "licences/Android-Checker-MIT.txt"))
            inputs.append((Path("android-auto/app/src/main/assets/credits/apache-2.0.txt"),
                           "licences/Android-Apache-2.0.txt"))
            for source, member in inputs:
                require(z.read(member) == payload(source, member), f"Stale parked kit file {member}")
            for member in (PHONE_DRIVE, full):
                require(sha256(z.read(member)).hexdigest() in z.read("INSTALL.txt").decode(), member)
        if name in (KIT, LIVE, PARKED):
            lines = z.read("SHA256SUMS.txt").decode().splitlines()
            require(len(lines) == len(names) - 1, name)
            require({line.split("  ", 1)[1] for line in lines} == names - {"SHA256SUMS.txt"}, name)
            for line in lines:
                digest, f = line.split("  ", 1)
                require(sha256(z.read(f)).hexdigest() == digest, f"{name}/{f}")
        if name == SOURCE:
            expected = {"Wayline-Auto/" + arc: path for path, arc in source_files()}
            require(names == set(expected), f"Check Android files, including {sorted(names ^ set(expected))[:6]}")
            for f in Path("android-auto/app/src").rglob("*"):
                if f.is_file():
                    member = "Wayline-Auto/" + f.relative_to("android-auto").as_posix()
                    require(member in names, "Missing Android source " + member)
            require(z.getinfo("Wayline-Auto/gradlew").external_attr >> 16 & 0o100, name)
            for f, data in expected.items():
                require(data.read_bytes() == z.read(f), f"Source mismatch {f}")
        if name == DESKTOP:
            for path in [Path("Makefile"), Path("build/resources/wayline.bin"), Path("build/wayline"),
                         *(Path(p) / f for p in ("assets", "build/resources") for f in STUDIO),
                         *(Path("build/resources") / f"ccs-{code}.wlc" for code in ("uk", "us", "fr")),
                         *Path("tools/studio").glob("*.py"), *Path("tools/studio").glob("*.cjs"),
                         Path("assets/i3-markers.zip"), Path("assets/i3s-markers.zip"),
                         Path("tools/studio/README.md"),
                         *Path("src").rglob("*")]:
                if path.is_file():
                    require(z.read("Wayline-i3/" + path.as_posix()) == path.read_bytes(), "Stale " + str(path))
            require(z.getinfo("Wayline-i3/build/wayline").external_attr >> 16 & 0o100, name)
        if name == SCREENS:
            require(sum(f.endswith(".png") and "/" not in f for f in names) == 62, name)
        if name == UK:
            require(names == {"uk.wlv", "uk.wlc", "gb.wlx", "uk.wlh"}, name)
            with z.open("uk.wlh") as heights:
                require(b"Copernicus WorldDEM" in heights.read(1048), "Missing height notice")
        print(f"PASS {name} ({len(names)} entries)", flush=True)


def main():
    verify_native_build()
    for dest, source in expected_builds().items():
        require(sha_file(dest) == sha_file(source), f"Not this Gradle build: {dest}")
    kits = [*NATIVE_KITS, KIT, LIVE, PARKED, SOURCE, DESKTOP, SCREENS, UK]
    for name in kits:
        verify_kit(name)
    files = [Path(p) for p in kits] + [ROOT / m for m in NATIVE_KITS.values()] + [
        ROOT / (PHONE + ".apk"), ROOT / (PHONE + ".aab"), ROOT / "wayline-public.pem", HTML,
        ROOT / "dhu" / ROTARY, ROOT / "dhu" / REPLAY, ROOT / "Wayline-Auto-Live.html"]
    current = {}
    for f in files:
        with f.open("rb") as payload:
            current[f.as_posix()] = file_digest(payload, "sha256").hexdigest()
    sums = ROOT / "SHA256SUMS.txt"
    require(current[UK] == UK_DIGEST, "Unexpected UK pack")
    with NamedTemporaryFile(dir=ROOT, suffix=".txt", delete=False) as out:
        out.write("".join(f"{v}  {k}\n" for k, v in current.items()).encode("utf-8"))
        path = Path(out.name)
    path.replace(sums)
    print(f"PASS local links and digests, {len(files)} current artifacts")


if __name__ == "__main__":
    main()
