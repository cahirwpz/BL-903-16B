# APFD: the loader's record for apps

The [boot loader](boot.md) leaves a 1024-byte record in SRAM at `0x20043800`.
It passes board ID, settings, flash bounds and panel data across warm resets.

Findings come from the decoded loader and stock `.dfxz` apps, checked against
Q47 [R2] (2026-12-28). None are live hardware tests. Apps clear the record if
magic or checksum fail, or if `+0x174` is zero.

## Core, menu and launch fields

**Table 1.** Core, launch and menu `APFD` fields (observed, 2026-12-28)

| Offset | Type | Meaning |
| --- | --- | --- |
| `+0x0` | `u32` | Magic `'APFD'` (`0x44465041`) |
| `+0x4` | `u16` | [Board ID](board-id.md), at `0x20043804` |
| `+0x6` | `u8` | Active menu language index (`0..11`) |
| `+0x7` | `char[256]` | Next app path (`1:/YogaGameData/...`) |
| `+0x107` | `u8` | [Launch flag](#launch-flag) |
| `+0x10a` | `u8` | `lcd initied flag`; apps still [init panel](panel.md#stock-app-setups) |
| `+0x10b` | `u8` | Menu cursor reset (`1` on cold boot; menu clears) |
| `+0x10c..0x112` | `s16[3]` | Saved main menu selection indices (`+0x10c`, `+0x110`, `+0x112`) |
| `+0x114` | `u8[48]` | Saved menu/app state buffer (`0x20043914`) |
| `+0x144` | `u8` | Copy of `+0x107` saved after warm reset |
| `+0x148..0x150` | `u32,u8,u8,u32` | App handoff check (`LoadData_SetPSResult` / `CheckPS`) |

## Hardware, storage and panel fields

**Table 2.** Hardware, flash and panel `APFD` fields (observed, 2026-12-28)

| Offset | Type | Meaning |
| --- | --- | --- |
| `+0x154` / `+0x155` | `u8` / `u8` | Volume (`0..7`) and brightness (`0..100`) from [syscfg](syscfg.md) |
| `+0x156` | `u8` | [UART log gate](#uart-log-gate) (`1` = log off, `PA12` mute) |
| `+0x157` / `+0x158` | `u8` / `u8` | SPI flash mode (`3`) and storage flag |
| `+0x15c..0x164` | `u32[3]` | NOR bounds: FAT off `-0xC00`, FAT size, reserved end |
| `+0x168` | `u8` | Launch mode (`0` = menu, `100` = `code_nesterj`, other = `code_nes`/app) |
| `+0x169` | `u8` | Storage: `0` = NOR (`1:/`), `1` = SD (`0:/`) |
| `+0x16a` / `+0x16d` / `+0x170` | `u16,u8,u8` | Shootgame index (`0..100`), key-remap flag (`0`), ready guard |
| `+0x174` / `+0x178` | `u32` / `u32` | Pointer to `+0x184` (`0x20043984`) and optional panel patch |
| `+0x17c` / `+0x180` | `s32` / `u8` | Speaker mute pin (`12` = `PA12`, `-1` off) and active level (`1`) |
| `+0x184` | `u8[200]` | `lcddev_t`: name, bus clock (`+0x28`), size (`+0x38/+0x3e`), init ptr (`+0x4c`) |
| `+0x3ff` | `u8` | Zero-sum checksum over all 1024 bytes |

## UART log gate

`+0x156` controls `PA12`. Zero enables UART0 logging and sets mute pin `+0x17c`
to `-1`. Non-zero silences UART0 and assigns `PA12` to speaker mute.

Our loader sets `1`; `0:/TestCfg.bin` can override it ([boot](boot.md#sd-card-boot)).

## Launch flag

The loader sets `+0x107` to `1` before jumping (observed). All 101 stock apps
clear it to `0` once drawing. After 40 failed file lookups, an app writes `2`.

On warm reset, any non-zero value forces the menu; `src/board/` leaves it
untouched.

[R2]: references.md#r2
