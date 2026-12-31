"""Phone OBD relay through the SDK Companion without a diagnostic grant.

Use a fresh JVM meter fixture from tests/android.py. Apart from adjusting
its timestamp, this uses the bytes created by the Android meter.
"""
import base64, os, socket, struct, subprocess as sp, tempfile, time
from pathlib import Path
from PIL import ImageGrab

meter = base64.urlsafe_b64decode(Path("build/link/meter.txt").read_text().splitlines()[0])
assert len(meter) == 18


def run(service):
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        dial, knob = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
        page = (root / "page").open("w+b")
        os.dup2(page.fileno(), 11)
        transport = dict(NBT_COMPANION_FD="11", NBT_COMPANION_EVENTS=str(root / "events"))
        env = dict(os.environ, NBT_DATA_DIR=folder, NBT_CDS_DIR=folder, NBT_LAUNCH="user", WAYLINE_DEMO="0")
        server = None
        if service:
            server = sp.Popen(["./build/wayline"], env=dict(env, **transport, NBT_ROLE="service",
                NBT_BRIDGE_CAPS="service,companion,car-data"), pass_fds=(11,))
        else:
            env.update(transport)
        viewer = sp.Popen(["./build/wayline"], env=dict(env, NBT_ROLE="app",
            NBT_BRIDGE_CAPS="show,controller,car-data," + ("service" if service else "companion"),
            NBT_CONTROLLER_FD=str(knob.fileno())), pass_fds=(11, knob.fileno()))
        seq = rotation = report = 0

        def turn(delta=0, button=0):
            nonlocal seq, rotation
            seq += 1
            rotation += delta
            dial.send(struct.pack("<4BIIi", 67, 1, 1, 0, seq, button, rotation))
            if button:
                turn()
            time.sleep(.09)

        def delivery(age=0):
            nonlocal report
            report += 1
            stamp = int(time.time()) - age
            value = base64.urlsafe_b64encode(struct.pack(">I", stamp) + meter[4:]).decode("ascii")
            for path, line in [("events", f"{report}\tbattery\t{value}"),
                               ("nbt-bridge1-cds-driving.speedActual", '%s {"speedActual":0}' % report),
                               ("nbt-bridge1-cds-sensors.temperatureExterior", '%s {"temperatureExterior":8}' % report)]:
                (root / "next").write_text(line + "\n")
                (root / "next").replace(root / path)

        def shot(name=""):
            time.sleep(.42)
            assert viewer.poll() is None
            frame = ImageGrab.grab(xdisplay=os.environ["DISPLAY"]).crop((0, 0, 1440, 540))
            if name:
                gallery=Path(os.environ.get('WAYLINE_PREVIEWS','previews'))
                if service:gallery.mkdir(parents=True,exist_ok=True)
                frame.save(gallery/(name+".png") if service else "build/test-"+name+".png")
            return frame

        def values():
            return shot().crop((40, 458, 808, 528)).tobytes()

        try:
            time.sleep(1.6)
            turn()
            turn(button=2);turn(9)   # Vehicle -> Charging, via the directory
            turn(button=1)
            missing = values()
            delivery()
            time.sleep(.9)
            assert values() == missing, "phone transfer received before local permission"
            turn(button=8)
            turn(16)  # Phone battery, starting from Car readings
            turn(button=1)
            time.sleep(.91)
            shot("relay")
            turn(button=4)
            delivery(20)
            time.sleep(.85)
            assert values() == missing, "stale sample displayed"
            for _ in range(3 if not service else 9):
                delivery()
                time.sleep(1.55)
            shot("phone-charging")
            assert values() != missing, "battery data did not reach Charging"
            if service:
                time.sleep(6.25)
                assert values() == missing, "stale battery data remained visible"
                delivery()
                time.sleep(.86)
                assert values() != missing, "no recovery after signal loss"
            turn(button=8)
            turn(14)  # With monitoring active Charging focuses Charge target
            turn(button=1)
            time.sleep(.9)
            turn(button=4)
            delivery()
            time.sleep(.9)
            assert values() == missing, "opt-out did not clear the display"
            turn(button=2);turn(button=2)
            assert viewer.wait(5) == 0
            print("PASS Android meter, local permission, charging, expiry and revocation",
                  "with service" if service else "without service")
        finally:
            for proc in (viewer, server):
                if proc and proc.poll() is None:
                    proc.terminate()
                    proc.wait(5)
            page.close()
            os.close(11)
            dial.close()
            knob.close()


if __name__ == "__main__":
    run(False)
    run(True)
