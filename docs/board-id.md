# Board IDs and hardware selection

Stock apps support many boards and choose one at run time from the loader's
board ID. Findings come from the [boot loader](boot.md) and 101 `.dfxz` apps
(2026-12-27), checked against [R2] and [R17]. None are live hardware tests.

## Selection by board ID

Every app reads the ID from [APFD](apfd.md) and branches on it (observed,
101/101). Our loader [sets **`0xad91`**](boot.md#state-at-app-start).

That ID takes the default path and Q47's [backlight PWM](controls.md#backlight-and-power)
(`10000 - 100 * level`). It reads `PA1` via an [ADC key ladder](controls.md#pa1-adc-key-ladder).
It also remaps `PA10`/`PA11` and mutes the speaker with `PA12` high.

**Table 1.** Setup path per board ID (local `.dfxz`, 2026-12-28)

| Board ID | Setup path | `src/board/` |
| --- | --- | --- |
| `0xac56`, `0xad98`, `0xbc34`, `0xca13`, `0xca14` | Four separate setup routines | Refused |
| `0xad91` (our loader) | Default (`PA1` ADC ladder, `PA12` mute high) | Supported |
| `0xad9a` (Q47 [R2]) | Default | Supported |
| `0xad94` | Default, inverted backlight PWM | Supported |
| Any other | Default | Accepted; extra buttons may differ |

Default-path stock apps use the display pins and [button map](controls.md#digital-buttons)
of [R2] (observed). Board `0xad91` remaps `PA10` and `PA11`. HOCO's drivers
therefore fit (strong inference).

See [startup](startup.md) for the clock, watchdog, log and panel steps.

## Lessons from bl903-homebrew

[R17] reports homebrew running on a `BL-903-16B V2.0` board. We have not
repeated it.

- **Black screen:** Its standalone apps set up no pins or panel and stayed
  dark. It now borrows a stock app's setup.
- **Buttons:** It copied a shift-register reader that stock apps use only for
  ID `0xad98`. Every button exited to the menu; its fix is unconfirmed.
- **Flash key:** It found the same [NOR chip check](boot.md#state-at-app-start)
  as we did.

## Our board layer

`src/board/` applies these findings without changing the HOCO submodule:

- It refuses the five IDs that need other wiring.
- It shows the SDK the Q47 ID for default-path boards.
- It enables the PSRAM cache and corrects the inverted backlight.
- It feeds the watchdog on every SDK timer read.
- It ignores `PA1` (HOCO `ON_VOL`) unless the ID is `0xad9a`.
- It wakes a known [panel](panel.md) that reports it is asleep or off.
- It takes the speaker mute level from [APFD](apfd.md#hardware-storage-and-panel-fields).

An app returns to the menu when `main()` returns. Long loops without SDL calls
must call `bl903_watchdog_feed()`.

### Limits

- A running or unknown panel stays as the menu left it. Our wake-up sends only
  standard commands, so colours may differ from stock.
- We do not set the CPU clock. Apps run at the
  [loader's speed](boot.md#state-at-app-start).
- Only host tests have run.

[R2]: references.md#r2
[R17]: references.md#r17
