# BL-903-16B

Independent hardware and software-format notes for a low-cost portable game
console. The aim is to document the board and enable original applications and
hardware experiments. The notes describe one specimen; other revisions may differ.

## Device

- PCB silk: `BL-903-16B V2.0 T=1.0MM`.
- Retail product: Connect Retro 32-bit, 100 built-in games.
- [Action Poland product 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/).
  The listing was available on 2026-12-26; stock and prices are not guaranteed.
- 2.8-inch colour LCD, four AAA batteries, D-pad, A/B, HOME and START,
  power switch, volume wheel and mono speaker (observed/packaging).
- Original boot logo file dimensions: 320 × 240, RGB565. The actual panel
  controller and bus mode have not been identified.

## Current findings

| Item | Finding | Confidence |
| --- | --- | --- |
| CPU ISA | C-SKY ABI v2, little-endian | Strong: native instruction encodings |
| SoC family | Taixin TXW81x, CK803-class core | Strong: SDK string, memory layout, executable format |
| Exact U1 | TXW818-C04L / TXW818-C08L candidates | Unconfirmed; physical pinout and silicon ID pending |
| U7 | 3 V-class Macronix SPI NOR, 256 Mbit / 32 MiB | JEDEC ID `C2 20 19` read on specimen; exact part unconfirmed |
| Filesystem | FAT16 at flash offset `0x65000`; 4 KiB logical sectors | Verified from local read |
| Applications | Native C-SKY, DFXZ (CRC-16/KERMIT + XZ) | 101/101 compressed images passed CRC |
| Debug | C-SKY JTAG2/CK-Link; PA9/PA10 candidate pins | Documented for TXW81x; not yet tested on this board |
| Development | Independent HOCO Q47 SDK is a promising reference | Same stock SDK revision, different board/storage |

## Documentation

- [Board, SoC, pinout and peripheral candidates](docs/board.md)
- [SPI NOR, physical flash layout and application format](docs/flash.md)
- [Debug and programming interfaces](docs/debug.md)
- [Development plan and open questions](docs/development.md)
- [References and evidence policy](docs/references.md)

## Read-only verification

A small standard-library Python 3 utility checks the FAT16 geometry, traverses
its allocation chains and validates DFXZ wrappers. It reports only aggregate
metadata; it never creates extracted files, changes an image or communicates
with a programmer.

```sh
python3 tools/inspect_flash.py /path/to/your-own-backup.bin
```

See [flash notes](docs/flash.md) for expectations and limitations.

## Scope

This repository is documentation and an original diagnostic utility only.
No retail firmware, bootloader, ROM images, game executables, resources,
artwork, audio, vendor SDK binaries, device serial numbers or PCB photographs
are included. The retail link is for identification only. Keep personal flash
backups and extracted data outside the repository, including Git history.
No affiliation with or endorsement by any retailer or chip vendor is implied.
