"""Exercise setup errors without fetching the large Android images."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import BytesIO, StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from unittest.mock import patch
from urllib.error import HTTPError

import robolectric


class AndroidImages(TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.dir = Path(directory.name)
        self.data = b"synthetic test runtime"
        self.args = self.dir, "test", len(self.data), sha256(self.data).hexdigest()
        self.enterContext(redirect_stdout(StringIO()))

    @patch("robolectric.urlopen")
    def test_throttled_then_cached(self, request):
        request.side_effect = [HTTPError("example", 429, "Busy", {}, None), BytesIO(self.data)]
        robolectric.prepare(*self.args)
        self.assertEqual(len(request.call_args_list), 2)
        for call, expected in zip(request.call_args_list, robolectric.SOURCES):
            self.assertTrue(call.args[0].startswith(expected + "/"))
        request.reset_mock()
        robolectric.prepare(*self.args)
        robolectric.prepare(*self.args, offline=True)
        request.assert_not_called()

    @patch("robolectric.urlopen")
    def test_changed_cache_and_invalid_responses(self, request):
        file = self.dir / "android-all-instrumented-test.jar"
        file.write_bytes(b"x" * len(self.data))
        with self.assertRaises(SystemExit):
            robolectric.prepare(*self.args, offline=True)
        request.assert_not_called()
        request.side_effect = [BytesIO(b"y" * len(self.data)), BytesIO(self.data + b"!")]
        with self.assertRaises(SystemExit):
            robolectric.prepare(*self.args)
        self.assertEqual(list(self.dir.iterdir()), [file])
        self.assertEqual(file.read_bytes(), b"x" * len(self.data))
        request.side_effect = [BytesIO(self.data)]
        robolectric.prepare(*self.args)
        self.assertEqual(file.read_bytes(), self.data)


if __name__ == "__main__":
    main()
