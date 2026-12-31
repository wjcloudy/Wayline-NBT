"""Film the actual native window under Xvfb with simulated iDrive events."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from window import run


def tour(d):
    def press(key=1, wait=.7):
        d.push(key)
        time.sleep(wait)

    def turn(count=1, wait=.65):
        d.turn(count)
        time.sleep(wait)

    time.sleep(1.95)             # Lane approach, open the tabs from the map
    press(256)
    turn(-1)
    turn(-1)
    turn(-1, 1.35)              # Rotary stop at All pages
    press(wait=1.9)
    turn(1, 1.1)                # Vehicle actions
    press(wait=1.05)
    for _ in range(7):
        turn(-1, .18)
    time.sleep(1.25)
    press(wait=1.55)            # Pack and power flow
    press(1024, .58)
    press(256)
    turn(1)
    press(wait=.55)             # Drive
    d.key("space")              # Resume the paused lane replay
    time.sleep(4.35)
    press(2048, 2.1)
    d.key("space")
    press(2, .73)
    press(2048, .52)
    press(2048, .86)
    press(wait=1.95)            # Efficiency
    turn(2, 1.25)
    press(wait=1.65)
    press(wait=1.82)
    turn(2, .86)
    press(wait=1.52)
    press(wait=1.98)
    press(4, .95)               # Back to contours
    press(128, 2.1)             # MAP


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else "build/wayline-motion.mp4")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder, run(Path(folder), "--lane") as d:
        cmd = [os.environ.get("FFMPEG", "ffmpeg"), "-v", "error", "-f", "x11grab",
               "-framerate", "30", "-draw_mouse", "0", "-video_size", "1440x540",
               "-i", os.environ["DISPLAY"], "-an", "-c:v", "libx264", "-preset", "veryfast",
               "-threads", "3", "-crf", "16", "-pix_fmt", "yuv420p", "-movflags", "+faststart",
               "-y", str(output)]
        process = subprocess.Popen(cmd, stdin=subprocess.PIPE)
        try:
            tour(d)
            assert d.proc.poll() is None
        finally:
            if process.poll() is None:
                process.communicate(b"q\n", timeout=25)
            if process.returncode:
                raise RuntimeError("ffmpeg recording failed")
    subprocess.run([cmd[0], "-v", "error", "-xerror", "-i", str(output), "-f", "null", "-"], check=True)
    print("PASS native cockpit tour", output, output.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
