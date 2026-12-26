#!/usr/bin/env python3
"""Read-only aggregate inspection of a privately supplied BL-903-16B image."""

import argparse
import collections
import lzma
import struct
import sys
from pathlib import Path

OFFSET = 0x65000
FLASH_SIZE = 0x2000000
SDK_ID = b"hgSDK-v2.5.2.7-27685"


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def crc16_kermit(data):
    crc = 0
    for byte in data:
        crc = (crc >> 8) ^ CRC_TABLE[(crc ^ byte) & 255]
    return crc


def crc_table():
    table = []
    for value in range(256):
        for _ in range(8):
            value = (value >> 1) ^ (0x8408 if value & 1 else 0)
        table.append(value)
    return table


CRC_TABLE = crc_table()


class Fat16:
    def __init__(self, data, offset):
        self.data = data
        self.offset = offset
        bpb = data[offset:offset + 512]
        if len(bpb) != 512 or bpb[510:512] != b"\x55\xaa":
            raise ValueError("missing FAT boot-sector signature")
        self.bps = u16(bpb, 11)
        self.spc = bpb[13]
        self.reserved = u16(bpb, 14)
        self.copies = bpb[16]
        self.root_entries = u16(bpb, 17)
        self.sectors = u16(bpb, 19) or u32(bpb, 32)
        self.fat_sectors = u16(bpb, 22)
        if (
            self.bps not in (512, 1024, 2048, 4096)
            or self.spc not in (1, 2, 4, 8, 16, 32, 64, 128)
            or not all((self.reserved, self.copies, self.root_entries,
                        self.sectors, self.fat_sectors))
        ):
            raise ValueError("invalid FAT geometry")
        self.cluster_size = self.bps * self.spc
        self.root_sectors = (self.root_entries * 32 + self.bps - 1) // self.bps
        overhead = self.reserved + self.copies * self.fat_sectors + self.root_sectors
        self.clusters = (self.sectors - overhead) // self.spc
        self.end = offset + self.sectors * self.bps
        self.fat_offset = offset + self.reserved * self.bps
        self.root_offset = self.fat_offset + self.copies * self.fat_sectors * self.bps
        self.data_offset = self.root_offset + self.root_sectors * self.bps
        if not (4085 <= self.clusters < 65525):
            raise ValueError("not a FAT16 cluster count")
        if self.end > len(data) or (self.clusters + 2) * 2 > self.fat_sectors * self.bps:
            raise ValueError("volume or FAT exceeds available data")
        self.references = collections.Counter()
        self.length_errors = 0

    def fat(self, cluster):
        return u16(self.data, self.fat_offset + 2 * cluster)

    def chain_data(self, start, size=None):
        if start == 0:
            if size not in (0, None):
                self.length_errors += 1
            return b""
        cluster = start
        seen = set()
        parts = []
        while cluster < 0xfff8:
            if not (2 <= cluster < self.clusters + 2) or cluster in seen:
                raise ValueError("invalid / cyclic cluster chain")
            seen.add(cluster)
            self.references[cluster] += 1
            pos = self.data_offset + (cluster - 2) * self.cluster_size
            parts.append(self.data[pos:pos + self.cluster_size])
            cluster = self.fat(cluster)
        content = b"".join(parts)
        if size is not None:
            if len(seen) != (size + self.cluster_size - 1) // self.cluster_size:
                self.length_errors += 1
            content = content[:size]
        return content

    @staticmethod
    def entries(directory):
        # FAT long filename records are stored in reverse ordinal order.
        # Short names suffice for entries without LFN records.
        long_parts = {}
        for pos in range(0, len(directory) - 31, 32):
            item = directory[pos:pos + 32]
            if item[0] == 0:
                break
            if item[0] == 0xe5:
                long_parts.clear()
                continue
            attr = item[11]
            if attr == 0x0f:
                if item[0] & 0x40:
                    long_parts.clear()
                long_parts[item[0] & 0x1f] = item[1:11] + item[14:26] + item[28:32]
                continue
            short = item[:8].decode("ascii", "replace").rstrip()
            ext = item[8:11].decode("ascii", "replace").rstrip()
            if long_parts:
                name = b"".join(long_parts[n] for n in sorted(long_parts))
                name = name.decode("utf-16le", "replace").split("\x00", 1)[0].rstrip("\uffff")
            else:
                name = short + ("." + ext if ext else "")
            long_parts.clear()
            if short in (".", "..") or attr & 0x08:
                continue
            yield name, attr, u16(item, 26), u32(item, 28)

    def files(self):
        root = self.data[self.root_offset:self.root_offset + self.root_entries * 32]
        pending = [root]
        visited_directories = set()
        while pending:
            directory = pending.pop()
            for name, attr, start, size in self.entries(directory):
                if attr & 0x10:
                    if not start or start in visited_directories:
                        raise ValueError("invalid or repeatedly referenced directory")
                    visited_directories.add(start)
                    pending.append(self.chain_data(start))
                else:
                    yield name, self.chain_data(start, size)

    def allocation_summary(self):
        # Ignore bad/reserved clusters when reporting unreferenced allocations.
        allocated = {
            c for c in range(2, self.clusters + 2)
            if 2 <= self.fat(c) < 0xfff0 or self.fat(c) >= 0xfff8
        }
        free = sum(self.fat(c) == 0 for c in range(2, self.clusters + 2))
        return free, sum(n > 1 for n in self.references.values()), len(allocated - self.references.keys())


def inspect(path):
    if path.stat().st_size != FLASH_SIZE:
        raise ValueError("expected a 32 MiB flash image")
    data = path.read_bytes()
    fat = Fat16(data, OFFSET)
    print(f"Flash bytes: {len(data):,}")
    print(f"16 MiB halves identical: {data[:FLASH_SIZE // 2] == data[FLASH_SIZE // 2:]}")
    print(f"FAT offset: 0x{fat.offset:07x}")
    print(f"FAT end (exclusive): 0x{fat.end:07x}")
    print(f"Bytes per sector: {fat.bps}")
    print(f"Sectors per cluster: {fat.spc}")
    print(f"Reserved sectors: {fat.reserved}")
    print(f"FAT copies: {fat.copies}")
    print(f"Sectors per FAT: {fat.fat_sectors}")
    print(f"Root entries: {fat.root_entries}")
    print(f"Total volume sectors: {fat.sectors}")
    print(f"FAT table / root / data: 0x{fat.fat_offset:07x} / "
          f"0x{fat.root_offset:07x} / 0x{fat.data_offset:07x}")
    counts = collections.Counter()
    valid = sdk_matches = startup_matches = 0
    sizes = []
    for name, content in fat.files():
        ext = Path(name).suffix.lower()
        counts[ext] += 1
        if ext != ".dfxz":
            continue
        if len(content) < 8 or content[2:8] != b"\xfd7zXZ\x00":
            continue
        try:
            raw = lzma.decompress(content[2:], format=lzma.FORMAT_XZ, memlimit=64 << 20)
        except lzma.LZMAError:
            continue
        if crc16_kermit(raw) != u16(content, 0):
            continue
        valid += 1
        sizes.append(len(raw))
        sdk_matches += SDK_ID in raw
        startup_matches += len(raw) >= 4 and u32(raw, 0) == 0x38000a68
    free, crosslinks, orphans = fat.allocation_summary()
    print(f"Files: {sum(counts.values())}")
    print(f"DFXZ wrappers valid: {valid}/{counts['.dfxz']}")
    print(f"Matching SDK identifier: {sdk_matches}/{valid}")
    print(f"Matching startup pointer: {startup_matches}/{valid}")
    if sizes:
        print(f"Decompressed size range: {min(sizes):,}..{max(sizes):,} bytes")
    print(f"Free clusters: {free} ({free * fat.cluster_size:,} bytes)")
    print(f"Cross-linked clusters: {crosslinks}")
    print(f"File-chain length mismatches: {fat.length_errors}")
    print(f"Orphan allocations: {orphans}")
    return 0 if valid == counts[".dfxz"] and not (crosslinks or fat.length_errors or orphans) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, help="path to your own 32 MiB flash backup")
    args = parser.parse_args()
    assert crc16_kermit(b"123456789") == 0x2189
    try:
        return inspect(args.image)
    except (OSError, ValueError, struct.error) as error:
        print(f"Inspection failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
