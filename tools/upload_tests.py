"""Synthetic unit tests for tools/upload.py: fake DebugServer and GDB scripts."""

import contextlib
import io
import tempfile
import unittest
from pathlib import Path

import upload

GOOD_GDB = "echo 'ram-run: board ID 0xad97'; echo 'ram-run: verified'"


class UploadTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.calls = self.root / "calls"
        self.calls.write_text("", encoding="utf-8")
        self.fake(upload.SERVER, "echo 'target remote 127.0.0.1:1025'; exec sleep 30")

    def tearDown(self):
        self._tmp.cleanup()

    def fake(self, name: str, body: str):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        log = f'echo "{path.name} $*" >>"{self.calls}"'
        path.write_text(f"#!/bin/sh\n{log}\n{body}\n", encoding="utf-8")
        path.chmod(0o755)

    def upload(self, **kwargs) -> str:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            upload.upload(self.root, self.root / "app.elf", **{"attach_timeout": 5, **kwargs})
        return out.getvalue()

    def count(self, name: str) -> int:
        return sum(x.startswith(name) for x in self.calls.read_text(encoding="utf-8").splitlines())

    def test_success_detaches(self):
        self.fake(upload.GDB, GOOD_GDB)
        self.assertIn("upload: running", self.upload())
        self.assertIn("-batch -ex detach", self.calls.read_text(encoding="utf-8"))
        self.assertEqual(self.count("csky-debugserver"), 1)

    def test_missing_server(self):
        (self.root / upload.SERVER).unlink()
        with self.assertRaisesRegex(upload.UploadError, "setup/Makefile debugserver"):
            self.upload()

    def test_no_probe_fails_at_once(self):
        self.fake(upload.SERVER, "echo 'ERROR: No T-HEAD CKLINK has been connected'; exit 255")
        with self.assertRaisesRegex(upload.UploadError, "no CK-Link probe"):
            self.upload()
        self.assertEqual(self.count("csky-debugserver"), 1)

    def test_retries_until_console_answers(self):
        self.fake(
            upload.SERVER,
            f'[ "$(grep -c . "{self.calls}")" -ge 3 ] || exit 255\n'
            "echo 'target remote 127.0.0.1:1025'; exec sleep 30",
        )
        self.fake(upload.GDB, GOOD_GDB)
        self.upload()
        self.assertEqual(self.count("csky-debugserver"), 3)

    def test_console_never_answers(self):
        self.fake(upload.SERVER, "exit 255")
        with self.assertRaisesRegex(upload.UploadError, "did not answer"):
            self.upload(attach_timeout=0.4)

    def test_missed_menu_start_retries(self):
        self.fake(
            upload.GDB,
            f'[ "$(grep -c -- -gdb "{self.calls}")" -ge 2 ] || exec sleep 30\n' + GOOD_GDB,
        )
        self.assertIn("missed the menu's start", self.upload(entry_timeout=0.4))
        self.assertEqual(self.count("csky-debugserver"), 2)

    def test_gdb_failures(self):
        self.fake(upload.GDB, f"exit {upload.BAD_RECORD}")
        with self.assertRaisesRegex(upload.UploadError, "board record"):
            self.upload()
        self.fake(upload.GDB, GOOD_GDB + "; exit 1")
        with self.assertRaisesRegex(upload.UploadError, "after attaching"):
            self.upload()

    def test_clock(self):
        self.fake(upload.GDB, GOOD_GDB)
        self.upload()
        self.assertIn("loaded at 1000 kHz", self.upload(clock=1000))
        calls = self.calls.read_text(encoding="utf-8")
        self.assertIn("-setclk 120k ", calls)
        self.assertIn("-setclk 1000k ", calls)
        for clock in (99, 24001):
            with self.assertRaisesRegex(upload.UploadError, "100 to 24000 kHz"):
                self.upload(clock=clock)
        self.assertEqual(self.count("csky-debugserver"), 2)

    def test_failed_read_back(self):
        self.fake(upload.GDB, "echo 'ram-run: board ID 0xad97'")
        with self.assertRaisesRegex(upload.UploadError, "1000 kHz; try a lower --clock"):
            self.upload(clock=1000)

    def test_interactive_stops_at_main(self):
        self.fake(upload.GDB, "exit 0")
        self.upload(interactive=True)
        calls = self.calls.read_text(encoding="utf-8")
        self.assertIn("-ex tbreak main -ex continue", calls)
        self.assertNotIn("-batch", calls)


if __name__ == "__main__":
    unittest.main()
