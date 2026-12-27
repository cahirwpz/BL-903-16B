# BL-903-16B

Open hardware notes and tools for an ultra-cheap discount-store handheld.
PCB silk reads `BL-903-16B V2.0 T=1.0MM` (Connect Retro 32-bit,
[Action Poland 3226176](https://www.action.com/pl-pl/p/3226176/konsola-do-gier-retro/),
listed 2026-12-26).

## The honest pitch

Its main selling point is the price: pocket change for a complete handheld.
Expect cheap plastic, four AAA cells, a mono speaker and zero 2D GPU. No
sprite blitter, no hardware synth, and we have not run homebrew on our unit
yet.

[Another project](docs/board-id.md#lessons-from-bl903-homebrew) reports homebrew
running on the same board marking.

Under the hood, it is not a locked-down NES-on-a-chip. You get a 32-bit
CK803 CPU (TXW81x candidate, up to 240 MHz) and 32 MiB flash. Add a
320 × 240 LCD and plain FAT16: a fun, disposable bare-metal target.

## What works and what is open

**Table 1.** Current reverse-engineering status on one specimen (other revisions may differ)

| Area | Status | Confidence |
| --- | --- | --- |
| CPU & SoC | C-SKY ABI v2; Taixin TXW81x / TXW818 candidate | Strong inference; SKU unconfirmed |
| Storage | 32 MiB Macronix SPI NOR (`C2 20 19`), FAT16 at `0x65000` | Verified from local dump |
| Boot loader | [Per-word cipher](docs/boot-encoding.md) decoded; [ID `0xad91`](docs/board-id.md), [SD boot](docs/boot.md#sd-card-boot) | Verified from local dump |
| App format | Flat binary at `0x38000000` in `.dfxz` (CRC16 + XZ) | Verified (101/101 stock files) |
| Toolchain | C-SKY GCC 6.3.0, CMake/Ninja, SDL2 shim, `flash.py`, `boot.py` | Working via `source ./activate` |
| LCD panel | Ribbon `FPC28E2005A1`; [GC9307 candidate](docs/panel.md) | Strong inference; panel ID unread |
| [Board layer](src/board/README.md) | Board ID, panel wake-up, watchdog, mute, menu return | Host tests only |
| Bring-up | [JTAG2](docs/debug.md), RAM upload, live LCD, buttons and audio | Untested on live hardware |

## Jump in

- **Hardware hackers:** Attach read-only [JTAG2](docs/debug.md) via a
  [probe](docs/probe.md), or [capture the LCD bus](docs/panel.md). Neither
  needs a flash write.
- **Game porters:** Write against the SDL2 shim and try it on the desktop with
  `bl903 run`. HOCO Q47 is a close cousin.
- **Demoscene coders:** Push 240 MHz CK803 software rendering and 8-bit
  `OSD_RGB_256` double-buffering (75 KiB in SRAM). Abuse `LCDC` gamma, CCM
  and alpha tricks.

## Quick start

```sh
source ./activate
bl903 test
bl903 build hello
python3 tools/flash.py inspect /path/to/backup.bin
python3 tools/boot.py inspect /path/to/backup.bin
```

## Documentation

Start with the [documentation guide](docs/README.md). It says why to read each
document and where to begin.

## Scope

Docs, original tools and MIT SDL2 shim only; see [LICENSE](LICENSE) and
[working rules](AGENTS.md). Never commit firmware, dumps, ROMs, media,
vendor SDKs or serials. Keep photos, PCB layouts, schematics and trace maps
out of Git too.

No affiliation with or endorsement by any retailer or chip vendor is implied.
