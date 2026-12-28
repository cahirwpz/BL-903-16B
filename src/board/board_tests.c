/* Host unit tests for src/board/ using a synthetic register map. */

#include <assert.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX_WRITES 32u

#define APFD_WORDS 256u

static uint32_t apfd[APFD_WORDS];
static struct { uint32_t address, value; } writes[MAX_WRITES];
static unsigned write_count;
static unsigned writes_at_hoco_init;
static int hoco_init_calls;
static int hoco_init_rc;
static int panel_calls;
static uint16_t panel_board;
static jmp_buf reset_jump;

static uint32_t mock_read(uint32_t address) {
    uint32_t index = (address - 0x20043800u) / 4u;
    return index < APFD_WORDS ? apfd[index] : 0;
}

static void mock_write(uint32_t address, uint32_t value) {
    uint32_t index = (address - 0x20043800u) / 4u;
    if (index < APFD_WORDS) apfd[index] = value;
    assert(write_count < MAX_WRITES);
    writes[write_count].address = address;
    writes[write_count++].value = value;
}

#define BOARD_READ(a) mock_read(a)
#define BOARD_WRITE(a, v) mock_write((a), (v))
#define BOARD_SYNC() ((void)0)
#include "board.c"
#include "pins.h"

int hoco_init(void) {
    ++hoco_init_calls;
    writes_at_hoco_init = write_count;
    return hoco_init_rc;
}

void bl903_panel_ensure_awake(uint16_t board_id) {
    assert(hoco_init_calls == 1);
    ++panel_calls;
    panel_board = board_id;
}

void hoco_reset(void) { longjmp(reset_jump, 1); }

static void reset(uint32_t id) {
    memset(apfd, 0, sizeof(apfd));
    apfd[0] = 0x44465041u;
    apfd[1] = 0x12340000u | id; /* upper half belongs to other fields */
    apfd[0x154 / 4] = 40u << 8;
    panel_calls = 0;
    memset(writes, 0, sizeof(writes));
    write_count = 0;
    writes_at_hoco_init = 0;
    hoco_init_calls = 0;
    hoco_init_rc = 0;
}

/* Last value written to address, or -1 if it was never written. */
static int64_t last_write(uint32_t address) {
    for (unsigned i = write_count; i-- > 0;) {
        if (writes[i].address == address) return writes[i].value;
    }
    return -1;
}

static void test_id_aliasing(void) {
    static const uint32_t other[] = { 0xac56u, 0xad98u, 0xbc34u, 0xca13u, 0xca14u };
    for (unsigned i = 0; i < sizeof(other) / sizeof(other[0]); ++i) {
        assert(!bl903_id_is_default_path(other[i]));
        assert(bl903_sdk_id_word(0x12340000u | other[i]) == (0x12340000u | other[i]));
    }
    assert(bl903_sdk_id_word(0x1234ad78u) == 0x1234ad9au);
    assert(bl903_sdk_id_word(0x1234ad91u) == 0x1234ad9au);
    assert(bl903_sdk_id_word(0x1234ad9au) == 0x1234ad9au);
}

static void test_default_board(uint16_t id) {
    reset(id);
    assert(bl903_board_init() == 0);
    assert(hoco_init_calls == 1);
    assert(panel_calls == 1 && panel_board == id);
    assert(writes[0].address == 0x40015004u && writes[0].value == 0xaaaau);
    assert(last_write(0xe000f008u) == 0x3800002d);
    assert(last_write(0xe000f000u) == 0x15);
    assert(last_write(0x40020000u) == (int64_t)(uint32_t)~0x3fac87e4u);
    assert(write_count == writes_at_hoco_init); /* backlight left to the SDK */
    assert(bl903_board_id() == id);
    assert(!(bl903_board_button_mask() & HOCO_ON_VOL));
    assert(bl903_board_button_mask() & HOCO_START);
}

static void test_q47(void) {
    reset(BL903_ID_Q47);
    assert(bl903_board_init() == 0);
    assert(write_count == 1); /* watchdog only: startup.S set up the cache */
    assert(bl903_board_button_mask() & HOCO_ON_VOL);
}

static void test_inverted_backlight(void) {
    reset(0xad94u);
    assert(bl903_board_init() == 0);
    assert(last_write(0x4001521cu) == 4000 && last_write(0x40015224u) == 4000);
    reset(0xad94u);
    apfd[0x154 / 4] = 255u << 8;
    assert(bl903_board_init() == 0);
    assert(last_write(0x4001521cu) == 10000);
}

static void test_failures(void) {
    reset(0xad98u);
    assert(bl903_board_init() == BL903_ERR_BOARD);
    assert(hoco_init_calls == 0 && write_count == 1);
    reset(0xad78u);
    apfd[0] = 0;
    assert(bl903_board_init() == BL903_ERR_NO_RECORD);
    assert(hoco_init_calls == 0 && write_count == 1);
    reset(0xad94u);
    hoco_init_rc = -3;
    assert(bl903_board_init() == -3);
    assert(last_write(0x4001521cu) == -1 && panel_calls == 0);
}

static void test_mute_level(void) {
    const uint32_t pa12 = 1u << 12, other = 1u << 3;
    assert(bl903_mute_output(pa12 | other, 12, 1) == (pa12 | other));
    assert(bl903_mute_output(pa12 | other, 12, 0) == other);
    assert(bl903_mute_output(other, 12, 0) == (pa12 | other));
    assert(bl903_mute_output(other, 12, 0xffffff00u) == (pa12 | other));
    assert(bl903_mute_output(pa12, 0xffffffffu, 0) == pa12); /* no mute pin */
}

static void test_jtag_pins(void) {
    assert(bl903_jtag_pin_bits(0x40020a00u) == (3u << 18 | 3u << 20));
    assert(bl903_jtag_pin_bits(0x40020a14u) == (15u << 4 | 15u << 8));
    assert(bl903_jtag_pin_bits(0x40020a1cu) == (15u << 4 | 15u << 8));
    assert(bl903_jtag_pin_bits(0x40020a50u) == (1u << 9 | 1u << 10));
    assert(bl903_jtag_pin_bits(0x40020c00u) == 0); /* another port */

    const unsigned jtag = HOCO_SELECT | HOCO_X;
    reset(0xad78u);
#ifdef BL903_KEEP_JTAG
    assert(!(bl903_board_button_mask() & jtag));
#else
    assert((bl903_board_button_mask() & jtag) == jtag);
#endif
}

static void exit_to_menu(void) {
    if (!setjmp(reset_jump)) bl903_exit_to_menu();
}

static void test_exit(void) {
    reset(0xad78u);
    for (unsigned i = 2; i < APFD_WORDS; ++i) apfd[i] = 0x01020304u * (i % 50u);
    uint32_t before[APFD_WORDS];
    memcpy(before, apfd, sizeof(apfd));
    exit_to_menu();

    uint8_t sum = 0;
    for (unsigned i = 0; i < 1024; ++i) sum = (uint8_t)(sum + (apfd[i / 4] >> 8 * (i % 4)));
    assert(sum == 0);
    for (unsigned i = 0; i < 1023; ++i) {
        uint8_t was = (uint8_t)(before[i / 4] >> 8 * (i % 4));
        uint8_t now = (uint8_t)(apfd[i / 4] >> 8 * (i % 4));
        int cleared = (i >= 7 && i <= 10) || i == 0x168;
        assert(now == (cleared ? 0 : was));
    }

    reset(0xad78u);
    apfd[0] = 0; /* no record: restart without inventing one */
    exit_to_menu();
    assert(write_count == 0);
}

int main(void) {
    test_id_aliasing();
    test_default_board(0xad91u); /* set by our loader */
    test_default_board(0xad78u);
    test_q47();
    test_inverted_backlight();
    test_failures();
    test_mute_level();
    test_jtag_pins();
    test_exit();
    puts("board_tests: all passed");
    return 0;
}
