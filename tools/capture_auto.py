"""Update the offline walkthrough from local AndroidX and Linux test output."""
import argparse
import json
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[1]
IMAGES = ["navigation-1440", "navigation-i3-1440", "navigation-960", "navigation-680",
          "navigation-i3-960", "navigation-i3-680", "oxford-1440", "oxford-960", "oxford-800",
          "oxford-i3-800", "air-study", "widget", "offline", "phone", "charge-card", "connection"]
NATIVE = ["sharing", "send-data"]
DATA = "finder.js"


def capture(android):
    folder = android / "app/build/auto-checks"
    out = ROOT / "previews/auto/media"
    out.mkdir(parents=True, exist_ok=True)
    samples = json.loads((folder / "finder.json").read_text(encoding="utf-8"))
    for scenario in ("low", "unknown"):
        samples.update(json.loads((folder / f"finder-{scenario}.json").read_text(encoding="utf-8")))
    assert set(samples) == {"live", "busy", "unknown", "lost", "added", "addedUnknown", "low", "topUp"}
    for sample in samples.values():
        assert set(sample) == {"title", "line", "message", "actions", "live", "fits",
                               "now", "arrival", "minutes", "target"}
        assert "Test CCS" in sample["title"]
        assert set(sample["actions"]) <= {"Add stop", "Remove", "Route here"}
    assert samples["live"]["fits"] and not samples["busy"]["fits"]
    assert "No charge needed" in samples["added"]["line"]
    assert not samples["lost"]["live"] and "arrival" not in samples["lost"]["line"]
    assert "Availability unknown" in samples["unknown"]["line"]
    assert "Availability unknown" in samples["addedUnknown"]["line"]
    assert samples["topUp"]["target"] > samples["topUp"]["arrival"] >= 0
    assert samples["topUp"]["minutes"] > 0 and samples["low"]["now"] == 25
    for name in IMAGES + NATIVE:
        source = (folder if name in IMAGES else ROOT / "previews") / (name + ".png")
        if source.is_symlink() or not source.is_file():
            raise ValueError(source)
        shutil.copyfile(source, out / source.name)
    data = json.dumps(samples, ensure_ascii=True, indent=2).replace("<", r"\u003c")
    (out / DATA).write_text("const finder = " + data + ";\n", encoding="utf-8")
    print("Captured", len(samples), "template states and", len(IMAGES + NATIVE), "test renders")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("android", nargs="?", type=Path, default=ROOT / "android-auto")
    capture(parser.parse_args().android)
