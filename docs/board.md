# Board and processor

Hardware notes for the BL-903-16B board and U1 SoC.

## Physical observations

**Table 1.** Visible board parts and status

| Ref | Description | Status |
| --- | --- | --- |
| U1 | Main SoC, unmarked, ~17 pins/side | Observed; package unmeasured |
| U7 | SOP16/SOIC16 NOR, unmarked | JEDEC read; see [flash](flash.md) |
| U4 | SOP8, marked `8002D` | Likely mono amp ([R11](references.md#r11)); maker unknown |
| U5 | Small IC near SW1 | Likely regulator; rails unconfirmed |
| Y1 | Crystal/oscillator beside U1 | Frequency unknown |
| CN1 | LCD flex header with pad rows | Observed; bus unconfirmed |
| SW1 | Power switch | Observed |
| RV | Volume wheel | Observed |
| T3 | Conductive track jumper | Observed; purpose unknown |
| BAT+/BAT- | Battery pads | Observed |
| SP+/SP- | Speaker pads | Observed |
| HOME/START/A/B | Button test pads | Observed; U1 pins unmapped |

Traces look mostly single-sided, though hidden routing may exist. Visual
traces are not electrically confirmed.

## U1 identification

App binaries use C-SKY ABI v2 encodings, including control-register transfers
at startup. The stock menu and 100 games share SDK ID `hgSDK-v2.5.2.7-27685`.
HOCO Q47 reports the same ID, wrapper, CK803S runtime and load base [R2].

These matches favour TXW81x / CK803 over ARM and Sunplus S+Core/SPG293
guesses. They do not prove the SKU or CPU revision. Q47's CK803S target is
not a CPU ID read here.

### Candidate device specs

**Table 2.** Datasheet specs for candidate TXW818 parts (not measured on board)

| Parameter | TXW818-C04L | TXW818-C08L |
| --- | --- | --- |
| Core | CK803 | CK803 |
| Max clock | 240 MHz | 240 MHz |
| SRAM | 272 KiB | 272 KiB |
| Package PSRAM | 4 MiB | 8 MiB |
| On-package flash | None | None |
| Package | QFN68, 7 × 7 mm | QFN68, 7 × 7 mm |

Datasheets list RGB/8080/6800 LCD, 2D DMA, scale, rotate, OSD, alpha, DAC and
timers [R3], [R4]. Availability here is untested. Do not read "32-bit"
branding as a pixel format or clock speed.

One 320 × 240 RGB565 frame is 153,600 bytes (150 KiB). Double buffering needs
300 KiB, exceeding SRAM, so it requires PSRAM or another scheme.

### Physical pinout comparison

TXW818 QFN68 has 17 pins per side, 0.35 mm pitch and an exposed ground pad.
Photos match the pin count, though an early look suggested QFP. Measure body
size and package type before treating this pinout as final.

With CN1 at right and speaker pads at bottom, pin 1 is bottom right. Assuming
TXW818, viewed from the top:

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

**Table 3.** Candidate TXW818 pins to check

| Pin | Name | Test |
| --- | --- | --- |
| 35 | VCC I/O | Measure rail, not battery voltage |
| 42 | VCC18 | Check after pinout is confirmed |
| 47 | PA10 | 5th pin from bottom, left edge |
| 48 | PA9 | 4th pin from bottom, left edge |
| 49 | PA8 | 3rd pin from bottom, left edge |
| 58 | DACOUT | Trace toward audio coupling/amp |
| 63, 64 | XI, XO | Check continuity to Y1 |

Crystal and DAC nets are strong checks, still untested. See [R4] for full
pinout; datasheet pins are not confirmed nets. See [debug notes](debug.md)
for pads and steps.

[R2]: references.md#r2
[R3]: references.md#r3
[R4]: references.md#r4
[R11]: references.md#r11
