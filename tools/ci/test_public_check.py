"""Synthetic privacy regressions. No real keys, identifiers or locations."""
import struct
import unittest
import zlib
from io import BytesIO
from zipfile import ZipFile

from public_check import check_path, inspect, png


class PublicFiles(unittest.TestCase):
    def test_identifiers_and_user_folders(self):
        for sample in (b"WB"+b"Y"+b"1"*14, b"VIN = "+b"Z"*17, b"-----BEGIN "+b"PRIVATE KEY-----",
                       b"C:\\"+b"Users\\sample\\scene.blend", b"/ho"+b"me/example/file",
                       b"ghp"+b"_"+b"a"*36):
            with self.assertRaises(ValueError):
                inspect("example.txt", sample)

    def test_location_device_and_source_changes(self):
        self.assertIsNone(inspect("demo.cpp", b"fix.longitude = position.x;"))
        self.assertTrue(inspect("demo.cpp", b"0.0000,"+b"0.0000"))
        self.assertTrue(inspect("demo.cpp", b"latitude="+b"0.1234"))
        self.assertTrue(inspect("demo.cpp", b"02:"+b"00:"*4+b"00"))
        self.assertNotEqual(inspect("test.wlr", b"first"), inspect("test.wlr", b"second"))
        for name in ("car.gpx", "app.p12", "local.properties", "previews/dhu/test.png", "unlisted.pem"):
            with self.assertRaises(ValueError):
                check_path(name)

    def test_png_metadata_is_checked_inside_the_marker_zip(self):
        def chunk(kind, value):
            return struct.pack(">I", len(value))+kind+value+struct.pack(">I", zlib.crc32(kind+value))
        start, end = b"\x89PNG\r\n\x1a\n", chunk(b"IEND", b"")
        for name in (b"eXIf", b"tEXt", b"zTXt", b"iTXt"):
            sample = start+chunk(name, b"sample")+end
            with self.assertRaises(ValueError):
                png(sample)
            out = BytesIO()
            with ZipFile(out, "w") as archive:
                archive.writestr("marker.png", sample)
            with self.assertRaises(ValueError):
                inspect("assets/i3-markers.zip", out.getvalue())


if __name__ == "__main__":
    unittest.main()
