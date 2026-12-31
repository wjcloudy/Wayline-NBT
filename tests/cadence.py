"""Time the actual Linux reader with controlled delay on disposable Unix sockets.

Run under Xvfb from the repository root. Each delay represents an illustrative
per-request round trip. It is not derived from a physical car or Manager scan.
"""
from collections import defaultdict
from math import ceil
from pathlib import Path
import fcntl
import socket
import struct
import sys
import tempfile
import threading
import time
import zlib

from window import run

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from drive_motion import Simulator


class DelayedReply:
    def __init__(self, bus, together):
        self.bus = bus
        self.together = together
        self.received = defaultdict(list)
        self.delivered = []
        self.probes = 0
        self.delay = 0
        self.index = 0

    def settimeout(self, seconds):
        self.bus.settimeout(seconds)

    def recv(self, length):
        q = self.bus.recv(length)
        assert q[6] == 0x22 and len(q) in (9, 11)
        did = int.from_bytes(q[7:9], 'big')
        self.received[did].append(time.monotonic())
        if len(q) == 11:
            self.probes += 1
            assert q[7:] == bytes.fromhex('dd68dd69')
        return q

    def send(self, reply):
        paired = len(reply) == 17 and reply[6:9] == b'\x62\xdd\x68' and reply[11:13] == b'\xdd\x69'
        jitter = (0, .15, -.2, .05, -.1, .20, -.05, -.05)
        wait = self.delay * (1 + jitter[self.index % len(jitter)])
        self.index += 1
        time.sleep(wait * .001)
        if paired and not self.together:
            assert self.probes == 1, 'repeated rejected multi-read'
            reply = reply[:6] + b'\x7f\x22\x31'
        elif paired or reply[6:9] == b'\x62\xdd\x69':
            if not self.probes:
                return self.bus.send(reply)  # Initial Normal pair before the Live page leases the worker.
            assert paired == self.together
            self.delivered.append(time.monotonic())
        return self.bus.send(reply)


def measure(together):
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        # Road and Panorama request the same drive unit, tyres and cells.
        prefs = b'WLC5' + bytes((0 if together else 16, 6, 2, 0, 3, 3))
        (root/'cockpit.bin').write_bytes(prefs + struct.pack('<I', zlib.crc32(prefs)))
        bus, child = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        delayed = DelayedReply(bus, together)
        sim = Simulator(root, delayed)
        # The desktop SDK requires diagnostic descriptor 10.
        fd = fcntl.fcntl(child.fileno(), fcntl.F_DUPFD_CLOEXEC, 10)
        with bus, child, socket.socket(fileno=fd) as diag, run(root, demo=False, diag=diag) as d:
            assert fd == 10, 'the desktop test requires FD 10 free'
            workers = [threading.Thread(target=f, daemon=True) for f in (sim.reply, sim.data)]
            for worker in workers:
                worker.start()
            try:
                d.shot("drive-latency-setup", 15, 3)
                assert delayed.delivered, (sim.errors, dict(delayed.received), len(sim.cluster))
                for milliseconds in (10, 40, 85):
                    delayed.delay = milliseconds
                    time.sleep(1.25)
                    start, before = len(delayed.delivered), len(sim.cluster)
                    time.sleep(13)
                    assert not sim.errors, sim.errors
                    samples = delayed.delivered[start:]
                    assert len(samples) >= 15, len(samples)
                    periods = sorted(b-a for a, b in zip(samples, samples[1:]))
                    rate = len(periods)/sum(periods)
                    p95 = periods[ceil(.95 * len(periods)) - 1]
                    count = len(sim.cluster) - before
                    if milliseconds == 10:
                        assert count >= 5, 'Speed assistance missing in spare slots'
                    if milliseconds == 85:
                        assert not count, 'Speed checks must yield when power is slow'
                    print('%-8s %2d ms per reply | %.2f Hz | %d samples | p95 %.0f ms | max %.0f ms | %d speed reads'
                          % ('Paired' if together else 'Separate', milliseconds, rate, len(samples),
                             p95*1000, periods[-1]*1000, count), flush=True)
                    assert rate <= (4.1 if together else 3.1) and periods[-1] < 1.55
                d.shot(None, 15, .25)
            finally:
                sim.end.set()
                for worker in workers:
                    worker.join(2)
            assert not sim.errors, sim.errors
            assert delayed.probes >= 1
            for did, period in [(0xdea7, 1), (0xdea6, 8), (0xde8c, 10), (0xddc0, 8), (0xddbc, 4),
                                (0xd111, 7)] + [(0xdc98+i, 30) for i in range(4)]:
                times = delayed.received[did]
                assert len(times) >= 2, (hex(did), len(times))
                assert min(b-a for a, b in zip(times, times[1:])) >= period-.01, hex(did)
            for did in (0xde86, 0xd10d, 0xdcdd, 0x6335, 0xddbf):
                assert not delayed.received[did], hex(did)
            print('PASS', 'Road' if together else 'Panorama', 'with slow replies, sensor clocks, all tyres and no unrelated reads')


if __name__ == '__main__':
    measure(True)
    measure(False)
