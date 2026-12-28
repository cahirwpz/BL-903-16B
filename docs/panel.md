# LCD panel

What we know about the 2.8" 320 × 240 panel on our unit. Nothing here has been
read from the live panel yet.

## Identification

**Table 1.** Panel evidence (2026-12-28)

| Clue | Finding | Confidence |
| --- | --- | --- |
| Ribbon marking | `FPC28E2005A1`, with `2628` below it | Observed |
| Matching name in apps | `WL_28X2005_A1` (10 MHz), identical in 101/101 apps | Observed (name match) |
| Fallback on `0xad91` | `WL_28X1005` (15 MHz) in both loader and apps | Observed |
| Controller / ID | GC9307 / `0x009307` [R18] | Candidate |
| Panel datasheet | None found for this marking | Unknown |

Both `WL_28X1005` and `WL_28X2005_A1` use `0xfe`/`0xef` unlock, `0x36 = 0x28`,
`0x3a = 0x05` (RGB565) and an 8-bit 8080 bus. They differ in bus clock (15 vs.
10 MHz) and private power/gamma registers (observed).

## Loader panel setups

The decoded [boot loader](boot.md) resets the panel (`PC10` high, `PC11`
low/high 100 ms) and reads `0x04`. It stores a 200-byte descriptor in
[APFD](apfd.md).

**Table 2.** Built-in 320 × 240 MCU-bus setups in the decoded loader (2026-12-27)

| Panel ID (`0x04`) | Loader setup | Bus clock | `0x36` |
| --- | --- | --- | --- |
| `0x9206`, `0x9306` | `bl28v9019` (`0xfe`/`0xef`) | 10 MHz | `0x28` (patched) |
| `0x9309` | `BT028QVQ_N32` (`0xfe`/`0xef`) | 10 MHz | `0x28` |
| `0x303001` | `FPC_2806_V1` | 7 MHz | `0x60` |
| `0x3e81f5`, `0x858552` | `wl28g105b` | 15 MHz | `0xa0` |
| Any other (incl. `0x009307`) | `WL_28X1005` (`0xfe`/`0xef`) | 15 MHz | `0x28` |

## Stock app setups

Each app start pulses `PC11`, reads `0x04` and sends full init. `APFD+0x10a`
does not skip this (observed).

**Table 3.** Panel IDs recognised by stock apps (101/101 apps, 2026-12-28)

| Panel ID | Likely controller | `0x36` | Inverted |
| --- | --- | --- | --- |
| `0x9206`, `0x9306` | GC9306 family | `0x28`; `0xe8` on `0xac57`, `0xad97` | No |
| `0x9309` | GC9309 | `0x28` | Yes, except `0xad84` |
| `0x303001`, `0x303030` | Unknown | `0x60`; `0xe8` on `0xad9b` | No |
| `0x3e81f5`, `0x858552` | ST7789V (second ID) | `0xa0` | Yes |

For unknown IDs (including `0x009307`), apps choose by board ID. Board
`0xad91` picks `WL_28X1005` (15 MHz, matching the loader). `WL_28X2005_A1` is
chosen only for `0xad64`, `0xad97..0xad98` and `0xad9b..0xad9c` (observed).

## How to confirm

`src/board/panel.c` reads `0x04` and `0x09`, resetting only a known asleep or
off panel. Capture `D0`–`D7` and control lines on a logic analyser to verify
`0x04` and `0x36`.

[R18]: references.md#r18
