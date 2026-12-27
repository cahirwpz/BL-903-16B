#!/usr/bin/env python3
"""Inspect, unpack and pack 32 MiB BL-903-16B SPI NOR flash images.

Usage: flash.py {inspect|list|unpack|pack} ...

Unpack writes boot.bin (0x0..0x65000), tail.bin (0x1FF4000..0x2000000) and
fs/ outside Git. Pack preserves boot.bin and tail.bin verbatim, fills unused
data clusters with 0xFF and rejects symlinks or volume overflow.

fatfs-ng notes:
- Call pyf_mkfs(..., n_fat=1, align=1, n_root=512, au_size=4096,
  workarea_size=4096); Partition.mkfs() defaults to workarea_size=512, which
  fails on 4 KiB sectors.
- write_file() silently short-writes when the volume is full; verify
  part.stat(path)["size"] == len(payload) after every write.
"""

import argparse
import collections
import contextlib
import os
import shutil
import struct
import sys
from pathlib import Path

from dfxz import crc16_kermit, unwrap_crc_xz

FLASH_SIZE = 0x2000000
FAT_OFFSET = 0x0065000
SECTOR_SIZE = 4096
FAT_SECTORS = 8079
FAT_SIZE = FAT_SECTORS * SECTOR_SIZE
TAIL_OFFSET = FAT_OFFSET + FAT_SIZE
TAIL_SIZE = FLASH_SIZE - TAIL_OFFSET
ROOT_ENTRIES = 512

SDK_ID = b"hgSDK-v2.5.2.7-27685"
STARTUP_WORD = 0x38000A68
XMP_BMP_SIZE = 13984
XMP_WIDTH = 94
XMP_HEIGHT = 74
RB_DIR_OFFSET = 0x400


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


class Fat16:
    """Read-only FAT16 validator reporting geometry and allocation integrity."""

    def __init__(self, data, offset):
        self.data = data
        self.offset = offset
        bpb = data[offset : offset + 512]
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
            or not all(
                (
                    self.reserved,
                    self.copies,
                    self.root_entries,
                    self.sectors,
                    self.fat_sectors,
                )
            )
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
        if (
            self.end > len(data)
            or (self.clusters + 2) * 2 > self.fat_sectors * self.bps
        ):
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
        while cluster < 0xFFF8:
            if not (2 <= cluster < self.clusters + 2) or cluster in seen:
                raise ValueError("invalid / cyclic cluster chain")
            seen.add(cluster)
            self.references[cluster] += 1
            pos = self.data_offset + (cluster - 2) * self.cluster_size
            parts.append(self.data[pos : pos + self.cluster_size])
            cluster = self.fat(cluster)
        content = b"".join(parts)
        if size is not None:
            if len(seen) != (size + self.cluster_size - 1) // self.cluster_size:
                self.length_errors += 1
            content = content[:size]
        return content

    @staticmethod
    def entries(directory):
        # FAT LFN records are stored in reverse ordinal order.
        long_parts = {}
        for pos in range(0, len(directory) - 31, 32):
            item = directory[pos : pos + 32]
            if item[0] == 0:
                break
            if item[0] == 0xE5:
                long_parts.clear()
                continue
            attr = item[11]
            if attr == 0x0F:
                if item[0] & 0x40:
                    long_parts.clear()
                long_parts[item[0] & 0x1F] = item[1:11] + item[14:26] + item[28:32]
                continue
            short = item[:8].decode("ascii", "replace").rstrip()
            ext = item[8:11].decode("ascii", "replace").rstrip()
            if long_parts:
                name = b"".join(long_parts[n] for n in sorted(long_parts))
                name = name.decode("utf-16le", "replace").split("\x00", 1)[0]
                name = name.rstrip("\uffff")
            else:
                ntres = item[12]
                base = short.lower() if ntres & 0x08 else short
                suffix = ext.lower() if ntres & 0x10 else ext
                name = base + ("." + suffix if suffix else "")
            long_parts.clear()
            if short in (".", "..") or attr & 0x08:
                continue
            yield name, attr, u16(item, 26), u32(item, 28)

    def files(self):
        root = self.data[self.root_offset : self.root_offset + self.root_entries * 32]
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
        allocated = {
            c
            for c in range(2, self.clusters + 2)
            if 2 <= self.fat(c) < 0xFFF0 or self.fat(c) >= 0xFFF8
        }
        free = sum(self.fat(c) == 0 for c in range(2, self.clusters + 2))
        crosslinks = sum(n > 1 for n in self.references.values())
        orphans = len(allocated - self.references.keys())
        return free, crosslinks, orphans


def decode_crc_xz(content):
    """Decompress a CRC-16/KERMIT + XZ container, or return None if invalid."""
    try:
        return unwrap_crc_xz(content)
    except ValueError:
        return None


def is_valid_xmp(content):
    raw = decode_crc_xz(content)
    return (
        raw is not None
        and len(raw) == XMP_BMP_SIZE
        and raw[:2] == b"BM"
        and u32(raw, 18) == XMP_WIDTH
        and u32(raw, 22) == XMP_HEIGHT
    )


def is_valid_resource_bank(content):
    if len(content) < RB_DIR_OFFSET + 4:
        return False
    count = u32(content, RB_DIR_OFFSET)
    if count > 512 or len(content) < RB_DIR_OFFSET + 4 + 12 * count:
        return False
    for idx in range(count):
        flags, off, slen = struct.unpack_from("<III", content, RB_DIR_OFFSET + 4 + 12 * idx)
        if flags not in (0, 2) or off + slen > len(content):
            return False
        sec = content[off : off + slen]
        if crc16_kermit(sec) != u16(content, 2 * idx):
            return False
        if flags == 2 and decode_crc_xz(sec) is None:
            return False
    return True


def _load_image(path):
    if path.stat().st_size != FLASH_SIZE:
        raise ValueError(f"expected a 32 MiB flash image ({FLASH_SIZE} bytes)")
    return path.read_bytes()


def inspect_image(path):
    data = _load_image(path)
    fat = Fat16(data, FAT_OFFSET)
    print(f"Flash bytes: {len(data):,}")
    print(f"16 MiB halves identical: {data[: FLASH_SIZE // 2] == data[FLASH_SIZE // 2 :]}")
    print(f"FAT offset: 0x{fat.offset:07x}")
    print(f"FAT end (exclusive): 0x{fat.end:07x}")
    print(f"Bytes per sector: {fat.bps}")
    print(f"Sectors per cluster: {fat.spc}")
    print(f"Reserved sectors: {fat.reserved}")
    print(f"FAT copies: {fat.copies}")
    print(f"Sectors per FAT: {fat.fat_sectors}")
    print(f"Root entries: {fat.root_entries}")
    print(f"Total volume sectors: {fat.sectors}")
    print(
        f"FAT table / root / data: 0x{fat.fat_offset:07x} / "
        f"0x{fat.root_offset:07x} / 0x{fat.data_offset:07x}"
    )
    counts = collections.Counter()
    dfxz_valid = sdk_matches = startup_matches = 0
    xmp_valid = rb_valid = 0
    sizes = []
    for name, content in fat.files():
        ext = Path(name).suffix.lower()
        counts[ext] += 1
        if ext == ".dfxz":
            raw = decode_crc_xz(content)
            if raw is not None:
                dfxz_valid += 1
                sizes.append(len(raw))
                sdk_matches += SDK_ID in raw
                startup_matches += len(raw) >= 4 and u32(raw, 0) == STARTUP_WORD
        elif ext == ".xmp":
            xmp_valid += is_valid_xmp(content)
        elif ext == ".bin":
            rb_valid += is_valid_resource_bank(content)
    free, crosslinks, orphans = fat.allocation_summary()
    print(f"Files: {sum(counts.values())}")
    print(f"DFXZ wrappers valid: {dfxz_valid}/{counts['.dfxz']}")
    print(f"Matching SDK identifier: {sdk_matches}/{dfxz_valid}")
    print(f"Matching startup pointer: {startup_matches}/{dfxz_valid}")
    if sizes:
        print(f"Decompressed size range: {min(sizes):,}..{max(sizes):,} bytes")
    print(f"XMP previews valid: {xmp_valid}/{counts['.xmp']}")
    print(f"Resource BIN banks valid: {rb_valid}/{counts['.bin']}")
    print(f"Free clusters: {free} ({free * fat.cluster_size:,} bytes)")
    print(f"Cross-linked clusters: {crosslinks}")
    print(f"File-chain length mismatches: {fat.length_errors}")
    print(f"Orphan allocations: {orphans}")
    ok = (
        dfxz_valid == counts[".dfxz"]
        and xmp_valid == counts[".xmp"]
        and rb_valid == counts[".bin"]
        and not (crosslinks or fat.length_errors or orphans)
    )
    return 0 if ok else 1


@contextlib.contextmanager
def _mount_fat(buf, *, format_new=False):
    import fatfs
    from fatfs.wrapper import PY_FR_OK, pyf_mkfs

    disk = fatfs.RamDisk(buf, sector_size=SECTOR_SIZE)
    part = fatfs.create_extended_partition(disk)
    try:
        if format_new:
            ret = pyf_mkfs(
                part.pname,
                n_fat=1,
                align=1,
                n_root=ROOT_ENTRIES,
                au_size=SECTOR_SIZE,
                workarea_size=SECTOR_SIZE,
            )
            if ret != PY_FR_OK:
                raise OSError(f"FatFs f_mkfs failed (code {ret})")
        part.mount()
        yield part
    finally:
        part.unmount()


def _safe_relpath(root_dir, fat_root, name):
    parts = [p for p in fat_root.strip("/").split("/") if p] + [name]
    for piece in parts:
        if piece in ("", ".", "..") or "/" in piece or "\\" in piece:
            raise ValueError(f"unsafe path component in FAT image: {piece!r}")
    dest = (root_dir / Path(*parts)).resolve()
    root_resolved = root_dir.resolve()
    if root_resolved != dest and root_resolved not in dest.parents:
        raise ValueError(f"path escapes output directory: {dest}")
    return dest


def list_image(image_path):
    data = _load_image(image_path)
    fat = Fat16(data, FAT_OFFSET)
    if fat.end != TAIL_OFFSET or fat.bps != SECTOR_SIZE:
        raise ValueError("unexpected FAT16 offset, end, or sector size")

    buf = bytearray(data[FAT_OFFSET:TAIL_OFFSET])
    with _mount_fat(buf, format_new=False) as part:
        for fat_root, dirs, files in part.walk("/"):
            prefix = fat_root.strip("/")
            for dname in sorted(dirs):
                rel = f"{prefix}/{dname}" if prefix else dname
                print(f"{'<DIR>':>10}  {rel}/")
            for fname in sorted(files):
                fat_path = f"{fat_root.rstrip('/')}/{fname}"
                rel = f"{prefix}/{fname}" if prefix else fname
                size = part.stat(fat_path)["size"]
                print(f"{size:>10}  {rel}")
    return 0


def unpack_image(image_path, out_dir, *, force=False):
    data = _load_image(image_path)
    fat = Fat16(data, FAT_OFFSET)
    if fat.end != TAIL_OFFSET or fat.bps != SECTOR_SIZE:
        raise ValueError("unexpected FAT16 offset, end, or sector size")

    if out_dir.exists():
        if not out_dir.is_dir():
            raise ValueError(f"output path is not a directory: {out_dir}")
        if any(out_dir.iterdir()):
            if not force:
                raise ValueError(f"output directory is not empty (use --force): {out_dir}")
            shutil.rmtree(out_dir)

    fs_dir = out_dir / "fs"
    fs_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "boot.bin").write_bytes(data[:FAT_OFFSET])
    (out_dir / "tail.bin").write_bytes(data[TAIL_OFFSET:])

    buf = bytearray(data[FAT_OFFSET:TAIL_OFFSET])
    dir_count = file_count = 0
    with _mount_fat(buf, format_new=False) as part:
        for fat_root, dirs, files in part.walk("/"):
            for dname in sorted(dirs):
                _safe_relpath(fs_dir, fat_root, dname).mkdir(parents=True, exist_ok=True)
                dir_count += 1
            for fname in sorted(files):
                fat_path = f"{fat_root.rstrip('/')}/{fname}"
                dest = _safe_relpath(fs_dir, fat_root, fname)
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(part.read_file(fat_path))
                file_count += 1

    print(
        f"Unpacked {dir_count} dirs, {file_count} files, boot.bin ({FAT_OFFSET:,} B), "
        f"tail.bin ({TAIL_SIZE:,} B) -> {out_dir}"
    )
    return 0


def pack_image(in_dir, out_image, *, boot_path=None, tail_path=None, force=False):
    if out_image.exists() and not force:
        raise ValueError(f"output image already exists (use --force): {out_image}")

    boot_file = boot_path or (in_dir / "boot.bin")
    tail_file = tail_path or (in_dir / "tail.bin")
    fs_dir = in_dir / "fs"
    if not fs_dir.is_dir():
        raise ValueError(f"missing filesystem directory: {fs_dir}")

    boot = boot_file.read_bytes()
    if len(boot) != FAT_OFFSET:
        raise ValueError(f"boot.bin must be {FAT_OFFSET} bytes (got {len(boot)})")
    tail = tail_file.read_bytes()
    if len(tail) != TAIL_SIZE:
        raise ValueError(f"tail.bin must be {TAIL_SIZE} bytes (got {len(tail)})")

    buf = bytearray(b"\xff" * FAT_SIZE)
    dir_count = file_count = 0
    with _mount_fat(buf, format_new=True) as part:
        for cur_root, dirs, files in os.walk(fs_dir, followlinks=False):
            dirs.sort()
            files.sort()
            cur_path = Path(cur_root)
            rel_root = cur_path.relative_to(fs_dir)
            for dname in dirs:
                host_dir = cur_path / dname
                if host_dir.is_symlink():
                    raise ValueError(f"symlinks are not supported: {host_dir}")
                rel = (rel_root / dname).as_posix()
                part.makedirs(f"/{rel}", exist_ok=True)
                dir_count += 1
            for fname in files:
                host_file = cur_path / fname
                if host_file.is_symlink() or not host_file.is_file():
                    raise ValueError(f"only regular files are supported: {host_file}")
                rel = (rel_root / fname).as_posix()
                payload = host_file.read_bytes()
                fat_path = f"/{rel}"
                part.write_file(fat_path, payload)
                written = part.stat(fat_path)["size"]
                if written != len(payload):
                    raise ValueError(
                        f"FAT16 volume full while writing /{rel} "
                        f"({written}/{len(payload)} bytes written)"
                    )
                file_count += 1

    image = boot + bytes(buf) + tail
    if len(image) != FLASH_SIZE:
        raise ValueError(f"internal error: image size {len(image)} != {FLASH_SIZE}")

    fat = Fat16(image, FAT_OFFSET)
    for _ in fat.files():
        pass
    free, crosslinks, orphans = fat.allocation_summary()
    if crosslinks or fat.length_errors or orphans:
        raise ValueError(
            f"FAT16 validation failed: crosslinks={crosslinks}, "
            f"length_errors={fat.length_errors}, orphans={orphans}"
        )

    out_image.parent.mkdir(parents=True, exist_ok=True)
    out_image.write_bytes(image)
    used = fat.clusters - free
    print(
        f"Packed {dir_count} dirs, {file_count} files; "
        f"clusters used {used}/{fat.clusters} ({free * fat.cluster_size:,} B free) "
        f"-> {out_image}"
    )
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    p_inspect = sub.add_parser("inspect", help="read-only inspection of a 32 MiB image")
    p_inspect.add_argument("image", type=Path, help="path to 32 MiB flash image")

    p_list = sub.add_parser("list", help="list directories and files in a 32 MiB image")
    p_list.add_argument("image", type=Path, help="path to 32 MiB flash image")

    p_unpack = sub.add_parser("unpack", help="unpack 32 MiB image into boot.bin, tail.bin and fs/")
    p_unpack.add_argument("image", type=Path, help="path to 32 MiB flash image")
    p_unpack.add_argument("out_dir", type=Path, help="output directory (keep outside Git)")
    p_unpack.add_argument("--force", action="store_true", help="replace non-empty output directory")

    p_pack = sub.add_parser("pack", help="pack boot.bin, tail.bin and fs/ into a 32 MiB image")
    p_pack.add_argument("in_dir", type=Path, help="directory containing boot.bin, tail.bin and fs/")
    p_pack.add_argument("out_image", type=Path, help="output 32 MiB flash image path")
    p_pack.add_argument("--boot", type=Path, default=None, help="override boot.bin path")
    p_pack.add_argument("--tail", type=Path, default=None, help="override tail.bin path")
    p_pack.add_argument("--force", action="store_true", help="overwrite existing output image")

    args = parser.parse_args(argv)
    assert crc16_kermit(b"123456789") == 0x2189
    try:
        if args.command == "inspect":
            return inspect_image(args.image)
        if args.command == "list":
            return list_image(args.image)
        if args.command == "unpack":
            return unpack_image(args.image, args.out_dir, force=args.force)
        if args.command == "pack":
            return pack_image(
                args.in_dir,
                args.out_image,
                boot_path=args.boot,
                tail_path=args.tail,
                force=args.force,
            )
    except (OSError, ValueError, struct.error) as error:
        print(f"flash.py {args.command} failed: {error}", file=sys.stderr)
        return 2
    return 2


if __name__ == "__main__":
    sys.exit(main())
