# Board layer

This code lets apps built with the HOCO SDK start on the BL-903-16B.

## Why it exists

The SDK in `third_party/hoco-public` targets one console, the HOCO Q47. It
refuses to start on any other board ID.

Our decoded loader sets board ID `0xad91`, which takes the default path. Its
display pins, backlight PWM and base button map match the Q47's.

We keep the SDK unmodified, so this layer adapts what differs.
[board-id](../../docs/board-id.md#our-board-layer) lists each change, its
evidence and the known limits. Only host tests have run.

## How apps use it

SDL2 apps need no extra code. `SDL_Init()` calls `bl903_board_init()`, and
returning from `main()` restarts the stock menu.

Call `bl903_watchdog_feed()` in long loops that make no SDL calls. Otherwise
the watchdog may reset the console.

## Files

**Table 1.** What each file does

| File | Role |
| --- | --- |
| [board.h](board.h) | Public functions and error codes |
| [board.c](board.c) | Startup, watchdog, button mask and return to the menu |
| [board_id.h](board_id.h) | Which board IDs we accept, and what the SDK sees |
| [apfd.h](apfd.h) | Addresses in the loader's board record |
| [pins.h](pins.h) | Speaker mute level and JTAG pins |
| [sdk_io.h](sdk_io.h) | Hooks into the SDK's register macros, included by the build |
| [panel.c](panel.c), [panel.h](panel.h) | Wake a known [LCD panel](../../docs/panel.md) that is asleep |
| [board_io.h](board_io.h) | Register access that host tests can replace |
| `*_tests.c` | Host tests, run by `bl903 test`; `sdk_io_tests.c` runs real SDK code |

`bl903 upload` builds with `BL903_KEEP_JTAG`. That leaves the
[JTAG pins](../../docs/probe.md#run-an-app-from-ram) alone, so SELECT and X do
nothing.
