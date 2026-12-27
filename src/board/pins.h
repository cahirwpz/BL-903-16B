/* Port A pins that need different treatment from the HOCO SDK's. */
#ifndef BL903_PINS_H
#define BL903_PINS_H

#include <stdint.h>

#define BL903_GPIOA_ODAT_ADDR 0x40020a24u
#define BL903_MUTE_PIN 12u /* PA12 */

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

#endif /* BL903_PINS_H */
