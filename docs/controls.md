# Controls, ADC keys, backlight and power

GPIO button map, `PA1` ADC ladder, backlight PWM and power-off paths for board
ID `0xad91`. Findings come from the decoded [boot loader](boot.md) and stock
`.dfxz` apps (2026-12-28). None are tested on hardware.

## Digital buttons

All 10 base GPIO buttons are active-low inputs (observed in stock apps). Bit
masks match the HOCO SDK constants in [R2].

**Table 1.** Base GPIO button map (observed, stock `.dfxz`, 2026-12-28)

| Pin | Bit | HOCO name | `0xad91` note |
| --- | --- | --- | --- |
| `PA8` | `0x0001` | `HOCO_START` | Start |
| `PA9` | `0x0002` | `HOCO_SELECT` | Shared with JTAG2 `TMS` ([debug](debug.md#shared-pins)) |
| `PC7` | `0x0004` | `HOCO_UP` | D-pad up |
| `PC9` | `0x0008` | `HOCO_DOWN` | D-pad down |
| `PC6` | `0x0010` | `HOCO_LEFT` | D-pad left |
| `PC8` | `0x0020` | `HOCO_RIGHT` | D-pad right |
| `PA13` | `0x0040` | `HOCO_A` | A |
| `PA14` | `0x0080` | `HOCO_B` | B |
| `PA10` | `0x0100` | `HOCO_X` | Shared with `TCK`; remapped to bit `0x0800` |
| `PA11` | `0x0200` | `HOCO_Y` | Remapped to `0x0001` unless `APFD+0x16d == 250` |

On `0xad91`, apps clear bit `0x0100` (`PA10`) and set bit `0x0800` instead.
Stock apps also include a 2-player joystick reader (`1P`/`2P`), unused on the
handheld.

## `PA1` ADC key ladder

Every 5 ms, apps on `0xad91` sample `PA1` (`ADKEY` ch 1, 12-bit) into
`0x20005c50` (observed). It is a resistor-ladder key input, not a digital
button or battery gauge.

**Table 2.** `PA1` 12-bit ADC ranges on `0xad91` (observed, 2026-12-28)

| ADC value | Key bit | Stock app action |
| --- | --- | --- |
| `0..300` | None | Ignored |
| `301..1199` | `0x8000` | Cycle brightness: `50 -> 70 -> 100 -> 50` |
| `1200..2099` | `0x2000` | Volume down: `7 -> 5 -> 2 -> 0` |
| `2100..3099` | `0x1000` | Volume up: `0 -> 2 -> 5 -> 7` |
| `3100..4095` | None | Idle |

Our unit has a physical volume wheel ([hardware](hardware.md)), so some ladder
taps may be unpopulated (candidate).

## Backlight and power

- **PWM:** `Timer1` (`0x40015200`, channel 1) drives backlight PWM with period
  `10000`. The loader sets `PC5` (alt 30) for PWM and `PC10` for power
  (observed).
- **Duty cycle:** `0xad91` uses `10000 - 100 * level` for `level` in `0..100`
  (clamped to `10..100` by the brightness key). `0xad94` inverts this to
  `100 * level` ([board-id](board-id.md)).
- **Low-battery shutdown:** Apps check ADC channel 5 (`< 3150`) only on board
  `0xad78`, not `0xad91` (observed).

[R2]: references.md#r2
