# Documentation guide

Notes on the BL-903-16B hardware, its stock software and how to write apps
for it. Much of this is not yet tested on a live console, so check the
[evidence labels](references.md).

## Start here

Pick the path that matches what you want to do:

- **New here:** [hardware](hardware.md), then [todo](todo.md) for what is
  still open.
- **Probing the console:** [debug](debug.md), [probe](probe.md),
  [board-id](board-id.md), then [panel](panel.md).
- **Writing or porting an app:** [controls](controls.md),
  [peripherals](peripherals.md), [cpu](cpu.md), [apfd](apfd.md), then
  [runtime](runtime.md).
- **Working with a flash dump:** [flash](flash.md), [syscfg](syscfg.md),
  [format](format.md), [menu](menu.md), then [boot](boot.md).

## All documents

Each fact has one owner page below. Other pages link to it.

**Table 1.** What each hardware and flash document is for

| Document | Why should I read this? |
| --- | --- |
| [hardware.md](hardware.md) | Learn which chip this likely is, what the console omits and what you could add |
| [board-id.md](board-id.md) | Learn what each board ID changes and why an app may show a black screen |
| [controls.md](controls.md) | Look up buttons, `PA1` ADC ladder, backlight PWM and power rules |
| [panel.md](panel.md) | Identify the LCD, its controller and its setup |
| [debug.md](debug.md) | Connect UART or JTAG2 safely and see which pins are shared |
| [probe-flash.md](probe-flash.md) | Flash CK-Link onto a Blue Pill with an RP2040, ST-Link or UART |
| [probe.md](probe.md) | Wire the Blue Pill CK-Link probe and run apps from RAM |
| [flash.md](flash.md) | Back up the flash chip and find data in the dump |
| [syscfg.md](syscfg.md) | Decode the two ping-pong settings sectors at the end of flash |
| [flash-jtag.md](flash-jtag.md) | See how a RAM program could rewrite the flash |
| [boot.md](boot.md) | See the boot header and what the loader does before an app starts |
| [boot-encoding.md](boot-encoding.md) | Understand and run the per-word loader scrambler |

**Table 2.** What each software and reference document is for

| Document | Why should I read this? |
| --- | --- |
| [apfd.md](apfd.md) | Look up every field the loader passes to an app |
| [system.md](system.md) | Look up register addresses, reset causes, watchdog, clocks and IRQ numbers |
| [format.md](format.md) | Unpack or build a `.dfxz` app and look up the memory map |
| [menu.md](menu.md) | See how the stock menu works and how `.bin` archives are laid out |
| [startup.md](startup.md) | See what stock apps do before their first frame |
| [runtime.md](runtime.md) | Build your own binary and get it loaded |
| [libraries.md](libraries.md) | See which kernel and C library the stock games use |
| [cpu.md](cpu.md) | Write fast code without an FPU and handle the cache |
| [peripherals.md](peripherals.md) | See what graphics and audio hardware can do for a game |
| [development.md](development.md) | See how the HOCO Q47 SDK and console differ from ours |
| [todo.md](todo.md) | Find the next open task or question |
| [references.md](references.md) | Check where a claim comes from and how sure we are |
