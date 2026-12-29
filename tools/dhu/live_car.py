"""Project the regular phone app to Google's DHU, with no replay or car transport on the PC."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
PROFILE = Path(__file__).with_name("i3.ini")
APP = "dev.wayline.autopreview"
REPLAY_PORT = "tcp:42751"


def tools():
    """Locate an installed SDK. Never download or install anything."""
    roots = [Path(os.environ[key]) for key in ("ANDROID_HOME", "ANDROID_SDK_ROOT") if os.environ.get(key)]
    if os.environ.get("LOCALAPPDATA"):
        roots.append(Path(os.environ["LOCALAPPDATA"]) / "Android" / "Sdk")

    def find(candidates, short_name):
        for candidate in candidates:
            if candidate.is_file():
                return str(candidate.resolve())
        found = shutil.which(short_name)
        if found:
            return found
        raise RuntimeError("Install Google's " + short_name + " using SDK Manager. See START.html.")

    exe = ".exe" if os.name == "nt" else ""
    adb = find([root / "platform-tools" / ("adb" + exe) for root in roots], "adb")
    devices = [ROOT / "build/dhu/google-2.1"] + [root / "extras/google/auto" for root in roots]
    dhu = find([d / ("desktop-head-unit" + exe) for d in devices], "desktop-head-unit")
    if not PROFILE.is_file():
        raise RuntimeError("Missing tools/dhu/i3.ini. Extract all the files from the kit.")
    return adb, dhu


def command(adb, *args):
    result = subprocess.run([adb, *args], capture_output=True, text=True,
                            errors="replace", timeout=15, check=False)
    if result.returncode:
        raise RuntimeError("Check that exactly one USB debugging phone is connected and authorised.")
    return result.stdout.strip()


def entries(listing):
    return [row.split() for row in listing.splitlines() if len(row.split()) == 3]


def ready(adb):
    serial = command(adb, "-d", "get-serialno")
    if not serial or serial == "unknown" or any(ch.isspace() for ch in serial):
        raise RuntimeError("Connect one authorised phone by USB.")
    def phone(*args):
        return command(adb, "-s", serial, *args)

    if phone("get-state") != "device":
        raise RuntimeError("Authorise the connected USB phone.")
    if any(row[1] == REPLAY_PORT for row in entries(phone("reverse", "--list"))):
        raise RuntimeError("The USB replay is connected. Stop Wayline SIM first, then try again.")
    if any(row[0] == serial and row[2] == "tcp:5277" for row in entries(phone("forward", "--list"))):
        raise RuntimeError("Another Android Auto forward already exists. Close its host first.")
    if not phone("shell", "pm", "path", APP).startswith("package:"):
        raise RuntimeError("Install the regular Wayline Auto phone app first. Wayline SIM cannot read the car.")
    return serial, phone


def project(adb, dhu, check_only=False):
    serial, phone = ready(adb)
    print("USB ready. Wayline Auto is installed. Verify the battery source in the app.", flush=True)
    if check_only:
        return 0
    port = phone("forward", "--no-rebind", "tcp:0", "tcp:5277")
    if not re.fullmatch(r"[0-9]{1,5}", port) or not 0 < int(port) < 65536:
        raise RuntimeError("ADB did not return a valid local port.")
    binding = [serial, "tcp:" + port, "tcp:5277"]
    try:
        print("Parked test | 1440 x 540 | Select Wayline Auto, not Wayline SIM.", flush=True)
        print("Use 1 and 2 to rotate, Enter to select and Backspace to return.", flush=True)
        print("Waiting for phone? Start the Android Auto head unit server on the phone.", flush=True)
        print("Type quit in this console to close the desktop receiver.", flush=True)
        status = subprocess.run([dhu, "--adb=" + port, "-c", str(PROFILE)], check=False).returncode
        if status:
            raise RuntimeError("The desktop receiver stopped. Check the Android Auto head unit server.")
    finally:
        try:
            if binding in entries(phone("forward", "--list")):
                phone("forward", "--remove", binding[1])
        except (RuntimeError, OSError, subprocess.TimeoutExpired):
            print("Could not verify cleanup. Reconnect the phone and check adb forward --list.",
                  file=sys.stderr)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Check USB and the app without starting projection")
    parser.add_argument("--pc-only", action="store_true", help="Check for installed desktop tools without accessing a phone")
    args = parser.parse_args()
    try:
        adb, dhu = tools()
        if args.pc_only:
            print("Found ADB, Google's Desktop Head Unit and the Wayline i3 profile.")
            return 0
        return project(adb, dhu, args.check)
    except (OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        print("Wayline Auto:", error, file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
