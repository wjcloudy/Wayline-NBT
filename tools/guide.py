"""Build the README walkthrough from the actual simulator and handset tests.

Never capture a real phone or a live head unit. Copy only the allow-listed PNGs.
The README outside the two bounded sections is hand-written.
"""
import argparse
import binascii
from io import BytesIO
from pathlib import Path
import struct
from typing import NamedTuple

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[1]
SCREENS = ROOT / "docs/screens"
ART = {
    "header": "Wayline beta for BMW i3 on NBT Manager, with the Android phone companion",
    "features": "Charging curve, efficiency by road speed and outside temperature, charger finder and Drive performance instruments",
}
NATIVE = {
    "drive-ice": "Drive with the Ice map and live instruments",
    "drive": "Drive in Ember with the map, tyre temperatures and a power trace",
    "settings": "Settings menu and colour theme preview",
    "pages": "All pages, arranged in four groups",
    "controls": "What the controller does on the Drive map",
    "instruments": "Drive instruments with power and recovery peaks",
    "car": "BMW i3 with battery charge and estimated range",
    "cabin": "Overhead cabin with the right-hand driver's seat heater on",
    "journey": "Journey with an upcoming exit and suggested lanes",
    "split": "Journey on the narrower BMW split screen",
    "battery": "Battery power and cell temperature history",
    "charging": "Charging curve, voltage spread and cell temperatures",
    "efficiency": "Learned efficiency by road speed and outside temperature",
}
PHONE = {
    "phone-start": "First launch on a phone without a paired car",
    "phone-pair": "Match the pairing codes while parked",
    "phone-link": "Paired phone with sharing switched off",
    "phone": "Live car readings on the phone planner",
    "offline-phone": "Prepare a map at home using Drive",
    "phone-upload": "UK map ready to send or install",
    "phone-dial": "Route from the iDrive controller",
    "phone-send": "Send an active phone trip",
    "phone-readings": "Phone controls for BMW readings",
    "phone-music": "Optional YouTube Music controls",
    "phone-plan": "Review a destination before calculating a phone route",
    "phone-live": "Live battery power, battery temperatures, tyre pressures and temperatures",
    "phone-navigation": "Default navigation app on this phone",
    "phone-journey": "Simulated navigation on the phone with an upcoming turn",
    "phone-chargers": "Charger list for the demo route",
    "phone-options": "Phone settings and car link",
}


class AutoCapture(NamedTuple):
    source: str
    size: tuple[int, int]
    alt: str


# Keep the UI test names separate from the stable links in the guide.
AUTO = {
    "navigation-1440": AutoCapture("guide-navigation-1440", (1440, 540),
                                   "Wayline navigation on the M40 with roadworks, speed limit, battery and range"),
    "navigation-960": AutoCapture("guide-navigation-960", (960, 540),
                                  "Wayline map in a narrower Android Auto viewport"),
    "map-drive": AutoCapture("guide-map-drive-1440", (1440, 540),
                            "Wayline map with arrival charge, live power, efficiency and green MAX speed estimate"),
    "map-shared": AutoCapture("guide-map-drive-960", (960, 540),
                             "The same M40 simulation with 960 pixels available to Wayline"),
    "map-narrow": AutoCapture("guide-map-drive-480", (480, 540),
                             "480 pixel map test with current and arrival charge, road limit and green MAX"),
    "map-stop": AutoCapture("guide-map-stop-960", (960, 540),
                           "Wayline map with expected battery level at the next planned charger"),
    "map-regen": AutoCapture("guide-map-regen-960", (960, 540),
                            "Wayline power panel during regeneration"),
    "charge-art": AutoCapture("charge-pane", (384, 384),
                              "Live i3 charge curve showing 41.1 kW and 18 minutes charging"),
    "tyre-art": AutoCapture("tyres-pane", (288, 288),
                            "Individual tyre pressures and temperatures while stopped"),
    "pack-art": AutoCapture("thermal-pane", (288, 288),
                            "Battery temperature spread with minimum, maximum and average"),
    "drive-art": AutoCapture("shared-pane", (384, 384),
                           "Power and range illustration with two peak marks and the last minute of power"),
    "widget-max": AutoCapture("panel-max-432", (432, 510),
                             "Android battery widget showing an estimated range speed of 60 mph for a shared stop"),
    "widget-trip": AutoCapture("panel-drive-432", (432, 510),
                               "Battery widget on a shared trip, 33 miles to go and about 41% on arrival"),
    "widget-car": AutoCapture("panel-solo-432", (432, 510),
                              "Battery widget without a route, showing power, pack voltage and cell temperatures"),
    "widget-charge": AutoCapture("panel-charge-432", (432, 510),
                                 "Charging widget at 41.1 kW with about 13 minutes to 80%"),
    "widget-trip-wide": AutoCapture("panel-drive-396", (396, 192),
                                    "Compact battery widget with arrival charge and miles to reserve"),
    "widget-charge-wide": AutoCapture("panel-charge-396", (396, 192),
                                      "Compact charging widget with time to target, cell temperature and voltage spread"),
}


def validate(name, data):
    """Catch empty renders, incomplete copies and the wrong display profile."""
    if len(data) < 4096 or not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError(f"{name} is missing a complete screenshot")
    pos = 8
    size = None
    while pos + 12 <= len(data):
        n, kind = struct.unpack_from(">I4s", data, pos)
        end = pos + n + 8
        if end + 4 > len(data) or binascii.crc32(data[pos + 4:end]) != struct.unpack_from(">I", data, end)[0]:
            raise ValueError(f"{name} contains a damaged PNG chunk")
        if pos == 8 and kind == b"IHDR":
            size = struct.unpack_from(">II", data, pos + 8)
        pos = end + 4
        if kind == b"IEND":
            break
    if not size or pos != len(data) or kind != b"IEND":
        raise ValueError(f"{name} is truncated")
    w, h = size
    if name in ART:
        valid = size == (2560, 1248 if name == "features" else 1024)
    elif name in AUTO:
        valid = size == AUTO[name].size
    elif name in NATIVE:
        valid = size == (960 if name == "split" else 1440, 540)
    else:
        valid = (w == 412 and h == 920) or (w == 1236 and 1100 <= h <= 7200)
    if not valid:
        raise ValueError(f"{name} unexpected capture size {w} × {h}")


def image(name, width):
    alt = AUTO[name].alt if name in AUTO else (NATIVE | PHONE | ART)[name]
    path = f"docs/screens/{name}.png"
    return f'<a href="{path}"><img alt="{alt}" src="{path}" width="{width}"></a>'


def pair(a, b, title, caption):
    return f"### {title}\n\n{caption}\n\n{image(a, 400)} {image(b, 400)}"


def replace(source, name, content):
    start, end = (f"<!-- wayline:{name}:{tag} -->" for tag in ("start", "end"))
    if source.count(start) != 1 or source.count(end) != 1 or source.index(start) > source.index(end):
        raise ValueError("Expected one README section for " + name)
    return source.split(start)[0] + start + "\n\n" + content.strip() + "\n\n" + end + source.split(end)[1]


def rounding_only(before, after):
    """Ignore a few RGB rounding differences between rasterisers, never a changed glyph."""
    if before.size != after.size or before.getchannel("A").tobytes() != after.getchannel("A").tobytes():
        return False
    histogram = ImageChops.difference(before.convert("RGB"), after.convert("RGB")).histogram()
    # Cap at 1,024 channel samples even on the 3 MP banners. Up to 16 may
    # differ by 2–5 levels. One stronger change always publishes the new file.
    changed = sum(n for i, n in enumerate(histogram) if i % 256)
    return (changed <= min(1024, before.width * before.height // 1000)
            and sum(n for i, n in enumerate(histogram) if i % 256 > 1) <= 16
            and not any(n for i, n in enumerate(histogram) if i % 256 > 5))


def stable_capture(name, target, data):
    """Keep the original PNG bytes when two verified captures look identical."""
    validate(name, data)
    if target.is_symlink():
        raise ValueError(f"Refusing a linked screenshot {target}")
    if not target.is_file():
        return data
    old = target.read_bytes()
    if data == old:
        return data
    with Image.open(BytesIO(data)) as source:
        current = source.convert("RGBA")
    try:
        validate(name, old)
        with Image.open(BytesIO(old)) as source:
            if source.getexif() or source.text:
                return data
            previous = source.convert("RGBA")
    except (OSError, ValueError):
        return data
    return old if rounding_only(previous, current) else data


def build(native, phone):
    files = {}
    for directory, names in ((native, NATIVE), (phone, PHONE), (phone, AUTO), (native.parent, ART)):
        for name in names:
            source_name = AUTO[name].source if name in AUTO else name
            source = directory / (source_name + ".png")
            if source.is_symlink() or not source.is_file():
                raise ValueError(f"Missing test capture {source}")
            target = SCREENS / (name + ".png")
            files[target] = stable_capture(name, target, source.read_bytes())
    doc = ROOT / "README.md"
    current = doc.read_text(encoding="utf-8")
    hero = image("header", 1200) + "<br>" + image("features", 1200) + "\n\n*Simulated i3 data. Map © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright).*"
    gallery = [
        "## Illustrated user guide\n\nOpen any screenshot to see it at full size. The examples use test data from the phone and iDrive simulators.",
        "### 1. Pair Wayline while parked\n\n**Already paired the NBT Manager app? Keep it paired. Wayline needs its own pairing as well.** It uses a separate key and one of [Manager’s four phone slots](https://github.com/NBTFoundry/manager/blob/main/PROTOCOL.md#L896-L904). You only need this for the phone link. Native BMW readings work without a phone.\n\nOn iDrive, open **NBT Manager → Settings → Pair a phone**. On Android, tap **Pair Wayline**. Use **Scan car QR code** on Android 10 or later to join the Wi-Fi, or connect manually. If wireless Android Auto already uses the car hotspot, keep that connection. Check the suggested network. Tap **Request code**. Compare all six digits, confirm on iDrive, then tap **Check confirmation** on the phone. Pairing leaves readings and automatic trip transfers off.",
        " ".join(image(n, 248) for n in ("phone-start", "phone-pair", "phone-link")),
        "### 2. See the car on your phone\n\nOn iDrive, choose **Wayline → Settings → Send car data**. On the phone, choose **Car link → Car readings → Read from iDrive**. Look for **Live** and compare the percentage with the car. All paired Manager phones with Companion access can read shared data. There’s no session timer. Stop sharing on iDrive or stop the service. Use **Keep widget live** for readings alongside another Android Auto app. Stale readings disappear. After a sustained disconnection, restart the widget link while parked.",
        " ".join(image(n, 248) for n in ("phone-readings", "phone-live", "phone")),
        "### 3. Put a map on iDrive\n\nOn the phone, open **Offline maps → Choose map files**. In Drive or Files, pick the original regional ZIP and optionally its matching WLG for offline routing. Select both at once or pick the ZIP first and then **Choose different map files** for the WLG. The phone checks the files against the signed map list. You can do this at home. To download the area directly, choose **Download a map instead**. Neither method needs a GitHub account.\n\nIn the parked car, connect to its Wi-Fi and tap **Send to iDrive**. Review the area and space needed before confirming. Keep iDrive awake and the transfer page open. After about 15 seconds, check **Settings → Map files** on iDrive. **Install on this phone** updates Wayline on Android and Android Auto separately. See [downloads, storage and USB](docs/Maps.md).",
        " ".join(image(n, 245) for n in ("offline-phone", "phone-upload")),
        "### 4. Choose where to start a trip\n\n**Settings → Phone navigation** sets the default app for new trips on your phone. You can also tap **Change** in the trip planner. Wayline gives spoken directions, or you can choose Google Maps and keep the charging plan in Wayline. This setting leaves the current trip and iDrive navigation alone.\n\nYou can try **Demo** on the phone without a car. The example route and charger counts are simulated.",
        " ".join(image(n, 195) for n in ("phone-options", "phone-navigation", "phone-journey", "phone-chargers")),
        "- **Phone first** — pick a destination and review the route. Once guidance starts and phone GPS is ready, open **Trip → Send to iDrive**. Automatic sending is optional.\n- **iDrive first** — end phone guidance, then tap **Car link → Navigate from iDrive → Start iDrive navigation**. Use **NAV** on the car. The car supplies GPS and the phone handles the online request. A matching WLG provides the offline fallback in automatic mode.\n- **Music** — choose Bluetooth audio in BMW iDrive. The optional **Car link → YouTube Music** session shares track details and playback controls.",
        " ".join(image(n, 195) for n in ("phone-plan", "phone-send", "phone-dial", "phone-music")),
        pair("pages", "controls", "5. Find a page", "Jog up to the menu, then turn and press. Turn left past Car for All pages. Hold OPTION for the current controls. Left or BACK returns one level."),
        pair("car", "cabin", "6. Check the car", "Press on Vehicle for tyre pressures and temperatures. Open Cabin for seat heat, then press for doors and boot. Dashes indicate missing or stale data."),
        pair("drive-ice", "drive", "Drive in Ice and Ember", "Change the colours in Settings. The same theme applies to road labels, instruments and the controller prompts."),
        pair("instruments", "journey", "7. Use Drive or Journey", "Jog right in Drive to swap between instruments and map. Turn on the map to zoom. The Drive map shows 60 seconds of power history. Jog Down to change instrument layout. Press MAP or NAV repeatedly to step through navigation pages. Journey adds a lane view where route data supports it."),
        pair("battery", "charging", "8. Monitor a charge", "Battery tracks recent power. Charging plots charge speed over time with battery temperatures and cell voltage spread. The charge target only affects estimates."),
        pair("efficiency", "split", "9. Review efficiency and split screen", "On Efficiency, press to change chart. The mint marker follows the car. Choose Training to see which cells you have driven in. [Read how speed, temperature and hills affect the estimate](docs/Efficiency.md). In Settings, Screen layout can reserve the right third for a BMW widget."),
        "### Android Auto\n\nOpen **Wayline Auto** for navigation or **Live i3**. The Android Auto host chooses the space each app gets. The images below use simulated readings. [Which screens can I use?](docs/AndroidAuto.md#what-appears-on-the-car-display)",
        "#### Live i3 instruments\n\nDrive shows the last 60 seconds of battery power. Charging shows a session curve. The other two pictures are available under **Battery details** when stopped. Android Auto lays out the surrounding text and controls.",
        " ".join(image(n, 194) for n in ("drive-art", "charge-art", "tyre-art", "pack-art")),
        "#### Wayline navigation\n\nWayline draws this map and its battery panel. Android Auto adds directions, arrival time and controls. The green **MAX** estimates the speed that would keep your planned reserve at the next stop. Follow signs and conditions. [Traffic example](docs/screens/navigation-1440.png) · [Compare map widths](docs/AndroidAuto.md#map-and-battery-widget)",
        image("map-drive", 800),
        "#### Battery widget\n\nThe same phone app includes **Wayline i3 battery**. On a shared trip the widget estimates charge on arrival. Without a route it shows pack voltage and cell temperatures. When charging it plots the charge curve and estimates time to target.",
        " ".join(image(n, 262) for n in ("widget-trip", "widget-car", "widget-charge")),
        "For background updates, choose **Car link → Car readings → Keep widget live** on the paired phone. You can add the widget to your Android home screen. A slot beside Google Maps on the i3 remains unverified. Wayline cannot draw on top of Google Maps in Android Auto. For an arrival estimate, [send the stop from Wayline](docs/Hybrid.md#hand-over-a-stop-from-wayline).",
        "**Compact layouts** show the trip or charging figures when there’s less room. [View the green MAX widget](docs/screens/widget-max.png).",
        " ".join(image(n, 396) for n in ("widget-trip-wide", "widget-charge-wide")),
        "*Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). [Full credits](NOTICE.md) · [All settings](docs/Settings.md) · [Troubleshooting](docs/ParkedTest.md).*",
    ]
    result = replace(replace(current, "hero", hero), "guide", "\n\n".join(gallery))
    files[doc] = result.encode("utf-8")
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", type=Path, default=ROOT / "build/guide/native")
    parser.add_argument("--phone", type=Path, default=ROOT / "android-auto/app/build/auto-checks")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    files = build(args.native, args.phone)
    changed = [p for p, data in files.items() if not p.is_file() or p.read_bytes() != data]
    if args.check and changed:
        raise SystemExit("Guide is stale: " + ", ".join(p.name for p in changed))
    for path in changed:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(files[path])
    print(f"PASS {len(NATIVE)+len(PHONE)+len(AUTO)} screenshots and both banners checked, {len(changed)} files updated")


if __name__ == "__main__":
    main()
