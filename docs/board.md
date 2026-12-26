# Board and processor

## Physical observations

| Reference | Description | Status |
| --- | --- | --- |
| U1 | Main SoC, top marking removed, visually about 17 terminals per side | Observed; exact package type/dimensions unmeasured |
| U7 | SOP16/SOIC16 serial NOR, top marking removed | JEDEC ID read; see [flash](flash.md) |
| U4 | SOP8, marked 8002D | Likely bridge-output mono audio amplifier ([R11](references.md#r11)); exact maker unknown |
| U5 | Small IC near power switch and supply components | Likely power regulation; identity and rails unconfirmed |
| Y1 | Crystal/oscillator component beside U1 | Frequency not reliably established |
| CN1 | LCD flex connector; adjacent two staggered rows of test pads | Observed; panel controller/interface unconfirmed |
| SW1 | Power switch | Observed |
| RV | Volume wheel / potentiometer | Observed |
| T3 | Conductive jumper/bridge crossing tracks | Observed; purpose unknown |
| BAT+/BAT- | Battery connections | Observed |
| SP+/SP- | Speaker connections | Observed |
| HOME/START/A/B | Individual button test pads visible | Observed; U1 pin numbers not measured/reported |

The visible routing looks largely single-sided; do not assume there are no
hidden connections or that every visual trace is electrically continuous.

## U1 identification

The main application binaries use recognisable C-SKY ABI v2 instruction
encodings (including control-register transfers at the startup address).
The stock menu and all 100 native games carry SDK identifier
`hgSDK-v2.5.2.7-27685`. The independent HOCO Q47 project reports the same
identifier on its stock menu and native games, the same executable wrapper,
and a CK803S application runtime with the same load base [R2].

These independent clues strongly favour TXW81x / CK803-class over the earlier
ARM and Sunplus S+Core/SPG293 hypotheses. They do not prove the silicon SKU or
the exact CPU revision. In particular, compiler targeting CK803S on the
reference board is not a direct CPU ID measurement on BL-903-16B.

### Candidate device specifications (not board measurements)

| Parameter | TXW818-C04L | TXW818-C08L |
| --- | --- | --- |
| Core | CK803 | CK803 |
| Maximum specified clock | 240 MHz | 240 MHz |
| SRAM | 272 KiB | 272 KiB |
| Package PSRAM | 4 MiB | 8 MiB |
| On-package flash | None | None |
| Package | QFN68, 7 × 7 mm | QFN68, 7 × 7 mm |

The manufacturer's block diagram includes LCD interfaces (RGB and 8080/6800),
2D DMA, scaling, rotation, OSD and alpha blending, audio DAC and timers
[R3](references.md#r3), [R4](references.md#r4). Availability or performance on this particular board is not
established. Do not equate the retailer's “32-bit” advertising with a pixel
format or a measured CPU speed. A 320 × 240 RGB565 framebuffer occupies
153,600 bytes (150 KiB); two full buffers need 300 KiB, more than the stated
on-chip SRAM, so PSRAM or a different buffering scheme would be required.

### Physical pinout comparison

TXW818 QFN68 is documented with 17 terminals per side, 0.35 mm pitch and an
exposed ground pad. The board photos appear consistent in terminal count,
but an earlier visual assessment described the package as QFP; measure body
size and verify terminal/package type before treating this pinout as final.

The U1 orientation in the overview photo with the LCD flex connector at the
right and speaker pads at the bottom has the pin-1 marker at bottom right.
If it is TXW818, viewed from the component side:

```text
             34 ........ 18
         35 +--------------+ 17
            |              |
         47 |              |
         48 |      U1      |
         49 |              |
         51 +-----------o--+ 1
             52 ........ 68
```

| Candidate physical pin | TXW818 name | Test |
| --- | --- | --- |
| 35 | VCC I/O | Check rail voltage, not battery voltage |
| 42 | VCC18 | Check only after pinout is corroborated |
| 47 | PA10 | Fifth terminal from bottom on left edge |
| 48 | PA9 | Fourth terminal from bottom on left edge |
| 49 | PA8 | Third terminal from bottom on left edge |
| 58 | DACOUT | Check route toward audio coupling network / amplifier |
| 63, 64 | XI, XO | Check continuity to Y1 oscillator network |

The crystal and DAC connections are useful independent corroboration points.
They have not yet been verified electrically. See [R4] for the full pinout;
a datasheet pin number is not itself a confirmed board net.

See [debug notes](debug.md) for candidate pads and test procedure.

[R2]: references.md#r2
[R3]: references.md#r3
[R4]: references.md#r4
