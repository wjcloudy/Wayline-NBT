"""Exercise DHU preflight, isolation and cleanup without connecting a phone."""
import configparser
from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"/"dhu"))
import live_car as live


class Usb:
    def __init__(self):
        self.package = "package:/data/app/dev.wayline.autopreview/base.apk"
        self.reverses = ""
        self.links = ["other tcp:59876 tcp:5277", "my-usb tcp:56006 tcp:8020"]
        self.new = "my-usb tcp:56111 tcp:5277"
        self.changes = []

    def __call__(self, exe, *args):
        assert exe == "adb"
        if args == ("-d", "get-serialno"):
            return "my-usb"
        assert args[:2] == ("-s", "my-usb")
        args = args[2:]
        if args == ("get-state",):
            return "device"
        if args == ("reverse", "--list"):
            return self.reverses
        if args == ("forward", "--list"):
            return "\n".join(self.links)
        if args == ("shell","pm","path","dev.wayline.autopreview"):
            return self.package
        self.changes.append(args)
        if args == ("forward", "--no-rebind", "tcp:0", "tcp:5277"):
            self.links.append(self.new)
            return "56111"
        if args == ("forward", "--remove", "tcp:56111"):
            self.links.remove(self.new)
            return ""
        raise AssertionError(args)


class TestProjection(unittest.TestCase):
    def setUp(self):
        self.usb = Usb()
        self.before = self.usb.links.copy()
        patch = mock.patch.object(live,"command",self.usb)
        patch.start()
        self.addCleanup(patch.stop)
        proc = mock.patch.object(live.subprocess,"run",return_value=mock.Mock(returncode=0))
        self.run_dhu = proc.start()
        self.addCleanup(proc.stop)

    def test_rotary_no_simulated_location(self):
        profile=configparser.ConfigParser()
        profile.read(live.PROFILE)
        p=profile["general"]
        w,h=map(int,p["resolution"].split("x"))
        self.assertEqual((1440,540),(w-p.getint("marginwidth"),h-p.getint("marginheight")))
        self.assertEqual(p["inputmode"],"rotary")
        self.assertEqual(p["driverposition"],"right")
        self.assertFalse(p.getboolean("touch"))
        self.assertFalse(profile["sensors"].getboolean("location"))

    def test_check_only(self):
        self.assertEqual(live.project("adb","dhu",True),0)
        self.assertEqual(self.usb.changes,[])
        self.run_dhu.assert_not_called()

    def test_cannot_use_replay(self):
        self.usb.reverses="UsbFfs tcp:42751 tcp:42751"
        with self.assertRaisesRegex(RuntimeError,"replay"):
            live.project("adb","dhu")
        self.assertEqual(self.usb.changes,[])
        self.run_dhu.assert_not_called()

    def test_missing_regular_apk(self):
        self.usb.package=""
        with self.assertRaisesRegex(RuntimeError,"regular Wayline"):
            live.project("adb","dhu")
        self.assertEqual(self.usb.changes,[])
        self.run_dhu.assert_not_called()

    def test_respect_existing_projection(self):
        self.usb.links.append("my-usb tcp:5277 tcp:5277")
        with self.assertRaisesRegex(RuntimeError,"Another Android Auto"):
            live.project("adb","dhu")
        self.assertEqual(self.usb.changes,[])
        self.run_dhu.assert_not_called()

    def test_start_close(self):
        self.assertEqual(live.project("adb","dhu"),0)
        self.run_dhu.assert_called_once_with(["dhu","--adb=56111","-c",str(live.PROFILE)], check=False)
        self.assertEqual(self.usb.links,self.before)
        self.assertEqual(len(self.usb.changes),2)

    def test_failed_start_still_cleans_up(self):
        self.run_dhu.side_effect = OSError("failed start")
        with self.assertRaises(OSError):
            live.project("adb","dhu")
        self.assertEqual(self.usb.links,self.before)

    def test_replaced_link_is_left_alone(self):
        def replaced(*args, **kwargs):
            self.usb.links[-1]="my-usb tcp:56111 tcp:1234"
            return mock.Mock(returncode=0)
        self.run_dhu.side_effect = replaced
        live.project("adb","dhu")
        self.assertEqual(len(self.usb.changes),1)
        self.assertIn("my-usb tcp:56111 tcp:1234", self.usb.links)


if __name__=="__main__":
    unittest.main()
