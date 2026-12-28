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
(observed, 2026-12-27). It stops the [watchdog](system.md#watchdog) before starting an app.

### UART log gate

`APFD+0x156` decides what `PA12` does. Zero keeps the UART log on. Any other
value turns the log off and frees `PA12` for speaker mute (observed).

The decoded loader sets `APFD+0x156 = 1` (observed), so `PA12` is quiet by
default. A silent `PA12` is therefore no proof of bad wiring.

## Launch

The loader puts the app at `0x38000000`, then calls the address in its first
word. It checks the CRC of a `.dfxz` and caps it at 1 MiB unpacked. A raw
`.bin` gets no CRC check (observed, decoded loader, 2026-12-28).

The caller ignores load errors, so a bad file may crash.

`APFD+0x107` records whether the last app started.

**Table 2.** Values of `APFD+0x107` (decoded loader and stock apps, 2026-12-28)

| Value | Set by | Meaning |
| --- | --- | --- |
| `1` | Loader, just before the jump | App has not drawn yet |
| `0` | App, in its frame routine | App runs |
| `2` | App, after 40 failed tries to find its file | App gave up and reset |

All 101 apps contain both writes (observed); we traced the frame routine in two.
The meanings are strong inference.

After a warm reset, any non-zero value makes the loader select the menu. It
also copies the value to `APFD+0x144` (observed).

Our `src/board/` never clears the flag. Its exit still selects the menu.
Resetting into another app would fail (strong inference, untested).

## Loader record

The loader builds `APFD` at `0x20043800` with board ID `0xad91`
([board-id](board-id.md)), speaker mute and flash bounds. Apps check the
magic and checksum; if bad, they clear the record.

## Panel

Each start also resets and sets up the [panel](panel.md#stock-app-setups).

## Return to menu

A stock exit clears path bytes `APFD+0x7..0xa` and `+0x168`. It then fixes the
checksum and resets the chip. It does not name a menu path (one app).
