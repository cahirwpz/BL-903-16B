# LCD panel

What we know about the 2.8" 320 × 240 panel on our unit. Nothing here has been
read from the live panel yet.

## Identification

**Table 1.** Panel evidence (2026-12-27)

| Clue | Finding | Confidence |
| --- | --- | --- |
| Ribbon marking | `FPC28E2005A1`, with `2628` below it | Observed |
| Matching stock setup | `WL_28X2005_A1`, identical in 101/101 apps | Strong inference (name only) |
| Controller | GC9307 [R18] | Candidate |
| Panel ID | `0x009307`, if the controller is right [R18] | Candidate |
| Panel datasheet | None found for this marking | Unknown |

The matching setup uses 21 private commands. [R18] documents 11 of them,
including the `0xfe`/`0xef` unlock pair. Related GalaxyCore chips share many,
so this is no proof.

## Board ID hint

Stock apps do not know ID `0x009307`, so they would choose by board ID. The
menu and one app agree on which boards use the matching setup.

**Table 2.** Boards that select `WL_28X2005_A1` (local `.dfxz`, 2026-12-27)

| Board ID | Address mode (`0x36`) | Buttons |
| --- | --- | --- |
| `0xad64` | `0x28` | Direct GPIO |
| `0xad97` | `0xe8` | Direct GPIO |
| `0xad9b` | `0xe8` | Direct GPIO, plus `PA0` and `PA1` |
| `0xad9c` | `0xe8` | Direct GPIO, plus an analog input |
| `0xad98` | `0xe8` | Shift register; [refused](board-id.md) by our layer |

If the match holds, our board ID is one of these five.

## Our wake-up code

`src/board/panel.c` reads the ID (`0x04`) and status (`0x09`). It resets
only a known panel that is asleep or off. [R18] does not describe the shorter
status read `0x0a`, so we avoid it.

## How to confirm

- **Logic analyser:** Capture `D0`–`D7`, `/CS`, `RS`, `/WR` and `/RD` during a
  stock app start. Use inputs only and share only ground.
- **What to look for:** The reply to `0x04` gives the panel ID. The value after
  `0x36` narrows down the board ID.
- **Test app:** Status bits 31–25 of `0x09` show the orientation the menu set.

[R18]: references.md#r18
