# Boot loader encoding

With `aes_en` set, the loader at `0x00C00..0x4E210` uses a per-word
flash-bus cipher (observed, own dump, 2026-12-27). It is not 128-bit AES.
Each 32-bit word decodes on its own with `tools/boot.py`.

## Per-word transform

Let `P = (p0, p1, p2, p3)` be a little-endian plaintext word at word index
`w = (flash_offset - 0xC00) >> 2`. Encoding runs three steps:

```text
1. Byte and nibble layer:
     a0 = bitrev8(p0)
     a1 = bitrev8(p2)
     a2 = SBOX[((p3 & 0x0F) << 4) | (p1 >> 4)]
     a3 = SBOX[((p1 & 0x0F) << 4) | (p3 >> 4)]

2. Circulant AES MixColumns in GF(2^8) mod 0x11B:
     [b0]   [2 1 1 3] [a0]
     [b1] = [3 2 1 1] [a1]      inverse col 0: [14, 11, 13, 9]
     [b2]   [1 3 2 1] [a2]
     [b3]   [1 1 3 2] [a3]

3. Fixed key and word-index XOR (32-bit little-endian):
     addr_mask(w) = bitrev32(((w << 23) & 0xFFFFFFFF) ^ w)
     C = b_u32 ^ 0x519D30E2 ^ addr_mask(w)
```

**Table 1.** Cipher parameters (observed, own dump, 2026-12-27)

| Parameter | Value | Status |
| --- | --- | --- |
| Block size | 32 bits, independent per word | Observed |
| S-box | Standard FIPS-197 AES forward S-box | Observed |
| Diffusion | Circulant `MixColumns`, `GF(2^8)` mod `0x11B` | Observed |
| Fixed key | `0x519D30E2` (zero word gives `0x32383024`) | Observed |
| Address bits | Bits `0..16` of `w` verified | Observed |

Whether `0x519D30E2` is fixed in ROM or varies by chip or build is unknown.

## How it was found

1. **Address mask:** Repeated vectors (`0x00C04..0x00C7C`) and zero runs
   differed only by `bitrev32(((w << 23) & 0xFFFFFFFF) ^ w)`.
2. **Linear mix:** Consecutive IRQ vectors had raw XORs matching `[2, 3, 1, 1]`
   in `GF(2^8)` mod `0x11B`.
3. **Even bytes:** Inverting `MixColumns` and reversing bits gave plain `p0`
   and `p2`. Half of every string became legible.
4. **Nibble swap:** `strerror` strings showed swapping high nibbles of `p1`
   and `p3` gave one byte lookup.
5. **S-box:** Testing dihedral maps on those pairs matched the FIPS-197 AES
   S-box with zero input key.

## Verification and usage

- Re-encoding matches `dump.bin` (`0x00C00..0x4E210`) byte-for-byte.
- `csky-elfabiv2-objdump` decodes `Reset_Handler` (`0x18000A68`) and all 29
  code pages cleanly (97–100% valid ops; rest are literals).
- All 86 `strerror` strings and 43,245 GBK/UTF-16 entries decode cleanly
  across `0x20000` and `0x40000`.
- Decoded `0x00180..0x00187` matches raw flash `0x00200..0x00207` (end exclusive).

```sh
source ./activate
tools/boot.py inspect /path/to/dump.bin
tools/boot.py decode /path/to/dump.bin /tmp/loader.bin
tools/boot.py encode /tmp/loader.bin /tmp/loader-enc.bin
```

See [boot loader](boot.md) for header fields and open CRC questions.
