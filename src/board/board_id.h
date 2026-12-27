#ifndef BL903_BOARD_ID_H
#define BL903_BOARD_ID_H

#include <stdint.h>

#include "board.h"

#define BL903_APFD_MAGIC_ADDR 0x20043800u
#define BL903_APFD_ID_ADDR 0x20043804u
#define BL903_APFD_MUTE_PIN_ADDR 0x2004397cu
#define BL903_APFD_MUTE_LEVEL_ADDR 0x20043980u
#define BL903_APFD_MAGIC 0x44465041u /* "APFD" */

#define BL903_GPIOA_ODAT_ADDR 0x40020a24u
#define BL903_MUTE_PIN 12u /* PA12 */

/* Stock apps send these IDs to separate display and input setup code. Every
 * other ID takes the default path, which HOCO's Q47 drivers follow.
 * See docs/board-id.md. */
static inline int bl903_id_is_default_path(uint32_t id) {
    switch (id) {
    case 0xac56u:
    case 0xad98u:
    case 0xbc34u:
    case 0xca13u:
    case 0xca14u:
        return 0;
    default:
        return 1;
    }
}

/* Present default-path IDs to the SDK as the one ID it accepts. */
static inline uint32_t bl903_sdk_id_word(uint32_t word) {
    if (!bl903_id_is_default_path(word & 0xffffu)) return word;
    return (word & 0xffff0000u) | BL903_ID_Q47;
}

/* HOCO mutes the speaker by driving PA12 high, and writes GPIOA's output
 * register for nothing else. Flip that bit on boards that mute when low; the
 * menu leaves the board's pin and level in the APFD record. */
static inline uint32_t bl903_mute_output(uint32_t value, uint32_t mute_pin, uint32_t mute_level) {
    int active_low = mute_pin == BL903_MUTE_PIN && !(mute_level & 0xffu);
    return active_low ? value ^ (1u << BL903_MUTE_PIN) : value;
}

/* Bits of a GPIOA register that set up the JTAG pins, PA9 and PA10. The SDK
 * writes these registers to make both pins button inputs. */
static inline uint32_t bl903_jtag_pin_bits(uint32_t address) {
    switch (address) {
    case 0x40020a00u: return 0x003c0000u; /* mode, 2 bits per pin */
    case 0x40020a14u:                     /* pull-up, 4 bits, PA8..PA15 */
    case 0x40020a1cu: return 0x00000ff0u; /* pull-down, same layout */
    case 0x40020a50u: return 0x00000600u; /* analog, 1 bit per pin */
    default: return 0;
    }
}

#endif /* BL903_BOARD_ID_H */
