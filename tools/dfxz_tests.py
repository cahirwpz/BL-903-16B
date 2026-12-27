"""Synthetic unit tests for tools/dfxz.py."""

import struct
import tempfile
import unittest
from pathlib import Path

import dfxz


class DfxzTest(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_crc16_vector(self) -> None:
        self.assertEqual(dfxz.crc16_kermit(b"123456789"), 0x2189)

    def test_wrap_verify_unwrap_roundtrip(self) -> None:
        raw_in = self.root / "app.bin"
        wrapped = self.root / "app.dfxz"
        raw_out = self.root / "unwrapped.bin"
        payload = struct.pack("<I", 0x38000A68) + bytes(range(256)) * 16
        raw_in.write_bytes(payload)

        self.assertEqual(dfxz.main(["wrap", str(raw_in), str(wrapped)]), 0)
        self.assertEqual(dfxz.main(["verify", str(wrapped)]), 0)
        self.assertEqual(dfxz.main(["unwrap", str(wrapped), str(raw_out)]), 0)
        self.assertEqual(raw_out.read_bytes(), payload)

        # Overwrite requires --force.
        self.assertEqual(dfxz.main(["unwrap", str(wrapped), str(raw_out)]), 2)
        self.assertEqual(
            dfxz.main(["unwrap", str(wrapped), str(raw_out), "--force"]), 0
        )

    def test_corrupt_inputs_rejected(self) -> None:
        good = dfxz.wrap_crc_xz(b"synthetic payload")
        # Bad magic
        with self.assertRaises(ValueError):
            dfxz.unwrap_crc_xz(b"\x00\x00not_xz_stream")
        # Bad CRC
        bad_crc = bytes([good[0] ^ 0xFF]) + good[1:]
        with self.assertRaises(ValueError):
            dfxz.unwrap_crc_xz(bad_crc)
        # Truncated XZ stream
        with self.assertRaises(ValueError):
            dfxz.unwrap_crc_xz(good[:-4])


if __name__ == "__main__":
    unittest.main()
