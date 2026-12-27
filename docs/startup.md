# Stock app startup

What the [boot loader](boot.md) and stock `.dfxz` apps do between reset and
the first frame. Found by disassembly on 2026-12-27; no live hardware tests.

"101/101" means the same
code is in every local app. "One app" means we traced a single game.

## Clock, watchdog and log

**Table 1.** System setup in stock apps (local `.dfxz`, 2026-12-27)

| Step | Stock behaviour | Seen in |
| --- | --- | --- |
| CPU clock | Requests 240 MHz (`0x0e4e1c00`) | 101/101 |
| Watchdog, early | Sets period code 4 in `0x40015000`, then starts it | 101/101 |
| Watchdog, later | Sets period code 9, which is 32 times longer | One app |
| Watchdog keys | `0x40015004`: `0xaaaa` feeds, `0xcccc` starts, `0xdddd` stops | One app |
| `PA10` | Drives it low before using the board ID | 101/101 |
| UART0 | Opens at 921600 baud | 101/101 |

The early watchdog period is probably 0.1–0.25 s (candidate). The decoded
[boot loader](boot.md) sets 240 MHz (`0x0e4e1c00`) before starting the menu
(observed, 2026-12-27). It also starts the watchdog at period code 8.

### UART log gate

`APFD+0x156` decides what `PA12` does. Zero keeps the UART log on. Any other
value turns the log off and frees `PA12` for speaker mute (observed).

The decoded loader sets `APFD+0x156 = 1` (observed), so `PA12` is quiet by
default. A silent `PA12` is therefore no proof of bad wiring.

## Loader record

The loader builds `APFD` at `0x20043800` with board ID `0xad91`
([board-id](board-id.md)), speaker mute and flash bounds. Apps check the
magic and checksum; if bad, they clear the record.

## Panel

Each start pulses the panel reset (`PC11`) and sends a full init sequence.
Apps first read the panel ID with DCS command `0x04` and choose a sequence.
The flag at `APFD+0x10a` does not skip this.

**Table 2.** Recognised panel IDs (one app, 2026-12-27)

| Panel ID | Likely controller | Address mode (`0x36`) | Inverted |
| --- | --- | --- | --- |
| `0x9206`, `0x9306` | GC9306 family | `0x28`; `0xe8` on `0xac57`, `0xad97` | No |
| `0x9309` | GC9309 | `0x28` | Yes, except `0xad84` |
| `0x303001`, `0x303030` | Unknown | `0x60`; `0xe8` on `0xad9b` | No |
| `0x3e81f5`, `0x858552` | ST7789V (second ID) | `0xa0` | Yes |

Controller names are inferred from the IDs. For any other ID, stock apps choose
by board ID. See [panel](panel.md) for our unit.

## Return to menu

A stock exit clears path bytes `APFD+0x7..0xa` and `+0x168`. It then fixes the
checksum and resets the chip. It does not name a menu path (one app).
