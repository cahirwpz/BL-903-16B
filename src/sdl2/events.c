/* Buttons as SDL keyboard and quit events. */

#include "internal.h"

#include "board.h"
#include "hoco.h"
#include "SDL2/SDL.h"
#include "SDL2/sdl2_hoco_keymap.h"

#define EVENT_QUEUE_CAP 32u
#define HOCO_BUTTON_COUNT 11u

typedef struct {
    SDL_Keycode sym;
    SDL_Scancode scancode;
} ButtonBinding;

static ButtonBinding g_keymap[HOCO_BUTTON_COUNT];
static uint16_t g_quit_mask;
static uint16_t g_prev_buttons;
static Uint8 g_keystate[SDL_NUM_SCANCODES];
static SDL_Event g_events[EVENT_QUEUE_CAP];
static uint32_t g_ev_head;
static uint32_t g_ev_tail;

void sdl2_events_init(void) {
    sdl2_hoco_reset_keymap();
    zero_bytes(g_keystate, sizeof(g_keystate));
    g_prev_buttons = 0;
    g_ev_head = 0;
    g_ev_tail = 0;
}

static void push_event(const SDL_Event *ev) {
    uint32_t next = (g_ev_tail + 1u) % EVENT_QUEUE_CAP;
    if (next == g_ev_head) return;
    copy_bytes(&g_events[g_ev_tail], ev, sizeof(*ev));
    g_ev_tail = next;
}

void sdl2_hoco_reset_keymap(void) {
    static const ButtonBinding defaults[HOCO_BUTTON_COUNT] = {
        { SDLK_RETURN, SDL_SCANCODE_RETURN }, /* 0: HOCO_START  */
        { SDLK_ESCAPE, SDL_SCANCODE_ESCAPE }, /* 1: HOCO_SELECT */
        { SDLK_UP,     SDL_SCANCODE_UP     }, /* 2: HOCO_UP     */
        { SDLK_DOWN,   SDL_SCANCODE_DOWN   }, /* 3: HOCO_DOWN   */
        { SDLK_LEFT,   SDL_SCANCODE_LEFT   }, /* 4: HOCO_LEFT   */
        { SDLK_RIGHT,  SDL_SCANCODE_RIGHT  }, /* 5: HOCO_RIGHT  */
        { SDLK_z,      SDL_SCANCODE_Z      }, /* 6: HOCO_A      */
        { SDLK_x,      SDL_SCANCODE_X      }, /* 7: HOCO_B      */
        { SDLK_a,      SDL_SCANCODE_A      }, /* 8: HOCO_X      */
        { SDLK_s,      SDL_SCANCODE_S      }, /* 9: HOCO_Y      */
        { SDLK_UNKNOWN, SDL_SCANCODE_UNKNOWN }/* 10: HOCO_ON_VOL */
    };
    for (uint32_t i = 0; i < HOCO_BUTTON_COUNT; ++i) {
        g_keymap[i] = defaults[i];
    }
    g_quit_mask = HOCO_ON_VOL;
}

void sdl2_hoco_set_button_key(uint16_t hoco_button_bit,
                              SDL_Keycode sym,
                              SDL_Scancode scancode) {
    for (uint32_t i = 0; i < HOCO_BUTTON_COUNT; ++i) {
        if ((uint16_t)(1u << i) == hoco_button_bit) {
            g_keymap[i].sym = sym;
            g_keymap[i].scancode = scancode;
            return;
        }
    }
}

void sdl2_hoco_set_quit_mask(uint16_t hoco_button_mask) {
    g_quit_mask = hoco_button_mask;
}

static void pump_buttons(void) {
    uint16_t cur = (uint16_t)(hoco_buttons() & bl903_board_button_mask());
    uint16_t diff = (uint16_t)(cur ^ g_prev_buttons);
    if (!diff) return;
    Uint32 now = hoco_ticks_ms();
    for (uint32_t i = 0; i < HOCO_BUTTON_COUNT; ++i) {
        uint16_t bit = (uint16_t)(1u << i);
        if (!(diff & bit)) continue;
        int down = (cur & bit) != 0;
        if ((g_quit_mask & bit) && down) {
            SDL_Event q;
            zero_bytes(&q, sizeof(q));
            q.type = SDL_QUIT;
            push_event(&q);
        }
        if (g_keymap[i].sym != SDLK_UNKNOWN) {
            SDL_Scancode sc = g_keymap[i].scancode;
            if ((uint32_t)sc < SDL_NUM_SCANCODES) {
                g_keystate[sc] = (Uint8)(down ? 1 : 0);
            }
            SDL_Event ev;
            zero_bytes(&ev, sizeof(ev));
            ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
            ev.key.type = ev.type;
            ev.key.timestamp = now;
            ev.key.windowID = 1;
            ev.key.state = (Uint8)(down ? SDL_PRESSED : SDL_RELEASED);
            ev.key.repeat = 0;
            ev.key.keysym.scancode = sc;
            ev.key.keysym.sym = g_keymap[i].sym;
            ev.key.keysym.mod = KMOD_NONE;
            push_event(&ev);
        }
    }
    g_prev_buttons = cur;
}

int SDL_PollEvent(SDL_Event *event) {
    if (!sdl2_initialized) return 0;
    pump_buttons();
    if (g_ev_head == g_ev_tail) return 0;
    if (event) copy_bytes(event, &g_events[g_ev_head], sizeof(*event));
    g_ev_head = (g_ev_head + 1u) % EVENT_QUEUE_CAP;
    return 1;
}

const Uint8 *SDL_GetKeyboardState(int *numkeys) {
    if (sdl2_initialized) pump_buttons();
    if (numkeys) *numkeys = SDL_NUM_SCANCODES;
    return g_keystate;
}
