# Original application development

Reference SDK comparison, bring-up tasks and open questions for homebrew.

## Related project

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) is an
independent SDK for the HOCO Q47 [R2]. It reports the same stock SDK ID,
CK803S ABI v2, PSRAM base and DFXZ format. It provides runtime, display,
input, timer, audio, FAT16, SDL2 simulation and a Game Boy sample.

We pin [yohanes/hoco-public](https://github.com/yohanes/hoco-public) (MIT)
untouched under `third_party/hoco-public`. Our bare-metal SDL2 shim lives in
`src/sdl2/` with a sample app in `src/apps/hello/`. No vendor SDK or
proprietary library is used.

### Differences that matter

**Table 1.** Key differences between HOCO Q47 and BL-903-16B

| Aspect | HOCO Q47 reference | BL-903-16B specimen |
| --- | --- | --- |
| Storage | SD card, 512 B sectors | SPI NOR, 4096 B FAT sectors |
| App memory | PSRAM base `0x38000000`, CK803S | Matching startup; PSRAM size unmeasured |
| Buttons / GPIO | Q47 pin map | D-pad, A/B, HOME, START; unmapped |
| LCD | Q47 panel init | Controller and bus unknown |
| Audio | Q47 driver | `8002D` amp; route unknown |
| Loader | Q47 menu/return (`0:/`, `APFD[0x169]=1`) | NOR path (`1:/`, `APFD[0x169]=0`) observed; untested |

Do not run Q47's SD installer on this console. Storage, pins, menu discovery,
raw BIN rules and return-to-menu behaviour may differ.

## Proposed work

### Hardware bring-up

- [ ] Verify SoC package, TXW818 rails and exact silicon/core variant.
- [ ] Map debug, button, audio and LCD signals privately on your test unit.
- [ ] Establish repeatable, read-only debugger attach.
- [ ] Save two matching full flash backups offline, outside Git.

### Software bring-up

- [x] Install the C-SKY toolchain [R10] (via `source ./activate`; GCC 6.3.0).
- [x] Build a bare-metal SDL2 shim (`src/sdl2/`) and sample `.dfxz` app.
- [ ] Read 16-bit board ID at `0x20043804` ([runtime](runtime.md)) to resolve
  exact GPIO pins.
- [ ] Run from RAM via debugger, or test a private flash copy keeping pre-FAT
  and tail intact.
- [ ] Program a spare flash chip and verify via readback.
- [ ] Test input, LCD and return-to-menu; benchmark RAM, clock, LCD, timer,
  DMA, 2D and audio.
- [ ] Evaluate emulators only after original native code runs.

The FAT volume has very little free space (40 KiB). Testing new apps may need
freeing space in a private image; keep stock apps outside Git.

## Open questions

### Hardware

- Is the main SoC a TXW818-C04L, C08L or another variant?
- Are JTAG2 pins (`PA9`/`PA10`) enabled, and do buttons share them?
- Which 256 Mbit Macronix SKU is the SPI NOR, and does it support SFDP?
- What are the oscillator, core clock, I/O rail and PSRAM size?
- Which bus and controller drive the LCD?

### Firmware

- How does the loader configure cache, peripherals, watchdog and memory?
- Can it load an original DFXZ app and return safely to the menu?
- What do the non-FAT startup region and final 48 KiB hold?
- What are the real display and audio limits on this board?

[R2]: references.md#r2
[R10]: references.md#r10
