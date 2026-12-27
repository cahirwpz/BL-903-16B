/* Host unit tests for src/board/panel.c using a synthetic panel. */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t panel_id;
static uint32_t panel_status;
static int panel_silent;
static uint32_t ifcon, length, baud, gpio;
static uint8_t reply[5];
static unsigned reply_index;
static uint8_t log_bytes[32]; /* commands and parameters since the last reset */
static unsigned log_count;
static int resets;
static uint32_t slept_ms;

#define ASLEEP 0x00610000u /* power-on status from the GC9307 datasheet */
#define AWAKE (ASLEEP | 1u << 17 | 1u << 10)

static uint32_t mock_read(uint32_t address) {
    switch (address) {
    case 0x40007004u: return ifcon;
    case 0x40007008u: return baud;
    case 0x4000700cu: assert(reply_index < sizeof(reply)); return reply[reply_index++];
    case 0x40007014u: return length;
    case 0x40007018u: return panel_silent ? 0 : 1u << 18;
    case 0x40020c24u: return gpio;
    default: assert(!"unexpected read"); return 0;
    }
}

static void mock_command(uint32_t value) {
    assert(!(ifcon & (1u << 17))); /* selected */
    if (ifcon & (1u << 19)) {
        assert(log_count < sizeof(log_bytes));
        log_bytes[log_count++] = (uint8_t)value;
        return;
    }
    assert(baud & 1u);
    reply_index = 0;
    memset(reply, 0xee, sizeof(reply)); /* dummy byte must be ignored */
    if (value == 0x04u) {
        assert(length == 3u);
        reply[1] = (uint8_t)(panel_id >> 16);
        reply[2] = (uint8_t)(panel_id >> 8);
        reply[3] = (uint8_t)panel_id;
    } else {
        assert(value == 0x09u && length == 4u);
        for (unsigned i = 0; i < 4; ++i) reply[i + 1] = (uint8_t)(panel_status >> (24 - 8 * i));
    }
}

static void mock_write(uint32_t address, uint32_t value) {
    switch (address) {
    case 0x40007004u: ifcon = value; break;
    case 0x40007008u: baud = value; break;
    case 0x4000700cu: mock_command(value); break;
    case 0x40007014u: length = value; break;
    case 0x40020c24u:
        if ((gpio & ~value) & (1u << 11)) { ++resets; log_count = 0; }
        gpio = value;
        break;
    case 0x40020000u: break;
    default: assert(!"unexpected write");
    }
}

#define BOARD_READ(a) mock_read(a)
#define BOARD_WRITE(a, v) mock_write((a), (v))
#define BOARD_SYNC() ((void)0)
#include "panel.c"

void hoco_sleep_ms(uint32_t ms) { slept_ms += ms; }

static void run(uint32_t id, uint32_t status, uint16_t board) {
    panel_id = id;
    panel_status = status;
    ifcon = 0x000f8190u;
    length = 76799u;
    baud = 24u;
    gpio = 1u << 11 | 1u << 3;
    log_count = 0;
    resets = 0;
    slept_ms = 0;
    bl903_panel_ensure_awake(board);
    /* The display bus and other pins must be left as they were. */
    assert(length == 76799u && baud == 24u && (ifcon & (1u << 17)));
    assert(gpio == (1u << 11 | 1u << 3));
}

static void test_left_alone(void) {
    run(0x009307u, AWAKE, 0);
    assert(resets == 0 && log_count == 0);
    run(0x123456u, ASLEEP, 0); /* unknown panel */
    assert(resets == 0 && log_count == 0);
    panel_silent = 1;
    run(0x009306u, ASLEEP, 0); /* no reply: must not hang */
    panel_silent = 0;
    assert(resets == 0 && log_count == 0);
}

static void test_wake(void) {
    static const uint8_t expected[] = {
        0x36, 0xa0, 0x3a, 0x55, 0x21, 0x2a, 0, 0, 1, 0x3f,
        0x2b, 0, 0, 0, 0xef, 0x11, 0x29
    };
    run(0x858552u, ASLEEP, 0);
    assert(resets == 1);
    assert(log_count == sizeof(expected) && memcmp(log_bytes, expected, sizeof(expected)) == 0);
    run(0x009306u, ASLEEP | 1u << 17, 0); /* sleep out, but display off */
    assert(resets == 1 && log_bytes[1] == 0x28u && log_bytes[4] == 0x2au);
    run(0x009306u, ASLEEP | 1u << 10, 0); /* display on, but asleep */
    assert(resets == 1);
}

static void test_board_variants(void) {
    static const struct { uint32_t id; uint16_t board; uint8_t mode, invert; } cases[] = {
        { 0x009206u, 0xad78u, 0x28u, 0 }, { 0x009306u, 0xad97u, 0xe8u, 0 },
        { 0x009306u, 0xac57u, 0xe8u, 0 }, { 0x009309u, 0xad84u, 0x28u, 0 },
        { 0x009307u, 0xad64u, 0x28u, 0 }, { 0x009307u, 0xad97u, 0xe8u, 0 },
        { 0x009307u, 0xad9bu, 0xe8u, 0 }, { 0x009307u, 0xad9cu, 0xe8u, 0 },
        { 0x009309u, 0xad8au, 0x28u, 1 }, { 0x303001u, 0xad9bu, 0xe8u, 0 },
        { 0x303030u, 0xad9au, 0x60u, 0 }, { 0x3e81f5u, 0xad9au, 0xa0u, 1 },
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        run(cases[i].id, ASLEEP, cases[i].board);
        assert(log_bytes[1] == cases[i].mode);
        assert((log_bytes[4] == 0x21u) == cases[i].invert);
    }
}

int main(void) {
    test_left_alone();
    test_wake();
    test_board_variants();
    puts("panel_tests: all passed");
    return 0;
}
