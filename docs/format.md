# Application format and memory map

FAT directory layout, DFXZ executable wrapper and reference CPU memory map.
See [flash layout](flash.md) for SPI NOR offsets and FAT16 geometry.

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

The six game groups hold 27, 8, 11, 9, 8 and 37 titles. Menu and game
binaries use DFXZ wrappers. Resource banks (`.bin`) and previews (`.xmp`) are
data, not executables.

Catalogs support several languages. The boot logo is a 320 × 240 RGB565 BMP.
No stock files or resources are stored in this repo.

## Native application format

```text
Offset 0    uint16 little-endian CRC-16/KERMIT over decompressed image
Offset 2    XZ stream (LZMA2)
```

CRC-16/KERMIT uses poly `0x1021` (reflected `0x8408`), init 0, reflected I/O
and xorout 0. Its test vector for ASCII `"123456789"` is `0x2189`.

All 101 stock DFXZ images passed decompression and CRC checks. Their common
first little-endian word is `0x38000A68`, matching a `0x38000000` load base.
Decompressed sizes range from 174,744 to 229,420 bytes.

No application payload is shipped here. The Q47 SDK uses XZ CRC64 and a
32 KiB LZMA2 dictionary [R2]. Treat those settings as a starting point, not a
proven limit; extra loader checks remain possible.

## CPU memory map

**Table 1.** Reference CPU addresses (untested on this specimen)

| CPU address | Role | Confidence |
| --- | --- | --- |
| `0x38000000` | PSRAM executable load base | Strong: startup pointers + Q47 ABI |
| `0x20000000..0x20043FFF` | 272 KiB SRAM | Q47 / reference device |
| `0x20043800..0x20043BFF` | APFD inherited loader record | Address/tag match; semantics unverified |

These CPU addresses are distinct from raw SPI NOR flash offsets. See
[development](development.md) for the homebrew bring-up plan.

[R2]: references.md#r2
