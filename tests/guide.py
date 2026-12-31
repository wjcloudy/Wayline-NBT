"""Capture the paused Linux simulator using the same knob protocol as the UI tests."""
from pathlib import Path
from tempfile import TemporaryDirectory

from window import PREVIEWS, run


def capture():
    # No BMW data, saved trips or clock-dependent phone requests are involved.
    with TemporaryDirectory() as tmp, run(Path(tmp), "--guide-still", "--lane", "--ember") as dial:
        dial.shot("journey", 2, .9)
        dial.push(2)
        dial.shot("pages", delay=.7)
        dial.push(4)
        dial.choose(4, 3)
        dial.shot("instruments", 15, .86)
        dial.push(2048)
        dial.shot("drive", 15, 1.1)
        dial.key("h")
        dial.shot("controls", delay=.8)
        dial.key("h")
    with TemporaryDirectory() as tmp, run(Path(tmp), "--guide-still", "--lane") as dial:
        dial.choose(4, 0)
        dial.shot("car", 0, .9)
        dial.choose(0, 2)
        dial.shot("cabin", 10, .85)
        dial.choose(2, 8)
        dial.shot("battery", 3, .85)
        dial.choose(8, 9)
        dial.shot("charging", 4, .85)
        dial.choose(9, 11)
        dial.shot("efficiency", 8, .85)
        dial.choose(11, 3)
        dial.push(2048)
        dial.shot("drive-ice", 15, 1.1)
    # Use the live menu structure with an empty file tree and synthetic input.
    with TemporaryDirectory() as tmp, run(Path(tmp), "--guide-still", demo=False, files=Path(tmp)) as dial:
        dial.push(8)
        dial.turn(25)
        dial.shot("settings", 12, .9)
    with TemporaryDirectory() as tmp, run(Path(tmp), "--guide-still", "--lane", "--compact") as dial:
        dial.shot("split", 2, .95)
    print("PASS simulated NBT screenshots in", PREVIEWS)


if __name__ == "__main__":
    capture()
