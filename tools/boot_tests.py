"""Synthetic unit tests for tools/boot.py."""

import struct
import tempfile
import unittest
from pathlib import Path

import boot


def _make_boot_image(code_bytes, *, code_offset=0x40, aes_en=True):
    """Build a minimal synthetic Taixin SPI boot image."""
    flags = (0x80 if aes_en else 0x00) | 0x40
    code_crc = boot.crc16_modbus(code_bytes)
    head = struct.pack(
        "<HBBIIIIHHBBHH",
        boot.BOOT_MAGIC,
        0,
        0x1C,
        0x18000000,
        0x18000000,
        code_offset,
        len(code_bytes),
        code_crc,
        0x0010,
        16,
        flags,
        0x0D28,
        0,
    )
    head += struct.pack("<H", boot.crc16_modbus(head))
    padding = b"\x00" * (code_offset - len(head))
    payload = boot.encode_code(code_bytes) if aes_en else code_bytes
    return head + padding + payload


class BootTest(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)

    def tearDown(self) -> None:
        self.tmp.cleanup()

    def test_crc16_modbus_vector(self) -> None:
        self.assertEqual(boot.crc16_modbus(b"123456789"), 0x4B37)

    def test_zero_word_and_address_mask(self) -> None:
        # At w_idx = 0, MC(0, 0, SBOX[0], SBOX[0]) ^ DEFAULT_KEY == 0x32383024.
        enc0 = boot.encode_word(b"\x00\x00\x00\x00", 0)
        self.assertEqual(struct.unpack("<I", enc0)[0], 0x32383024)
        self.assertEqual(boot.decode_word(enc0, 0), b"\x00\x00\x00\x00")

        # Exercise every word-index bit 0..16, including bit 8 shift wrap.
        for bit in range(17):
            w_idx = 1 << bit
            enc = boot.encode_word(b"\x00\x00\x00\x00", w_idx)
            expected = 0x32383024 ^ boot.addr_mask(w_idx)
            self.assertEqual(struct.unpack("<I", enc)[0], expected)
            self.assertEqual(boot.decode_word(enc, w_idx), b"\x00\x00\x00\x00")

    def test_full_byte_domain_roundtrip(self) -> None:
        # Cover all 256 values across all four byte positions and arbitrary keys.
        plain = bytearray()
        for i in range(256):
            plain.extend((i, (i * 3 + 7) & 0xFF, (i ^ 0xA5) & 0xFF, (255 - i) & 0xFF))
        plain_bytes = bytes(plain)

        for key in (boot.DEFAULT_KEY, 0x00000000, 0xDEADBEEF):
            for start_word in (0, 0x100, 0x13580):
                scrambled = boot.encode_code(plain_bytes, key=key, start_word=start_word)
                self.assertNotEqual(scrambled, plain_bytes)
                self.assertEqual(
                    boot.decode_code(scrambled, key=key, start_word=start_word),
                    plain_bytes,
                )
                # Word helper matches bulk helper.
                self.assertEqual(
                    boot.encode_word(plain_bytes[:4], start_word, key=key),
                    scrambled[:4],
                )
                self.assertEqual(
                    boot.decode_word(scrambled[:4], start_word, key=key),
                    plain_bytes[:4],
                )

    def test_non_aligned_rejected(self) -> None:
        with self.assertRaises(ValueError):
            boot.encode_code(b"\x01\x02\x03")
        with self.assertRaises(ValueError):
            boot.decode_code(b"\x01\x02\x03")

    def test_cli_header_and_raw_roundtrip(self) -> None:
        plain = struct.pack("<4I", 0x18000A68, 0x180009B8, 0x20001740, 0x00000000)
        image = _make_boot_image(plain, code_offset=0x40, aes_en=True)
        img_path = self.root / "boot.bin"
        dec_path = self.root / "decoded.bin"
        enc_path = self.root / "encoded.bin"
        raw_dec_path = self.root / "raw_decoded.bin"
        img_path.write_bytes(image)

        self.assertEqual(boot.main(["inspect", str(img_path)]), 0)
        self.assertEqual(boot.main(["decode", str(img_path), str(dec_path)]), 0)
        self.assertEqual(dec_path.read_bytes(), plain)

        # Overwrite requires --force.
        self.assertEqual(boot.main(["decode", str(img_path), str(dec_path)]), 2)
        self.assertEqual(
            boot.main(["decode", str(img_path), str(dec_path), "--force"]), 0
        )

        # Raw encode + raw decode round-trip matches image payload.
        self.assertEqual(boot.main(["encode", str(dec_path), str(enc_path)]), 0)
        self.assertEqual(enc_path.read_bytes(), image[0x40:])
        self.assertEqual(
            boot.main(["decode", "--raw", str(enc_path), str(raw_dec_path)]), 0
        )
        self.assertEqual(raw_dec_path.read_bytes(), plain)

    def test_corrupt_header_and_plain_image_rejected(self) -> None:
        plain = b"\x11\x22\x33\x44" * 4
        bad_crc_img = bytearray(_make_boot_image(plain))
        bad_crc_img[0x1F] ^= 0xFF
        with self.assertRaises(ValueError):
            boot.parse_header(bytes(bad_crc_img))

        plain_img_path = self.root / "plain.bin"
        plain_img_path.write_bytes(_make_boot_image(plain, aes_en=False))
        self.assertEqual(
            boot.main(["decode", str(plain_img_path), str(self.root / "out.bin")]), 2
        )


if __name__ == "__main__":
    unittest.main()
