#!/usr/bin/env python3
"""Inspect, decode and encode Taixin TXW818 scrambled SPI boot loader code.

Usage:
  boot.py inspect INPUT
  boot.py decode INPUT OUTPUT [--raw] [--offset N] [--length N] [--key HEX] [--force]
  boot.py encode INPUT OUTPUT [--key HEX] [--force]

When INPUT starts with the Taixin SPI boot magic (0x5A69) and --raw is not set,
decode reads code_offset and code_length from the header and validates header
CRC-16/MODBUS blocks first. See docs/boot.md and docs/boot-encoding.md.
"""

import argparse
import struct
import sys
from pathlib import Path

BOOT_MAGIC = 0x5A69
DEFAULT_KEY = 0x519D30E2
HEADER_SIZE = 0x20

# Standard FIPS-197 AES forward S-box.
SBOX = bytes(
    [
        0x63, 0x7C, 0x77, 0x7B, 0xF2, 0x6B, 0x6F, 0xC5, 0x30, 0x01, 0x67, 0x2B, 0xFE, 0xD7, 0xAB, 0x76,
        0xCA, 0x82, 0xC9, 0x7D, 0xFA, 0x59, 0x47, 0xF0, 0xAD, 0xD4, 0xA2, 0xAF, 0x9C, 0xA4, 0x72, 0xC0,
        0xB7, 0xFD, 0x93, 0x26, 0x36, 0x3F, 0xF7, 0xCC, 0x34, 0xA5, 0xE5, 0xF1, 0x71, 0xD8, 0x31, 0x15,
        0x04, 0xC7, 0x23, 0xC3, 0x18, 0x96, 0x05, 0x9A, 0x07, 0x12, 0x80, 0xE2, 0xEB, 0x27, 0xB2, 0x75,
        0x09, 0x83, 0x2C, 0x1A, 0x1B, 0x6E, 0x5A, 0xA0, 0x52, 0x3B, 0xD6, 0xB3, 0x29, 0xE3, 0x2F, 0x84,
        0x53, 0xD1, 0x00, 0xED, 0x20, 0xFC, 0xB1, 0x5B, 0x6A, 0xCB, 0xBE, 0x39, 0x4A, 0x4C, 0x58, 0xCF,
        0xD0, 0xEF, 0xAA, 0xFB, 0x43, 0x4D, 0x33, 0x85, 0x45, 0xF9, 0x02, 0x7F, 0x50, 0x3C, 0x9F, 0xA8,
        0x51, 0xA3, 0x40, 0x8F, 0x92, 0x9D, 0x38, 0xF5, 0xBC, 0xB6, 0xDA, 0x21, 0x10, 0xFF, 0xF3, 0xD2,
        0xCD, 0x0C, 0x13, 0xEC, 0x5F, 0x97, 0x44, 0x17, 0xC4, 0xA7, 0x7E, 0x3D, 0x64, 0x5D, 0x19, 0x73,
        0x60, 0x81, 0x4F, 0xDC, 0x22, 0x2A, 0x90, 0x88, 0x46, 0xEE, 0xB8, 0x14, 0xDE, 0x5E, 0x0B, 0xDB,
        0xE0, 0x32, 0x3A, 0x0A, 0x49, 0x06, 0x24, 0x5C, 0xC2, 0xD3, 0xAC, 0x62, 0x91, 0x95, 0xE4, 0x79,
        0xE7, 0xC8, 0x37, 0x6D, 0x8D, 0xD5, 0x4E, 0xA9, 0x6C, 0x56, 0xF4, 0xEA, 0x65, 0x7A, 0xAE, 0x08,
        0xBA, 0x78, 0x25, 0x2E, 0x1C, 0xA6, 0xB4, 0xC6, 0xE8, 0xDD, 0x74, 0x1F, 0x4B, 0xBD, 0x8B, 0x8A,
        0x70, 0x3E, 0xB5, 0x66, 0x48, 0x03, 0xF6, 0x0E, 0x61, 0x35, 0x57, 0xB9, 0x86, 0xC1, 0x1D, 0x9E,
        0xE1, 0xF8, 0x98, 0x11, 0x69, 0xD9, 0x8E, 0x94, 0x9B, 0x1E, 0x87, 0xE9, 0xCE, 0x55, 0x28, 0xDF,
        0x8C, 0xA1, 0x89, 0x0D, 0xBF, 0xE6, 0x42, 0x68, 0x41, 0x99, 0x2D, 0x0F, 0xB0, 0x54, 0xBB, 0x16,
    ]
)

INV_SBOX = bytes(SBOX.index(i) for i in range(256))
BITREV8 = bytes(int(f"{i:08b}"[::-1], 2) for i in range(256))


def _gf_mul(a, b):
    product = 0
    for _ in range(8):
        if b & 1:
            product ^= a
        high = a & 0x80
        a = (a << 1) & 0xFF
        if high:
            a ^= 0x1B
        b >>= 1
    return product


_MUL2 = bytes(_gf_mul(2, i) for i in range(256))
_MUL3 = bytes(_gf_mul(3, i) for i in range(256))
_MUL9 = bytes(_gf_mul(9, i) for i in range(256))
_MUL11 = bytes(_gf_mul(11, i) for i in range(256))
_MUL13 = bytes(_gf_mul(13, i) for i in range(256))
_MUL14 = bytes(_gf_mul(14, i) for i in range(256))


def _make_modbus_table():
    table = []
    for value in range(256):
        for _ in range(8):
            value = (value >> 1) ^ (0xA001 if value & 1 else 0)
        table.append(value)
    return table


_MODBUS_TABLE = _make_modbus_table()


def crc16_modbus(data):
    """Compute CRC-16/MODBUS (poly 0x8005 reflected to 0xA001, init 0xFFFF)."""
    crc = 0xFFFF
    for byte in data:
        crc = (crc >> 8) ^ _MODBUS_TABLE[(crc ^ byte) & 0xFF]
    return crc


def _bitrev32(value):
    return (
        (BITREV8[value & 0xFF] << 24)
        | (BITREV8[(value >> 8) & 0xFF] << 16)
        | (BITREV8[(value >> 16) & 0xFF] << 8)
        | BITREV8[(value >> 24) & 0xFF]
    )


def addr_mask(word_index):
    """Return the 32-bit LE address XOR mask for a 32-bit word index."""
    shifted = ((word_index << 23) & 0xFFFFFFFF) ^ (word_index & 0xFFFFFFFF)
    return _bitrev32(shifted)


def encode_word(word_bytes, word_index, key=DEFAULT_KEY):
    """Encode one 4-byte LE plaintext word at word_index."""
    p0, p1, p2, p3 = word_bytes
    a0 = BITREV8[p0]
    a1 = BITREV8[p2]
    a2 = SBOX[((p3 & 0x0F) << 4) | (p1 >> 4)]
    a3 = SBOX[((p1 & 0x0F) << 4) | (p3 >> 4)]

    # Circulant MixColumns with first column [2, 3, 1, 1].
    b0 = _MUL2[a0] ^ a1 ^ a2 ^ _MUL3[a3]
    b1 = _MUL3[a0] ^ _MUL2[a1] ^ a2 ^ a3
    b2 = a0 ^ _MUL3[a1] ^ _MUL2[a2] ^ a3
    b3 = a0 ^ a1 ^ _MUL3[a2] ^ _MUL2[a3]

    mask = key ^ addr_mask(word_index)
    return bytes(
        (
            b0 ^ (mask & 0xFF),
            b1 ^ ((mask >> 8) & 0xFF),
            b2 ^ ((mask >> 16) & 0xFF),
            b3 ^ ((mask >> 24) & 0xFF),
        )
    )


def decode_word(word_bytes, word_index, key=DEFAULT_KEY):
    """Decode one 4-byte LE scrambled word at word_index."""
    mask = key ^ addr_mask(word_index)
    b0 = word_bytes[0] ^ (mask & 0xFF)
    b1 = word_bytes[1] ^ ((mask >> 8) & 0xFF)
    b2 = word_bytes[2] ^ ((mask >> 16) & 0xFF)
    b3 = word_bytes[3] ^ ((mask >> 24) & 0xFF)

    # Inverse circulant MixColumns with first column [14, 11, 13, 9].
    a0 = _MUL14[b0] ^ _MUL9[b1] ^ _MUL13[b2] ^ _MUL11[b3]
    a1 = _MUL11[b0] ^ _MUL14[b1] ^ _MUL9[b2] ^ _MUL13[b3]
    a2 = _MUL13[b0] ^ _MUL11[b1] ^ _MUL14[b2] ^ _MUL9[b3]
    a3 = _MUL9[b0] ^ _MUL13[b1] ^ _MUL11[b2] ^ _MUL14[b3]

    p0 = BITREV8[a0]
    p2 = BITREV8[a1]
    s2 = INV_SBOX[a2]
    s3 = INV_SBOX[a3]
    p1 = ((s2 & 0x0F) << 4) | (s3 >> 4)
    p3 = ((s3 & 0x0F) << 4) | (s2 >> 4)
    return bytes((p0, p1, p2, p3))


def encode_code(plain, key=DEFAULT_KEY, start_word=0):
    """Encode a 4-byte-aligned plain boot loader code blob."""
    if len(plain) % 4 != 0:
        raise ValueError(f"code length must be a multiple of 4 (got {len(plain)})")
    out = bytearray(len(plain))
    bitrev8 = BITREV8
    sbox = SBOX
    m2, m3 = _MUL2, _MUL3
    for offset in range(0, len(plain), 4):
        p0 = plain[offset]
        p1 = plain[offset + 1]
        p2 = plain[offset + 2]
        p3 = plain[offset + 3]
        a0 = bitrev8[p0]
        a1 = bitrev8[p2]
        a2 = sbox[((p3 & 0x0F) << 4) | (p1 >> 4)]
        a3 = sbox[((p1 & 0x0F) << 4) | (p3 >> 4)]

        b0 = m2[a0] ^ a1 ^ a2 ^ m3[a3]
        b1 = m3[a0] ^ m2[a1] ^ a2 ^ a3
        b2 = a0 ^ m3[a1] ^ m2[a2] ^ a3
        b3 = a0 ^ a1 ^ m3[a2] ^ m2[a3]

        w_idx = start_word + (offset >> 2)
        shifted = ((w_idx << 23) & 0xFFFFFFFF) ^ (w_idx & 0xFFFFFFFF)
        mask = key ^ (
            (bitrev8[shifted & 0xFF] << 24)
            | (bitrev8[(shifted >> 8) & 0xFF] << 16)
            | (bitrev8[(shifted >> 16) & 0xFF] << 8)
            | bitrev8[(shifted >> 24) & 0xFF]
        )
        out[offset] = b0 ^ (mask & 0xFF)
        out[offset + 1] = b1 ^ ((mask >> 8) & 0xFF)
        out[offset + 2] = b2 ^ ((mask >> 16) & 0xFF)
        out[offset + 3] = b3 ^ ((mask >> 24) & 0xFF)
    return bytes(out)


def decode_code(scrambled, key=DEFAULT_KEY, start_word=0):
    """Decode a 4-byte-aligned scrambled boot loader code blob."""
    if len(scrambled) % 4 != 0:
        raise ValueError(f"code length must be a multiple of 4 (got {len(scrambled)})")
    out = bytearray(len(scrambled))
    bitrev8 = BITREV8
    inv_sbox = INV_SBOX
    m9, m11, m13, m14 = _MUL9, _MUL11, _MUL13, _MUL14
    for offset in range(0, len(scrambled), 4):
        w_idx = start_word + (offset >> 2)
        shifted = ((w_idx << 23) & 0xFFFFFFFF) ^ (w_idx & 0xFFFFFFFF)
        mask = key ^ (
            (bitrev8[shifted & 0xFF] << 24)
            | (bitrev8[(shifted >> 8) & 0xFF] << 16)
            | (bitrev8[(shifted >> 16) & 0xFF] << 8)
            | bitrev8[(shifted >> 24) & 0xFF]
        )
        b0 = scrambled[offset] ^ (mask & 0xFF)
        b1 = scrambled[offset + 1] ^ ((mask >> 8) & 0xFF)
        b2 = scrambled[offset + 2] ^ ((mask >> 16) & 0xFF)
        b3 = scrambled[offset + 3] ^ ((mask >> 24) & 0xFF)

        a0 = m14[b0] ^ m9[b1] ^ m13[b2] ^ m11[b3]
        a1 = m11[b0] ^ m14[b1] ^ m9[b2] ^ m13[b3]
        a2 = m13[b0] ^ m11[b1] ^ m14[b2] ^ m9[b3]
        a3 = m9[b0] ^ m13[b1] ^ m11[b2] ^ m14[b3]

        s2 = inv_sbox[a2]
        s3 = inv_sbox[a3]
        out[offset] = bitrev8[a0]
        out[offset + 1] = ((s2 & 0x0F) << 4) | (s3 >> 4)
        out[offset + 2] = bitrev8[a1]
        out[offset + 3] = ((s3 & 0x0F) << 4) | (s2 >> 4)
    return bytes(out)


def parse_header(data):
    """Parse and verify the 32-byte Taixin SPI boot header at offset 0."""
    if len(data) < HEADER_SIZE:
        raise ValueError(f"input too short for boot header ({len(data)} < {HEADER_SIZE})")
    (
        flag,
        version,
        size,
        load_addr,
        run_addr,
        code_offset,
        code_length,
        code_crc,
        field_16,
        spi_clk,
        flags,
        mode,
        reserved,
        head_crc,
    ) = struct.unpack_from("<HBBIIIIHHBBHHH", data, 0)
    if flag != BOOT_MAGIC:
        raise ValueError(f"bad boot magic 0x{flag:04x} (expected 0x{BOOT_MAGIC:04x})")
    actual_crc = crc16_modbus(data[:0x1E])
    if actual_crc != head_crc:
        raise ValueError(
            f"boot header CRC-16/MODBUS mismatch: got 0x{actual_crc:04x}, "
            f"expected 0x{head_crc:04x}"
        )
    return {
        "flag": flag,
        "version": version,
        "size": size,
        "load_addr": load_addr,
        "run_addr": run_addr,
        "code_offset": code_offset,
        "code_length": code_length,
        "code_crc": code_crc,
        "field_16": field_16,
        "spi_clk": spi_clk,
        "flags": flags,
        "aes_en": bool(flags & 0x80),
        "crc_en": bool(flags & 0x40),
        "mode": mode,
        "reserved": reserved,
        "head_crc": head_crc,
    }


def _parse_int(text):
    return int(text, 0)


def _write_output(path, payload, *, force=False):
    if path.exists() and not force:
        raise ValueError(f"output already exists (use --force): {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(payload)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    p_inspect = sub.add_parser("inspect", help="inspect a Taixin SPI boot header")
    p_inspect.add_argument("input", type=Path, help="path to flash dump or boot.bin")

    p_decode = sub.add_parser("decode", help="decode scrambled boot loader code")
    p_decode.add_argument("input", type=Path, help="boot image or raw code blob")
    p_decode.add_argument("output", type=Path, help="decoded binary output path")
    p_decode.add_argument(
        "--raw", action="store_true", help="treat input as raw code (ignore 0x5A69 header)"
    )
    p_decode.add_argument("--offset", type=_parse_int, default=None, help="byte offset")
    p_decode.add_argument("--length", type=_parse_int, default=None, help="byte length")
    p_decode.add_argument(
        "--key", type=_parse_int, default=DEFAULT_KEY, help="32-bit LE key word"
    )
    p_decode.add_argument("--force", action="store_true", help="overwrite existing output")

    p_encode = sub.add_parser("encode", help="encode plain boot loader code")
    p_encode.add_argument("input", type=Path, help="plain 4-byte-aligned code binary")
    p_encode.add_argument("output", type=Path, help="scrambled code output path")
    p_encode.add_argument(
        "--key", type=_parse_int, default=DEFAULT_KEY, help="32-bit LE key word"
    )
    p_encode.add_argument("--force", action="store_true", help="overwrite existing output")

    args = parser.parse_args(argv)
    assert crc16_modbus(b"123456789") == 0x4B37
    try:
        if args.command == "inspect":
            data = args.input.read_bytes()
            hdr = parse_header(data)
            print(
                f"OK: magic=0x{hdr['flag']:04x} ver={hdr['version']} "
                f"load=0x{hdr['load_addr']:08x} run=0x{hdr['run_addr']:08x} "
                f"code=0x{hdr['code_offset']:x}+0x{hdr['code_length']:x} "
                f"({hdr['code_length']:,} B) aes={int(hdr['aes_en'])} "
                f"crc={int(hdr['crc_en'])} code_crc=0x{hdr['code_crc']:04x} "
                f"head_crc=0x{hdr['head_crc']:04x}"
            )
            return 0
        if args.command == "decode":
            data = args.input.read_bytes()
            use_header = (
                not args.raw
                and args.offset is None
                and args.length is None
                and len(data) >= HEADER_SIZE
                and struct.unpack_from("<H", data, 0)[0] == BOOT_MAGIC
            )
            if use_header:
                hdr = parse_header(data)
                if not hdr["aes_en"]:
                    raise ValueError("header has aes_en=0 (code is not scrambled)")
                offset = hdr["code_offset"]
                length = hdr["code_length"]
            else:
                offset = 0 if args.offset is None else args.offset
                length = (len(data) - offset) if args.length is None else args.length
            if offset < 0 or length < 0 or offset + length > len(data):
                raise ValueError(
                    f"slice 0x{offset:x}+0x{length:x} out of range for {len(data)} B input"
                )
            plain = decode_code(data[offset : offset + length], key=args.key)
            _write_output(args.output, plain, force=args.force)
            first = struct.unpack_from("<I", plain, 0)[0] if len(plain) >= 4 else 0
            print(
                f"Decoded {length:,} B from 0x{offset:x} -> {args.output} "
                f"(first_word=0x{first:08x}, crc16=0x{crc16_modbus(plain):04x})"
            )
            return 0
        if args.command == "encode":
            plain = args.input.read_bytes()
            scrambled = encode_code(plain, key=args.key)
            _write_output(args.output, scrambled, force=args.force)
            print(f"Encoded {len(plain):,} B -> {args.output}")
            return 0
    except (OSError, ValueError, struct.error) as error:
        print(f"boot.py {args.command} failed: {error}", file=sys.stderr)
        return 2
    return 2


if __name__ == "__main__":
    sys.exit(main())
