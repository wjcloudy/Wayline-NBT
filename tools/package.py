"""Build checked Wayline private developer kits. Run in the NBT checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
from archives import bundle, payload, reference_files

args = argparse.ArgumentParser(description=__doc__)
args.add_argument("--parked", action="store_true", help="Also bundle the verified full NBT and live phone apps together")
options = args.parse_args()
version = next(line.split()[-1] for line in Path("Makefile").read_text().splitlines()
               if line.startswith("VER := "))
release = Path("release")
key = release / "wayline-public.pem"
instructions = release / "INSTALL.txt"
record = release / "results.txt"
guide = release / "START.html"
packages = {
    "-Core": release / f"wayline-{version}-core.nbt",
    "": release / f"wayline-{version}.nbt",
}
notes = instructions.read_text(encoding="utf-8")
der = subprocess.check_output(["openssl", "pkey", "-pubin", "-in", str(key), "-outform", "DER"])
for data in [der] + [p.read_bytes() for p in packages.values()]:
    if hashlib.sha256(data).hexdigest() not in notes:
        raise ValueError("Refresh INSTALL.txt for the signed pair and public key")
subprocess.run(["make", "verify"], check=True, stdout=subprocess.DEVNULL)


def local(paths):
    return [(p, p.as_posix()) for p in paths]


tool = Path.home() / ".cache/wayline/nbt-toolchain-1.6.0/share/licenses"
licences = [(p, "licences/toolchain/" + p.relative_to(tool).as_posix())
            for p in sorted(tool.rglob("*")) if p.is_file()]
if not licences:
    raise RuntimeError("Missing toolchain licences")
assets = [Path("assets") / s for s in ("Lato.txt", "MPL-2.0.txt", "NBTFoundry-NOTICE.txt")]
guides, references, headers, projection, auto = reference_files()
common = (local([record] + guides + auto + references + headers) + projection
          + [(p, "licences/" + p.name) for p in assets] + licences)
for label, package in packages.items():
    bundle(f"Wayline-EVO-{version}{label}.zip",
           [(p, p.name) for p in (guide, instructions, package, key)] + common)

if options.parked:
    from stage_auto import ROTARY, VERSION as phone_version, expected_builds, digest
    apk = release / "dhu" / ROTARY
    if digest(apk) != digest(expected_builds()[apk]):
        raise ValueError("Stage the current live APK before building the parked kit")
    entries = [(release / "PARKED.html", "START.html"), (guide, "NBT.html"),
               (instructions, instructions.name), (packages[""], packages[""].name),
               (key, key.name), (apk, apk.name), (Path("android-auto/NETWORKS.md"), "NETWORKS.md"),
               (Path("android-auto/app/src/main/assets/offline/credits.txt"), "licences/Android-map-credits.txt")]
    entries += local([Path("previews/lanes.png"), Path("previews/lanes-i3.png")]) + common
    with TemporaryDirectory(dir="build") as folder:
        sums = Path(folder) / "SHA256SUMS.txt"
        sums.write_text("".join(f"{hashlib.sha256(payload(p, arc)).hexdigest()}  {arc}\n"
                                for p, arc in entries), encoding="utf-8")
        bundle(f"Wayline-i3-{version}-Auto-{phone_version}-Parked.zip", entries + [(sums, sums.name)])

# The gallery's JSON also defines the screen allowlist. Include alternate markers.
index = Path("previews/index.html")
html = index.read_text(encoding="utf-8")
groups, _ = json.JSONDecoder().raw_decode(html.split("const groups=", 1)[1].lstrip())
labels = [entry[0] for _, entries in groups for entry in entries]
variants = html.split("const variants=", 1)[1].split(";", 1)[0]
alternate = re.findall(r":\s*'([a-z0-9-]+)'", variants)
if len(alternate) != 3 or not all(re.fullmatch("[a-z0-9-]+", n) for n in labels):
    raise ValueError("Check gallery image paths")
screens = [index] + [index.with_name(n + ".png") for n in labels + alternate]
bundle(f"Wayline-{version}-Screens.zip", [(p, p.name) for p in screens]
       + [(p, p.relative_to(index.parent).as_posix()) for p in auto]
       + local([Path("docs/Maps.md")]) + [(p, "licences/" + p.name) for p in assets])

files = [Path(s) for s in (
    "Makefile", ".gitattributes", ".gitignore", "README.md", "Launch Wayline.cmd", "run.sh",
    "build/wayline", "build/resources/wayline.bin", "build/m40.wlmap", "build/icon.png",
    "release/core.args", "release/package.args", "assets/example.js", "assets/i3.png",
    "assets/base.png", "assets/studio.png", "assets/road.png", "assets/symbols.png",
    "assets/i3-front.png", "assets/i3-nav.png", "assets/i3-side.png", "assets/i3-top.png",
    "assets/replay/gb.wlx", "assets/replay/uk.wlc", "assets/replay/uk.wlv",
    "assets/replay/route0.wlr", "assets/replay/updates.wlf", "tests/data/london-oxford.json", "tests/data/legacy-meter.txt",
)] + [guide, instructions, key, record] + guides + assets + screens + auto + headers
for pattern in ("src/*.cpp", "src/*.hpp", "src/ui/*.inc", "tests/*.py", "tests/*.cpp",
                "tests/*.java", "tests/*.cjs", "tests/*.sh", "tools/*.html", "tools/*.py",
                "tools/*.sh", "tools/*.cjs", "tools/maps/*.cpp", "tools/maps/*.py", "tools/maps/*.sh"):
    files.extend(sorted(Path(".").glob(pattern)))
bundle(f"Wayline-{version}-Desktop-Source.zip", local(files) + projection + licences, "Wayline-i3/")
