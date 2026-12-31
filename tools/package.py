"""Build checked Wayline developer kits. Run in the NBT checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
from archives import bundle, reference_files

args = argparse.ArgumentParser(description=__doc__)
args.add_argument("--parked", action="store_true", help="Build just the signed Wayline and live phone test kit")
options = args.parse_args()
if options.parked:
    from drive_release import build
    build()
    raise SystemExit(0)
version = next(line.split()[-1] for line in Path("Makefile").read_text().splitlines()
               if line.startswith("VER := "))
release = Path("release")
key = release / "wayline-public.pem"
instructions = release / "INSTALL.txt"
record = release / "results.txt"
guide = release / "START.html"
packages = {
    "": release / f"wayline-{version}.nbt",
}
notes = instructions.read_text(encoding="utf-8")
der = subprocess.check_output(["openssl", "pkey", "-pubin", "-in", str(key), "-outform", "DER"])
for data in [der] + [p.read_bytes() for p in packages.values()]:
    if hashlib.sha256(data).hexdigest() not in notes:
        raise ValueError("Refresh INSTALL.txt for the signed package and public key")
subprocess.run(["make", "verify"], check=True, stdout=subprocess.DEVNULL)


def local(paths):
    return [(p, p.as_posix()) for p in paths]


tool = Path.home() / ".cache/wayline/nbt-toolchain-1.6.0/share/licenses"
licences = [(p, "licences/toolchain/" + p.relative_to(tool).as_posix())
            for p in sorted(tool.rglob("*")) if p.is_file()]
if not licences:
    raise RuntimeError("Missing toolchain licences")
assets = [Path("assets") / s for s in ("Runtime-NOTICE.txt", "Lato.txt", "MPL-2.0.txt", "NBTFoundry-NOTICE.txt", "i3-NOTICE.txt",
                                       "Tabler-LICENSE.txt", "Readings-NOTICE.txt", "Map-NOTICE.txt", "Height-NOTICE.txt", "Wayline-NOTICE.txt")]
guides, references, headers, projection, auto = reference_files()
terms = [Path(n) for n in ("LICENSE.md", "NOTICE.md", "release/ICON-LICENSE.md", "release/icon.svg", "release/icon.png")]
common = (local(terms + [Path("android-auto/NETWORKS.md"), record] + guides + auto + references + headers) + projection
          + [(p, "licences/" + p.name) for p in assets] + licences)
for label, package in packages.items():
    bundle(f"Wayline-EVO-{version}{label}.zip",
           [(p, p.name) for p in (guide, instructions, package, key)] + common)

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
       + local([Path("docs/Maps.md"), Path("docs/Efficiency.md"), Path("docs/Drive.md"), Path("android-auto/NETWORKS.md")]) + [(p, "licences/" + p.name) for p in assets])

files = [Path(s) for s in (
    "Makefile", ".gitattributes", ".gitignore", "README.md", "Launch Wayline.cmd", "run.sh",
    "build/wayline", "build/resources/wayline.bin", "build/m40.wlmap", "release/icon.png", "release/icon.svg", "release/ICON-LICENSE.md", "LICENSE.md", "NOTICE.md",
    "docs/Community.md", "docs/Settings.md", ".github/workflows/build.yml", ".github/workflows/chargers.yml",
    "build/resources/ccs-uk.wlc", "build/resources/ccs-us.wlc", "build/resources/ccs-fr.wlc",
    *("android-auto/app/src/main/assets/" + name for name in
      ("ccs.jsonl", "us.jsonl", "fr.jsonl", "charger-editions.json", "irve-ports.json")),
    "android-auto/app/src/main/res/drawable-nodpi/i3_studio.png", "android-auto/app/src/main/assets/wayline-night.png", "android-auto/README.md", "android-auto/NETWORKS.md", "release/drive.png", "release/cabin.png",
    f"release/notes/{version}.md", "maps/README.md", "maps/catalogue.txt", "maps/catalogue-v2.txt", "docs/CockpitPlan.md",
    "assets/i3.wl3", "assets/i3s.wl3", "build/resources/i3.wl3", "build/resources/i3s.wl3",
    "assets/english.wlvoice", "assets/instruments.wli", "assets/type.wli", "build/resources/english.wlvoice",
    "build/resources/Runtime-NOTICE.txt", "build/resources/Map-NOTICE.txt", "build/resources/Wayline-NOTICE.txt", "build/resources/MPL-2.0.txt",
    "build/resources/NBTFoundry-NOTICE.txt", "build/resources/Lato.txt",
    "build/resources/Tabler-LICENSE.txt", "build/resources/Readings-NOTICE.txt",
    "build/resources/i3-NOTICE.txt", "tools/studio/README.md",
    "assets/cabin.wl3", "assets/cabins.wl3", "build/resources/cabin.wl3", "build/resources/cabins.wl3",
    "release/package.args", "assets/example.js", "assets/i3.png",
    "assets/base.png", "assets/studio.png", "assets/road.png", "assets/symbols.png",
    "assets/i3-front.png", "assets/i3-nav.png", "assets/i3-side.png", "assets/i3-top.png",
    "assets/i3-markers.zip", "assets/i3s-markers.zip",
    "assets/replay/gb.wlx", "assets/replay/uk.wlc", "assets/replay/uk.wlv",
    "assets/replay/route0.wlr", "assets/replay/updates.wlf", "tests/data/london-oxford.json",
)] + [guide, instructions, key, record] + guides + assets + screens + auto + headers
for pattern in ("src/*.cpp", "src/*.hpp", "src/ui/*.inc", "tests/*.py", "tests/*.cpp",
                "tests/*.java", "tests/*.cjs", "tests/*.sh", "tools/*.html", "tools/*.py",
                "tools/*.sh", "tools/*.cjs", "tools/maps/*.cpp", "tools/maps/*.py", "tools/maps/*.sh",
                "tools/studio/*.py", "tools/studio/*.cjs",
                "tools/ci/*.*", "docs/screens/*.png"):
    files.extend(sorted(Path(".").glob(pattern)))
bundle(f"Wayline-{version}-Desktop-Source.zip", local(files) + projection + licences, "Wayline-i3/")
