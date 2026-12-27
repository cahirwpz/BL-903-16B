# BL-903-16B

Open hardware notes and tools for an ultra-cheap discount-store handheld.
PCB silk reads `BL-903-16B V2.0 T=1.0MM` (Connect Retro 32-bit,
[Action Poland 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/),
listed 2026-12-26).

## The honest pitch

Its main selling point is the price: pocket change for a complete handheld.
Expect cheap plastic, four AAA cells, a mono speaker and zero 2D GPU. No
sprite blitter, no hardware synth, and no live homebrew has run on this
board yet.

Under the hood, it is not a locked-down NES-on-a-chip. You get a 32-bit
CK803 CPU (TXW81x candidate, up to 240 MHz) and 32 MiB flash. Add a
320 × 240 LCD and plain FAT16: a fun, disposable bare-metal target.

## What works and what is open

**Table 1.** Current reverse-engineering status on one specimen (other revisions may differ)

| Area | Status | Confidence |
| --- | --- | --- |
| CPU & SoC | C-SKY ABI v2; Taixin TXW81x / TXW818 candidate | Strong inference; SKU unconfirmed |
| Storage | 32 MiB Macronix SPI NOR (`C2 20 19`), FAT16 at `0x65000` | Verified from local dump |
| App format | Flat binary at `0x38000000` in `.dfxz` (CRC16 + XZ) | Verified (101/101 stock files) |
| Toolchain | C-SKY GCC 6.3.0, GDB, `flash.py` and `dfxz.py` | Working via `source ./activate` |
| Bring-up | JTAG2 (`PA9`/`PA10` candidates), LCD bus, button/mute GPIOs | Untested on live hardware |

## Jump in

- **Hardware hackers:** Verify TXW818 rails and trace JTAG2 (`PA9`/`PA10`)
  on your board. Attach CK-Link read-only and read the board ID at
  `0x20043804`.
- **Game porters:** Wire up startup, framebuffer and mono PCM DMA once pins
  are mapped. HOCO Q47 is a close cousin.
- **Demoscene coders:** Push 240 MHz CK803 software rendering and 8-bit
  `OSD_RGB_256` double-buffering (75 KiB in SRAM). Abuse `LCDC` gamma, CCM
  and alpha tricks.

## Quick start

```sh
source ./activate
python3 tools/flash.py inspect /path/to/backup.bin
python3 tools/flash.py unpack /path/to/backup.bin extracted/
python3 tools/flash.py pack extracted/ /path/outside/repo/repacked.bin
python3 tools/dfxz.py verify extracted/fs/YogaGameData/GAMECODE/app.dfxz
```

## Documentation

**Table 2.** Repository documentation index

| Document | Covers |
| --- | --- |
| [board.md](docs/board.md) | SoC specs, reference-design delta and feature mods |
| [peripherals.md](docs/peripherals.md) | Display, 2D, DMA and audio capabilities for apps |
| [flash.md](docs/flash.md) | SPI NOR chip, read procedure, flash map and FAT16 |
| [format.md](docs/format.md) | Directory layout, DFXZ/XMP formats and memory map |
| [runtime.md](docs/runtime.md) | Executable startup, MMIO bases and APFD handoff |
| [debug.md](docs/debug.md) | Debug and programming interfaces |
| [development.md](docs/development.md) | Bring-up plan, Q47 comparison and open questions |
| [references.md](docs/references.md) | Evidence labels and external references |

## Scope

Docs and original tools only; see [working rules](AGENTS.md). Never commit
firmware, dumps, ROMs, media, vendor SDKs or serials. Keep photos, PCB
layouts, schematics and trace maps out of Git too.

No affiliation with or endorsement by any retailer or chip vendor is implied.
