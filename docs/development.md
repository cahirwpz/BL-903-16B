# Original application development

Our reference SDK, how its console differs and where our own code lives. Open
work is in [todo](todo.md).

## Related project

[yohanes/hoco-public](https://github.com/yohanes/hoco-public) is an
independent SDK for the HOCO Q47 [R2]. It reports the same stock SDK ID,
CK803S ABI v2, PSRAM base and DFXZ format. It provides runtime, display,
input, timer, audio, FAT16, SDL2 simulation and a Game Boy sample.

We pin it (MIT) untouched under `third_party/hoco-public`. No vendor SDK or
proprietary library is used.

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
| Loader | Q47 menu/return (`0:/`) | NOR; [empty path](startup.md#return-to-menu) selects menu |

Do not run Q47's SD installer on this console. Storage, pins, menu discovery,
raw BIN rules and return-to-menu behaviour may differ.

## Free space

The FAT volume has very little free space (40 KiB). Testing new apps may need
freeing space in a private image; keep stock apps outside Git.

[R2]: references.md#r2
