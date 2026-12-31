"""Private, checked phone archives. Use after the native and Android tests."""
import base64
import hashlib
import json
from pathlib import Path
from tempfile import NamedTemporaryFile
from zipfile import ZipFile, ZIP_STORED

from archives import PUBLIC_KEYS, bundle, reference_files
from stage_auto import NAME, VERSION
from capture_auto import IMAGES, NATIVE, DATA


AUTO = Path("android-auto")
RELEASE = Path("release")
PREVIEW = Path("previews/auto")
RECORD = RELEASE / "results.txt"
APK = RELEASE / (NAME + ".apk")
BUNDLE = RELEASE / (NAME + ".aab")
HTML = RELEASE / f"Wayline-Auto-{VERSION}.html"
CREDITS = AUTO / "app/src/main/assets/offline/credits.txt"


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def checked_assets():
    # The phone's random-access readers require uncompressed files inside the APK.
    with ZipFile(APK) as apk, ZipFile(BUNDLE) as aab:
        for name in ("gb.wlx", "uk.wlv", "uk.wlc"):
            part = "assets/offline/" + name
            data = (AUTO / "app/src/main" / part).read_bytes()
            if apk.getinfo(part).compress_type != ZIP_STORED or apk.read(part) != data:
                raise ValueError("Wrong APK data or compression for " + part)
            if aab.read("base/" + part) != data:
                raise ValueError("Wrong app bundle data for " + part)
        if not any(p.startswith("META-INF/") and p.endswith((".RSA", ".EC")) for p in aab.namelist()):
            raise ValueError("Expected the signed development bundle")
        for file in (AUTO / "app/src/main/assets").rglob("*"):
            if not file.is_file():
                continue
            path = file.relative_to(AUTO / "app/src/main").as_posix()
            if apk.read(path) != file.read_bytes() or aab.read("base/" + path) != file.read_bytes():
                raise ValueError("Stale " + path + " in Android builds")


def standalone():
    """Include the renders once. No HTTP requests or local file API needed."""
    data = {}
    for name in IMAGES + NATIVE:
        png = (PREVIEW / "media" / (name + ".png")).read_bytes()
        if not png.startswith(b"\x89PNG\r\n\x1a\n"):
            raise ValueError(name)
        data[name] = "data:image/png;base64," + base64.b64encode(png).decode("ascii")
    html = (PREVIEW / "index.html").read_text(encoding="utf-8")
    for name in data:
        html = html.replace('src="media/' + name + '.png"', 'data-image="' + name + '"')
    script = (PREVIEW / "media" / DATA).read_text(encoding="utf-8")
    if "</script" in script.lower() or not script.startswith("const finder = "):
        raise ValueError("Unexpected test data")
    embedded = json.dumps(data, separators=(",", ":"))
    js = ("<script>\n" + script + "const media=" + embedded + ";\n"
          "for(const img of document.querySelectorAll('[data-image]'))img.src=media[img.dataset.image];\n</script>")
    html = html.replace('<script src="media/finder.js"></script>', js)
    html = html.replace("get(id).src='media/'+key+'.png'", "get(id).src=media[key]")
    if "media/" in html or "get(id).src=media[key]" not in html or "const finder = " not in html:
        raise ValueError("Check preview dependencies")
    with NamedTemporaryFile(dir=RELEASE, suffix=".html", delete=False) as out:
        out.write(html.encode("utf-8"))
        path = Path(out.name)
    path.replace(HTML)


def support_files():
    guides, references, headers, projection, auto = reference_files()
    notices = [Path(n) for n in ("LICENSE.md", "NOTICE.md", "release/ICON-LICENSE.md", "release/icon.png", "release/icon.svg")]
    return [(f, f.as_posix()) for f in [RECORD] + notices + guides + references + headers + auto] + projection


def source_files():
    fixed = (".gitignore", "README.md", "NETWORKS.md", "gradle.properties", "gradlew", "gradlew.bat",
             "build.gradle", "settings.gradle", "tests/auto.cjs", "tests/nbt.cjs", "tools/verify_debug.py", "app/build.gradle",
             "gradle/wrapper/gradle-wrapper.jar", "gradle/wrapper/gradle-wrapper.properties")
    source = [(AUTO / member, member) for member in fixed]
    allowed = set("css html ico java jpeg js json jsonl png svg txt webp wlc wlr wlv wlx xml".split())
    for part in ("main", "test"):
        for file in sorted((AUTO / "app/src" / part).rglob("*")):
            if file.is_dir():
                continue
            if (file.suffix.lstrip(".").lower() not in allowed and file not in PUBLIC_KEYS) or file.name.startswith("."):
                raise ValueError("Check unexpected Android source file " + str(file))
            source.append((file, file.relative_to(AUTO).as_posix()))
    return source + support_files()


def package():
    checked_assets()
    standalone()
    files = [(HTML, "START.html"), (APK, APK.name), (BUNDLE, BUNDLE.name),
             (CREDITS, "credits.txt"), (AUTO / "NETWORKS.md", "NETWORKS.md")] + support_files()
    sums = RELEASE / "AUTO-SHA256.txt"
    sums.write_text("".join(f"{digest(p)}  {arc}\n" for p, arc in files), encoding="utf-8")
    bundle(f"Wayline-Auto-{VERSION}.zip", files + [(sums, "SHA256SUMS.txt")])
    bundle(f"Wayline-Android-{VERSION}-Auto-Source.zip", source_files(), "Wayline-Auto/")


if __name__ == "__main__":
    package()
