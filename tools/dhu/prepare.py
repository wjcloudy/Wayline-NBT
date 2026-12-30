"""Create the separate USB-only Wayline SIM APK source tree. Production stays untouched."""
from pathlib import Path
import hashlib
import json
import shutil

root = Path(__file__).resolve().parents[2]
source = root / "android-auto"
dest = root / "build/dhu/sim"
main = dest / "app/src/main"
pkg = main / "java/dev/wayline"
templates = root / "tools/dhu"
if not (root/"tests/data/london-oxford.json").is_file():
    raise SystemExit("Run in the Wayline checkout with its sample route and Android sources")
dest.mkdir(parents=True, exist_ok=True)
for name in ("settings.gradle", "gradle.properties", "build.gradle", "gradlew", "gradlew.bat"):
    shutil.copyfile(source/name, dest/name)
shutil.copytree(source/"gradle/wrapper",dest/"gradle/wrapper",dirs_exist_ok=True)
shutil.copytree(source/"app/src/main", main, dirs_exist_ok=True)
build = (source/"app/build.gradle").read_text(encoding="utf-8").replace(
    "'dev.wayline.autopreview'", "'dev.wayline.dhu'").replace("'0.81-auto'", "'0.81-dhu'")
if "'dev.wayline.dhu'" not in build or "'dev.wayline.autopreview'" in build:
    raise RuntimeError("Simulator must use a separate application ID")
(dest/"app/build.gradle").write_text(build,encoding="utf-8")
shutil.copyfile(templates/"AndroidManifest.xml", main/"AndroidManifest.xml")
for extra in ("Sim.java","SimActivity.java"):
    shutil.copyfile(templates/extra,pkg/extra)
# No Wi-Fi permissions, pairing or real car path are needed by the USB fixture.
# Drop the production resolver from the debug app instead of enabling its APIs.
shutil.copyfile(templates/"SimWifi.java",pkg/"NbtWifi.java")
test = dest/"app/src/test/java/dev/wayline"
test.mkdir(parents=True, exist_ok=True)
shutil.copyfile(templates/"SimUiTest.java", test/"SimUiTest.java")
raw = (root/"tests/data/london-oxford.json").read_bytes().replace(b"\r\n", b"\n")
route = json.loads(raw)
samples = templates/"oxford-limits.json"
if json.loads(samples.read_text(encoding="utf-8"))["fixture"] != hashlib.sha256(raw).hexdigest():
    raise ValueError("The road limits belong to a different route")
shutil.copyfile(samples, main/"assets/oxford-limits.json")
route["waypoints"] = [{"distance":0}, {"distance":0}]
(main/"assets/oxford.json").write_text(json.dumps(route),encoding="utf-8")


def edit(name, rules):
    path = pkg/(name+".java")
    text = path.read_text(encoding="utf-8")
    for before, after in rules:
        if text.count(before) != 1:
            raise RuntimeError(f"Check simulator integration for {name}: {before[:55]}")
        text = text.replace(before,after)
    path.write_text(text,encoding="utf-8")


drive = (pkg/"Drive.java").read_text(encoding="utf-8")
gps = drive[drive.index("            teslaChecked=-1;",drive.index("public int onStartCommand")):drive.index("            tick.run();")]
edit("Drive",[
    ('if(limitRoad!=road||limitRoute!=generation)resetLimits();',
     'if(limitRoad!=road||limitRoute!=generation)resetLimits();Sim.localLimits(this);'),
    ('new Intent(this,Main.class)','new Intent(this,SimActivity.class)'),
    (gps, """            HeadUnitFeed.watch(this,this);
            Sim.begin(this);
            receiveHeadUnit(HeadUnitFeed.current());
"""),
    ("ServiceInfo.FOREGROUND_SERVICE_TYPE_LOCATION","ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC"),
    ('if(!gps.isProviderEnabled(LocationManager.GPS_PROVIDER))status="Turn on phone location";',''),
    ('if(!autoSimulation)NbtLink.update(this,out);',''),
    ('.put("speedBands",trim.bands())','.put("sampleHistory",true).put("speedBands",trim.bands())'),
    ('history.getString(airKey,null)','null'),
    ('if(autoSimulation||!airProfile.dirty','if(Sim.local()||autoSimulation||!airProfile.dirty'),
    ('void scan(){','void scan(){if(Sim.local()){Sim.sites(this);return;}'),
    ('void refreshAvailability(){','void refreshAvailability(){if(Sim.local()){Sim.reports(this);return;}'),
    ('void route(){','void route(){if(Sim.local()){Sim.resume(this);return;}'),
    ('void onDestroy(){','void onDestroy(){Sim.stop(this);'),
    ('android.widget.Toast.makeText(this,"Allow precise location and notifications on your phone"', 'Sim.error(e);android.widget.Toast.makeText(this,"Wayline SIM could not load its sample trip"'),
])
edit("HeadUnitFeed",[
    ('return NbtLink.paired(c)&&NbtLink.prefs(c).getBoolean(ENABLED,false);','return true;'),
    ('if(!NbtLink.paired(c))return "Pair the car in BMW iDrive";',''),
    ('"Live iDrive · SME"','"NBT SIM · SME"'),
    ('HuReading h=read(NbtLink.connect(c));','HuReading h=Sim.pull();'),
    ('"On iDrive, select Settings → Send car data"','"Waiting for NBT simulator"'),
    ('complete(token,null,NbtLink.explain(ex))','complete(token,null,"Waiting for the USB test link")'),
])
edit("AutoJourney",[
    ('Send short route sections to Valhalla for this trip? Limits can miss variable or temporary signs.',
     'Use the saved speed limits for this replay? No route sections will be sent.'),
])
edit("AutoStops",[
    ('private int filter,page,sequence;','int filter,page,sequence;'),
    ('private void choose(JSONObject','void choose(JSONObject'),
])
edit("AutoMap",[
    ('area=new Rect(r);queue();','area=new Rect(r);Sim.area(r);queue();'),
    ('if(watching||stopped||','if(Sim.local()||watching||stopped||'),
    ('if(!Position.valid(last,SystemClock.elapsedRealtime()))return null;', 'if(Sim.local())return Sim.origin();\n        if(!Position.valid(last,SystemClock.elapsedRealtime()))return null;'),
    ('painter.draw(c,frame,tiles);','painter.draw(c,frame,tiles);Sim.surface(c);'),
])
edit("AutoService",[
    ("home.update(data,g);","home.update(data,g);\n            Sim.observe(home,data,getCarContext().getCarService(ScreenManager.class));"),
    ('new Intent(c,Main.class)','new Intent(c,SimActivity.class)'),
])
edit("AutoHome",[
    ('"Wayline  ·  BMW i3"','"Wayline SIM  ·  BMW i3"'),
    ('if(nearby&&!location())','if(nearby&&!Sim.local()&&!location())'),
    ('void destination(AutoPlaces.Place p){','void destination(AutoPlaces.Place p){if(Sim.local()){toast("SIM · Start the Oxford replay on the phone");return;}'),
    ('void maps(Drive d){','void maps(Drive d){if(Sim.local()){toast("Maps handoff is off during the replay");return;}'),
])
edit("Network",[
    ("static volatile Transport transport=Network::download;","static volatile Transport transport=Sim::offline;"),
])
print("Built simulation sources in build/dhu/sim. No production sources changed.")
