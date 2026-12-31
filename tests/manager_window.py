"""Run the real pause timer in NBT Manager's local Linux test host.

The SDK viewer and service run as separate processes under Manager's limits.
Use the desktop build under Xvfb or --arm with the SDK's simulated renderer.
No phone, vehicle, user settings or real installation is involved.
"""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import signal
import sys
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
MANAGER = Path(os.environ.get("WAYLINE_MANAGER", ROOT / "deps/manager")).resolve()
SDK = Path(os.environ.get("NBT_SDK_DIR", ROOT / "deps/sdk")).resolve()
sys.path.insert(0, str(MANAGER / "tests"))
import test_app_host as host


def launcher(path, command, environment):
    """Give a test application the desktop display or the ARM emulator."""
    path.write_text("#!/usr/bin/python3\nimport os,sys\n"
                    f"os.environ.update({environment!r})\n"
                    f"argv={command!r}+sys.argv[1:]\n"
                    "os.execv(argv[0],argv)\n")
    path.chmod(0o700)


class WindowTest(host.AppHostTests):
    arm = False

    def install_fixture(self):
        active = self.root / "apps/test/bin/app"
        environment = {"NBT_ASSETS_DIR": str(ROOT / "build/resources")}
        uses = "show,controller"
        if self.arm:
            uses += ",runner"
            active.write_bytes((ROOT / "build/wayline.so").read_bytes())
            runner = Path(self.tmp.name) / "runner"
            environment.update(NBT_RUNNER_FAKE_GL="1", NBT_RUNNER_FAKE_AUDIO="1")
            command = shlex.split(os.environ.get("WAYLINE_ARM_EXEC", ""))
            command.append(str(SDK / "build/nbt-runner-linux"))
            command[0] = shutil.which(command[0]) or command[0]
            launcher(runner, command, environment)
            os.environ["NBT_TEST_RUNNER"] = str(runner)
            self.addCleanup(os.environ.pop, "NBT_TEST_RUNNER", None)
        else:
            environment.update(DISPLAY=os.environ["DISPLAY"], LIBGL_ALWAYS_SOFTWARE="1", WAYLINE_DEMO="0")
            if "XAUTHORITY" in os.environ:
                environment["XAUTHORITY"] = os.environ["XAUTHORITY"]
            launcher(active, [str(ROOT / "build/wayline")], environment)
        active.chmod(0o700)
        digest = hashlib.sha256(active.read_bytes()).hexdigest()
        record = self.root / "state/test/installed"
        record.write_text("NBTSTATE2\nsequence=00000000000000000001\nhighwater=00000000000000000001\n"
                          f"version=v1\nsha256={digest}\nbridge=1.26\nbridge-uses={uses}\n"
                          "bridge-optional=service,status,live-settings,number-keys\n")
        # Start the official test host's simulated controller in neutral.
        self.most_environment(["WAIT 500", self.most_message(
            0xC46, bytes([0x4c, 128, 0, 0, 0, 0, 0, 255]), fblock=0xE5, inst=3)])

    def runTest(self):
        self.install_fixture()
        service_lock = self.root / "state/test/service.lock"
        service_lease = self.root / "state/test/service.lease"
        status = self.root / "data/test/readings.wlb"
        resume = status.with_name("resume.wlb")
        _, command = self.worker()
        try:
            self.assertEqual(command("START test"), "OK screen")
            self.wait_for(lambda: host.show_holder(self.host_lock))
            self.wait_for(lambda: host.app_holder(service_lease))
            self.wait_for(status.exists)
            manager = host.lock_holder(self.host_lock)
            viewer = host.app_holder(self.lease)
            service = host.app_holder(service_lease)
            self.assertGreater(min(manager, viewer, service), 1)

            def paused():
                return Path(f"/proc/{viewer}/stat").read_text().rsplit(")", 1)[1].split()[0] == "T"

            def pause():
                self.assertEqual(host.lock_holder(self.host_lock), manager)
                self.assertEqual(host.app_holder(self.lease), viewer)
                os.kill(manager, signal.SIGUSR2)
                self.wait_for(paused)

            for seconds in (.35, 4.5, .55, 5):
                pause()
                time.sleep(seconds)
                if seconds > 4:
                    self.assertFalse(status.exists())
                self.assertEqual(host.app_holder(service_lease), service)
                self.assertEqual(command("START test"), "OK screen")
                self.wait_for(lambda: not paused() and status.exists(), seconds=3)
                self.assertEqual(host.app_holder(self.lease), viewer)
                time.sleep(.6)
            print("PASS four Manager handovers on the same viewer and service")
            pause()
            start = time.monotonic()
            self.wait_for(lambda: not status.exists(), seconds=5)
            print("Screen requests expired in %.2f s" % (time.monotonic() - start))
            self.wait_for(lambda: not host.lock_holder(self.host_lock), seconds=129)
            elapsed = time.monotonic() - start
            self.assertLess(abs(elapsed - 120), 4)
            self.assertEqual(host.app_holder(service_lease), service)
            self.assertEqual(command("RUNNING"), "RUNNING\t0")
            self.assertTrue(resume.exists())
            self.assertEqual(command("START test"), "OK screen")
            self.wait_for(status.exists)
            self.wait_for(lambda: not resume.exists())
            self.assertGreater(host.app_holder(self.lease), 1)
            self.assertNotEqual(host.app_holder(self.lease), viewer)
            self.assertEqual(host.app_holder(service_lease), service)
            print("PASS Manager retired the viewer at %.2f s and reopened on the original service" % elapsed)
        finally:
            command("STOP test")
            self.wait_for(lambda: not host.lock_holder(self.host_lock) and not host.lock_holder(service_lock),
                          seconds=8, fail=False)
            command("QUIT")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--arm", action="store_true")
    check = WindowTest()
    check.arm = parser.parse_args().arm
    result = unittest.TextTestRunner().run(check)
    sys.exit(0 if result.wasSuccessful() else 1)
