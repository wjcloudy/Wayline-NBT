"""Assemble the parked kit without any SIM, AAB or second head-unit build."""
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from archives import bundle, payload
from stage_auto import APP, build_apk, digest
from verify_release import (NATIVE, PARKED, PHONE, PHONE_DRIVE, ROOT, UK, UK_DIGEST,
                            require, verify_native_build, verify_kit)


def build():
    public = ROOT / "wayline-public.pem"
    binary = ROOT / f"wayline-{NATIVE}.nbt"
    apk = build_apk(APP, "dev.wayline.autopreview", "-auto")
    staged = ROOT / (PHONE + ".apk")
    proof = Path("output/wayline-drive")
    proof.mkdir(parents=True, exist_ok=True)
    subprocess.run(["make", "-s", "verify"], check=True, stdout=subprocess.DEVNULL)
    der = subprocess.check_output(["openssl", "pkey", "-pubin", "-in", public, "-outform", "DER"])
    notes = (ROOT / "INSTALL.txt").read_text(encoding="utf-8")
    for stamp in (digest(apk), digest(binary), sha256(der).hexdigest()):
        require(stamp in notes, "Check the build, key and recorded SHA-256 in INSTALL.txt")
    if Path(UK).exists():
        require(digest(Path(UK)) == UK_DIGEST, "Unexpected UK map revision")
    graph = Path("build/pack/uk.wlg")
    if graph.exists():
        stamp = digest(graph) + "  uk.wlg"
        require(stamp in notes and stamp in (ROOT / "results.txt").read_text(encoding="utf-8"),
                "Check UK routing file, version and published checksums")
    if not staged.exists() or digest(staged) != digest(apk):
        shutil.copyfile(apk, staged)
    verify_native_build()

    licences = Path.home() / ".cache/wayline/nbt-toolchain-1.6.0/share/licenses"
    entries = [(p, "licences/toolchain/" + p.relative_to(licences).as_posix())
               for p in sorted(licences.rglob("*")) if p.is_file()]
    require(entries, "Toolchain notices are missing")
    for name in ("i3-NOTICE.txt", "NBTFoundry-NOTICE.txt", "Runtime-NOTICE.txt", "Lato.txt", "MPL-2.0.txt",
                 "Tabler-LICENSE.txt", "Readings-NOTICE.txt", "Map-NOTICE.txt", "Height-NOTICE.txt", "Wayline-NOTICE.txt"):
        entries.append((Path("assets") / name, "licences/" + name))
    entries.extend([
        (public, public.name), (binary, binary.name), (staged, PHONE_DRIVE),
        (ROOT / "PARKED.html", "START.html"), (ROOT / "START.html", "NBT.html"),
        (ROOT / "INSTALL.txt", "INSTALL.txt"), (ROOT / "results.txt", "results.txt"),
        *[(Path(name), name) for name in ("LICENSE.md", "NOTICE.md", "release/ICON-LICENSE.md",
                                         "release/icon.svg", "release/icon.png")],
        (APP / "src/main/assets/credits/apache-2.0.txt", "licences/Android-Apache-2.0.txt"),
        (APP / "src/main/assets/credits/checker-mit.txt", "licences/Android-Checker-MIT.txt"),
        (Path("android-auto/NETWORKS.md"), "android-auto/NETWORKS.md"),
        (Path("docs/screens/settings.png"), "docs/screens/settings.png"),
        (APP / "src/main/assets/offline/credits.txt", "licences/Android-map-credits.txt"),
        (Path("docs/Efficiency.md"), "docs/Efficiency.md"), (Path("docs/Settings.md"), "docs/Settings.md"),
        (Path("docs/Drive.md"), "docs/Drive.md"), (Path("docs/Maps.md"), "docs/Maps.md"),
    ])
    # Previews are optional and supplied separately, so the kit rebuild never
    # needs a proprietary car image source, a browser, a phone or an emulator.
    with TemporaryDirectory(dir="build") as temp:
        sums = Path(temp) / "SHA256SUMS.txt"
        sums.write_text("".join(f"{sha256(payload(src, arc)).hexdigest()}  {arc}\n"
                                for src, arc in entries), encoding="utf-8")
        bundle(PARKED, entries + [(sums, sums.name)])
    verify_kit(PARKED)
    with ZipFile(PARKED) as archive:
        for name in ("START.html", "NBT.html", "INSTALL.txt", "docs/Drive.md", "docs/Maps.md", "docs/Efficiency.md", "docs/Settings.md",
                     "results.txt", public.name, binary.name, PHONE_DRIVE):
            target = proof / name
            target.parent.mkdir(parents=True, exist_ok=True)
            if not target.is_file() or digest(target) != sha256(archive.read(name)).hexdigest():
                target.write_bytes(archive.read(name))
            require(sha256(archive.read(name)).hexdigest() == digest(target), name)
    files = [binary.name, PHONE_DRIVE, public.name]
    (proof / "SHA256SUMS.txt").write_text("".join(
        f"{digest(proof / name)}  {name}\n" for name in files), encoding="utf-8")
    print(f"PASS current kit, links, notices and SHA-256 {digest(Path(PARKED))}")


if __name__ == "__main__":
    build()
