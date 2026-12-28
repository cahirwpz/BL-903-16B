# Boot loader

The first 404 KiB of flash hold the loader that starts the menu. Taixin's
`fwinfo.h` [R22] names the header fields. The header and its four function blocks
pass their CRC-16/MODBUS checks (observed, own dump, 2026-12-27).

## Regions

**Table 1.** Loader regions at raw flash offsets, end exclusive (own dump, 2026-12-27)

| Start | End | Contents | Status |
| --- | --- | --- | --- |
| `0x00000` | `0x000B1` | Boot header and four function blocks | Observed |
| `0x00200` | `0x00207` | Copy of decoded loader `0x00180..0x00187` | Observed |
| `0x00C00` | `0x4E210` | Loader code, 316,944 B ([encoding](boot-encoding.md)) | Observed |
| `0x4E210` | `0x64C00` | 92,656 B blob; four geometry words at `0x64BF0` | Unknown |

The second blob lies outside the header length. Past its code, the loader
disables bus descrambling and checks `0x50000` for an `AA 55 C3` header. If absent, it
reads `0x64BF0..0x64C00` as [flash](flash.md) bounds (`0x01FF4000`,
`0x01FEA000`, `0x01F8F000`, `0x00064400`).

## Header fields

**Table 2.** Decoded header values (own dump; names from [R22])

| Field | Value | Meaning |
| --- | --- | --- |
| Flag, version | `0x5A69`, 0 | Taixin SPI boot header |
| Load and run address | `0x18000000` | Flash window in a TXW818 linker script [R23] |
| Code offset, length | `0xC00`, `0x4D610` | Matches Table 1 |
| Read command | `0xEB`, 6 dummy cycles | Quad I/O read |
| Read delay | `0x55AA` | Same default as [R23] |
| SPI clock | 16 | MHz, going by the field name |
| Mode | `0x0D28` | PLL on from 40 MHz, no boot log |
| AES, code CRC | Both on | Code CRC-16 is `0xAE10` |
| SDK version, revision | 2.5.2.7, 27866 | Games say revision 27685 |
| Build date | 2026-04-23 | Function block 2 |
| Chip ID | `0x8410` | Same as the TXW818 in [R23] |
| Customer ID | 0 | Function block 3 |

Function block 4 is not in [R22]. It repeats the SDK version and revision.

## State at app start

Before it starts an app, the loader (observed, 2026-12-27):

- Writes board ID `0xad91` ([meaning](board-id.md)) to [APFD](apfd.md).
- Sets the CPU to 240 MHz (`0x0e4e1c00`), before the menu.
- Stops the [watchdog](system.md#watchdog).
- Checks a 16-byte digest of the NOR chip's UUID, also when booting from SD. A
  copy on a spare chip may not run.

## SD card boot

The loader mounts 4-bit `SDHOST` as `0:/` (observed, decoded loader,
2026-12-27; untested). Pins: `PA5` (`CLK`), `PA4` (`CMD`), `PA6`/`PA7`/`PA2`/`PA3`
(`DAT0..3`).

- **Cold boot:** Prefers NOR (`1:/`) while its menu file exists
  (`0x2000097a = 3`). If absent on NOR, it boots
  `0:/YogaGameData/gamecode/code_mainmenu_gamedata.bin` (or `.dfxz`).
- **Warm reboot:** Loads any `0:/` path in [APFD](apfd.md) to
  `0x38000000`.

## Checks and limits

`CRC-16/MODBUS` of the decoded loader is `0xC1E4` (raw is `0xAAC7`), not
`0xAE10`. Appending `0x4E210..0x64C00` does not yield `0xAE10`. In [R23],
with AES off, it does match (observed).

One non-zero word at decoded `0x4D60C` (`0xAEC02E8E`) and header offset `0x16`
(`0x0010`) remain unknown. Why `0xAE10` differs with AES on is still open.

The header enables no quad-enable command sequence. The flash chip may
therefore need its quad-enable bit set already (candidate). Check this before
booting from a spare chip.

[R22]: references.md#r22
[R23]: references.md#r23
