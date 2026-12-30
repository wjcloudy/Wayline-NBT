"""Local i3 fixture for the Linux Wayline NBT build. No access to a car.

The simulated SME/DSC answers go through the desktop module's normal parser.
Only the Companion text produced by that module crosses the test bridge.
"""
import json
import os
from pathlib import Path
import socket
import struct
import subprocess as sp
import tempfile
import threading
import time

OUT = Path("build/dhu/live").resolve()
OUT.mkdir(parents=True, exist_ok=True)
RUN = (OUT / "run.id").read_text().strip()
stop = threading.Event()
requested = set()
level, charging, speed, current = 250, False, 0, 0
step = 0


def ours():
    try:
        return (OUT / "run.id").read_text().strip() == RUN
    except OSError:
        return False


def wait_until(condition, timeout=12):
    when = time.monotonic()
    while not condition():
        if time.monotonic()-when > timeout or not ours():
            raise RuntimeError("Simulator did not reach the next state")
        time.sleep(.07)


def charge_sample(seconds):
    # Synthetic i3 DC session. Integrate the same kW curve we put on the
    # simulated bus, so the traced power and change of charge agree.
    curve = [(0, 1.0), (9, 13.2), (18, 34.6), (26, 41.1),
             (105, 41.1), (230, 37.8), (430, 30.0), (650, 21.0)]
    elapsed = max(0.0, seconds)
    power = total = 0.0
    for (start, a), (end, b) in zip(curve, curve[1:]):
        t = min(end-start, max(0.0, elapsed-start))
        power = a + (b-a)*t/(end-start)
        total += (a+power)*t*.5/3600
        if elapsed <= end:
            break
    soc = 673+total*1000/34.11
    if soc >= 800:
        return 800, 0
    return round(soc), round(power*100000/369.24)


def response(did):
    data = {0xddbc: struct.pack(">HHH", level, 965, 80),
            0xdd68: struct.pack(">H", 36924),
            0xdd69: struct.pack(">i", current if charging else (-4095 if speed else -146)),
            0xddc0: struct.pack(">hhh", 1925, 2115, 2020),
            0xddbf: struct.pack(">HH", 3836, 3851),
            0xd10d: struct.pack(">II", 48123, 48123),
            0xd111: struct.pack(">6H", 1560, 2170, 0, 65535, 16700, 96),
            0xdcdd: bytes(12)}
    if did in data:
        return data[did]
    wheel = did-0xdc98
    if not 0 <= wheel <= 3:
        raise ValueError("Unknown simulated sensor")
    return struct.pack("<4xBHb21x", wheel, 2250+wheel*120, 14+wheel)


def vehicle(bus):
    bus.settimeout(.2)
    while not stop.is_set():
        try:
            q = bus.recv(128)
        except socket.timeout:
            continue
        op, ecu, seq, timeout = struct.unpack_from("<BBHH", q)
        did = int.from_bytes(q[7:9], "big")
        if op != 1 or len(q) != 9 or q[6] != 0x22 or ecu != (0x56 if did == 0xdcdd else 0x60 if did in (0xd10d, 0xd111) else 0x29 if did < 0xdd00 else 0x07):
            raise ValueError("Unexpected request in local test bus")
        requested.add(did)
        bus.send(struct.pack("<BBHBB", 0x81, ecu, seq, 0, 1)+b"\x62"+q[7:]+response(did))


def reports(root):
    seq = 0
    while not stop.is_set():
        seq += 1
        for name, value in [("sensors.temperatureExterior", 8), ("driving.speedActual", speed),
                            ("driving.displayRangeElectricVehicle", round(209 * level / 1000)),
                            ("sensors.temperatureInterior", 20), ("driving.odometer", 48123)]:
            temp = root / "scratch"
            temp.write_text('%d {"%s":%s}\n' % (seq, name.split(".")[1], value))
            temp.replace(root / ("nbt-bridge1-cds-"+name))
        stop.wait(.45)


def key(name):
    sp.check_call(["xdotool", "key", name])
    time.sleep(.18)


def run(root):
    global level, charging, speed, current
    (root / "data").mkdir()
    bus, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
    page = (root / "page").open("w+b")
    os.dup2(child.fileno(), 10)
    os.dup2(page.fileno(), 11)
    env = dict(os.environ, NBT_DATA_DIR=str(root/"data"), NBT_CDS_DIR=str(root),
               WAYLINE_DEMO="0", NBT_LAUNCH="user")
    worker = sp.Popen(["./build/wayline"], env=dict(env, NBT_ROLE="service", NBT_APP_ID="wayline",
            NBT_BRIDGE_CAPS="service,diag,car-data,companion,runner",
            NBT_DIAG_FD="10", NBT_COMPANION_FD="11", NBT_COMPANION_EVENTS=str(root/"events")),
            pass_fds=(10, 11))
    threads = [threading.Thread(target=f, args=(arg,), daemon=True)
               for f, arg in [(vehicle, bus), (reports, root)]]
    viewer = None

    # The simulated cluster and SME have different polling intervals. Changing
    # fixture must not expose low charge together with the high range (or vice versa).
    def same_fixture(page, scenario):
        if scenario == "charge":
            return True  # Range and charge both evolve during the power trace.
        level = 673 if scenario == "high" else 250
        for line in page.splitlines():
            if line.startswith("text\tWayline EV1 "):
                fields = line.split()[1:]
                return (len(fields) == 18 and fields[3] == "S" and
                        fields[4] == str(level) and fields[6] == str(10 * round(209 * level / 1000)))
        return False

    def data():
        raw = (root/"page").read_bytes()
        pos = raw.rfind(b"title\tWayline")
        if pos == -1:
            return ""
        safe = [line for line in raw[pos:].decode("ascii", "replace").splitlines()
                if line.startswith(("text\tWayline EV1 ", "text\tWayline TY1 ", "text\tWayline LS1 "))]
        return "COMPANION\tready\ntitle\tWayline\n" + "".join(s+"\n" for s in safe)

    for thread in threads:
        thread.start()
    try:
        wait_until(lambda: (root/"page").stat().st_size > 0)
        viewer = sp.Popen(["./build/wayline"], env=dict(env, NBT_ROLE="app", NBT_BRIDGE_CAPS="show,service,car-data"))
        wid = sp.check_output(["xdotool", "search", "--sync", "--name", "Wayline"], timeout=10).splitlines()[0]
        sp.check_call(["xdotool", "windowfocus", wid])
        wait_until(lambda: (root/"data/readings.wlb").exists())
        time.sleep(1.05)
        # New native installs start polling when stopped. Pressing the first
        # row here would switch that off. Explicitly opt in to SIM sharing only.
        wait_until(lambda: len(requested) >= 11)
        key("o")
        for _ in range(9):
            key("Left")
        key("Return")
        wait_until(lambda: " S 250 " in data() and "Wayline TY1 " in data())
        print("Wayline service active. Simulated battery data is available.", flush=True)
        key("Escape")
        viewer.wait(5)
        start = time.monotonic()
        old = ""
        plugged_in = None
        speed_mps = 19
        while ours() and time.monotonic()-start < 7100:
            if worker.poll() is not None or not all(t.is_alive() for t in threads):
                raise RuntimeError("Wayline simulator stopped")
            try:
                scenario = (OUT/"profile").read_text().strip()
            except OSError:
                scenario = "low"
            charging = scenario == "charge"
            try:
                scene = (OUT/"scene").read_text().strip()
            except OSError:
                scene = "hold"
            speed_mps = {"start":8,"approach":8,"motorway":29,"fork":25,
                         "lanes":19,"city":12}.get(scene, speed_mps)
            speed = 0 if charging else round(speed_mps*3.6, 1)
            if charging:
                if plugged_in is None:
                    plugged_in = time.monotonic()
                level, current = charge_sample(time.monotonic()-plugged_in)
            else:
                plugged_in = None
                level = 673 if scenario == "high" else 250
            payload = data()
            if (payload != old and "Wayline EV1 " in payload and "Wayline TY1 " in payload
                    and same_fixture(payload, scenario)):
                temp = OUT / ("page-"+RUN+".tmp")
                temp.write_text(payload, encoding="ascii")
                try:
                    temp.replace(OUT / "page.txt")
                    old = payload
                except PermissionError:
                    pass
            time.sleep(.12)
    finally:
        stop.set()
        for app in [viewer, worker]:
            if app and app.poll() is None:
                app.terminate()
                try:
                    app.wait(timeout=4)
                except sp.TimeoutExpired:
                    app.kill()
                    app.wait()
        for thread in threads:
            thread.join(1)
        page.close()
        bus.close()
        child.close()
        os.close(10)
        os.close(11)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="wayline-dhu-") as folder:
        run(Path(folder))
