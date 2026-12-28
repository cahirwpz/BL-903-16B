# Stock app startup

What the [boot loader](boot.md) and stock `.dfxz` apps do between reset and
the first frame. Found by disassembly on 2026-12-27 and 2026-12-28; no live
hardware tests.

"101/101" means the same code is in every local app. "One app" means we traced
a single game.

## Clock, watchdog and log

**Table 1.** System setup in stock apps (local `.dfxz`, 2026-12-28)

| Step | Stock behaviour | Seen in |
| --- | --- | --- |
| CPU clock | Requests 240 MHz (`0x0e4e1c00`) | 101/101 |
| Watchdog, early | Sets period code 4 in `0x40015000`, then starts it | 101/101 |
| Watchdog, later | Sets period code 9, which is 32 times longer | One app |
| `PA10` | Drives it low before using the board ID | 101/101 |
| UART0 | Opens at 921600 baud | 101/101 |
| NOR security | Checks NOR security register and customer ID | 101/101 |

The early [watchdog](system.md#watchdog) period is probably 0.1–0.25 s
(candidate). The loader has already
[set the clock and stopped the watchdog](boot.md#state-at-app-start).

## Launch

The loader puts the app at `0x38000000`, then calls the address in its first
word. It checks the CRC of a `.dfxz` and caps it at 1 MiB unpacked. A raw
`.bin` gets no CRC check (observed, decoded loader, 2026-12-28).

The caller ignores load errors, so a bad file may crash. The
[launch flag](apfd.md#launch-flag) records whether the app started.

## Panel and audio

Each start resets and sets up the [panel](panel.md#stock-app-setups).
`audio_da_init` waits 20 ms before unmuting `PA12` when volume is non-zero
(observed).

## Return to menu

All 101 stock apps share `LoadData_Jump2File`. To return to the menu, an app
clears `APFD+0x168` and the first four path bytes. It then updates the
checksum and resets the chip (observed).
