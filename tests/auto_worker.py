"""Test the phone reader against NBT Manager's own loopback worker.

The publisher replays the page captured by tests/service.py over the real
Companion file descriptor. Only the wall time and page revision are updated.
Never connects to an actual car. Run from the native project's root.
"""
import hashlib
import os
from pathlib import Path
import select
import subprocess
import sys
import time

sys.path.insert(0, os.environ.get("WAYLINE_MANAGER", "deps/manager") + "/tests")
from test_files import PhoneFilesTests


def publisher(env, fixture):
    app = env.root / "apps/wayline/bin/app"
    for folder in ["apps/wayline", "apps/wayline/bin", "data/wayline"]:
        (env.root / folder).mkdir(mode=0o700)
    # Same test application contract as test_app_host.py in Manager.
    app.write_text("""#!/usr/bin/python3
import fcntl, os, re, time
from pathlib import Path
fcntl.lockf(4, fcntl.LOCK_SH | fcntl.LOCK_NB)
root = Path(%r)
capture = %r
fd = int(os.environ['NBT_COMPANION_FD'])
seq = 0
while True:
    seq += 1
    revoke = (root / 'revoke').exists()
    stamp = str(int(time.time()))
    lines = re.sub(r'(Wayline [A-Z]{2}1 )\\d+', lambda m: m[1] + stamp, capture)
    if revoke:
        lines = 'title\\tWayline\\n'
    data = (str(seq) + '\\n' + lines).encode('ascii')
    os.pwrite(fd, data, 0)
    os.ftruncate(fd, len(data))
    os.write(3, b'R')
    (root / ('revoked' if revoke else 'ready')).touch()
    time.sleep(.5)
""" % (str(env.root), fixture))
    app.chmod(0o700)
    env.install("wayline", "bridge=1.9\nbridge-uses=\nbridge-optional=companion\n")
    installed = env.root / "state/wayline/installed"
    installed.write_text(installed.read_text().replace("0" * 64, hashlib.sha256(app.read_bytes()).hexdigest()))
    installed.chmod(0o600)
    (env.root / "trust/apps/wayline.conf").chmod(0o600)



def beside_publisher(env):
    """A Manager service forwards the live Linux SIM page unchanged. A stand-in
    with its own hold + companion grants models a competing receiver process."""
    location = (Path("build/dhu/live") / "page.txt").resolve()
    assert location.is_file(), "Start the Linux replay before --beside"
    (env.root/"manager").mkdir(mode=0o700, exist_ok=True)
    (env.root/"trust/keys").mkdir(mode=0o700, exist_ok=True)
    for app, grants in [
            ("wayline", "bridge=1.9\nbridge-uses=show\nbridge-optional=service,companion\n"),
            ("receiver", "bridge=1.9\nbridge-uses=hold\nbridge-optional=companion\n")]:
        binary = env.root / f"apps/{app}/bin/app"
        (env.root / f"apps/{app}").mkdir(mode=0o700)
        binary.parent.mkdir(mode=0o700)
        (env.root / f"data/{app}").mkdir(mode=0o700)
        binary.write_text("""#!/usr/bin/python3
import fcntl, os, signal, time
from pathlib import Path
app, root, page = %r, Path(%r), Path(%r)
fcntl.lockf(4, fcntl.LOCK_SH | fcntl.LOCK_NB)
signal.signal(signal.SIGUSR1, signal.SIG_IGN)
role = os.environ.get("NBT_ROLE")
caps = set(os.environ.get("NBT_BRIDGE_CAPS", "").split(","))
if app == "wayline":
    if role == "app":
        assert "show" in caps and "NBT_COMPANION_FD" not in os.environ
        os.write(3, b"R")
        time.sleep(1)
        (root/"viewer-left").touch()
        raise SystemExit(0)
    assert role == "service" and "show" not in caps and "hold" not in caps
    assert not os.environ.get("NBT_SURFACE")
else:
    assert "hold" in caps
    os.pwrite(int(os.environ["NBT_HOLD_FD"]), b"1 hold\\n", 0)
fd = int(os.environ["NBT_COMPANION_FD"])
seq = 0
while True:
    seq += 1
    if app == "receiver":
        content = "title\\tReceiver\\n"
    elif (root/"revoke").exists():
        content = "title\\tWayline\\n"
    else:
        content = page.read_text().split("COMPANION\\tready\\n", 1)[1]
        assert content.startswith("title\\tWayline\\n") and "Wayline EV1 " in content
    data = (str(seq) + "\\n" + content).encode("ascii")
    os.pwrite(fd, data, 0)
    os.ftruncate(fd, len(data))
    os.write(3, b"R")
    (root / ("receiver-up" if app == "receiver" else "revoked" if "EV1" not in content else "ready")).touch()
    time.sleep(.3)
""" % (app, str(env.root), str(location)))
        binary.chmod(0o700)
        env.install(app, grants)
        record = env.root / f"state/{app}/installed"
        record.write_text(record.read_text().replace("0" * 64, hashlib.sha256(binary.read_bytes()).hexdigest()))
        record.chmod(0o600)
        (env.root / f"trust/apps/{app}.conf").chmod(0o600)


def concurrent(env):
    expected = "RUNNING\t1\treceiver"
    deadline = time.monotonic() + 8
    while env.command("RUNNING") != expected and time.monotonic() < deadline:
        time.sleep(.1)
    relay = env.root/"nbt-bridge1-hmi"
    def held():
        return relay.exists() and relay.read_text().split()[1:] == ["1", "receiver", "hold"]
    while not held() and time.monotonic() < deadline:
        time.sleep(.1)
    assert held(), logs(env.root)
    assert env.command("RUNNING") == expected, env.command("RUNNING")
    assert env.command("SERVICES") == "SERVICES\t1\twayline", env.command("SERVICES")


def logs(root):
    return "\n".join(str(p.name) + " " + p.read_text(errors="replace")[-680:] for p in root.rglob("*.log"))[-1650:]


def wait_for(path):
    end = time.monotonic() + 10
    while not path.exists():
        if time.monotonic() > end:
            raise AssertionError(path.name + " " + logs(path.parent))
        time.sleep(.05)


def check(env, java, beside=False):
    assert env.host.startswith("127.0.0.1:")
    if beside:
        beside_publisher(env)
    else:
        raw = Path("build/link/head-unit.txt").read_text()
        header = "COMPANION\tready\n"
        assert raw.startswith(header) and "Wayline EV1" in raw and "Wayline TY1" in raw
        publisher(env, raw[len(header):].rstrip("\n") + "\n")
    assert env.command("PHONE OPEN") == "OK"
    with subprocess.Popen([java, "-Xmx64m", "-cp", "build/auto-worker", "dev.wayline.AutoWorker", env.host],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as phone:
        def response():
            if not select.select([phone.stdout], [], [], 15)[0]:
                raise TimeoutError("Waiting for test client")
            s = phone.stdout.readline().strip()
            if not s:
                raise AssertionError("Test client closed")
            return s

        def advance(text):
            print(text, file=phone.stdin, flush=True)
            return response()

        try:
            code = response()
            req = env.command("PHONE STATUS").split("\t")
            assert code.isdigit() and len(code) == 6
            assert req[:2] == ["PHONE", "pair"] and req[3:5] == ["Wayline Auto", code]
            assert env.command("PHONE YES " + req[2]) == "OK paired"
            assert advance("approved") == "paired"
            if beside:
                # The generic install session locks the selected app. Close it
                # before starting the two apps from the local Manager menu.
                assert env.command("CANCEL") == "OK"
            started = env.command("START wayline")
            if started not in ("OK", "OK screen"):
                msg=os.read(env.worker.stderr.fileno(),4096).decode() if select.select([env.worker.stderr], [], [], .5)[0] else ""
                raise AssertionError(started + " " + logs(env.root) + msg[-500:])
            wait_for(env.root / "ready")
            if beside:
                wait_for(env.root / "viewer-left")
                deadline = time.monotonic() + 6
                while env.command("RUNNING") != "RUNNING\t0" and time.monotonic() < deadline:
                    time.sleep(.15)
                assert env.command("SERVICES") == "SERVICES\t1\twayline", logs(env.root)
                started = env.command("START receiver")
                assert started == "OK", started + logs(env.root)
                wait_for(env.root / "receiver-up")
                concurrent(env)
                addr = env.command("SESSION lo " + env.host.split(":")[1])
                assert addr.split("\t")[1:] == [env.host], addr
                samples = advance("beside")
                assert samples.startswith("received "), samples
                concurrent(env)
                print("PASS viewer closed, receiver holds foreground, Wayline service " + samples)
            else:
                assert advance("running") == "received"
            (env.root / "revoke").touch()
            wait_for(env.root / "revoked")
            assert advance("revoked") == "revoked"
            assert env.command("STOP wayline") == "OK"
            result = advance("stopped")
            if beside:
                assert env.command("RUNNING") == "RUNNING\t1\treceiver"
                assert env.command("STOP receiver") == "OK"
            assert result.startswith("PASS ") and phone.wait(5) == 0
            print(result)
        finally:
            if beside:
                for app in ("receiver", "wayline"):
                    env.command("STOP " + app)
            if phone.poll() is None:
                phone.kill()


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Assertions must be enabled")
    env = PhoneFilesTests()
    try:
        env.setUp()
        check(env, sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != "--beside" else "java", "--beside" in sys.argv)
    finally:
        env.doCleanups()
