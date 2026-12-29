"""Launch an extracted Linux source kit under a private X server."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import os
import subprocess as sp
import sys
import time
from PIL import ImageGrab, ImageChops


def run(root, width, editing):
    flags = ["--lane"] + (["--compact"] if width == 960 else [])
    env = dict(os.environ, WAYLINE_DESKTOP_PREFS=str(root / "prefs"))
    app = sp.Popen(["bash", "run.sh", *flags], cwd=root, env=env)
    try:
        wid = sp.check_output(["xdotool", "search", "--sync", "--onlyvisible", "--name", "Wayline"],
                              timeout=10).splitlines()[0]
        sp.check_call(["xdotool", "windowfocus", wid])
        geometry = sp.check_output(["xdotool", "getwindowgeometry", "--shell", wid], text=True)
        dims = dict(line.split("=", 1) for line in geometry.splitlines() if "=" in line)
        assert int(dims["WIDTH"]) == width and int(dims["HEIGHT"]) == 540, geometry
        x, y = int(dims["X"]), int(dims["Y"])

        def screen():
            time.sleep(.65)
            picture = ImageGrab.grab(xdisplay=env["DISPLAY"]).crop((x, y, x + width, y + 540))
            assert app.poll() is None and picture.getcolors(256) is None
            return picture

        before = screen()
        if editing:
            for key in ("o", "Return", "Right", "Return", "BackSpace"):
                sp.check_call(["xdotool", "key", key])
                time.sleep(.18)
            after = screen()
            difference = ImageChops.difference(before, after)
            assert difference.crop((355, 351, 470, 464)).getbbox()
            assert difference.crop((1000, 350, 1106, 435)).getbbox()
        sp.check_call(["xdotool", "key", "Escape"])
        assert app.wait(timeout=6) == 0
        print(f"PASS extracted Linux demo {width} x 540, input and exit", flush=True)
    finally:
        if app.poll() is None:
            app.kill()
            app.wait()


def main():
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    with TemporaryDirectory() as temp:
        root = Path(temp) / "Wayline-i3"
        with ZipFile(sys.argv[1]) as kit:
            for info in kit.infolist():
                if not info.filename.startswith("Wayline-i3/") or ".." in Path(info.filename).parts:
                    raise ValueError("Unexpected path in developer kit")
            assert kit.getinfo("Wayline-i3/build/wayline").external_attr >> 16 & 0o100
            kit.extractall(temp)
        (root / "build/wayline").chmod(0o755)
        assert (root / "previews/auto/media/finder.js").is_file()
        assert (root / "docs/AndroidAuto.md").is_file()
        run(root, 1440, True)
        run(root, 960, False)


if __name__ == "__main__":
    main()
