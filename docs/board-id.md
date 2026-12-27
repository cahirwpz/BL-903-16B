# Board IDs and hardware selection

Stock apps support many boards and choose one at run time from the loader's
board ID. Findings come from the [boot loader](boot.md) and 101 `.dfxz` apps
(2026-12-27), checked against [R2] and [R17]. None are live hardware tests.

## Selection by board ID

Every app reads the ID at `0x20043804` and branches on it (observed,
101/101). Our decoded [boot loader](boot.md) hardcodes **`0xad91`** and
writes it to `APFD+0x04` (observed, 2026-12-27).

`0xad91` takes the default path and Q47's backlight PWM
(`10000 - 100 * level`). It reads `PA1` via ADC and sets speaker mute to
`PA12` high (`APFD+0x17c = 12`, `+0x180 = 1`).

**Table 1.** Setup path per board ID (local `.dfxz`, 2026-12-27)

| Board ID | Setup path | `src/board/` |
| --- | --- | --- |
| `0xac56`, `0xad98`, `0xbc34`, `0xca13`, `0xca14` | Four separate setup routines | Refused |
| `0xad91` (our loader) | Default (`PA1` ADC, `PA12` mute high) | Supported |
| `0xad9a` (Q47 [R2]) | Default | Supported |
| `0xad94` | Default, inverted backlight PWM | Supported |
| Any other | Default | Accepted; extra buttons may differ |

We disassembled one app. Its default path uses the display pins and base
button map of [R2]. HOCO's drivers should therefore fit (strong inference).

See [startup](startup.md) for the clock, watchdog, log and panel steps.

## Lessons from bl903-homebrew

[R17] reports homebrew running on a `BL-903-16B V2.0` board. We have not
repeated it.

- **Black screen:** Its standalone apps set up no pins or panel and stayed
  dark. It now borrows a stock app's setup.
- **Buttons:** It copied a shift-register reader that stock apps use only for
  ID `0xad98`. Every button exited to the menu; its fix is unconfirmed.
- **Flash key:** Both [R17] and our decoded loader confirm a 16-byte SPI NOR
  UUID digest check. A copy on a spare chip may not run.

## Our board layer

`src/board/` applies these findings without changing the HOCO submodule:

- It refuses the five IDs that need other wiring.
- It shows the SDK the Q47 ID for default-path boards.
- It enables the PSRAM cache and corrects the inverted backlight.
- It feeds the watchdog on every SDK timer read.
- It ignores `PA1` (HOCO `ON_VOL`) unless the ID is `0xad9a`.
- It wakes a known [panel](panel.md) that reports it is asleep or off.
- It takes the speaker mute level from `APFD+0x180`.

An app returns to the menu when `main()` returns. Long loops without SDL calls
must call `bl903_watchdog_feed()`.

### Limits

- A running or unknown panel stays as the menu left it. Our wake-up sends only
  standard commands, so colours may differ from stock.
- We do not set the CPU clock. Apps run at the loader's speed (240 MHz; see
  [startup](startup.md)).
- Only host tests have run.

[R2]: references.md#r2
[R17]: references.md#r17
