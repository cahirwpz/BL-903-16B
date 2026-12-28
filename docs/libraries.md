# Libraries inside stock apps

Which kernel and C library the stock games use, and what we can reuse. We
examined all 101 unpacked `.dfxz` apps on 2026-12-28. Nothing here ran on
hardware.

Each app is one flat binary with its own copy of every layer. No system
software stays loaded beneath it.

## Layers

**Table 1.** Software in stock apps (local `.dfxz`, 2026-12-28)

| Layer | What it is | Seen in | Confidence |
| --- | --- | --- | --- |
| Vendor SDK | Taixin `hgSDK` 2.5.2.7, revision 27685 | 101/101 | Observed (version text) |
| Kernel | AliOS Rhino behind C-SKY's CSI wrapper | 101/101 | Strong inference (names) |
| C library | C-SKY Minilibc | 101/101 | Observed (code match) |
| `double` maths | Software routines from `libgcc` | 101/101 | Observed (code match) |
| `float` maths | Software routines from `libgcc` | 3/101 | Observed (code match) |
| Files | FatFs | 101/101 | Strong inference (names) |
| Memory | Taixin `mmpool` | 101/101 | Strong inference (names) |

The [boot loader](boot.md) matches the same C library and shares several kernel
names. Its SDK revision is newer.

## Evidence

**C library:** We compared compiled functions with our toolchain's `libc.a` and
`libgcc.a`. Bytes that the linker fills in were ignored. The toolchain is
"V3.10.33 Minilibc" with GCC 6.3.0 ([R10]).

`strcmp`, `strcpy`, `strlen`, `fputs` and parts of `printf` match in every app.

**Not newlib:** The `assert` and error texts look like newlib's. Minilibc holds
the same texts, so they prove nothing.

**Kernel:** Names such as `idle_task`, `timer_queue`, `res_sem` and `UserMutex`
match the Rhino source in [R13] (`05bd1742`). We have not compared its compiled
code.

## What this means for our apps

- Our toolchain already includes Minilibc. Our apps do not link it, because they
  build with `-nostdlib`.
- Linking it could add `printf`, `sscanf` and string functions. It would need
  hooks for output and memory (untested).
- Leave `libgcc` and `libcc-rt` out, so that [floating point](cpu.md#coding-rules-and-bring-up-checks)
  still fails at link time.
- We need no kernel. Our SDL2 shim has one thread and polls the hardware.

[R10]: references.md#r10
[R13]: references.md#r13
