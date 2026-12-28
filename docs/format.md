# Application format and memory map

FAT directory layout, container formats and reference CPU memory map. See
[flash layout](flash.md) for SPI NOR offsets and FAT16 geometry.

## Directory and file types

```text
LOGO/
YogaGameData/
    MAINMENU/
    GAMECODE/
    GAME1/RESOURCE/
    ...
    GAME6/RESOURCE/
```

The six game groups hold 27, 8, 11, 9, 8 and 37 titles. See [menu](menu.md)
for the 12 `GameList*.txt` catalogs, model tag, `LOGO/` bitmap and shared audio.

## Container formats

```text
Offset 0    uint16 little-endian CRC-16/KERMIT over decompressed image
Offset 2    XZ stream (LZMA2)
```

CRC-16/KERMIT uses poly `0x1021` (reflected `0x8408`), init 0, reflected I/O
and xorout 0. Its check vector for `"123456789"` is `0x2189`.

All 377 files in the examined image match formats documented by Q47 [R2]:

- **DFXZ apps (101/101 valid):** 1 menu and 100 games, CRC64 XZ. Common first
  word is `0x38000A68` (`0x38000000` load base); raw sizes span
  174,744–229,420 bytes.
- **XMP previews (100/100 valid):** same CRC16+XZ wrapper around 13,984-byte
  94 × 74 RGB565 BMPs.
- **Resource `.bin` banks (102/102):** 100 game banks (3–7 sections) plus 2
  menu banks (7 and 62). See [menu](menu.md#resource-bin-archive-format) for
  the header and 12-byte record layout.

No stock assets ship here. Q47's XZ CRC64 and 32 KiB window [R2] are a
starting point. Extra loader checks may still exist.

## CPU memory map

**Table 1.** Reference CPU addresses (untested on this specimen)

| CPU address | Role | Confidence |
| --- | --- | --- |
| `0x18000000` | SPI NOR XIP window ([boot](boot.md)) | Observed in loader |
| `0x20000000..0x20043FFF` | 272 KiB SRAM | Strong: Q47 + stock `.bss` |
| `0x20043800..0x20043BFF` | [APFD](apfd.md) loader record | Observed in loader and apps |
| `0x20043C00..0x20043FFF` | ROM boot info ([system](system.md#boot-information-in-sram)) | Observed in loader and apps |
| `0x38000000` | PSRAM executable load base | Strong: startup pointers + Q47 ABI |

CPU addresses are distinct from raw SPI NOR flash offsets. See
[runtime](runtime.md) for startup details, and `tools/dfxz.py` for
wrapping.

[R2]: references.md#r2
