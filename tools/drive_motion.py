"""Capture the native instrument display against timed local Manager test sockets.

Only simulated data. No serial, CAN, network or physical car is accessed.
"""
from pathlib import Path
from math import sin, cos
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests"))
from window import run


def signals(t):
    kph = 75 + 16 * sin(t * .51) + 6 * sin(t * .98 + .26)
    accel = (16 * .51 * cos(t * .51) + 6 * .98 * cos(t * .98 + .26)) / 3.6
    lateral = 2.65 * sin(t * .67) + .61 * sin(t * 1.32)
    output = max(-43, min(115, 3.8 + kph ** 2 / 700. + accel * kph * (.355 if accel > 0 else .239)))
    return kph, accel, lateral, output


class Simulator:
    def __init__(self, root, bus, track=()):
        self.track = track
        self.root, self.bus = root, bus
        self.end = threading.Event()
        self.start = time.monotonic()
        self.samples, self.errors = [], []
        self.cluster = []
        self.rapid_cds = False

    def data(self):
        try:
            seq = 0
            vertex = 1
            metres, previous = 0., 0.
            while not self.end.is_set():
                t = time.monotonic() - self.start
                kph, accel, lateral, output = signals(t)
                metres += kph * (t - previous) / 3.6
                previous = t
                seq += 1
                if seq % 3 == 1:
                    reports = {"driving.acceleration": '{"lateral":%.2f,"longitudinal":%.2f}' % (lateral, accel),
                               "driving.acceleratorPedal": '{"position":%d,"ecoPosition":0}' % max(0, round(output / 1.22)),
                               "driving.brakeContact": int(output < -40)}
                    if self.track and seq % 6 == 1:
                        while vertex < len(self.track)-1 and self.track[vertex][2] <= metres:
                            vertex += 1
                        x, y, at = self.track[vertex-1]
                        u, v, end = self.track[vertex]
                        q = min(1., (metres-at) / max(1, end-at))
                        reports["navigation.GPSPosition"] = ('{"latitude":%.7f,"longitude":%.7f}' %
                            ((y+q*(v-y))/1e6, (x+q*(u-x))/1e6))
                    if self.rapid_cds or seq % 18 == 1:
                        reports["driving.speedActual"] = round(kph)
                    if seq % 60 == 1:
                        reports["sensors.temperatureExterior"] = "9.5"
                    for key, value in reports.items():
                        temp = self.root / 'mock-new'
                        temp.write_text('%d {"%s":%s}\n' % (seq, key.split('.')[1], value))
                        temp.replace(self.root / ('nbt-bridge1-cds-' + key))
                self.end.wait(.048)
        except BaseException as e:
            self.errors.append(e)

    def reply(self):
        self.bus.settimeout(.12)
        try:
            while not self.end.is_set():
                try:
                    q = self.bus.recv(256)
                except socket.timeout:
                    continue
                op, ecu, seq, timeout = struct.unpack_from("<BBHH", q)
                assert op == 1 and timeout == 800 and q[6] == 0x22 and len(q) in (9, 11)
                t = time.monotonic() - self.start
                kph, accel, lateral, output = signals(t)
                volts = round(37421 - 11 * output)
                amps = round(-1e7 * output / volts)
                rpm = kph * 56.6
                torque = round(9549 * (output - 1.25) / rpm)
                temp = round(2140 + t * 1.34)
                fields = {
                    0xddbc: struct.pack(">HHH", 674 - int(t // 15), 965, 80),
                    0xdd68: struct.pack(">H", volts),
                    0xdd69: struct.pack(">i", amps),
                    0xddbf: struct.pack(">HH", 3836, 3851),
                    0xddc0: struct.pack(">hhh", temp - 91, temp + 96, temp),
                    0xdea7: struct.pack(">HhhB", round(2 * rpm + 10000), torque * 2, torque * 2 + 4, 5),
                    0xdea6: struct.pack(">hh", round(3650 + t * 4), round(3700 + t * 4.2)),
                    0xde8c: struct.pack(">hhhhh20x", 2800, 2840, 2880, 2700, 2460),
                    0x6335: bytes([0, 0, 0, 94]),
                    0xd107: struct.pack(">H", round(kph * 10)),
                    0xd10d: struct.pack(">II", 48123, 48123),
                    0xd111: struct.pack(">6H", 1570, 2170, 0, 65535, 16700, 96),
                    0xdcdd: bytes([0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 0])}
                for i in range(4):
                    fields[0xdc98 + i] = struct.pack('<4xBHbH5xH12x', i, 2290 + (i % 2) * 20 + i // 2 * 380,
                                                     17 + i + int(t // 30), 2300 if i < 2 else 2700, 48 + i)
                answer = bytearray([0x62])
                for j in range(7, len(q), 2):
                    did = int.from_bytes(q[j:j+2], "big")
                    answer.extend(q[j:j+2] + fields[did])
                    if did == 0xd107:
                        assert ecu == 0x60
                        self.cluster.append(t)
                    if did == 0xdd69:
                        self.samples.append(t)
                self.bus.send(struct.pack("<BBHBB", 0x81, ecu, seq, 0, 1) + answer)
        except BaseException as e:
            self.errors.append(e)

def record(d, sim, output):
    encoder = os.environ.get("FFMPEG", "ffmpeg")
    args = [encoder, "-v", "error", "-f", "x11grab", "-framerate", "30", "-draw_mouse", "0",
            "-video_size", "1440x540", "-i", os.environ["DISPLAY"], "-an", "-c:v", "libx264",
            "-preset", "veryfast", "-threads", "3", "-crf", "15", "-pix_fmt", "yuv420p",
            "-movflags", "+faststart", "-y", str(output)]
    d.turn(-1)
    time.sleep(6)
    d.shot("drive-live-check", 15)
    d.push(8)
    d.shot("drive-feed-paired", 12, 1.2)
    assert len(sim.cluster) >= 3
    sim.rapid_cds = True
    time.sleep(1.3)
    n = len(sim.cluster)
    d.shot("drive-feed-cds", 12, 1.3)
    assert len(sim.cluster) <= n+1, "Fast CDS should suppress extra cluster reads"
    sim.rapid_cds = False
    d.push(8)
    d.shot("drive-live-restored", 15, 1)
    if os.environ.get('WAYLINE_CHECK_ONLY'):
        return
    # Build a full 30 s trace in real time before starting the recorder.
    while time.monotonic() - sim.start < 34:
        assert not sim.errors and d.proc.poll() is None, sim.errors
        time.sleep(.25)
    proc = subprocess.Popen(args, stdin=subprocess.PIPE)
    try:
        for name, seconds in [('A1', 8), ('M1', 7), ('A4', 8)]:
            if name == 'M1':
                d.push(2048)
            if name == 'A4':
                # Down switches from Map directly to the other instrument layout.
                d.push(512)
            time.sleep(seconds)
            assert not sim.errors, sim.errors
            d.shot('drive-live-' + name, 15, 0)
    finally:
        if proc.poll() is None:
            proc.communicate(b"q\n", timeout=25)
        if proc.returncode:
            raise RuntimeError("ffmpeg failed")
    subprocess.run([encoder, "-v", "error", "-xerror", "-i", str(output), "-f", "null", "-"], check=True)
    print("PASS native instrument recording", output, output.stat().st_size, "bytes")


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else "build/Simulated-Drive.mp4")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        prefs = b'WLC5' + bytes([0, 6, 2, 0, 3, 3])
        (root / 'cockpit.bin').write_bytes(prefs + struct.pack('<I', zlib.crc32(prefs)))
        bus, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        os.dup2(child.fileno(), 10)
        with bus, child, socket.socket(fileno=10) as channel:
            # Replay positions along the public example only. Keep M1 in
            # free drive with offline roads, without any imported routes.
            replay = Path('assets/replay')
            r = (replay / 'route0.wlr').read_bytes()
            assert r[:8] == b"WLROUTE1" and r[43:49] == b"Oxford"
            count, = struct.unpack_from('<I', r, 20)
            track = [struct.unpack_from('<iiI', r, 43+r[42]+i*12) for i in range(count)]
            sim = Simulator(root, bus, track)
            (root / 'uk.wlv').symlink_to((replay / 'uk.wlv').resolve())
            heights = Path('build/pack/uk.wlh')
            if heights.is_file():
                (root / 'uk.wlh').symlink_to(heights.resolve())
            with run(root, demo=False, diag=channel, files=root) as d:
                threads = [threading.Thread(target=f, daemon=True) for f in [sim.reply, sim.data]]
                for task in threads:
                    task.start()
                try:
                    record(d, sim, output)
                finally:
                    sim.end.set()
                    for task in threads:
                        task.join(2)
                assert not sim.errors, sim.errors
                assert len(sim.samples) > 20 and len(sim.cluster) > 4, (len(sim.samples), len(sim.cluster))
                hz = (len(sim.samples)-2)/(sim.samples[-1]-sim.samples[1])
                assert 2.7 <= hz < 4.15, hz
                print("PASS mock input: %d KOMBI replies and %d power samples, %.2f Hz with settings transitions"
                      % (len(sim.cluster), len(sim.samples), hz))


if __name__ == "__main__":
    main()
