# Boot loader

The first 404 KiB of flash hold the loader that starts the [menu](menu.md).
Taixin's `fwinfo.h` [R22] names the header fields. All header blocks pass
CRC-16/MODBUS (observed, own dump, 2026-12-28).

## Regions

**Table 1.** Loader regions at raw flash offsets, end exclusive (own dump, 2026-12-28)

| Start | End | Contents | Status |
| --- | --- | --- | --- |
| `0x00000` | `0x000B8` | Header, 4 blocks, `0xFF` pointer block (`0x200`, CRC `0xD491`) | Observed |
| `0x00200` | `0x00208` | Copy of decoded loader `0x00180..0x00187` | Observed |
| `0x00C00` | `0x4E210` | Loader code, 316,944 B ([encoding](boot-encoding.md)) | Observed |
| `0x4E210` | `0x64BF0` | Unreferenced structured padding (92,640 B) | Observed |
| `0x64BF0` | `0x64C00` | Four [flash](flash.md) geometry words | Observed |
| `0x64C00` | `0x65000` | 1 KiB zero padding before FAT16 | Observed |

The loader disables bus descrambling from `0x50000` upward and checks `0x50000`
for an `AA 55 C3` header. When absent, it reads only `0x64BF0..0x64BFF` and
never reads `0x4E210..0x64BEF` (observed).

The four geometry words give FAT end (`0x01FF4000`) and reserved end
(`0x01FEA000`). The last two give FAT size (`0x01F8F000`) and FAT offset minus
`0xC00` (`0x00064400`).

## Header fields

**Table 2.** Decoded header values (own dump; names from [R22])

| Field | Value | Meaning |
| --- | --- | --- |
| Flag, version | `0x5A69`, 0 | Taixin SPI boot header |
| Load / run address | `0x18000000` | Flash window [R23] |
| Code offset, length | `0xC00`, `0x4D610` | Matches Table 1 |
| Read command, delay | `0xEB` (6 dummy), `0x55AA` | Quad I/O read [R23] |
| SPI clock, mode | 16 MHz, `0x0D28` | PLL on (40 MHz), no boot log |
| AES, code CRC | Both on (`0xAE10`) | See [Checks and limits](#checks-and-limits) |
| SDK, build date | 2.5.2.7 rev 27866, 2026-04-23 | Games say rev 27685 |
| Chip / Customer ID | `0x8410` / 0 | Matches TXW818 [R23] |

## State at app start

On cold boot, the loader copies SRAM code (`0x1804c100..0x1804d440` to
`0x20000000`). It verifies PSRAM, loads [syscfg](syscfg.md) and drives `PA10`
low before starting the boot task (observed, 2026-12-28). Before jumping:

- Sets board ID `0xad91` ([board-id](board-id.md)) and geometry in [APFD](apfd.md).
- Sets CPU clock to 240 MHz (`0x0e4e1c00`) and stops the [watchdog](system.md#watchdog).
- Checks a 16-byte NOR UUID digest (`spi_nor_read_security_reg` / `burning key`).
  All 101 stock apps also run NOR security-register checks.

## SD card boot

The loader mounts 4-bit `SDHOST` as `0:/` (`PA5` `CLK`, `PA4` `CMD`,
`PA6`/`PA7`/`PA2`/`PA3` `DAT0..3`). It enables internal pull-ups and sets a
24 MHz clock (observed, untested).

- **Cold boot:** Prefers SD (`0:/YogaGameData/gamecode/code_mainmenu_gamedata.bin`
  or `.dfxz`) when mounted. Falls back to NOR (`1:/`) if absent.
- **Warm reboot:** Boots `APFD+0x7`, or launches external `code_nes.bin` /
  `code_nesterj.bin` (absent here) when `APFD+0x168` selects NES mode.
- **UART log trigger:** `0:/TestCfg.bin` starting with `AA B3 CD 69 00`
  enables `PA12` UART0 logging (`LoadData_CheckDebuger`, observed).

## Checks and limits

`CRC-16/MODBUS` of the decoded loader is `0xC1E4` (raw `0xAAC7`), not `0xAE10`.
In [R23], with AES off, it matches.

Decoded word `0x4D60C` (`0xAEC02E8E`) and header offset `0x16` (`0x0010`)
remain unknown. The header runs no quad-enable sequence, so a spare chip may
need QE set already (candidate).

[R22]: references.md#r22
[R23]: references.md#r23
