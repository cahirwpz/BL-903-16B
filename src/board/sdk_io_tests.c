/* Host unit tests for src/board/sdk_io.h.
 *
 * Runs the real SDK sources through our hooks against synthetic registers. If
 * an SDK update renames a register macro, its hook would silently stop
 * applying. These tests then crash or fail instead.
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX_REGISTERS 128u

#define TIMER_COUNTER 0x4001510cu
#define GPIOA 0x40020a00u

static struct { uint32_t address, value; } registers[MAX_REGISTERS];
static unsigned register_count;
static unsigned watchdog_feeds;

static uint32_t *mock_register(uint32_t address) {
    for (unsigned i = 0; i < register_count; ++i) {
        if (registers[i].address == address) return &registers[i].value;
    }
    assert(register_count < MAX_REGISTERS);
    registers[register_count].address = address;
    registers[register_count].value = 0;
    return &registers[register_count++].value;
}

static uint32_t mock_read(uint32_t address) {
    uint32_t *value = mock_register(address);
    return address == TIMER_COUNTER ? (*value)++ : *value;
}

static void mock_write(uint32_t address, uint32_t value) {
    *mock_register(address) = value;
}

#define BOARD_READ(a) mock_read((uint32_t)(a))
#define BOARD_WRITE(a, v) mock_write((uint32_t)(a), (v))
#define BOARD_SYNC() ((void)0)
#include "sdk_io.h"

/* The build includes sdk_io.h before each SDK file; so does this one. The
 * SDK files each define a static bits(). */
#include "q47_display_setup.h"
#include "q47_time.c"
#define bits button_bits
#include "q47_buttons.c"
#undef bits
#define bits audio_bits
#include "q47_audio.c"

void bl903_watchdog_feed(void) {
    ++watchdog_feeds;
}

void input_poll(void) {}

static void reset(uint32_t id) {
    register_count = 0;
    watchdog_feeds = 0;
    *mock_register(BL903_APFD_ID_ADDR) = id;
    *mock_register(0x20043954u) = 1u << 16; /* APFD+0x156: PA12 is the mute pin */
    ready = 0; /* q47_audio.c */
}

static void test_board_ids(void) {
    reset(0xad97u);
    assert(q47_display_setup() == 0);
    assert(q47_time_init() == 0);
    assert(buttons_init() == 0);
    assert(q47_audio_init() == 0);

    reset(0xad98u); /* needs other wiring */
    assert(q47_display_setup() != 0);
    assert(q47_time_init() != 0);
    assert(buttons_init() != 0);
    assert(q47_audio_init() != 0);
}

static void test_timer_feeds_watchdog(void) {
    reset(0xad97u);
    (void)q47_millis();
    assert(watchdog_feeds == 1);
}

static void test_mute_level(void) {
    const uint32_t pa12 = 1u << 12;
    reset(0xad97u);
    *mock_register(BL903_APFD_MUTE_PIN_ADDR) = 12;
    *mock_register(BL903_APFD_MUTE_LEVEL_ADDR) = 1;
    speaker_mute(1);
    assert(*mock_register(BL903_GPIOA_ODAT_ADDR) & pa12);

    *mock_register(BL903_APFD_MUTE_LEVEL_ADDR) = 0;
    speaker_mute(1);
    assert(!(*mock_register(BL903_GPIOA_ODAT_ADDR) & pa12));
    speaker_mute(0);
    assert(*mock_register(BL903_GPIOA_ODAT_ADDR) & pa12);
}

static void test_jtag_pins(void) {
    static const uint32_t offsets[] = { 0x00u, 0x14u, 0x1cu, 0x50u };
    reset(0xad97u);
    for (unsigned i = 0; i < 4; ++i) *mock_register(GPIOA + offsets[i]) = 0xffffffffu;
    assert(buttons_init() == 0);
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t value = *mock_register(GPIOA + offsets[i]);
        uint32_t jtag = bl903_jtag_pin_bits(GPIOA + offsets[i]);
#ifdef BL903_KEEP_JTAG
        assert((value & jtag) == jtag);
#else
        assert((value & jtag) != jtag);
#endif
        assert((value | jtag) != 0xffffffffu); /* other pins are set up */
    }
}

int main(void) {
    test_board_ids();
    test_timer_feeds_watchdog();
    test_mute_level();
    test_jtag_pins();
    puts("sdk_io_tests: all passed");
    return 0;
}
