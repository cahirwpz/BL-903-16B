# BL-903-16B

Independent hardware and format notes for a low-cost portable game console.
They document one specimen to enable original apps and hardware tests. Other
revisions may differ.

## Device

- PCB silk: `BL-903-16B V2.0 T=1.0MM`.
- Retail product: Connect Retro 32-bit, 100 built-in games.
- [Action Poland product 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/)
  (listed on 2026-12-26; stock and price vary).
- Controls and I/O: 2.8-inch LCD, four AAA cells, D-pad, A/B, HOME, START.
- Hardware extras: power switch, volume wheel and mono speaker (observed).
- Boot logo: 320 × 240 RGB565. The panel controller and bus are unknown.

## Current findings

**Table 1.** Summary of hardware and software findings on the specimen

| Item | Finding | Confidence |
| --- | --- | --- |
| CPU ISA | C-SKY ABI v2, little-endian | Strong: native instruction encodings |
| SoC family | Taixin TXW81x, CK803-class core | Strong: SDK string, memory layout, format |
| Exact U1 | TXW818-C04L / TXW818-C08L candidates | Unconfirmed; pinout and silicon ID pending |
| U7 | 3 V-class Macronix SPI NOR, 256 Mbit / 32 MiB | JEDEC ID `C2 20 19`; exact SKU unconfirmed |
| Filesystem | FAT16 at flash offset `0x65000`; 4 KiB sectors | Verified from local read |
| Applications | Native C-SKY, DFXZ (CRC-16/KERMIT + XZ) | 101/101 compressed images passed CRC |
| Debug | C-SKY JTAG2/CK-Link; PA9/PA10 candidate pins | Documented for TXW81x; untested on board |
| Development | Independent HOCO Q47 SDK is a strong reference | Same stock SDK revision; different board |

## Documentation

- [Board, SoC, pinout and peripheral candidates](docs/board.md)
- [SPI NOR, read procedure, flash map and FAT16](docs/flash.md)
- [Directory layout, DFXZ format and memory map](docs/format.md)
- [Executable runtime, MMIO map and APFD handoff](docs/runtime.md)
- [Debug and programming interfaces](docs/debug.md)
- [Development plan and open questions](docs/development.md)
- [References and evidence policy](docs/references.md)

## Flash and container tools

`tools/flash.py` inspects, lists, unpacks and packs 32 MiB flash images via
`fatfs-ng`, without root. `tools/dfxz.py` verifies, unwraps and wraps `.dfxz`
and `.xmp` containers.

```sh
source ./activate
python3 tools/flash.py inspect /path/to/your-own-backup.bin
python3 tools/flash.py list /path/to/your-own-backup.bin
python3 tools/flash.py unpack /path/to/your-own-backup.bin extracted/
python3 tools/flash.py pack extracted/ /path/outside/repo/repacked.bin
python3 tools/dfxz.py verify extracted/fs/YogaGameData/GAMECODE/app.dfxz
```

See [flash notes](docs/flash.md) and [runtime notes](docs/runtime.md).

## Scope

This repo holds docs and original tools only; see [working rules](AGENTS.md).
It omits retail firmware, bootloaders, ROMs, executables, artwork, audio,
vendor SDKs, serials and PCB photos. The retail link is for ID only.

Keep personal flash backups and extracted files outside Git and its history.
No link to or endorsement by any retailer or chip vendor is implied.
