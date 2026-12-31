"""Generate and check a local community entry from a committed Wayline tree.

Uses an inspected checkout of the official review scripts. No pull request,
credential or signing key is needed. Only the public SDK history is fetched.
"""
import argparse
import importlib.util
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
SDK = "cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24"
REPOSITORY = "wjcloudy/Wayline-NBT"
BUILD = 'sudo apt-get update -qq && sudo apt-get install -y --no-install-recommends python3-numpy python3-pil fonts-lato && make -j"$(nproc)" ASSET_PY=/usr/bin/python3 module'


def git(*args):
    return subprocess.check_output(["git", "-C", ROOT, *args]).decode().strip()


def source(commit, file):
    return git("show", f"{commit}:{file}")


def entry(commit):
    makefile = source(commit, "Makefile")
    version = re.search(r"(?m)^VER := (\d+\.\d+\.\d+)$", makefile)[1]
    tokens = source(commit, "release/package.args").splitlines()
    fields = dict(zip(tokens[::2], tokens[1::2]))
    if fields["--app"] != "wayline" or fields["--icon"] != "release/icon.png" or "--assets" in fields:
        raise ValueError("Review the committed Manager manifest")
    for f in ("LICENSE.md", "NOTICE.md", "release/ICON-LICENSE.md", "release/icon.png",
              "release/icon.svg", f"release/notes/{version}.md"):
        if git("cat-file", "-t", f"{commit}:{f}") != "blob":
            raise ValueError("Missing release material " + f)
    return dict(repository=REPOSITORY, commit=commit, version=version, sdk=SDK,
                build=BUILD, payload="build/wayline.so", assets="build/resources",
                name=fields["--name"],
                summary="BMW i3 EV dashboard with read-only car data, charging, offline maps, test directions, optional phone link and parked fault scans.",
                license="LicenseRef-Wayline, MPL-2.0, MIT, OFL-1.1, CC BY 4.0, CC BY-SA 4.0, ODbL 1.0",
                category="tool")


def verify(checkout, reserved, dest, item):
    # Work on a temporary copy of the official entry set. The author's checkout
    # and the upstream checkout are both left unchanged.
    with TemporaryDirectory() as tmp:
        view = Path(tmp)
        shutil.copytree(checkout / "apps", view / "apps")
        (view / "tools").mkdir()
        check = view / "tools/check_entries.py"
        shutil.copy2(checkout / "tools/check_entries.py", check)
        shutil.copy2(dest / "apps/wayline.json", view / "apps")
        matrix = json.loads(subprocess.check_output(
            [sys.executable, "-B", "-I", check, "--reserved", reserved, "--only", "wayline"]))
        if len(matrix) != 1 or matrix[0]["commit"] != item["commit"]:
            raise ValueError("Missing or stale build matrix")
        (dest / "matrix.json").write_text(json.dumps(matrix, indent=2) + "\n")
    spec = importlib.util.spec_from_file_location("scan_sources", checkout / "tools/scan_sources.py")
    scan = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(scan)
    files = scan.read_commit(ROOT, item["commit"])
    found, count, submodules = scan.scan_tree(REPOSITORY, *files, build=item["build"])
    # Verify ancestry on every run, with no cached override.
    with TemporaryDirectory() as tmp:
        if not scan.sdk_on_main(Path(tmp), SDK):
            raise ValueError("SDK is not on NBTFoundry/sdk main")
    report = scan.report("wayline", REPOSITORY, item["commit"], found, count, submodules, None)
    (dest / "review.md").write_text(report, encoding="utf-8")
    print(report.splitlines()[2])
    if any(row[0] == scan.FAIL for row in found):
        raise SystemExit("Inspect the source review before submitting")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--commit", default="HEAD")
    parser.add_argument("--community", type=Path, help="inspected local community-apps checkout")
    parser.add_argument("--reserved", type=Path, help="NBTFoundry.github.io/apps.json")
    args = parser.parse_args()
    if bool(args.community) != bool(args.reserved):
        parser.error("Supply --community and --reserved together")
    commit = git("rev-parse", "--verify", "--end-of-options", args.commit + "^{commit}")
    item = entry(commit)
    output = ROOT / "build/community-submission"
    (output / "apps").mkdir(exist_ok=True, parents=True)
    manifest = output / "apps/wayline.json"
    manifest.write_text(json.dumps(item, indent=2) + "\n", encoding="utf-8")
    print("Local candidate", manifest, commit)
    if args.community:
        verify(args.community.resolve(), args.reserved.resolve(), output, item)
    print("No submission made.")
