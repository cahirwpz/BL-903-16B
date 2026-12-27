/* Register hooks for third_party/hoco-public, force-included into its C files.
 *
 * The SDK lets a build replace its register macros. We use that to answer its
 * board ID checks, feed the watchdog and correct the speaker mute level, so
 * the submodule stays unmodified.
 */
#ifndef BL903_SDK_IO_H
#define BL903_SDK_IO_H

#include <stdint.h>

#include "apfd.h"
#include "board_id.h"
#include "board_io.h"
#include "pins.h"

static inline uint32_t bl903_sdk_read(uintptr_t address) {
    uint32_t value = BOARD_READ(address);
    return address == BL903_APFD_ID_ADDR ? bl903_sdk_id_word(value) : value;
}

static inline void bl903_sdk_write(uintptr_t address, uint32_t value) {
    BOARD_WRITE(address, value);
}

/* Every SDK wait loop polls the timer, so feeding here covers them all. */
static inline uint32_t bl903_sdk_time_read(uintptr_t address) {
    bl903_watchdog_feed();
    return bl903_sdk_read(address);
}

static inline void bl903_sdk_audio_write(uintptr_t address, uint32_t value) {
    if (address == BL903_GPIOA_ODAT_ADDR) {
        value = bl903_mute_output(value, bl903_sdk_read(BL903_APFD_MUTE_PIN_ADDR),
                                  bl903_sdk_read(BL903_APFD_MUTE_LEVEL_ADDR));
    }
    bl903_sdk_write(address, value);
}

/* A debug build keeps PA9 and PA10 as they were, so the probe stays attached. */
static inline void bl903_sdk_button_write(uintptr_t address, uint32_t value) {
#ifdef BL903_KEEP_JTAG
    uint32_t keep = bl903_jtag_pin_bits(address);
    if (keep) value = (value & ~keep) | (bl903_sdk_read(address) & keep);
#endif
    bl903_sdk_write(address, value);
}

#define Q47_IO_READ(a) bl903_sdk_read(a)
#define Q47_IO_WRITE(a, v) bl903_sdk_write((a), (v))
#define BUTTON_READ(a) bl903_sdk_read(a)
#define BUTTON_WRITE(a, v) bl903_sdk_button_write((a), (v))
#define TIME_READ(a) bl903_sdk_time_read(a)
#define TIME_WRITE(a, v) bl903_sdk_write((a), (v))
#define AUDIO_READ(a) bl903_sdk_read(a)
#define AUDIO_WRITE(a, v) bl903_sdk_audio_write((a), (v))
#define AUDIO_SYNC() BOARD_SYNC()

#endif /* BL903_SDK_IO_H */
