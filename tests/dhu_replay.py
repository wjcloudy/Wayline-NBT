"""Exercise the Linux NBT side of the desktop head unit without a phone."""
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def check():
    repo = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix="wayline-replay-") as work:
        build = Path(work) / "build"
        link = build / "dhu/live"
        link.mkdir(parents=True)
        for name in ("wayline", "resources"):
            (build / name).symlink_to(repo / "build" / name)
        (link / "run.id").write_text("test")
        (link / "profile").write_text("low")
        (link / "scene").write_text("approach")
        child = subprocess.Popen([sys.executable, "-Bu", str(repo / "tools/dhu/nbt.py")], cwd=work)

        def await_reading(mode, previous=0):
            (link / "next").write_text(mode)
            (link / "next").replace(link / "profile")
            page = link / "page.txt"
            deadline = time.monotonic() + 21
            while time.monotonic() < deadline:
                assert child.poll() is None, "Replay exited before the phone could read it"
                time.sleep(.12)
                if not page.is_file():
                    continue
                text = page.read_text()
                assert text.startswith("COMPANION\tready\ntitle\tWayline\n")
                assert "Wayline LS1" not in text
                current = next(row.split()[1:] for row in text.splitlines() if row.startswith("text\tWayline EV1 "))
                if int(current[2]) <= previous:
                    continue
                assert current[3] == "S" and int(current[10]) >= 0
                soc, km, amps = map(int, (current[4], current[6], current[9]))
                if mode == "charge":
                    if soc < 673 or km < 1410 or amps <= 0:
                        continue
                elif (soc, km) != ((250, 520) if mode == "low" else (673, 1410)) or amps >= 0:
                    continue
                if "2250 14 2370 15 2490 16 2610 17" in text and current[13] == "202" and current[16] == "15":
                    return int(current[2])
            raise AssertionError("Missing fresh battery, power, range or tyre readings for " + mode)

        try:
            stamp = 0
            for mode in ("low", "high", "charge", "low"):
                stamp = await_reading(mode, stamp)
        finally:
            (link / "run.id").write_text("stop")
            try:
                child.wait(timeout=10)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()
                raise
        assert child.returncode == 0
        print("PASS desktop NBT replay, background power, low/high charge, charging, battery and tyre updates")


if __name__ == "__main__":
    check()
