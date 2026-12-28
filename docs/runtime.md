# Executable runtime

Startup contract and build workflow for `.dfxz` apps. Findings come from
disassembling local `.dfxz` binaries. None are live hardware tests.

See [APFD](apfd.md) for what the loader hands to an app, and
[system](system.md#register-bases) for register addresses.

## Flat binary startup (`0x38000000`)

All 101 stock `.dfxz` files unwrap to flat CK803 binaries linked at
`0x38000000` (observed). Every file shares the same leading vectors: `vec[0] =
0x38000a68` (reset) and `vec[1..15] = 0x380009b8` (default trap).

At `0x38000a68`, startup clears IRQs (`psrclr ee, ie`), sets `cr<0,0>` to
`0x80000200` and clears bit 3 of `cr<31,0>`. It sets stack `r14` in SRAM
(`0x20002680`), copies `.data` to `0x20001000` and zeroes `.bss`. It then
calls init and `main`.

## Toolchain workflow

```sh
source ./activate
python3 tools/dfxz.py unwrap app.dfxz /tmp/app.bin
csky-elfabiv2-objdump -D -b binary -m csky --adjust-vma=0x38000000 /tmp/app.bin
```

Build apps with `csky-elfabiv2-gcc -mcpu=ck803 -Os` and flatten with
`csky-elfabiv2-objcopy -O binary`. Wrap via `tools/dfxz.py wrap` and repack
with `tools/flash.py pack`, keeping `boot.bin` and `tail.bin` intact.
