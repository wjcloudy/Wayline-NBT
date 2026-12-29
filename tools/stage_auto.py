"""Stage exactly one Gradle build for both phone kits and a separate replay."""
from hashlib import file_digest
import json
from pathlib import Path
import re
import shutil
from tempfile import NamedTemporaryFile
from zipfile import ZipFile

APP = Path("android-auto/app")
SIM = Path("build/dhu/sim/app")
RELEASE = Path("release")
DHU = RELEASE / "dhu"
GRADLE = (APP / "build.gradle").read_text(encoding="utf-8")
VERSION = re.search(r"versionName\s+'(\d+\.\d+)-auto'", GRADLE)[1]
CODE = int(re.search(r"versionCode\s+(\d+)", GRADLE)[1])
NAME = f"Wayline-{VERSION}-Auto-debug"
ROTARY = f"Wayline-{VERSION}-Auto-rotary-debug.apk"
REPLAY = f"Wayline-{VERSION}-SIM-debug.apk"
BUNDLE = APP / "build/outputs/bundle/debug/app-debug.aab"


def digest(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def build_apk(app, package, suffix):
    folder = app / "build/outputs/apk/debug"
    info = json.loads((folder / "output-metadata.json").read_text(encoding="utf-8"))
    item, = info["elements"]
    if (info["variantName"] != "debug" or info["applicationId"] != package or
            item["versionName"] != VERSION + suffix or item["versionCode"] != CODE or
            item["outputFile"] != "app-debug.apk"):
        raise ValueError("Check the Gradle outputs for " + str(app))
    source = folder / item["outputFile"]
    with ZipFile(source) as archive:
        if ("assets/oxford.json" in archive.namelist()) != (app == SIM):
            raise ValueError("SIM and vehicle APKs cannot be mixed")
        if archive.testzip() is not None:
            raise ValueError("Damaged APK")
    return source


def expected_builds():
    phone = build_apk(APP, "dev.wayline.autopreview", "-auto")
    replay = build_apk(SIM, "dev.wayline.dhu", "-dhu")
    return {RELEASE / (NAME + ".apk"): phone, RELEASE / (NAME + ".aab"): BUNDLE,
            DHU / ROTARY: phone, DHU / REPLAY: replay}


def stage():
    DHU.mkdir(exist_ok=True, parents=True)
    for target, source in expected_builds().items():
        if not source.is_file() or source.stat().st_size == 0:
            raise ValueError(source)
        with NamedTemporaryFile(dir=target.parent, delete=False) as out, source.open("rb") as f:
            shutil.copyfileobj(f, out)
            staged = Path(out.name)
        if digest(source) != digest(staged):
            raise ValueError(target)
        staged.replace(target)
        print(digest(target), target)
    files = [DHU / name for name in (ROTARY, REPLAY, "Wayline-i3-screens.html", "README.txt")]
    (DHU / "SHA256SUMS.txt").write_text("".join(digest(p)+"  "+p.name+"\n" for p in files), encoding="utf-8")


if __name__ == "__main__":
    stage()
