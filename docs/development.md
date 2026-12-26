# Original application development

## Related project

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) is an independent
SDK for the HOCO Q47. The README and hardware/build/install documentation
[R2] report the same stock SDK identifier, little-endian CK803S ELF ABI v2,
similar PSRAM load base and DFXZ format. It supplies a C application runtime,
display, buttons, timer, audio and FAT16 APIs, host SDL2 simulation and
examples. Its Game Boy example demonstrates emulation on Q47 with
user-supplied ROMs; performance on BL-903-16B is unknown.

No code from that project has been imported here. This repository does not
contain the manufacturer's SDK or depend on proprietary firmware libraries.

### Differences that matter

| Aspect | HOCO Q47 reference | BL-903-16B specimen |
| --- | --- | --- |
| Storage | SD card, 512-byte logical sectors | SPI NOR, 4096-byte FAT logical sectors |
| App memory | PSRAM base 0x38000000, CK803S runtime | Matching startup pointers; exact PSRAM size unmeasured |
| Buttons / board GPIO | Q47-specific pin definitions | D-pad, A/B, HOME/START; mapping pending |
| LCD | Q47-specific initialized panel | Panel controller and bus mode pending |
| Audio | Q47-specific implementation | 8002D amplifier marking; route pending |
| Loader | Q47-specific menu/return contract | Similar evidence, compatibility not tested |

Do not directly apply Q47's SD installer to this console. Its assumptions
about storage, pin mapping, menu application discovery, raw BIN precedence,
and return-to-menu behaviour may not hold on this board.

## Proposed work

- [ ] Verify U1 pinout and determine exact silicon/core variant.
- [ ] Map debug contacts, buttons, oscillator, audio output and power rails.
- [ ] Establish repeatable non-destructive debugger attach.
- [ ] Obtain two identical full flash backups; keep them offline, outside Git.
- [ ] Obtain the C-SKY toolchain from its published source [R10]; reference
  Q47 build uses Xuantie-800 Tools V3.10.33 (GCC 6.3.0).
- [ ] Build an original test application (e.g. colour bars), minimal
  startup/handoff, no storage writes.
- [ ] Prefer running from RAM if debugger permits; otherwise prepare a
  modified *private copy* of a flash image, preserving pre-FAT and tail regions.
- [ ] Program a spare compatible flash part and verify it after readback.
- [ ] Test input, panel and return-to-menu; document results without game assets.
- [ ] Measure SRAM/PSRAM, CPU frequency, display transfer time, timer accuracy,
  refresh synchronisation, DMA, 2D functions and audio throughput.
- [ ] Assess emulator ports only after original native code runs.

The FAT volume has very little free space in the examined image. Adding a
new application may require freeing space in a private working image.
Neither a modified retail image nor a stock app is included. Original
homebrew, synthetic test data and independently written tools are the
intended repository contents.

## Open questions

- Is U1 the TXW818-C04L, C08L, or another compatible variant?
- Are debug pins accessible and enabled? Which button nets share them?
- Which 256 Mbit Macronix SKU is U7? Is SFDP available?
- What is the actual oscillator frequency, core clock, I/O rail and PSRAM size?
- What bus and controller are used by the LCD?
- How does the loader configure cache, peripherals, watchdog and memory?
- Can it load an original DFXZ application and return safely to the menu?
- What is the role of the non-FAT startup area and final 48 KiB?
- What are the real graphics and audio limits on this board?

[R2]: references.md#r2
[R10]: references.md#r10
