# APFD: the loader's record for apps

The [boot loader](boot.md) leaves a 1024-byte record in SRAM at `0x20043800`.
It tells an app which board it runs on.

Findings come from the decoded loader and stock `.dfxz` apps, checked against
Q47 [R2]. None are live hardware tests.

Stock apps check the magic and checksum. If either is bad, they clear the
record.

## Fields

**Table 1.** Known `APFD` fields (2026-12-28)

| Offset | Field | Provenance |
| --- | --- | --- |
| `+0x0` | Magic `'APFD'` (`0x44465041`) | Observed in `.dfxz` + [R2] |
| `+0x4` | 16-bit [board ID](board-id.md), at `0x20043804` | Observed in `.dfxz` and loader |
| `+0x7` | Next app path (`1:/YogaGameData/...`) | Observed in `.dfxz` + [R2] |
| `+0x107` | [Launch flag](#launch-flag) | Observed in `.dfxz` and loader |
| `+0x10a` | Panel flag; apps [set up the panel](panel.md#stock-app-setups) regardless | Observed (one app) |
| `+0x144` | Copy of the launch flag after a warm reset | Observed in loader |
| `+0x156` | `PA12` use; see [UART log gate](#uart-log-gate) | Observed; loader sets `1` |
| `+0x168` | Unknown; cleared on exit to the menu | Observed (one app) |
| `+0x169` | Storage: `0` = NOR (`1:/`), `1` = SD (`0:/`) | Observed in `.dfxz`; Q47 uses `1` |
| `+0x17c` / `+0x180` | Speaker mute pin and active level | Observed; loader sets `PA12`, `1` |
| `+0x184` | 200-byte LCD [panel](panel.md) descriptor | Observed in loader |
| `+0x3ff` | Zero-sum checksum over 1024 bytes | Observed in `.dfxz` + [R2] |

## UART log gate

`+0x156` decides what `PA12` does. Zero keeps the UART log on. Any other value
turns the log off and frees `PA12` for speaker mute (observed).

Our loader sets it to `1`, so `PA12` is quiet by default. A silent `PA12` is
therefore no proof of bad wiring.

## Launch flag

`+0x107` records whether the last app started.

**Table 2.** Values of `+0x107` (decoded loader and stock apps, 2026-12-28)

| Value | Set by | Meaning |
| --- | --- | --- |
| `1` | Loader, just before the jump | App has not drawn yet |
| `0` | App, in its frame routine | App runs |
| `2` | App, after 40 failed tries to find its file | App gave up and reset |

All 101 apps contain both writes (observed); we traced the frame routine in two.
The meanings are strong inference.

After a warm reset, any non-zero value makes the loader select the menu
(observed).

Our `src/board/` never clears the flag. Its exit still selects the menu.
Resetting into another app would fail (strong inference, untested).

[R2]: references.md#r2
