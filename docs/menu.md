# Stock main menu and resource archives

How the stock menu app works and how the flash archives are structured.
Findings come from `code_mainmenu_gamedata.bin.dfxz`, `mainmenu_gamedata.bin`,
`BgAllWav.bin` and 100 game `.dfxz` files (own dump, 2026-12-28). None are
tested on hardware.

## Main menu behaviour

The menu is a normal `.dfxz` app loaded to `0x38000000` by the
[boot loader](boot.md). Unlike game binaries, it owns boot visuals, catalog
browsing and settings persistence (observed):

- **Boot logo:** Displays `1:/logo/logo.bmp` (or `0:/logo/logo.bmp` on SD),
  a 320 × 240 RGB565 BMP. The loader does not draw it.
- **Catalogs:** Reads 12 localized `GameList*.txt` catalogs per group. Languages
  are `En`, `GER`, `DEN`, `NED`, `FRA`, `ESP`, `ITA`, `POR`, `SWE`, `FIN`,
  `NOR` and `POL`.
- **Model tag:** `YogaGameData/mainmenu/XBL_BL903A100.txt` is a 0-byte marker
  file; the menu binary does not reference its name.
- **Launching apps:** Writes the path, cursor (`APFD+0x10c..0x112`) and jump
  flag (`APFD+0x168`) via `LoadData_Jump2File`, then resets.
- **Settings:** Saves brightness, volume and language to [syscfg](syscfg.md).
- **SD and NES paths:** Monitors SD hotplug and scans `0:\NesGame\` (`*.nes`,
  `*.bin`). No emulator ships in flash. All 100 stock games are native CK803
  apps.
- **Diagnostics:** Includes `main test` and `LED_TEST` self-test routines.

## Resource `.bin` archive format

All 102 `.bin` banks share one layout (100 game banks, `mainmenu_gamedata.bin`
and `BgAllWav.bin`; observed).

**Table 1.** Resource `.bin` bank layout (observed, 102/102 files, 2026-12-28)

| Offset | Size | Field |
| --- | --- | --- |
| `0x000` | 1024 B | `uint16[512]` per-section CRC-16 table (zero-padded) |
| `0x400` | 4 B | `uint32` section count `N` |
| `0x404 + 12*i` | 4 B | `uint32` mode: `0` raw, `2` CRC-16/KERMIT + XZ |
| `0x408 + 12*i` | 4 B | `uint32` byte offset from start of `.bin` (4-byte aligned) |
| `0x40c + 12*i` | 4 B | `uint32` stored byte length |

## Shared audio archive (`BgAllWav.bin`)

Games load shared sounds from `1:/YogaGameData/mainmenu/resource/BgAllWav.bin`
(2.75 MiB, 62 mode-2 sections; observed). Each unwrapped section begins with
a 32-byte `DFRMAUDIO_V01` header (observed in 101/101 apps).

**Table 2.** `DFRMAUDIO_V01` section header (observed in `BgAllWav.bin`, 2026-12-28)

| Offset | Size | Example | Meaning |
| --- | --- | --- | --- |
| `+0x00` | 16 B | `DFRMAUDIO_V01\0\0\0` | Format magic |
| `+0x10` | 4 B | `8000` (`0x1f40`) | Sample rate in Hz |
| `+0x14` | 4 B | `119673` | Uncompressed PCM byte length (strong inference) |
| `+0x18` | 8 B | `0` | Reserved |
