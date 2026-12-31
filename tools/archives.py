"""Checked developer archives for both Wayline targets."""
import hashlib
from pathlib import Path, PurePosixPath
from tempfile import NamedTemporaryFile
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo


def reference_files():
    """Keep the same relative documentation tree for offline phone and car kits."""
    from capture_auto import DATA, IMAGES, NATIVE
    guides = [Path("docs") / f"{name}.md"
              for name in ("Drive", "Setup", "Maps", "Efficiency", "Compatibility", "Testing", "Artwork", "AndroidAuto",
                           "ParkedTest", "DesktopHeadUnit", "Receiver", "Hybrid", "NavigationMarker")]
    guides += [Path(f"docs/architecture/wayline-{n}.png") for n in range(1, 8)]
    guides += [Path("output/pdf/Wayline-i3-architecture.pdf")]
    guides += [Path(f"previews/receiver/{name}.png")
               for name in ("driving", "reserve", "charging", "waiting", "lost")]
    references = [Path("tests") / f for f in ("receiver_keys.cpp", "receiver_keys.sh", "receiver_pair.sh",
                                              "receiver_panel.cpp", "receiver_panel.sh", "receiver_leg.cpp")]
    headers = [Path("receiver/next_stop.hpp"), Path("receiver/panel.hpp")]
    # Personal Desktop Head Unit captures stay on the developer’s PC.
    projection = []
    walk = Path("previews") / "auto"
    auto = [walk / "index.html", walk / "media" / DATA]
    auto.extend(walk / "media" / (name + ".png") for name in IMAGES + NATIVE)
    return guides, references, headers, projection, auto


def payload(source, arc):
    """Keep links local when a guide moves from release/ to the archive root."""
    data = source.read_bytes()
    if source == Path("release/START.html") and arc in ("START.html", "NBT.html"):
        return data.replace(b'href="../', b'href="')
    if source == Path("release/PARKED.html") and arc == "START.html":
        return (data.replace(b'href="START.html"', b'href="NBT.html"')
                .replace(b'href="../', b'href="').replace(b'src="../', b'src="')
                .replace(b'href="dhu/', b'href="'))
    # Installer kits place notices together. Keep operational references
    # local and link developer material to the tagged source tree.
    if arc in ("NOTICE.md", "docs/Efficiency.md", "docs/Maps.md", "docs/Settings.md"):
        version = next(line.split()[-1] for line in Path("Makefile").read_text().splitlines()
                       if line.startswith("VER := "))
        repo = f"https://github.com/wjcloudy/Wayline-NBT/blob/v{version}/".encode()
        data = data.replace(b"](assets/", b"](licences/").replace(b"](../assets/", b"](../licences/")
        if arc == "docs/Settings.md":
            data = data.replace(b"](Compatibility.md", b"](" + repo + b"docs/Compatibility.md")
        for name in (b"../README.md", b"../src/", b"../tools/"):
            data = data.replace(b"](" + name, b"](" + repo + name[3:])
    return data


# The two public verification keys are the only PEM files a kit can include.
PUBLIC_KEYS = {Path("release/wayline-public.pem"),
               Path("android-auto/app/src/main/res/raw/map_key.pem")}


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
                        or {"..", ".git", "__pycache__", "deps", ".gradle", ".idea", "local.properties"}.intersection(parts)
                        or PurePosixPath(arc).as_posix() != arc or arc in expected or not source.is_file() or source.is_symlink()
                        or any(parent.is_symlink() for parent in source.parents)
                        or (source.suffix.lower() == ".pem" and source not in PUBLIC_KEYS)
                        or source.suffix.lower() in {".pyc", ".key", ".p12", ".jks", ".keystore"}):
                    raise ValueError(f"Unexpected archive member {source} -> {arc}")
                data = payload(source, arc)
                if source in PUBLIC_KEYS and not data.startswith(b"-----BEGIN PUBLIC KEY-----"):
                    raise ValueError(f"Expected a public verification key in {source}")
                if b"PRIVATE KEY" + b"-----" in data:
                    raise ValueError(f"Signing material in {source}")
                info = ZipInfo.from_file(source, arc)
                info.create_system = 3
                executable = source.as_posix() == "build/wayline" or source.suffix == ".sh" or source.name == "gradlew"
                info.external_attr = (0o100755 if executable else 0o100644) << 16
                info.compress_type = ZIP_STORED if source.suffix in {".aab", ".apk", ".zip", ".jar"} else ZIP_DEFLATED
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
