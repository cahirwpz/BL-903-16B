"""Synthetic end-to-end tests for tools/flash.py (no retail fixtures)."""

import contextlib
import io
import lzma
import struct
import tempfile
import unittest
from pathlib import Path

import flash


def make_crc_xz(payload: bytes) -> bytes:
    xz = lzma.compress(
        payload,
        format=lzma.FORMAT_XZ,
        check=lzma.CHECK_CRC64,
        filters=[{"id": lzma.FILTER_LZMA2, "dict_size": 32768}],
    )
    return struct.pack("<H", flash.crc16_kermit(payload)) + xz


def make_synthetic_xmp() -> bytes:
    bmp = bytearray(flash.XMP_BMP_SIZE)
    bmp[0:2] = b"BM"
    struct.pack_into("<II", bmp, 18, flash.XMP_WIDTH, flash.XMP_HEIGHT)
    return make_crc_xz(bytes(bmp))


def make_synthetic_resource_bank() -> bytes:
    raw_sec = b"PALETTE0"
    xz_sec = make_crc_xz(b"SPRITE_DATA" * 16)
    out = bytearray(flash.RB_DIR_OFFSET + 4 + 12 * 2)
    struct.pack_into("<I", out, flash.RB_DIR_OFFSET, 2)
    off0 = len(out)
    out.extend(raw_sec)
    while len(out) % 4:
        out.append(0)
    off1 = len(out)
    out.extend(xz_sec)
    struct.pack_into("<H", out, 0, flash.crc16_kermit(raw_sec))
    struct.pack_into("<H", out, 2, flash.crc16_kermit(xz_sec))
    struct.pack_into("<III", out, flash.RB_DIR_OFFSET + 4, 0, off0, len(raw_sec))
    struct.pack_into("<III", out, flash.RB_DIR_OFFSET + 16, 2, off1, len(xz_sec))
    return bytes(out)


def make_synthetic_dfxz() -> bytes:
    payload = struct.pack("<I", flash.STARTUP_WORD) + b"\x00" * 32 + flash.SDK_ID
    return make_crc_xz(payload)


class FlashToolTest(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def _make_constituents(self) -> Path:
        src = self.root / "src"
        fs = src / "fs"
        (fs / "EmptyDir").mkdir(parents=True)
        (fs / "YogaGameData" / "GAMECODE").mkdir(parents=True)
        (fs / "YogaGameData" / "GAME1" / "RESOURCE").mkdir(parents=True)

        (src / "boot.bin").write_bytes(b"\xaa" * flash.FAT_OFFSET)
        (src / "tail.bin").write_bytes(b"\x55" * flash.TAIL_SIZE)

        (fs / "empty.txt").write_bytes(b"")
        (fs / "YogaGameData" / "GAMECODE" / "code_HELLO.bin.dfxz").write_bytes(
            make_synthetic_dfxz()
        )
        (fs / "YogaGameData" / "GAME1" / "RESOURCE" / "Hello World.xmp").write_bytes(
            make_synthetic_xmp()
        )
        (fs / "YogaGameData" / "GAME1" / "RESOURCE" / "Hello World.bin").write_bytes(
            make_synthetic_resource_bank()
        )
        (fs / "YogaGameData" / "GAME1" / "RESOURCE" / "GameList.txt").write_bytes(
            b"HELLO WORLD\n"
        )
        # Multi-cluster file (> 4 KiB)
        (fs / "YogaGameData" / "large.txt").write_bytes(bytes(range(256)) * 40)
        return src

    def test_pack_inspect_unpack_roundtrip(self) -> None:
        src = self._make_constituents()
        img = self.root / "flash.bin"
        self.assertEqual(flash.pack_image(src, img), 0)
        self.assertEqual(img.stat().st_size, flash.FLASH_SIZE)

        # Verify boot, tail and 0xFF erased free clusters.
        raw = img.read_bytes()
        self.assertEqual(raw[: flash.FAT_OFFSET], b"\xaa" * flash.FAT_OFFSET)
        self.assertEqual(raw[flash.TAIL_OFFSET :], b"\x55" * flash.TAIL_SIZE)
        fat = flash.Fat16(raw, flash.FAT_OFFSET)
        free_cluster = next(
            c for c in range(2, fat.clusters + 2) if fat.fat(c) == 0
        )
        pos = fat.data_offset + (free_cluster - 2) * fat.cluster_size
        self.assertEqual(raw[pos : pos + fat.cluster_size], b"\xff" * fat.cluster_size)

        # Inspect passes all container & FAT integrity checks.
        self.assertEqual(flash.inspect_image(img), 0)

        # List prints directories and files with sizes without extracting.
        listing = io.StringIO()
        with contextlib.redirect_stdout(listing):
            self.assertEqual(flash.list_image(img), 0)
        lines = listing.getvalue().splitlines()
        self.assertIn("     <DIR>  EmptyDir/", lines)
        self.assertIn("         0  empty.txt", lines)
        self.assertIn("     10240  YogaGameData/large.txt", lines)
        self.assertIn("        12  YogaGameData/GAME1/RESOURCE/GameList.txt", lines)

        # Unpack and verify exact directory/file parity.
        unpacked = self.root / "unpacked"
        self.assertEqual(flash.unpack_image(img, unpacked), 0)
        self.assertEqual((unpacked / "boot.bin").read_bytes(), b"\xaa" * flash.FAT_OFFSET)
        self.assertEqual((unpacked / "tail.bin").read_bytes(), b"\x55" * flash.TAIL_SIZE)
        self.assertTrue((unpacked / "fs" / "EmptyDir").is_dir())

        src_files = {
            p.relative_to(src / "fs").as_posix(): p.read_bytes()
            for p in (src / "fs").rglob("*")
            if p.is_file()
        }
        got_files = {
            p.relative_to(unpacked / "fs").as_posix(): p.read_bytes()
            for p in (unpacked / "fs").rglob("*")
            if p.is_file()
        }
        self.assertEqual(got_files, src_files)

    def test_guards_and_errors(self) -> None:
        src = self._make_constituents()
        img = self.root / "flash.bin"
        self.assertEqual(flash.pack_image(src, img), 0)

        # Existing output image requires --force.
        with self.assertRaises(ValueError):
            flash.pack_image(src, img, force=False)
        self.assertEqual(flash.pack_image(src, img, force=True), 0)

        # Non-empty unpack directory requires --force.
        out = self.root / "out"
        out.mkdir()
        (out / "marker").write_text("keep")
        with self.assertRaises(ValueError):
            flash.unpack_image(img, out, force=False)
        self.assertEqual(flash.unpack_image(img, out, force=True), 0)

        # Wrong boot.bin size fails cleanly.
        bad_boot = self.root / "bad_boot.bin"
        bad_boot.write_bytes(b"\x00" * 16)
        with self.assertRaises(ValueError):
            flash.pack_image(src, self.root / "bad.bin", boot_path=bad_boot)

        # Volume overflow raises ValueError rather than silently truncating.
        (src / "fs" / "too_big.dat").write_bytes(b"\x01" * (33 * 1024 * 1024))
        with self.assertRaises(ValueError):
            flash.pack_image(src, self.root / "overflow.bin")


if __name__ == "__main__":
    unittest.main()
