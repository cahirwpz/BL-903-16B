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

## Loader panel setups

Our decoded [boot loader](boot.md) sets board ID `0xad91`
([board-id](board-id.md)). It resets the panel (`PC10` high, `PC11` low/high
100 ms), reads `0x04` and writes `APFD+0x184`.

**Table 2.** Built-in 320 × 240 MCU-bus setups in the decoded loader (2026-12-27)

| Panel ID (`0x04`) | Loader setup | Bus clock | `0x36` |
| --- | --- | --- | --- |
| `0x9206`, `0x9306` | `bl28v9019` (`0xfe`/`0xef`) | 10 MHz | `0x28` (patched) |
| `0x9309` | `BT028QVQ_N32` (`0xfe`/`0xef`) | 10 MHz | `0x28` |
| `0x303001` | `FPC_2806_V1` | 7 MHz | `0x60` |
| `0x3e81f5`, `0x858552` | `wl28g105b` | 15 MHz | `0xa0` |
| Any other (incl. `0x009307`) | `WL_28X1005` (`0xfe`/`0xef`) | 15 MHz | `0x28` |

On `0xad91`, an unknown ID falls back to `0x28`, matching `src/board/panel.c`.

## Stock app setups

Each app start pulses `PC11` and sends a full init sequence. Apps read the ID
with `0x04`; the flag at `APFD+0x10a` does not skip this.

**Table 3.** Panel IDs recognised by stock apps (one app, 2026-12-27)

| Panel ID | Likely controller | `0x36` | Inverted |
| --- | --- | --- | --- |
| `0x9206`, `0x9306` | GC9306 family | `0x28`; `0xe8` on `0xac57`, `0xad97` | No |
| `0x9309` | GC9309 | `0x28` | Yes, except `0xad84` |
| `0x303001`, `0x303030` | Unknown | `0x60`; `0xe8` on `0xad9b` | No |
| `0x3e81f5`, `0x858552` | ST7789V (second ID) | `0xa0` | Yes |

Controller names are inferred from the IDs. For any other ID, apps choose by
board ID.

## Our wake-up code

`src/board/panel.c` reads the ID (`0x04`) and status (`0x09`). It resets
only a known panel that is asleep or off. [R18] does not describe the shorter
status read `0x0a`, so we avoid it.

## How to confirm

- **Logic analyser:** Capture `D0`–`D7`, `/CS`, `RS`, `/WR` and `/RD` during a
  stock app start. Use inputs only and share only ground.
- **What to look for:** The reply to `0x04` gives the panel ID. The value after
  `0x36` confirms the panel orientation.
- **Test app:** Status bits 31–25 of `0x09` show the orientation the menu set.

[R18]: references.md#r18
