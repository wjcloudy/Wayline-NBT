"""Build checked Wayline private developer kits. Run in the NBT checkout."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import subprocess
from tempfile import NamedTemporaryFile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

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


def bundle(name, entries, root=""):
    """Refuse unsafe inputs and publish only after reading every member back."""
    expected = {}
    with NamedTemporaryFile(dir=".", prefix=".wayline-", suffix=".zip", delete=False) as tmp:
        path = Path(tmp.name)
    try:
        with ZipFile(path, "w") as archive:
            for source, member in entries:
                arc = root + member
                parts = PurePosixPath(arc).parts
                if (not parts or arc.startswith("/") or "\\" in arc or ":" in arc
                        or {"..", ".git", "__pycache__", "deps"}.intersection(parts)
                        or arc in expected or not source.is_file() or source.is_symlink()
                        or any(parent.is_symlink() for parent in source.parents)
                        or (source.suffix.lower() == ".pem" and source != key)
                        or source.suffix.lower() in {".pyc", ".key", ".p12", ".jks", ".keystore"}):
                    raise ValueError(f"Unexpected archive member {source} -> {arc}")
                data = source.read_bytes()
                if b"PRIVATE KEY" + b"-----" in data:
                    raise ValueError(f"Signing material in {source}")
                info = ZipInfo.from_file(source, arc)
                info.create_system = 3
                executable = source.as_posix() == "build/wayline" or source.suffix == ".sh"
                info.external_attr = (0o100755 if executable else 0o100644) << 16
                info.compress_type = ZIP_DEFLATED
                archive.writestr(info, data)
                expected[arc] = hashlib.sha256(data).digest()
        with ZipFile(path) as archive:
            if archive.namelist() != list(expected):
                raise ValueError("Member list changed")
            for member, digest in expected.items():
                if hashlib.sha256(archive.read(member)).digest() != digest:
                    raise ValueError(f"Readback failed for {member}")
        path.replace(name)
        print(f"{name}  {len(entries)} verified files", flush=True)
    finally:
        path.unlink(missing_ok=True)


tool = Path.home() / ".cache/wayline/nbt-toolchain-1.6.0/share/licenses"
licences = [(p, "licences/toolchain/" + p.relative_to(tool).as_posix())
            for p in sorted(tool.rglob("*")) if p.is_file()]
if not licences:
    raise RuntimeError("Missing toolchain licences")
assets = [Path("assets") / s for s in ("Lato.txt", "MPL-2.0.txt", "NBTFoundry-NOTICE.txt")]
guides = [Path("docs") / f"{name}.md"
          for name in ("Setup", "Maps", "Compatibility", "Testing", "Artwork")]
for label, package in packages.items():
    bundle(f"Wayline-EVO-{version}{label}.zip",
           [(p, p.name) for p in (guide, instructions, package, key)]
           + local([record] + guides)
           + [(p, "licences/" + p.name) for p in assets] + licences)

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
       + local([Path("docs/Maps.md")]) + [(p, "licences/" + p.name) for p in assets])

files = [Path(s) for s in (
    "Makefile", ".gitattributes", ".gitignore", "README.md", "Launch Wayline.cmd", "run.sh",
    "build/wayline", "build/resources/wayline.bin", "build/m40.wlmap", "build/icon.png",
    "release/core.args", "release/package.args", "assets/example.js", "assets/i3.png",
    "assets/base.png", "assets/studio.png", "assets/road.png", "assets/symbols.png",
    "assets/i3-front.png", "assets/i3-rear.png", "assets/i3-side.png", "assets/i3-top.png",
    "assets/replay/gb.wlx", "assets/replay/uk.wlc", "assets/replay/uk.wlv",
    "assets/replay/route0.wlr", "assets/replay/updates.wlf", "tests/data/london-oxford.json",
)] + [guide, instructions, key, record] + guides + assets + screens
for pattern in ("src/*.cpp", "src/*.hpp", "src/ui/*.inc", "tests/*.py", "tests/*.cpp",
                "tests/*.java", "tests/*.cjs", "tests/*.sh", "tools/*.html", "tools/*.py",
                "tools/*.sh", "tools/*.cjs", "tools/maps/*.cpp", "tools/maps/*.py", "tools/maps/*.sh"):
    files.extend(sorted(Path(".").glob(pattern)))
bundle(f"Wayline-{version}-Desktop-Source.zip", local(files) + licences, "Wayline-i3/")
