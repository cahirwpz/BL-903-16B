# Tools

Utilities in `tools/` inspect, unpack, pack and verify BL-903-16B images and
containers. Each tool's docstring states its contract and library quirks. Run
`source ./activate` first.

**Table 1.** Flash and container utilities

| Tool | Does |
| --- | --- |
| [bl903.py](bl903.py) | builds, tests and runs `src/apps/` targets (`bl903` on `PATH`) |
| [upload.py](upload.py) | `bl903 upload`: runs an app from RAM over [JTAG](../docs/probe.md#run-an-app-from-ram) |
| [ram-run.gdb](ram-run.gdb) | GDB steps for `upload.py` |
| [png2c.py](png2c.py) | converts `src/apps/*/assets/*.png` into C headers at build time |
| [flash.py](flash.py) | inspects, lists, unpacks and packs 32 MiB SPI NOR images |
| [boot.py](boot.py) | inspects, decodes and encodes TXW818 [boot loader](../docs/boot-encoding.md) code |
| [dfxz.py](dfxz.py) | verifies, unwraps and wraps CRC-16/KERMIT + XZ files |

Shared CRC-16 and XZ helpers live in [dfxz.py](dfxz.py); avoid copying them.
Committed tests (`*_tests.py`) use synthetic fixtures only.

## Local verification notes

Keep unpacked files in `/tmp` or gitignored `extracted/`. Validate a repacked
FAT16 volume (`0x65000..0x1FF4000`) with `dosfsck`:

```sh
dd if=/tmp/repacked.bin of=/tmp/fat16.img bs=4096 skip=101 count=8079 status=none
dosfsck -n -v /tmp/fat16.img
```

`csky-elfabiv2-gdb` is built without Python scripting (`--without-python`);
use `csky-elfabiv2-objdump` or GDB MI2 for scripted checks. See
[runtime](../docs/runtime.md) for disassembly and build commands.
