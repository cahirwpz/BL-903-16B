# SPI NOR and storage layout

## U7 identification and read procedure

| Parameter | Observation |
| --- | --- |
| JEDEC RDID | `C2 20 19` |
| Manufacturer | Macronix (`C2`) |
| Density | 256 Mbit = 32 MiB = 33,554,432 bytes |
| Package | SOP16 / SOIC16 |
| Voltage | Approximately 2.98 V recorded during investigation (measurement conditions not fully recorded) |
| Candidate family | MX25L256xx / compatible Macronix parts |
| Exact device | Unknown; several parts share the same JEDEC ID |
| Confirmed supply pins | Pin 2 VCC, pin 10 GND |
| Other checks | Pin 11 did not appear tied to VCC; pin 6 did not appear tied to GND |

The MX25L25635F 16-pin datasheet is a useful candidate reference [R5]:
`2=VCC, 7=CS#, 8=SO/IO1, 9=WP#/IO2, 10=GND, 15=SI/IO0, 16=SCLK`.
Other pins, especially HOLD#/RESET#/IO3, may differ by device revision; do
not use a candidate part profile for writing without confirming the
applicable pinout, status-register behaviour, erase geometry and addressing.

The specimen was read with a TL866II+ and an SOIC16 clip / DIP adapter using
minipro 0.7.4. Initially autodetect returned all ones and a subsequent attempt
triggered overcurrent even with batteries removed and the power switch OFF.
After physically isolating U7 VCC by cutting its supply trace, autodetect
returned the correct ID and a complete 32 MiB read was obtained.

The existing cut can be bridged with a removable jumper for normal operation.
Never disconnect GND alone as an isolation method. Remove batteries before
using an external programmer, and do not connect two active supplies.
VCC isolation does not guarantee isolation of every signal; verify bus
contention/backfeeding and restore the correct supply for normal operation.

Recorded nondestructive autodetection command (minipro 0.7.4):

```sh
minipro -a 16
```

With a confirmed chip profile and compatible adapter, read two independent
backups and compare them locally with `cmp` and `sha256sum`. The programmer
must support addressing above 16 MiB (four-byte addressing or the
part-specific alternative). The exact write profile and 32 MiB sector-write
support are not yet validated. Avoid `Chip Erase` and do not disable hardware
overcurrent protection. The original memory remains the recovery path.

## Physical flash map

All addresses are **byte offsets into the raw SPI NOR**, not CPU addresses.
Ranges are half-open: [start, end).

| Start | End | Size | Description |
| --- | --- | --- | --- |
| `0x0000000` | `0x0065000` | 404 KiB | Non-FAT region; probable startup firmware/configuration, partly patterned/encoded |
| `0x0065000` | `0x0066000` | 4 KiB | FAT16 reserved/boot sector |
| `0x0066000` | `0x006A000` | 16 KiB | Single FAT (four logical sectors) |
| `0x006A000` | `0x006E000` | 16 KiB | Fixed root directory (512 entries) |
| `0x006E000` | `0x1FF4000` | remainder of volume | Cluster data area |
| `0x1FF4000` | `0x2000000` | 48 KiB | Unidentified trailing bytes, not entirely erased |

The boot region has not been decoded. Its purpose and any encryption or
authentication mechanism remain unconfirmed. Do not overwrite it or assume
the tail is unused.

### FAT16 volume

| BPB field | Value |
| --- | ---: |
| Volume offset | `0x65000` (413,696) |
| Bytes per logical sector | 4096 |
| Sectors per cluster | 1 |
| Reserved sectors | 1 |
| FAT copies | 1 |
| Sectors per FAT | 4 |
| Root directory entries | 512 |
| Total logical sectors | 8079 |
| Volume byte length | 33,091,584 (`0x1F8F000`) |
| Free clusters | 10 (40 KiB) in the examined image |

This is a FAT16 volume starting at a fixed offset, not a conventional
512-byte-sector SD card. The examined image has 377 files, 101 of which
are compressed applications (one menu plus 100 games). Its two 16 MiB
halves differ; all 101 DFXZ wrappers passed decompression and CRC validation.
FAT chain checks found no cross-links, file-chain length mismatches or
orphan allocations. These checks are not a substitute for a second read.

A read-only Linux mount can be attempted against a private backup:

```sh
sudo mkdir -p /mnt/bl903
sudo mount -o ro,loop,offset=$((0x65000)),sizelimit=$((0x1f8f000)) \
    /path/to/your-own-backup.bin /mnt/bl903
# when done:
sudo umount /mnt/bl903
```

For tools requiring a volume file, copy just the FAT range into a file
outside this repository (still contains original proprietary files):

```sh
dd if=/path/to/your-own-backup.bin of=/path/outside/repo/volume.img \
   bs=4096 skip=101 count=8079 status=progress
```

Neither command has been tested with a kernel mount in this workspace;
the geometry and byte ranges were checked directly. The diagnostic script
requires no mounts/root privileges.

### Directory and file types

```text
LOGO/
YogaGameData/
    MAINMENU/
    GAMECODE/
    GAME1/RESOURCE/
    ...
    GAME6/RESOURCE/
```

The six groups contain 27, 8, 11, 9, 8 and 37 games respectively.
Menu and game executables use DFXZ wrappers. Resource banks (.bin) and
preview files (.xmp) are distinct from native executable files; not every
.bin is a program. Catalogs include multiple languages. The boot logo
file is a 320 × 240 RGB565 BMP. No stock resources are included here.

## Native application format

```text
Offset 0    uint16 little-endian CRC-16/KERMIT over decompressed image
Offset 2    XZ stream (LZMA2)
```

CRC-16/KERMIT parameters: polynomial 0x1021 (reflected 0x8408),
initial value zero, reflected input/output, xorout zero. The known-vector
CRC of ASCII "123456789" is 0x2189.

All 101 stock DFXZ files checked successfully. The common first little-endian
word of the decompressed applications is `0x38000A68`, consistent with a
startup pointer for an application linked at CPU address `0x38000000`.
Raw decompressed sizes ranged from 174,744 to 229,420 bytes. No application
payload is distributed. The reference Q47 SDK uses XZ CRC64 and a 32 KiB
LZMA2 dictionary [R2]; those specific encoder settings are a reasonable
starting point rather than a fully established loader constraint here.
The observed wrapper provides integrity checking; additional loader checks
or authentication have not been ruled out.

### CPU memory map (reference, not tested on this unit)

| CPU address | Role | Confidence |
| --- | --- | --- |
| `0x38000000` | PSRAM executable load base | Strong: observed startup pointers + Q47 ABI |
| `0x20000000..0x20043FFF` | 272 KiB SRAM | Q47/reference device |
| `0x20043800..0x20043BFF` | APFD inherited loader record | Matching literal address/tag in examined app, exact semantics unverified |

CPU memory addresses above are distinct from physical flash offsets. See
[development](development.md) for the application port strategy.

[R2]: references.md#r2
[R5]: references.md#r5
