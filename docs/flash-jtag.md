# Programming flash over JTAG

Can a program uploaded over JTAG rewrite the SPI NOR? Probably yes (strong
inference, 2026-12-28). We have not tried it, and JTAG attach itself is still
[untested](probe.md).

## Why it should work

- [`bl903 upload`](probe.md#run-an-app-from-ram) already runs a program from
  PSRAM, so flash can be busy.
- The decoded [loader](boot.md) erases 4 KiB sectors and programs pages itself.
- Erase and program code runs from SRAM (`0x20000000..0x20001340`, copied from
  `0x1804c100`; `QSPI` `0x40000000`, IRQ 5; observed).
- It enters 4-byte mode (`0xB7`) above 16 MiB and disables bus descrambling
  past `0x50000` (`spi_nor_custom_encry_disable_range`; observed).
- No status-register protection has been checked (unknown).

GDB `load` cannot do this alone. It writes memory, not NOR commands.

## Proposed flasher

1. Upload a small flasher that reads the JEDEC ID. Expect `C2 20 19`.
2. Read back a few sectors and compare them with your backup.
3. Copy one 4 KiB sector to PSRAM with GDB `restore`.
4. Erase, program, read back and compare that sector.
5. Repeat only for sectors that differ from the backup.

Build the new image with `tools/flash.py pack`. Start with one unused sector.

## Speed and other routes

Developing needs no flash writes: `bl903 upload` runs apps from RAM. Installing
an app should rewrite only changed sectors.

**Table 1.** Ways to move data to the console (estimates, untested, 2026-12-28)

| Route | 100 KB | 32 MiB | Main limit |
| --- | --- | --- | --- |
| JTAG, 120 kHz | 7 s | 37 min | Safe first-attach speed |
| JTAG, 2 MHz | 0.4 s | 2.5 min | Probe and wiring; cleanest choice |
| SD card | Under 1 s | Flash erase time | Needs a socket on `PA2..PA7` |
| UART, 921600 baud | 1.1 s | 6 min | Needs a receive pin and protocol |
| USB | Unknown | Unknown | Pins are buttons; no USB code |
| TL866 and clip | Full chip only | Minutes | Isolate flash power; writes untested |

Times are lower bounds and leave out flash erase and program time. DebugServer
accepts 100 kHz to 24 MHz. See [how to raise the clock](probe.md#raise-the-clock).

SD and UART need JTAG or the clip once, to start the first program. On a cold
boot, the loader [ignores SD](boot.md#sd-card-boot) while the menu is in flash.
After a warm reset it can start an app straight from SD.

## Limits and risks

- Never write `0x00000..0x65000` or the [tail](flash.md#physical-flash-map).
  A bad loader needs the programmer clip.
- Keep two matching backups and a working clip first.
- Use fresh batteries. Power loss during an erase corrupts data.
- Turn off the flash window's cache, or invalidate it after each write.
- Stop the [watchdog](system.md#watchdog) and mask interrupts.
- No flasher exists in this repo yet.
