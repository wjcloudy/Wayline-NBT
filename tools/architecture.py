"""Build the static Wayline i3 architecture sheets. Requires reportlab and pypdf."""
from pathlib import Path
import os
from reportlab.pdfgen.canvas import Canvas
from reportlab.pdfbase import pdfmetrics as fonts
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.colors import HexColor
from pypdf import PdfReader

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "output/pdf/Wayline-i3-architecture.pdf"
OUT.parent.mkdir(parents=True, exist_ok=True)
W, H = 960, 633
INK, TEXT, NOTE, LINE = "#F3F8FF", "#DAE7F6", "#ADC4DF", "#304766"
BASE, FIELD, BRIGHT = "#081421", "#102236", "#15314A"
BLUE, ICE, GREEN, GOLD = "#79BCFF", "#79DBFA", "#69E1C3", "#FFCC84"
for key, name, alt in (("book", "segoeui", "DejaVuSans"), ("bold", "seguisb", "DejaVuSans-Bold")):
    path = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts" / (name + ".ttf")
    if not path.exists():
        path = Path("/usr/share/fonts/truetype/dejavu") / (alt + ".ttf")
    fonts.registerFont(TTFont(key, str(path)))

# Each sheet follows the data left to right. Controls travel separately.
PAGES = [
    dict(title="Wayline in Android Auto", tag="ANDROID AUTO", engine="Wayline Auto",
         desc="The phone draws the map. The BMW supplies vehicle readings and displays Android Auto.",
         inputs=[
             ("gps", "Phone GPS and local files", "Position, speed and bearing", "UK road pack and chargers"),
             ("web", "Phone internet", "OSRM routes and lanes", "Valhalla limits*, TomTom traffic*"),
             ("bat", "BMW i3 sensors", "Wayline NBT Full in background", "Manager Companion via Wi-Fi")],
         device="phone", host="ON THE PHONE",
         steps=[("Navigation", "Match GPS to the route", "Draw roads, signs and turns"),
                ("Energy and charging", "Combine battery and route", "Predict arrival and plan stops")],
         link="Projection", out="screen", end="ON THE BMW", display="Foundry receiver",
         sections=[("Android Auto", "Map, turns and ETA", "Full screen or split view"),
                   ("Car data", "Charge, range and tyres", "when the feed is fresh")],
         control=("iDrive knob", "Foundry receiver", "Android Auto focus", "Wayline action"),
         note="The design uses one car Wi-Fi link for both projection and the paired feed. No dongle is required.",
         test="The service and receiver controls passed bench tests separately. Wireless operation in the i3 is unverified.",
         footer="* Optional services. Operator feeds supply availability. The EV feed excludes GPS."),
    dict(title="Wayline native on NBT EVO", tag="NATIVE NBT", engine="Wayline NBT",
         desc="The head unit runs navigation locally. The phone prepares new routes and sends updates.",
         inputs=[
             ("gps", "BMW GPS and sensors", "Position, range, outside temp.", "Full adds pack and tyre data"),
             ("file", "BMW local storage", "Wayline UK roads and chargers", "Up to three saved routes"),
             ("phone", "Wayline on the phone", "OSRM route, traffic and stops", "Manager Files via car Wi-Fi")],
         device="chip", host="ON THE BMW",
         steps=[("Native navigation", "Match BMW GPS to the route", "Use phone progress if needed"),
                ("Vehicle service", "Read the car with consent", "Predict energy and range")],
         link="Local", out="screen", end="ON THE BMW", display="iDrive display",
         sections=[("Navigation", "Local vector map", "Turns, lanes and stops"),
                   ("Vehicle pages", "Battery and charge curve", "Tyres and temperatures")],
         control=("iDrive knob", "NBT Manager", "Wayline native UI", "Select or go back"),
         note="A saved route works offline with installed maps. New routes and live reports need the phone.",
         test="Linux desktop tested. Check GPS access and optional diagnostic permissions on the parked i3.",
         footer="Core reads standard BMW data. Full adds read-only battery and wheel diagnostics where supported."),
    dict(title="Wayline on the phone", tag="ANDROID", engine="Wayline Android",
         desc="The phone can navigate on its own or send a trip to the native BMW app.",
         inputs=[
             ("gps", "Android location", "GPS position and speed", "Network position as a fallback"),
             ("web", "Maps and routes", "OpenFreeMap and local samples", "OSRM routes and rerouting"),
             ("bat", "Optional i3 feed", "Wayline NBT Full service", "Manager Companion via Wi-Fi")],
         device="phone", host="ON THE PHONE",
         steps=[("Trip planner", "Search places and chargers", "Review route and charge stops"),
                ("Live guidance", "Monitor arrival charge", "Add limits and traffic if enabled")],
         link="Local", out="phone", end="ON THE PHONE", display="Phone screen",
         sections=[("Drive", "Map, voice and turns", "Traffic and charging"),
                   ("Review", "Energy and efficiency", "Pack and cell readings")],
         control=("Phone input", "Wayline trip", "Optional Wi-Fi sync", "Native NBT files"),
         note="Sending a trip to the BMW and reading car data are separate settings. Each can run on its own.",
         test="Full offline maps for Android Auto and NBT are installed separately. The phone screen uses its own tile source.",
         footer="With no fresh battery reading, treat charge predictions as unavailable. Live reports need connectivity."),
    dict(title="Google Maps with Wayline", tag="MAPS HANDOFF", engine="Two apps",
         desc="Choose a stop in Wayline. Maps guides there while Wayline tracks its own energy estimate.",
         inputs=[
             ("gps", "Android location", "Maps selects a position source", "Wayline uses the phone fix"),
             ("pin", "Google Maps + destination", "Google roads and traffic", "Wayline sends a place or stop"),
             ("bat", "Optional i3 feed", "Wayline NBT Full via Wi-Fi", "Manager Companion to Wayline")],
         device="phone", host="ON THE PHONE",
         steps=[("Google Maps", "Choose route and ETA", "Generate turns and signs"),
                ("Wayline trip", "Use the paired BMW feed", "Estimate on its own route")],
         link="Maps only", out="screen", end="ON THE BMW", display="Android Auto",
         sections=[("Google Maps", "Google map and turns", "Google travel time"),
                   ("Other cards", "Android Auto chooses", "media and widgets")],
         control=("iDrive knob", "Foundry receiver", "Android Auto focus", "Google Maps"),
         note="Wayline shares a stop. Changing the destination in Maps does not update the Wayline trip.",
         test="The phone can show an energy card. Availability and placement of car widgets depend on the Android Auto host.",
         footer="The optional i3 feed is for Wayline. It does not supply battery readings to Google Maps."),
    dict(title="Desktop Head Unit replay", tag="SIMULATION", engine="Wayline SIM",
         desc="A Linux simulation supplies i3 readings. A real Android phone projects to Google's desktop receiver.",
         inputs=[
             ("gps", "Saved UK route", "London to Oxford turns", "Simulated position and speed"),
             ("file", "Phone test files", "Offline M40 vector roads", "Saved limits and test incidents"),
             ("chip", "Linux NBT in WSL", "Simulated i3 battery and tyres", "USB bridge sends EV1 and TY1")],
         device="phone", host="ON THE PIXEL",
         steps=[("Isolated SIM app", "Decode the simulated feed", "Run the real charge planner"),
                ("Android Auto", "Render the Wayline map", "Supply turns and host controls")],
         link="USB", out="screen", end="ON THE PC", display="Google DHU",
         sections=[("1440 × 540", "Rotary navigation", "Full and split panes"),
                   ("Test scenarios", "Low battery or charging", "Lost feed and roadworks")],
         control=("PC keyboard", "DHU rotary mode", "Android Auto focus", "Wayline action"),
         note="This checks the phone and display. The replay uses simulated GPS and car data, with no dongle.",
         test="It does not test BMW diagnostics, QNX or the wireless receiver. The real controller decoder is tested separately.",
         footer="DHU = Desktop Head Unit. USB carries the test feed and projection over separate connections."),
    dict(title="Wayline beside projected navigation", tag="RECEIVER PROTOTYPE", engine="Side panel",
         desc="A bench test for a separate BMW panel. Android Auto would keep its own navigation and music area.",
         inputs=[
             ("pin", "Navigation status", "Synthetic turns and stop distance", "Pinned NBT receiver decoder"),
             ("bat", "WSL i3 simulation", "Fresh battery and BMW range", "Power, air and cell readings"),
             ("chip", "Energy assumptions", "Usable energy and efficiency", "No route geometry required")],
         device="chip", host="ON THE TEST PC",
         steps=[("First stop", "Check guidance is active", "Require a fresh distance"),
                ("Wayline estimate", "Project charge at that stop", "Clear on reroute or loss")],
         link="Render", out="screen", end="BENCH OUTPUT", display="432 × 540",
         sections=[("Driving", "BMW range and charge", "Next stop estimate"),
                   ("Charging", "Power and cell spread", "Battery temperature")],
         control=("iDrive knob", "Foundry receiver", "Android Auto focus", "No panel input"),
         note="Separate screen space would have to be reserved by the receiver. The panel is read-only.",
         test="Real Maps distance reports and simultaneous composition on NBT EVO still need an in-car test.",
         footer="The tested decoder reads distance to the first reported stop. It does not supply a complete Google route."),
    dict(title="Live i3 energy inside Google Maps", tag="PROPOSED INTEGRATION", engine="EV receiver",
         desc="The receiver would supply live energy to Maps. Google would calculate the route and charging stops.",
         inputs=[
             ("bat", "BMW battery", "Verified live usable energy", "Capacity, freshness and consent"),
             ("file", "i3 charging profile", "UK connector types and limits", "Time at different charge rates"),
             ("chip", "Energy calibration", "Vehicle mass and efficiency", "Speed and temperature effects")],
         device="chip", host="RECEIVER WORK",
         steps=[("i3 configuration", "Advertise EV capabilities", "Supply the energy model"),
                ("Live readings", "Update available energy", "Stop on stale readings")],
         link="If accepted", out="screen", end="PROJECTED APP", display="Maps",
         sections=[("Maps route and GPS", "Battery on arrival", "Charging stops"),
                   ("Manual fallback", "Enter starting charge", "if the profile allows")],
         control=("iDrive knob", "Foundry receiver", "Android Auto focus", "Google Maps"),
         note="The inspected Foundry release sets petrol and clears connectors. It sends no battery data.",
         test="The current Wayline service feeds Wayline apps only. Google support for this UK i3 remains unverified.",
         footer="Check Battery predictions in the Google Maps vehicle profile for the manual option.")
]

c = Canvas(str(OUT), pagesize=(W,H), pageCompression=1, invariant=1)
c.setTitle("Wayline | BMW i3 app architecture")
c.setAuthor("Wayline")
c.setSubject("GPS, map, vehicle and controller paths in Wayline, plus receiver concepts")

def label(x,y,text,pt=14,col=TEXT,bold=False,limit=950,align="left"):
    font = "bold" if bold else "book"
    while fonts.stringWidth(text,font,pt)>limit and pt>10.75:
        pt-=.25
    if fonts.stringWidth(text,font,pt)>limit:
        raise ValueError((text,limit,pt))
    c.setFillColor(HexColor(col))
    c.setFont(font,pt)
    (c.drawCentredString if align=="center" else c.drawRightString if align=="right" else c.drawString)(x,H-y,text)

def rect(x,y,w,h,col,stroke="",radius=11):
    c.setFillColor(HexColor(col))
    c.setLineWidth(1)
    if stroke:
        c.setStrokeColor(HexColor(stroke))
    c.roundRect(x,H-y-h,w,h,radius,fill=1,stroke=int(bool(stroke)))

def line(x,y,x1,y1,col=LINE,weight=1):
    c.setLineWidth(weight)
    c.setStrokeColor(HexColor(col))
    c.line(x,H-y,x1,H-y1)

def arrow(x,end,y,col):
    line(x,y,end,y,col,1.7)
    for dy in (-4.5,4.5):
        line(end-5.5,y+dy,end,y,col,1.7)

def icon(name,x,y,col):
    c.saveState()
    c.translate(x,H-y)
    c.scale(1,-1)
    c.setLineWidth(1.65)
    c.setStrokeColor(HexColor(col))
    r,box,ln=c.circle,c.roundRect,c.line
    if name=="gps":
        r(12,12,8)
        r(12,12,2.4)
        for ax,ay in ((0,1),(1,0),(0,-1),(-1,0)):
            ln(12+ax*6,12+ay*6,12+ax*11,12+ay*11)
    elif name=="web":
        r(12,12,10)
        c.ellipse(7.6,2,16.4,22)
        ln(2,12,22,12)
        ln(4,6.5,20,6.5)
        ln(4,17.5,20,17.5)
    elif name=="bat":
        box(1,6,20,12,2)
        ln(23,10,23,14)
        for k in (5,9,13):ln(k,9,k,15)
    elif name=="phone":
        box(5,1,14,22,3)
        ln(10,20,14,20)
        ln(11,4,13,4)
    elif name=="screen":
        box(0,3,24,15,2.5)
        ln(7,22,17,22)
        ln(12,18,12,22)
        ln(4,14,7,11)
        ln(7,11,13,11)
        ln(13,11,17,7)
    elif name=="file":
        box(3,2,18,20,2.5)
        for k in (7,12,17): ln(7,k,16 if k!=17 else 13,k)
    elif name=="pin":
        r(12,9,3)
        p=c.beginPath()
        p.moveTo(12,23)
        p.curveTo(7,17,3,13,3.5,9)
        p.curveTo(4,-1.5,20,-1.5,20.5,9)
        p.curveTo(21,13,17,17,12,23)
        c.drawPath(p)
    elif name=="chip":
        box(4,4,16,16,2)
        box(8,8,8,8,1)
        for k in (8,12,16):
            ln(k,1,k,4)
            ln(k,20,k,23)
            ln(1,k,4,k)
            ln(20,k,23,k)
    c.restoreState()

def node(x,y,w,name,host,title,info,accent):
    rect(x,y,w,300,FIELD,LINE)
    rect(x+1,y+1,w-2,78,BRIGHT,radius=10)
    rect(x+1,y+60,w-2,20,BRIGHT,radius=0)
    icon(name,x+17,y+27,accent)
    label(x+54,y+28,host,11.5,accent,True,w-63)
    label(x+54,y+56,title,20,INK,True,w-65)
    for i,(head,one,two) in enumerate(info):
        yy=y+109+104*i
        if i:line(x+17,yy-24,x+w-17,yy-24)
        label(x+18,yy,head,16.5,accent,True,w-30)
        label(x+18,yy+25,one,15,TEXT,False,w-28)
        label(x+18,yy+46,two,15,TEXT,False,w-28)

def sheet(index,m):
    rect(0,0,W,H,BASE,radius=0)
    c.setLineCap(1)
    c.setLineJoin(1)
    label(34,35,"WAYLINE   /   BMW i3     +     NBT EVO",12,ICE,True)
    label(W-34,35,f"{m['tag']}      /      {index:02d}   of   {len(PAGES):02d}",12,NOTE,True,380,"right")
    label(32,78,m["title"],31,INK,True,890)
    label(34,106,m["desc"],16,TEXT,False,892)
    y=142
    for i,(glyph,head,one,two) in enumerate(m["inputs"]):
        colour=[BLUE,ICE,GREEN][i]
        t=y+105*i
        rect(34,t,276,90,FIELD,LINE)
        icon(glyph,47,t+13,colour)
        label(81,t+30,head,16.5,colour,True,219)
        label(49,t+55,one,14.5,TEXT,False,246)
        label(49,t+75,two,14.5,TEXT,False,246)
        arrow(314,358,t+45,colour)
    node(364,y,239,m["device"],m["host"],m["engine"],m["steps"],ICE)
    yy=273 if index==4 else y+150
    label(649,yy-11,m["link"],12.5,ICE,True,82,"center")
    arrow(608,689,yy,ICE)
    node(695,y,231,m["out"],m["end"],m["display"],m["sections"],GREEN)
    line(34,461,926,461)
    label(35,492,"TRIP SYNC" if index==3 else "CONTROLS",11.5,NOTE,True)
    for i,(x,s) in enumerate(zip((205,393,615,839),m["control"])):
        label(x,492,s,14.5,INK,True,[153,149,191,170][i],"center")
    for a,b in ((285,310),(476,502),(719,746)):arrow(a,b,487,BLUE)
    line(34,511,926,511)
    label(34,544,m["note"],16.25,INK,True,892)
    label(34,569,m["test"],14.25,NOTE,False,892)
    label(34,609,m["footer"],12,NOTE,False,890)
    c.showPage()

for number,page in enumerate(PAGES,1):
    sheet(number,page)
c.save()
pdf=PdfReader(OUT)
assert len(pdf.pages)==len(PAGES)
for i,page in enumerate(pdf.pages):
    assert not page.get("/Annots") and PAGES[i]["engine"] in page.extract_text()
print(f"Checked {len(pdf.pages)} static architecture sheets")
