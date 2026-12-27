#!/usr/bin/env python3
"""Wrap, unwrap and verify CRC-16/KERMIT + XZ containers (.dfxz / .xmp)."""

import argparse
import lzma
import struct
import sys
from pathlib import Path

XZ_MAGIC = b"\xfd7zXZ\x00"
XZ_FILTERS = [{"id": lzma.FILTER_LZMA2, "dict_size": 32768, "preset": 6}]
MAX_DECOMPRESSED_MEM = 64 << 20


def _make_crc_table():
    table = []
    for value in range(256):
        for _ in range(8):
            value = (value >> 1) ^ (0x8408 if value & 1 else 0)
        table.append(value)
    return table


CRC_TABLE = _make_crc_table()


def crc16_kermit(data):
    """Compute CRC-16/KERMIT (poly 0x1021 reflected to 0x8408, init 0)."""
    crc = 0
    for byte in data:
        crc = (crc >> 8) ^ CRC_TABLE[(crc ^ byte) & 255]
    return crc


def wrap_crc_xz(raw):
    """Wrap raw bytes in 2-byte LE CRC-16/KERMIT + XZ (LZMA2 32 KiB, CRC64)."""
    xz = lzma.compress(
        raw,
        format=lzma.FORMAT_XZ,
        check=lzma.CHECK_CRC64,
        filters=XZ_FILTERS,
    )
    return struct.pack("<H", crc16_kermit(raw)) + xz


def unwrap_crc_xz(content):
    """Decompress and verify a CRC-16/KERMIT + XZ container, or raise ValueError."""
    if len(content) < 8 or content[2:8] != XZ_MAGIC:
        raise ValueError("not a CRC16+XZ container (missing XZ magic at offset 2)")
    try:
        raw = lzma.decompress(
            content[2:], format=lzma.FORMAT_XZ, memlimit=MAX_DECOMPRESSED_MEM
        )
    except lzma.LZMAError as error:
        raise ValueError(f"XZ decompression failed: {error}") from None
    expected = struct.unpack_from("<H", content, 0)[0]
    actual = crc16_kermit(raw)
    if actual != expected:
        raise ValueError(f"CRC-16/KERMIT mismatch: got 0x{actual:04x}, expected 0x{expected:04x}")
    return raw


def _write_output(path, payload, *, force=False):
    if path.exists() and not force:
        raise ValueError(f"output already exists (use --force): {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(payload)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    p_verify = sub.add_parser("verify", help="verify CRC-16 and XZ integrity")
    p_verify.add_argument("input", type=Path, help="path to .dfxz or .xmp file")

    p_unwrap = sub.add_parser("unwrap", help="decompress and verify into raw binary")
    p_unwrap.add_argument("input", type=Path, help="input .dfxz or .xmp file")
    p_unwrap.add_argument("output", type=Path, help="output raw file path")
    p_unwrap.add_argument("--force", action="store_true", help="overwrite existing output")

    p_wrap = sub.add_parser("wrap", help="compress raw binary into CRC-16 + XZ")
    p_wrap.add_argument("input", type=Path, help="input raw binary file")
    p_wrap.add_argument("output", type=Path, help="output .dfxz or .xmp file")
    p_wrap.add_argument("--force", action="store_true", help="overwrite existing output")

    args = parser.parse_args(argv)
    assert crc16_kermit(b"123456789") == 0x2189
    try:
        if args.command == "verify":
            content = args.input.read_bytes()
            raw = unwrap_crc_xz(content)
            crc = struct.unpack_from("<H", content, 0)[0]
            first = struct.unpack_from("<I", raw, 0)[0] if len(raw) >= 4 else 0
            print(
                f"OK: compressed={len(content):,} B, raw={len(raw):,} B, "
                f"crc16=0x{crc:04x}, first_word=0x{first:08x}"
            )
            return 0
        if args.command == "unwrap":
            content = args.input.read_bytes()
            raw = unwrap_crc_xz(content)
            _write_output(args.output, raw, force=args.force)
            print(f"Unwrapped {len(content):,} B -> {len(raw):,} B ({args.output})")
            return 0
        if args.command == "wrap":
            raw = args.input.read_bytes()
            wrapped = wrap_crc_xz(raw)
            _write_output(args.output, wrapped, force=args.force)
            print(f"Wrapped {len(raw):,} B -> {len(wrapped):,} B ({args.output})")
            return 0
    except (OSError, ValueError, struct.error) as error:
        print(f"dfxz.py {args.command} failed: {error}", file=sys.stderr)
        return 2
    return 2


if __name__ == "__main__":
    sys.exit(main())
