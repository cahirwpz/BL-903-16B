# Open tasks and questions

Everything still to do or find out. Linked pages say how. When you finish an
item, record the result on its page and delete it here.

## First attach

- [ ] Verify the SoC package, rails and exact variant ([hardware](hardware.md)).
- [ ] Map debug, button, audio and LCD signals privately on your test unit.
- [ ] Find accessible pads for the [JTAG pins](debug.md#shared-pins).
- [ ] Establish repeatable, read-only [debugger attach](probe.md#attach).
- [ ] [Run an app from RAM](probe.md#run-an-app-from-ram).

## Board and panel

- [ ] Read the ID of our [LCD panel](panel.md#how-to-confirm).
- [ ] Test input, LCD and [return to menu](startup.md#return-to-menu).
- [ ] Confirm that `PA12` [mutes the speaker](apfd.md#hardware-storage-and-panel-fields)
  when high, and check which [PA1 ADC keys](controls.md#pa1-adc-key-ladder) are wired.
- [ ] Evaluate emulators only after original native code runs.

## Performance

- [ ] Measure CPU speed, cache size, ways and latency ([cpu](cpu.md)).
- [ ] Benchmark RAM, LCD and timers.
- [ ] Benchmark `M2M_DMA`, both 1D and single-kick `BLKCPY`
  ([peripherals](peripherals.md)).
- [ ] Test `OSD_RGB_256` scanout, global `ALPHA`, gamma LUTs and `CCM`.
- [ ] Test `AUDAC` above 16 kHz, plus hardware `AUALAW` and `AUFADE`.

## Flash

- [ ] Save two matching [full backups](flash.md) offline, outside Git.
- [ ] Check the chip's quad-enable bit before booting from a spare chip
  ([boot](boot.md#checks-and-limits)).
- [ ] Program a spare chip; the loader may
  [reject it](boot.md#state-at-app-start).
- [ ] Test a private flash copy that keeps the loader and tail intact.
- [ ] Write a [RAM flasher](flash-jtag.md#proposed-flasher).

## Open questions

### Hardware

- Is the SoC a TXW818-C04L, C08L or another variant?
- Which 256 Mbit Macronix SKU is the [flash chip](flash.md), and does it
  support SFDP?
- What are the physical crystal, I/O rail and PSRAM size (code targets 240 MHz)?
- What are the real display and audio limits on this board?

### Firmware

- Can the loader run an original DFXZ app and return safely on live hardware?
  (Static flow is verified.)
- Why does the loader's [code CRC](boot.md#checks-and-limits) differ with AES on?
- What are decoded word `0x4D60C` and header offset `0x16`?
- Is the [loader key](boot-encoding.md) fixed in ROM, or does it vary by chip
  or build?
