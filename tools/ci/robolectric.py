#!/usr/bin/env python3
"""Stage only the two Android test runtimes needed by Robolectric 4.14.1."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.request import urlopen

SOURCES = (
    "https://repo.maven.apache.org/maven2",
    "https://maven-central.storage-download.googleapis.com/maven2",
)
IMAGES = {
    "14-robolectric-10818077-i7": (151142227, "3fdac2d463f431c6b8d83b9d0ca739e795de75fffedee648c6761bd4bd864701"),
    "15-robolectric-12650502-i7": (199527464, "33c2d7cc4186d4605269d5d411fa1818972c5b30a9f70bfbbd3d430b076af52f"),
}


def verified(file, size, expected):
    if not file.is_file() or file.stat().st_size != size:
        return False
    checksum = sha256()
    with file.open("rb") as stream:
        while chunk := stream.read(1024 * 1024):
            checksum.update(chunk)
    return checksum.hexdigest() == expected


def prepare(directory, version, size, expected, offline=False):
    name = f"android-all-instrumented-{version}.jar"
    dest = directory / name
    if verified(dest, size, expected):
        print("Verified cached", name)
        return
    if offline:
        raise SystemExit("Missing or damaged offline runtime " + name)
    for origin in SOURCES:
        url = f"{origin}/org/robolectric/android-all-instrumented/{version}/{name}"
        print("Fetching", url, flush=True)
        with NamedTemporaryFile(dir=directory, delete=False) as out:
            tmp = Path(out.name)
        try:
            with urlopen(url, timeout=90) as raw, tmp.open("wb") as out:
                while chunk := raw.read(1024 * 1024):
                    if out.tell() + len(chunk) > size:
                        raise OSError("unexpected size")
                    out.write(chunk)
            if not verified(tmp, size, expected):
                raise OSError("unexpected length or checksum")
            tmp.replace(dest)
            print("Verified", name)
            return
        except OSError as exc:
            print("Could not use this source.", exc)
        finally:
            tmp.unlink(missing_ok=True)
    raise SystemExit("No verified copy of " + name)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--offline", action="store_true")
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    for revision, (length, digest) in IMAGES.items():
        prepare(args.directory, revision, length, digest, args.offline)
