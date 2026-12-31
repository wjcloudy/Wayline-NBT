"""Build the phone-sized, offline setup reference from verified guide captures."""
from pathlib import Path
import re

from reportlab.lib.colors import HexColor
from reportlab.lib.utils import ImageReader
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas
from reportlab.lib.utils import simpleSplit

ROOT = Path(__file__).resolve().parents[2]
IMAGES = ROOT / "docs/screens"
FONT = ROOT / "android-auto/app/src/main/res/font"
DEST = ROOT / "output/pdf/Wayline-Start.pdf"
W, H, M = 440, 790, 23
WHITE, BODY, ICE, QUIET = "#F3FAFF", "#CEE1F4", "#79DCFF", "#9DBAD5"
CAR = re.search(r"^VER := ([\d.]+)", (ROOT / "Makefile").read_text(), re.M)[1]
PHONE = re.search(r"versionName\s+'([\d.]+)-auto'", (ROOT / "android-auto/app/build.gradle").read_text())[1]


def write():
    for face in ("regular", "semibold"):
        pdfmetrics.registerFont(TTFont(face, str(FONT / ("lato_" + face + ".ttf"))))
    DEST.parent.mkdir(parents=True, exist_ok=True)
    c = canvas.Canvas(str(DEST), pagesize=(W, H), pageCompression=1, invariant=True)
    c.setTitle("Wayline for BMW i3 | Quick start")
    c.setAuthor("Wayline")

    def label(x, y, s, size=15, colour=BODY, face="regular", end=False):
        width = pdfmetrics.stringWidth(s, face, size)
        assert (x - width if end else W - x - width) > 0, s
        c.setFillColor(HexColor(colour))
        c.setFont(face, size)
        (c.drawRightString if end else c.drawString)(x, H-y, s)

    def rule(y, start=M, end=W-M):
        c.setStrokeColor(HexColor("#285171"))
        c.setLineWidth(.65)
        c.line(start, H-y, end, H-y)

    def para(x, y, s, width, size=16, line=21, colour=BODY, face="regular"):
        for row in simpleSplit(s, face, size, width):
            assert pdfmetrics.stringWidth(row, face, size) <= width + .01, row
            label(x, y, row, size, colour, face)
            y += line
        return y

    def shot(name, x, y, w, limit, frame=True):
        src = ImageReader(str(IMAGES / (name + ".png")))
        a, b = src.getSize()
        scale = min(w/a, limit/b)
        h = b*scale
        x += (w-a*scale)/2
        w = a*scale
        c.saveState()
        if frame:
            p = c.beginPath()
            p.roundRect(x, H-y-h, w, h, 10)
            c.clipPath(p, stroke=0)
        c.drawImage(src, x, H-y-h, w, h, mask="auto")
        c.restoreState()
        if frame:
            c.setStrokeColor(HexColor("#497493"))
            c.setLineWidth(.7)
            c.roundRect(x, H-y-h, w, h, 10, stroke=1, fill=0)
        return y+h

    def start(index, title):
        key = "section" + str(index)
        c.bookmarkPage(key)
        c.addOutlineEntry(title, key)
        c.linearGradient(0, H, 0, 0, [HexColor("#102f50"), HexColor("#07192d"),
                                       HexColor("#030c18")], positions=[0, .27, 1])
        label(M, 32, "WAYLINE    /    BMW i3", 12, ICE, "semibold")
        label(W-M, 32, f"0{index}    /    07", 12, WHITE, end=True)
        rule(47)
        label(M, 87, title, 31, WHITE, "semibold")
        rule(748)
        label(M, 770, f"NBT {CAR}    /    Android {PHONE}", 12, QUIET)
        label(W-M, 770, "Beta    ·    Simulated screens", 11, QUIET, end=True)

    def section(y, title, copy, x=M, width=W-2*M):
        label(x, y, title, 18, ICE, "semibold")
        return para(x, y+23, copy, width, size=16, line=20) + 13

    def phone(index, title, intro, screen, steps, foot):
        start(index, title)
        y = para(M, 116, intro, W-2*M, 17, 22, WHITE) + 4
        top = y + 3
        bottom = shot(screen, M, top, 171, 629-top)
        for head, copy in steps:
            y = section(y+15, head, copy, 214, W-214-M)
        assert max(y-18, bottom) <= 642, (title, y, bottom)
        rule(650)
        end = para(M, 676, foot, W-2*M, 15, 19, QUIET)
        assert end <= 755, (title, end)
        c.showPage()

    start(1, "Set up your i3")
    shot("header", 0, 106, W, 178, frame=False)
    y = section(314, "1    In NBT Manager on Android",
                f"Open More → Downloads → Add file. Select wayline-{CAR}.nbt. Update Wayline in place. Check the developer fingerprint aac9 9184 8083 eb97. Stop if it differs.")
    y = section(y+10, "2    On iDrive",
                "Allow Car data and Diagnostics. Add Service for background readings, Files for maps and Companion for the phone link. Open Wayline and compare the readings with the dashboard.")
    y = section(y+10, "3    On your phone",
                f"Install Wayline-Auto-{PHONE}.apk to send maps and trips or see the car on Android. You can use the car dashboard without installing the APK.")
    assert y < 699, y
    rule(692)
    label(M, 712, "Beta. Use at your own risk. Park and stop other diagnostic readers.", 13, QUIET)
    label(M, 731, "Map © OpenStreetMap contributors   /   openstreetmap.org/copyright", 11, QUIET)
    c.linkURL("https://www.openstreetmap.org/copyright", (M, H-736, W-M, H-716))
    c.showPage()

    phone(2, "Pair Wayline once",
          "Already paired NBT Manager? Keep it paired. Wayline needs its own key and a second phone slot.",
          "phone-pair", [
              ("On iDrive", "Open NBT Manager → Settings → Pair a phone. Leave it open."),
              ("On Android", "Tap Pair Wayline. Scan the car QR code on Android 10+ or join Wi-Fi manually. Tap Request code."),
              ("On both screens", "Match all six digits. Confirm on iDrive, then tap Check confirmation on the phone.")
          ], "Wayline can suggest a network but cannot see another app’s pairing. Use your own car Wi-Fi. The local connection is unencrypted.")

    phone(3, "See live readings",
          "The car reads the sensors. Sharing with your phone is a separate choice.",
          "phone-live", [
              ("On iDrive", "Open Wayline → Settings. Check Car readings. Turn on Send car data."),
              ("On Android", "Go to Car link → Car readings → Read from iDrive. Check for Live and compare the charge percentage."),
              ("Under other apps", "Keep widget live lets the phone keep checking. Stop it from the notification.")
          ], "No timer. All paired phones with Companion access can read data. Turn off Send car data to end sharing. Minimising can leave it active.")

    phone(4, "Send an offline map",
          "In Offline maps, tap Download a map instead. For files already in Drive, tap Choose map files.",
          "phone-upload", [
              ("Choose files", "Use the r2 ZIP for roads, terrain and chargers. Keep it closed. Add the matching WLG for offline directions."),
              ("Send to iDrive", "Park and join car Wi-Fi. Check iDrive storage. Confirm the area and size. Keep the page open and the car awake."),
              ("Check the dates", "Wait 15 seconds. Open Settings → Map files in Wayline on iDrive.")
          ], "UK needs about 452 MiB, or 1.29 GiB with routing, plus working space. Install on this phone updates Android and Android Auto separately.")

    phone(5, "Choose where to start",
          "Phone navigation is a setting. It changes which app opens for new trips on the phone.",
          "phone-navigation", [
              ("Set the default", "In Settings → Phone navigation, choose Wayline or Google Maps and tap Save. iDrive stays as it is."),
              ("From Android", "Start a Wayline trip with a GPS fix. Tap Trip → Send to iDrive and confirm the transfer."),
              ("From iDrive", "End phone guidance. On Android choose Car link → Navigate from iDrive → Start iDrive navigation. Use NAV in the car.")
          ], "The companion works independently of projection. Android Auto controls its own layout and needs a trusted installation for in-car projection.")

    start(6, "Use the controller")
    end = shot("pages", M, 108, W-2*M, 152)
    y = section(end+32, "Find a page",
                "Press MENU for all pages. Turn to move, press to open. Jog up to the top menu and turn left to reach all pages. Jog left or press BACK to return one level.")
    y = shot("drive-ice", M, y+1, W-2*M, 152)
    y = section(y+32, "Try Drive",
                "Jog Down for Road or Panorama. Jog Right for the map. Turn left to zoom out. Repeat MAP or NAV to cycle pages. Hold OPTION for the Control guide.")
    assert y <= 684, y
    rule(680)
    label(M, 703, "Use the BMW instruments and approved navigation. Check", 14, QUIET)
    label(M, 722, "road signs and access independently. Map © OpenStreetMap contributors.", 11.5, QUIET)
    c.showPage()
    start(7, "Android Auto")
    y = section(121, "Live i3", "Open Wayline Auto for the last minute of power and recovery. During a charge, see the session curve.")
    for i, name in enumerate(("drive-art", "charge-art", "tyre-art")):
        end = shot(name, M+i*134, y, 126, 126, frame=False)
    y = section(end+29, "Wayline navigation", "Green MAX estimates a speed to keep your reserve. The red ring is a mapped limit. Follow road signs.")
    end = shot("map-drive", M, y-2, W-2*M, 148)
    y = section(end+28, "Using Google Maps instead", "Send a stop to Maps from Wayline. The floating card stays on the phone. A separate widget beside Maps is unconfirmed on the i3.")
    assert y <= 718, y
    label(M, 731, "Simulated map © OpenStreetMap contributors", 12, QUIET)
    c.showPage()
    c.save()
    print("Wrote", DEST)


if __name__ == "__main__":
    write()
