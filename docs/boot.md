# Boot loader

The first 404 KiB of flash hold the loader that starts the menu. Taixin's
`fwinfo.h` [R22] names the header fields. All four header blocks pass their
CRC-16/MODBUS check (observed, own dump, 2026-12-27).

## Regions

**Table 1.** Loader regions at raw flash offsets (own dump, 2026-12-27)

| Start | End | Contents | Status |
| --- | --- | --- | --- |
| `0x00000` | `0x000B1` | Boot header and three function blocks | Observed |
| `0x00200` | `0x00207` | Seven bytes, then zeros | Unknown |
| `0x00C00` | `0x4E210` | Loader code, 316,944 bytes, scrambled | Observed |
| `0x4E210` | `0x64BFF` | 92,655 bytes with uniform byte counts | Unknown |

The second blob lies outside the length the header gives. It may be
compressed or encrypted data.

## Header fields

**Table 2.** Decoded header values (own dump; names from [R22])

| Field | Value | Meaning |
| --- | --- | --- |
| Flag, version | `0x5A69`, 0 | Taixin SPI boot header |
| Load and run address | `0x18000000` | Flash window in a TXW818 linker script [R23] |
| Code offset, length | `0xC00`, `0x4D610` | Matches Table 1 |
| Read command | `0xEB`, 6 dummy cycles | Quad I/O read |
| Read delay | `0x55AA` | Same default as [R23] |
| SPI clock | 16 | MHz, going by the field name |
| Mode | `0x0D28` | PLL on from 40 MHz, no boot log |
| AES, code CRC | Both on | Code CRC-16 is `0xAE10` |
| SDK version, revision | 2.5.2.7, 27866 | Games say revision 27685 |
| Build date | 2026-04-23 | Function block 2 |
| Chip ID | `0x8410` | Same as the TXW818 in [R23] |
| Customer ID | 0 | Function block 3 |

Function block 4 is not in [R22]. It repeats the SDK version and revision.

## Checks and limits

The CRC-16 over the stored code does not match `0xAE10`. In [R23], which has
AES off, it does match (observed). Our CRC most likely covers the unscrambled
code.

The header enables no quad-enable command sequence. The flash chip may
therefore need its quad-enable bit set already (candidate). Check this before
booting from a spare chip.

Keep `0x00000..0x65000` intact. `tools/flash.py pack` copies it unchanged.

[R22]: references.md#r22
[R23]: references.md#r23
