# System settings (`syscfg`)

Persistent user settings live in two ping-pong sectors at the end of SPI NOR.
Findings come from `tail.bin`, the decoded [boot loader](boot.md) and the
[main menu](menu.md) (own dump, 2026-12-28). None are tested on hardware.

## Sector layout

`syscfg_info_get` places two 4 KiB sectors at the end of flash:
`flash_size - 2 * sector_size` and `flash_size - sector_size`. On our 32 MiB
chip, those are `0x1FFE000` and `0x1FFF000` ([flash map](flash.md#physical-flash-map)).

Each sector holds a 260-byte record (6-byte header plus 254 bytes). To save,
the menu writes the alternate sector and zeroes the old magic.

**Table 1.** Ping-pong `syscfg` sectors observed in `tail.bin` (2026-12-28)

| Offset | `0x1FFE000` (active) | `0x1FFF000` (previous) | Meaning |
| --- | --- | --- | --- |
| `+0x00` | `0x1234` | `0x0000` | Record magic (`0x1234` valid) |
| `+0x02` | `0x9bce` | `0x92ea` | `CRC-16/MODBUS` over `+0x0c..+0x103` (248 B) |
| `+0x04` | `248` (`0x00f8`) | `248` (`0x00f8`) | Payload length (`260 - 12`, from `+0x0c`) |
| `+0x06` | `0x0103` (`259`) | `0x0103` (`259`) | Config version marker |
| `+0x18..+0x63` | SDK Wi-Fi defaults | SDK Wi-Fi defaults | Unused Taixin `sys_config` fields |
| `+0xc4..+0x103` | 64-byte user block | 64-byte user block | Console brightness, volume, language |

Both sectors match except in magic, checksum, language byte and user-block
checksum (observed).

## User save block (`+0xc4..+0x103`)

The loader copies this 64-byte block into SRAM (`0x20001970`) and checks its
header and checksum.

**Table 2.** Console user block fields inside `syscfg` (observed, 2026-12-28)

| Offset | Active value | Previous value | Field |
| --- | ---: | ---: | --- |
| `+0xc4` | `0x63` | `0x63` | Magic byte (must be `0x63`) |
| `+0xc5` | `100` (`0x64`) | `100` (`0x64`) | Backlight brightness (`0..100`) |
| `+0xc6` | `7` (`0x07`) | `7` (`0x07`) | Speaker volume (`0..7`) |
| `+0xc7` | `0` (`0x00`) | `11` (`0x0b`) | Menu language index (`0..11`) |
| `+0x103` | `0x32` | `0x27` | Zero-sum byte over `+0xc4..+0x103` |

All 64 bytes from `+0xc4` through `+0x103` sum to `0` modulo 256 (observed on
both sectors).

## Boot and menu flow

- On cold boot, the loader reads `syscfg` before building [APFD](apfd.md).
- It copies volume (`+0xc6`) to `APFD+0x154` and brightness (`+0xc5`) to
  `APFD+0x155`.
- If the user block is invalid, it resets defaults (volume 7, brightness 100).
- The [main menu](menu.md) writes updated settings back via `syscfg` and
  skips writes when data is unchanged.
