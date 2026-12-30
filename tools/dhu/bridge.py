"""Windows localhost bridge for an isolated Google DHU and simulated i3."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import socket
import socketserver
import subprocess as sp
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / "build/dhu"
LIVE = BASE / "live"
UI = BASE / "shots"
CONTROL = LIVE / "controller"
PORT = 42751
WAYLINE = "dev.wayline.dhu"
APK = BASE / "sim/app/build/outputs/apk/debug/app-debug.apk"
if not APK.is_file():
    APK = ROOT / "release/dhu/Wayline-0.82-SIM-debug.apk"
DHU = BASE / "google-2.1/desktop-head-unit.exe"
PROFILE = ROOT / "tools/dhu/i3.ini"
PROFILES = ("low", "high", "charge", "lost")
SCENES = ("approach", "motorway", "lanes", "city", "drive", "hold", "start", "fork")
VIEWS = ("map", "finder", "page2", "filters", "detail", "full", "unknown", "options", "nearby", "battery",
         "car", "arrow", "back", "apply", "remove", "search", "trip", "energy", "overview", "wheels",
         "conditions", "session", "tools", "range", "efficiency", "air", "learning", "pack", "directions", "display", "traffic", "clearroad", "camera")
ADB = shutil.which("adb") or "adb"
LOCK = threading.RLock()


def put(path, text):
    with LOCK:
        tmp = path.with_name(path.name + ".writing")
        tmp.write_text(text, encoding="utf-8")
        for attempt in range(20):
            try:
                tmp.replace(path)
                return
            except PermissionError:
                time.sleep(.025)
        raise OSError("Cannot update " + path.name)


def read(path):
    try:
        return path.read_text(encoding="utf-8").strip()
    except OSError:
        return ""


def adb(*args, check=True, timeout=12):
    r = sp.run([ADB, "-d", *args], capture_output=True, encoding="utf-8", errors="replace",
               timeout=timeout, creationflags=getattr(sp, "CREATE_NO_WINDOW", 0))
    if check and r.returncode:
        raise RuntimeError((r.stderr or r.stdout).strip()[:350])
    return r.stdout.strip()


def maps(active):
    # Only remove the exact, ephemeral forwards owned by this launcher.
    if active:
        reverse = "tcp:%d" % PORT
        if any(reverse == s.split()[-2] for s in adb("reverse","--list").splitlines() if len(s.split()) >= 3):
            raise RuntimeError("The simulation's reverse port is in use. Stop the other session first.")
        adb("reverse", "--no-rebind", reverse, reverse)
        try:
            port = int(adb("forward", "--no-rebind", "tcp:0", "tcp:5277"))
        except Exception:
            adb("reverse", "--remove", reverse, check=False)
            raise
        return port
    raise ValueError()


def unlink(port):
    reverse = "tcp:%d" % PORT
    if any(s.endswith(reverse+" "+reverse) for s in adb("reverse","--list",check=False).splitlines()):
        adb("reverse","--remove",reverse,check=False)
    if any(s.endswith("tcp:%d tcp:5277" % port) for s in adb("forward","--list",check=False).splitlines()):
        adb("forward","--remove","tcp:%d" % port,check=False)


def change(value):
    if value in PROFILES:
        put(LIVE/"profile", value)
    elif value in SCENES:
        put(LIVE/"scene", value)
    elif value in VIEWS:
        put(LIVE/"view", str(time.time_ns())+" "+value)
    elif value != "read":
        raise ValueError("Unknown fixture")


def payload():
    profile, scene = read(LIVE/"profile"), read(LIVE/"scene")
    now = int(time.time())
    page = read(LIVE/"page.txt") if profile != "lost" else ""
    match = re.search(r"^text\tWayline EV1 (\d+) ", page, re.M)
    if not match or not 0 <= now-int(match.group(1)) < 7:
        page = ""
    view = read(LIVE/"view").split()
    message = {}
    if len(view)==2 and view[0].isdigit() and view[1] in VIEWS and 0 <= time.time_ns()-int(view[0]) < 8_000_000_000:
        message = {"view":view[1], "request":view[0]}
    return {**message, "v":1, "utc":now, "page":page+"\n" if page else "", "profile":profile, "scene":scene}


class Reader(socketserver.StreamRequestHandler):
    def handle(self):
        self.connection.settimeout(2)
        try:
            msg = json.loads(self.rfile.readline(2048))
            if not isinstance(msg,dict) or msg.get("v") != 1:
                return
            change(msg.get("action","read"))
            # No phone identifiers, location, destination, account or notification data.
            state = {k:v for k,v in msg.items() if k in (
                "soc","source","temp","delta","outside","wheel","kw","screen","width","height","trip",
                "left","top","road","visibleWidth","visibleHeight","summary","edit","via","planned","lane","dist","speed","charging",
                "limit","limitUnit","rangeMax","sign","traffic",
                "chargerCount","arrival","hardware","miles","live","error","scene","target","plan","turn")
                and type(v) in (int,bool,str,float) and len(str(v)) < 128}
            state["receipt"] = int(time.time())
            put(LIVE/"phone.json", json.dumps(state))
            self.wfile.write((json.dumps(payload(),separators=(",",":"))+"\n").encode("utf-8"))
        except (TimeoutError, ValueError, OSError, AttributeError):
            return


def host():
    token = read(LIVE/"host.id")
    CONTROL.mkdir(exist_ok=True)
    UI.mkdir(exist_ok=True)
    if not token or adb("get-state") != "device":
        raise RuntimeError("Connect one USB debugging phone and authorise this computer")
    with socketserver.ThreadingTCPServer(("127.0.0.1",PORT), Reader) as listener:
        listener.daemon_threads = True
        port = maps(True)
        thread = threading.Thread(target=listener.serve_forever,daemon=True)
        thread.start()
        process = log = None
        start = time.monotonic()
        def projection(launch):
            nonlocal process,log
            if process is not None and process.poll() is None:
                try:
                    process.stdin.write(b"quit\n")
                    process.stdin.flush()
                    process.wait(6)
                except (sp.TimeoutExpired, OSError):
                    if process.poll() is None:
                        process.terminate()
                        process.wait(5)
            if log:
                log.close()
            log = process = None
            if not launch:
                return
            log = (LIVE/"projection.log").open("wb")
            process = sp.Popen([str(DHU), "--adb="+str(port), "-c", str(PROFILE)],
                cwd=UI,stdin=sp.PIPE,stdout=log,stderr=sp.STDOUT,
                creationflags=getattr(sp,"CREATE_NO_WINDOW",0))
            print("Desktop Head Unit", process.pid,flush=True)

        print("Simulator ready on USB",PORT,"DHU forward",port,flush=True)
        put(LIVE/"state","waiting")
        current = None
        try:
            while read(LIVE/"host.id")==token and time.monotonic()-start < 7080:
                for f in sorted(CONTROL.glob(token+"-*.txt")):
                    action = read(f)
                    if not action:
                        continue
                    f.unlink(missing_ok=True)
                    if action in ("project","close"):
                        projection(action=="project")
                    elif action in SCENES+PROFILES+VIEWS:
                        change(action)
                    elif process and process.poll() is None and re.fullmatch(
                            r"(?:night|day|dpad (?:up|down|left|right|click|back|rotate (?:left|right))|"
                            r"keycode (?:home|navigation|nav|search)|screenshot [a-z0-9_-]{1,50}\.png)",action):
                        try:
                            process.stdin.write((action+"\n").encode("ascii"))
                            process.stdin.flush()
                        except OSError:
                            print("DHU closed before",action,flush=True)
                state = None if process is None else process.poll()
                next_state = "waiting" if not process else ("running" if state is None else "ended "+str(state))
                if next_state!=current:
                    put(LIVE/"state",next_state)
                    print(next_state,flush=True)
                    current=next_state
                time.sleep(.12)
        finally:
            projection(False)
            listener.shutdown()
            unlink(port)
            put(LIVE/"state","stopped")


def send(action):
    token = read(LIVE/"host.id")
    if not re.fullmatch(r"[a-f0-9]{32}",token):
        raise RuntimeError("No session")
    put(CONTROL/(token+"-"+str(time.time_ns())+".txt"),action)


def install():
    if not APK.is_file():
        raise FileNotFoundError(APK)
    print(adb("install","-r","-t",str(APK),timeout=160))
    if adb("shell","pm","path",WAYLINE).startswith("package:"):
        print("Installed the separate Wayline SIM package")
    else:
        raise RuntimeError("Android did not install the simulator build")
    open_sim()


def open_sim():
    print(adb("shell","am","start","-W","-n",WAYLINE+"/dev.wayline.SimActivity",timeout=35))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("op",choices=["host","install","open","status","stop","project","close","keys"]+list(PROFILES+SCENES+VIEWS))
    p.add_argument("keys",nargs="*")
    args=p.parse_args()
    if args.op=="host":
        host()
    elif args.op=="install":
        install()
    elif args.op=="open":
        open_sim()
    elif args.op=="status":
        print(read(LIVE/"state"),read(LIVE/"phone.json"))
        print(payload())
    elif args.op=="stop":
        if not LIVE.is_dir():
            return
        put(LIVE/"host.id","stopped")
        put(LIVE/"run.id","stopped")
    elif args.op=="keys":
        for key in args.keys:
            send(key)
            time.sleep(.32)
    else:
        send(args.op)


if __name__=="__main__":
    main()
