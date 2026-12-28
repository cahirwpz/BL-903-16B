# Original application development

Reference SDK comparison, bring-up tasks and open questions for homebrew.

## Related project

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) is an
independent SDK for the HOCO Q47 [R2]. It reports the same stock SDK ID,
CK803S ABI v2, PSRAM base and DFXZ format. It provides runtime, display,
input, timer, audio, FAT16, SDL2 simulation and a Game Boy sample.

We pin [yohanes/hoco-public](https://github.com/yohanes/hoco-public) (MIT)
untouched under `third_party/hoco-public`. No vendor SDK or proprietary library is used.

Our bare-metal SDL2 shim lives in `src/sdl2/`, with a sample app in
`src/apps/hello/`. Board selection lives in `src/board/`; see
[board-id](board-id.md).

### Differences that matter

**Table 1.** Key differences between HOCO Q47 and BL-903-16B

| Aspect | HOCO Q47 reference | BL-903-16B specimen |
| --- | --- | --- |
| Storage | SD card, 512 B sectors | SPI NOR, 4096 B FAT sectors |
| App memory | PSRAM base `0x38000000`, CK803S | Matching startup; PSRAM size unmeasured |
| Buttons / GPIO | Q47 pin map | `PA8..11`, `PA13..14`, `PC6..9`, `PA1` ADC ([board-id](board-id.md)) |
| LCD | Q47 panel init | Same default pins in stock code; GC9307 [candidate](panel.md) |
| Audio | Q47 driver | `DACOUT` to `8002D` amp ([hardware](hardware.md)) |
| Loader | Q47 menu/return (`0:/`, `APFD[0x169]=1`) | NOR; [empty path](startup.md#return-to-menu) selects menu |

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
- [x] Build a bare-metal SDL2 shim (`src/sdl2/`), board layer (`src/board/`) and
  sample `.dfxz` app. Only host tests have run.
- [x] Identify our [board ID](board-id.md) (`0xad91` in the decoded loader).
- [ ] Run from RAM via debugger, or test a private flash copy keeping pre-FAT
  and tail intact.
- [ ] Program a spare flash chip; stock apps may [reject it](board-id.md).
- [ ] Test input, LCD and return-to-menu; benchmark RAM, clock, LCD, timer,
  DMA, 2D and audio.
- [ ] Evaluate emulators only after original native code runs.

The FAT volume has very little free space (40 KiB). Testing new apps may need
freeing space in a private image; keep stock apps outside Git.

## Open questions

### Hardware

- Is the main SoC a TXW818-C04L, C08L or another variant?
- Are JTAG2 pads (`PA9`/`PA10`, shared with buttons) accessible for debug?
- Which 256 Mbit Macronix SKU is the SPI NOR, and does it support SFDP?
- What are the oscillator, core clock, I/O rail and PSRAM size?
- Which ID does our [LCD panel](panel.md) report?

### Firmware

- Can the loader run an original DFXZ app and return safely to the menu?
- What does the [second loader blob](boot.md#regions) hold?
- What are the real display and audio limits on this board?

[R2]: references.md#r2
[R10]: references.md#r10
