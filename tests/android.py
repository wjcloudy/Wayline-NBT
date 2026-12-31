"""Generate the Android encoder fixtures for the native integration tests.

Pass a built Wayline Auto checkout, an android-all.jar for org.json and
optionally the full UK ZIP to exercise the memory-bounded file importer.
Uses local classes only. Run from this checkout's root with JDK 17 or newer.
"""
from argparse import ArgumentParser
from pathlib import Path
import os
import shutil
import subprocess


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("android_all", type=Path)
    parser.add_argument("--pack", type=Path)
    parser.add_argument("--classes", type=Path)
    a = parser.parse_args()
    classes = a.classes or a.checkout / "app/build/intermediates/javac/debug/compileDebugJavaWithJavac/classes"
    package = Path("dev/wayline")
    if not (classes / package / "NbtLink.class").is_file():
        parser.error("Build Wayline Auto in android-auto first, or pass --classes")
    if not a.android_all.is_file():
        parser.error("Supply an android-all.jar with a functional org.json implementation")
    dest = Path("build/bridge")
    dest.mkdir(parents=True, exist_ok=True)
    cp = os.pathsep.join(map(str, [classes, a.android_all]))
    run("javac", "--release", "17", "-encoding", "UTF-8", "-d", dest, "-cp", cp, "tests/NbtFixture.java",
        "tests/NbtMapFixture.java", "tests/NbtWorker.java")
    # The worker also runs on Linux without Android or an Android stub JAR.
    for group in ("NbtProtocol", "NbtPack", "MapRegion", "NbtStorage"):
        for source in (classes / package).glob(group + "*.class"):
            shutil.copy2(source, dest / package / source.name)
    for fixture in ["NbtFixture"] + (["NbtMapFixture"] if a.pack else []):
        run("java", "-Xmx64m", "-cp", cp + os.pathsep + str(dest),
            "dev.wayline." + fixture, *([a.pack] if fixture == "NbtMapFixture" else []))
    parity = Path("build/parity.tsv")
    if parity.exists():
        out = Path("build/energy")
        out.mkdir(exist_ok=True)
        run("javac", "-encoding", "UTF-8", "-d", out, a.checkout / "app/src/main/java/dev/wayline/Energy.java",
            "tests/Parity.java")
        run("java", "-cp", out, "dev.wayline.Parity")


if __name__ == "__main__":
    main()
