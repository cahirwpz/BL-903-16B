/* Bare-metal SDL2-subset shim over third_party/hoco-public (<hoco.h>).
 * Freestanding C99, zero malloc, zero floating-point math.
 */

#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "hoco.h"
#include "SDL2/SDL.h"
#include "SDL2/sdl2_hoco_keymap.h"

#define SCREEN_W ((int)HOCO_WIDTH)
#define SCREEN_H ((int)HOCO_HEIGHT)
#define MAX_TEXTURES 16u
#define TEX_POOL_BYTES (512u * 1024u)
#define EVENT_QUEUE_CAP 32u
#define HOCO_BUTTON_COUNT 11u
#define AUDIO_QUEUE_CAP 2048u /* samples; a power of two */

struct SDL_Window {
    int active;
    int w;
    int h;
};

struct SDL_Renderer {
    int active;
    int logical_w;
    int logical_h;
    int integer_scale;
    SDL_Rect viewport;
    Uint16 draw_color;
};

struct SDL_Texture {
    int active;
    Uint32 format;
    int access;
    int w;
    int h;
    uint32_t offset;
    uint32_t size;
    uint16_t *pixels;
};

typedef struct {
    SDL_Keycode sym;
    SDL_Scancode scancode;
} ButtonBinding;

static const char *g_error = "";
static int g_initialized;
static int g_cursor_visible = 1;

static SDL_Window g_window;
static SDL_Renderer g_renderer;
static SDL_PixelFormat g_surface_format;
static SDL_Surface g_surface;
static SDL_Texture g_textures[MAX_TEXTURES];

static uint8_t *g_tex_pool;
static uint32_t g_tex_pool_size;

#if defined(__CSKY__)
extern char _data_load[];
extern char _data_start[];
extern char _data_end[];
#define TXW818_PSRAM_END ((uintptr_t)0x38400000u)
#else
static uint8_t g_host_tex_pool[TEX_POOL_BYTES] __attribute__((aligned(16)));
#endif

static ButtonBinding g_keymap[HOCO_BUTTON_COUNT];
static uint16_t g_quit_mask;
static uint16_t g_prev_buttons;
static Uint8 g_keystate[SDL_NUM_SCANCODES];
static SDL_Event g_events[EVENT_QUEUE_CAP];
static uint32_t g_ev_head;
static uint32_t g_ev_tail;

static int g_audio_open;
static int g_audio_paused;
static SDL_AudioCallback g_audio_cb;
static void *g_audio_userdata;
static int16_t g_audio_queue[AUDIO_QUEUE_CAP];
static uint32_t g_audio_queue_in; /* free-running counters */
static uint32_t g_audio_queue_out;

static void set_error(const char *msg) {
    g_error = msg ? msg : "";
}

static Uint16 pack_rgb565(Uint8 r, Uint8 g, Uint8 b) {
    return (Uint16)(((Uint16)(r & 0xF8u) << 8) |
                    ((Uint16)(g & 0xFCu) << 3) |
                    ((Uint16)b >> 3));
}

static Uint16 unpack_rgb555_to_565(Uint16 p) {
    Uint16 r = (Uint16)((p & 0x7C00u) << 1);
    Uint16 g = (Uint16)(((p & 0x03E0u) << 1) | ((p & 0x0200u) >> 4));
    Uint16 b = (Uint16)(p & 0x001Fu);
    return (Uint16)(r | g | b);
}

static Uint16 unpack_xrgb8888_to_565(Uint32 p) {
    Uint8 r = (Uint8)((p >> 16) & 0xFFu);
    Uint8 g = (Uint8)((p >> 8) & 0xFFu);
    Uint8 b = (Uint8)(p & 0xFFu);
    return pack_rgb565(r, g, b);
}

static void zero_bytes(void *dst, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = 0;
}

static void copy_bytes(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) *d++ = *s++;
}

#if defined(__CSKY__)
/* GCC may emit calls to memcpy/memset for struct copies under -nostdlib. */
void *memcpy(void *dst, const void *src, size_t n) {
    copy_bytes(dst, src, n);
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = (uint8_t)c;
    return dst;
}
#endif

static void init_tex_pool(void) {
#if defined(__CSKY__)
    uintptr_t data_size = (uintptr_t)(_data_end - _data_start);
    uintptr_t start = ((uintptr_t)_data_load + data_size + 15u) & ~(uintptr_t)15u;
    if (start >= TXW818_PSRAM_END) {
        g_tex_pool = NULL;
        g_tex_pool_size = 0;
    } else {
        uintptr_t avail = (TXW818_PSRAM_END - start) & ~(uintptr_t)15u;
        g_tex_pool = (uint8_t *)start;
        g_tex_pool_size = avail < TEX_POOL_BYTES ? (uint32_t)avail : TEX_POOL_BYTES;
    }
#else
    g_tex_pool = g_host_tex_pool;
    g_tex_pool_size = TEX_POOL_BYTES;
#endif
}

static int pool_alloc(uint32_t bytes, uint32_t *out_offset) {
    uint32_t aligned = (bytes + 15u) & ~15u;
    if (!g_tex_pool || aligned == 0 || aligned > g_tex_pool_size) return -1;

    /* Candidate offsets: 0 and immediately after every active texture block. */
    uint32_t best = 0xFFFFFFFFu;
    for (uint32_t c = 0; c <= MAX_TEXTURES; ++c) {
        uint32_t cand = 0;
        if (c > 0) {
            if (!g_textures[c - 1u].active) continue;
            cand = g_textures[c - 1u].offset + g_textures[c - 1u].size;
        }
        if (cand > g_tex_pool_size || aligned > g_tex_pool_size - cand) continue;
        int overlap = 0;
        for (uint32_t i = 0; i < MAX_TEXTURES; ++i) {
            if (!g_textures[i].active) continue;
            uint32_t a0 = cand, a1 = cand + aligned;
            uint32_t b0 = g_textures[i].offset, b1 = b0 + g_textures[i].size;
            if (a0 < b1 && b0 < a1) {
                overlap = 1;
                break;
            }
        }
        if (!overlap && cand < best) best = cand;
    }
    if (best == 0xFFFFFFFFu) return -1;
    *out_offset = best;
    return 0;
}

static void update_viewport(SDL_Renderer *r) {
    if (r->logical_w <= 0 || r->logical_h <= 0) {
        r->viewport.x = 0;
        r->viewport.y = 0;
        r->viewport.w = SCREEN_W;
        r->viewport.h = SCREEN_H;
        return;
    }
    int lw = r->logical_w;
    int lh = r->logical_h;
    int vw, vh;
    if (r->integer_scale) {
        int sx = SCREEN_W / lw;
        int sy = SCREEN_H / lh;
        int s = sx < sy ? sx : sy;
        if (s < 1) s = 1;
        vw = lw * s;
        vh = lh * s;
        if (vw > SCREEN_W) vw = SCREEN_W;
        if (vh > SCREEN_H) vh = SCREEN_H;
    } else if (lw * SCREEN_H >= lh * SCREEN_W) {
        vw = SCREEN_W;
        vh = (lh * SCREEN_W) / lw;
    } else {
        vh = SCREEN_H;
        vw = (lw * SCREEN_H) / lh;
    }
    if (vw < 1) vw = 1;
    if (vh < 1) vh = 1;
    r->viewport.w = vw;
    r->viewport.h = vh;
    r->viewport.x = (SCREEN_W - vw) / 2;
    r->viewport.y = (SCREEN_H - vh) / 2;
}

static int map_coord(int v, int logical_span, int vp_origin, int vp_span) {
    if (logical_span <= 0) return v;
    int32_t scaled = (int32_t)v * (int32_t)vp_span;
    if (scaled < 0) scaled -= (logical_span - 1);
    return vp_origin + (int)(scaled / logical_span);
}

static SDL_Rect map_rect_to_screen(const SDL_Renderer *r, const SDL_Rect *in) {
    SDL_Rect out;
    if (r->logical_w <= 0 || r->logical_h <= 0) {
        out = *in;
        return out;
    }
    int x0 = map_coord(in->x, r->logical_w, r->viewport.x, r->viewport.w);
    int y0 = map_coord(in->y, r->logical_h, r->viewport.y, r->viewport.h);
    int x1 = map_coord(in->x + in->w, r->logical_w, r->viewport.x, r->viewport.w);
    int y1 = map_coord(in->y + in->h, r->logical_h, r->viewport.y, r->viewport.h);
    out.x = x0;
    out.y = y0;
    out.w = x1 - x0;
    out.h = y1 - y0;
    return out;
}

static void put_pixel_raw(uint16_t *fb, int x, int y, Uint16 color) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
        fb[y * SCREEN_W + x] = color;
    }
}

static void fill_rect_raw(uint16_t *fb, int pitch_pixels, int surf_w, int surf_h,
                          int x, int y, int w, int h, Uint16 color) {
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w;
    int y1 = y + h;
    if (x1 > surf_w) x1 = surf_w;
    if (y1 > surf_h) y1 = surf_h;
    if (x0 >= x1 || y0 >= y1) return;
    for (int row = y0; row < y1; ++row) {
        uint16_t *dst = fb + row * pitch_pixels + x0;
        for (int col = x0; col < x1; ++col) {
            *dst++ = color;
        }
    }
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

/* --- Core --- */

int SDL_Init(Uint32 flags) {
    (void)flags;
    if (g_initialized) {
        set_error("");
        return 0;
    }
    int rc = bl903_board_init();
    if (rc != 0) {
        set_error(rc == BL903_ERR_BOARD ? "unsupported board"
                  : rc == BL903_ERR_NO_RECORD ? "no board ID from loader"
                  : "hoco_init failed");
        return -1;
    }
    init_tex_pool();
    sdl2_hoco_reset_keymap();
    zero_bytes(&g_window, sizeof(g_window));
    zero_bytes(&g_renderer, sizeof(g_renderer));
    zero_bytes(g_textures, sizeof(g_textures));
    zero_bytes(g_keystate, sizeof(g_keystate));
    g_prev_buttons = 0;
    g_ev_head = 0;
    g_ev_tail = 0;
    g_audio_open = 0;
    g_audio_paused = 1;
    g_audio_cb = NULL;
    g_audio_userdata = NULL;

    g_surface_format.format = SDL_PIXELFORMAT_RGB565;
    g_surface_format.BitsPerPixel = 16;
    g_surface_format.BytesPerPixel = 2;
    g_surface_format.Rmask = 0xF800u;
    g_surface_format.Gmask = 0x07E0u;
    g_surface_format.Bmask = 0x001Fu;
    g_surface_format.Amask = 0;

    g_surface.flags = 0;
    g_surface.format = &g_surface_format;
    g_surface.w = SCREEN_W;
    g_surface.h = SCREEN_H;
    g_surface.pitch = SCREEN_W * 2;
    g_surface.pixels = hoco_framebuffer();

    g_initialized = 1;
    set_error("");
    return 0;
}

void SDL_Quit(void) {
    if (g_audio_open) {
        SDL_CloseAudioDevice(1);
    }
    zero_bytes(g_textures, sizeof(g_textures));
    g_renderer.active = 0;
    g_window.active = 0;
    g_initialized = 0;
}

const char *SDL_GetError(void) {
    return g_error;
}

SDL_bool SDL_SetHint(const char *name, const char *value) {
    (void)name;
    (void)value;
    return SDL_TRUE;
}

int SDL_ShowCursor(int toggle) {
    if (toggle == SDL_DISABLE) g_cursor_visible = 0;
    else if (toggle == SDL_ENABLE) g_cursor_visible = 1;
    return g_cursor_visible;
}

/* --- Window --- */

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags) {
    (void)title;
    (void)x;
    (void)y;
    (void)flags;
    if (!g_initialized) {
        set_error("SDL not initialized");
        return NULL;
    }
    if (w <= 0 || h <= 0) {
        set_error("invalid window size");
        return NULL;
    }
    g_window.active = 1;
    g_window.w = SCREEN_W;
    g_window.h = SCREEN_H;
    g_surface.pixels = hoco_framebuffer();
    return &g_window;
}

void SDL_SetWindowTitle(SDL_Window *window, const char *title) {
    (void)window;
    (void)title;
}

void SDL_DestroyWindow(SDL_Window *window) {
    if (window == &g_window) {
        g_window.active = 0;
    }
}

/* --- Surface --- */

SDL_Surface *SDL_GetWindowSurface(SDL_Window *window) {
    if (window != &g_window || !g_window.active) {
        set_error("invalid window");
        return NULL;
    }
    g_surface.pixels = hoco_framebuffer();
    return &g_surface;
}

int SDL_UpdateWindowSurface(SDL_Window *window) {
    if (window != &g_window || !g_window.active) {
        set_error("invalid window");
        return -1;
    }
    if (hoco_present_checked() != 0) {
        set_error("hoco_present failed");
        return -1;
    }
    return 0;
}

Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b) {
    if (format && (format->format == SDL_PIXELFORMAT_ARGB8888 ||
                   format->format == SDL_PIXELFORMAT_RGB888)) {
        return ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
    }
    return pack_rgb565(r, g, b);
}

int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color) {
    if (!dst || !dst->pixels) {
        set_error("invalid surface");
        return -1;
    }
    int x = rect ? rect->x : 0;
    int y = rect ? rect->y : 0;
    int w = rect ? rect->w : dst->w;
    int h = rect ? rect->h : dst->h;
    fill_rect_raw((uint16_t *)dst->pixels, dst->pitch / 2, dst->w, dst->h,
                  x, y, w, h, (Uint16)color);
    return 0;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
                    SDL_Surface *dst, SDL_Rect *dstrect) {
    if (!src || !src->pixels || !dst || !dst->pixels) {
        set_error("invalid surface");
        return -1;
    }
    int sx = srcrect ? srcrect->x : 0;
    int sy = srcrect ? srcrect->y : 0;
    int sw = srcrect ? srcrect->w : src->w;
    int sh = srcrect ? srcrect->h : src->h;
    int dx = dstrect ? dstrect->x : 0;
    int dy = dstrect ? dstrect->y : 0;

    if (sx < 0) { sw += sx; dx -= sx; sx = 0; }
    if (sy < 0) { sh += sy; dy -= sy; sy = 0; }
    if (dx < 0) { sw += dx; sx -= dx; dx = 0; }
    if (dy < 0) { sh += dy; sy -= dy; dy = 0; }
    if (sx + sw > src->w) sw = src->w - sx;
    if (sy + sh > src->h) sh = src->h - sy;
    if (dx + sw > dst->w) sw = dst->w - dx;
    if (dy + sh > dst->h) sh = dst->h - dy;
    if (sw <= 0 || sh <= 0) return 0;

    int spitch = src->pitch / 2;
    int dpitch = dst->pitch / 2;
    const uint16_t *sp = (const uint16_t *)src->pixels;
    uint16_t *dp = (uint16_t *)dst->pixels;
    for (int row = 0; row < sh; ++row) {
        const uint16_t *srow = sp + (sy + row) * spitch + sx;
        uint16_t *drow = dp + (dy + row) * dpitch + dx;
        for (int col = 0; col < sw; ++col) {
            drow[col] = srow[col];
        }
    }
    if (dstrect) {
        dstrect->x = dx;
        dstrect->y = dy;
        dstrect->w = sw;
        dstrect->h = sh;
    }
    return 0;
}

/* --- Renderer & Texture --- */

SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, int index, Uint32 flags) {
    (void)index;
    (void)flags;
    if (window != &g_window || !g_window.active) {
        set_error("invalid window");
        return NULL;
    }
    zero_bytes(&g_renderer, sizeof(g_renderer));
    g_renderer.active = 1;
    g_renderer.draw_color = 0;
    update_viewport(&g_renderer);
    return &g_renderer;
}

void SDL_DestroyRenderer(SDL_Renderer *renderer) {
    if (renderer == &g_renderer) {
        zero_bytes(g_textures, sizeof(g_textures));
        g_renderer.active = 0;
    }
}

int SDL_RenderSetLogicalSize(SDL_Renderer *renderer, int w, int h) {
    if (renderer != &g_renderer || !g_renderer.active || w < 0 || h < 0) {
        set_error("invalid logical size");
        return -1;
    }
    renderer->logical_w = w;
    renderer->logical_h = h;
    update_viewport(renderer);
    return 0;
}

int SDL_RenderSetIntegerScale(SDL_Renderer *renderer, SDL_bool enable) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    renderer->integer_scale = enable ? 1 : 0;
    update_viewport(renderer);
    return 0;
}

int SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    (void)a;
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    renderer->draw_color = pack_rgb565(r, g, b);
    return 0;
}

int SDL_RenderClear(SDL_Renderer *renderer) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    hoco_clear(renderer->draw_color);
    return 0;
}

int SDL_RenderDrawPoint(SDL_Renderer *renderer, int x, int y) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    if (renderer->logical_w > 0 && renderer->logical_h > 0) {
        SDL_Rect r = { x, y, 1, 1 };
        SDL_Rect d = map_rect_to_screen(renderer, &r);
        if (d.w < 1) d.w = 1;
        if (d.h < 1) d.h = 1;
        fill_rect_raw(hoco_framebuffer(), SCREEN_W, SCREEN_W, SCREEN_H,
                      d.x, d.y, d.w, d.h, renderer->draw_color);
    } else {
        put_pixel_raw(hoco_framebuffer(), x, y, renderer->draw_color);
    }
    return 0;
}

int SDL_RenderDrawLine(SDL_Renderer *renderer, int x1, int y1, int x2, int y2) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    int px1 = map_coord(x1, renderer->logical_w, renderer->viewport.x, renderer->viewport.w);
    int py1 = map_coord(y1, renderer->logical_h, renderer->viewport.y, renderer->viewport.h);
    int px2 = map_coord(x2, renderer->logical_w, renderer->viewport.x, renderer->viewport.w);
    int py2 = map_coord(y2, renderer->logical_h, renderer->viewport.y, renderer->viewport.h);

    int dx = px2 >= px1 ? (px2 - px1) : (px1 - px2);
    int dy = py2 >= py1 ? (py2 - py1) : (py1 - py2);
    int sx = px1 < px2 ? 1 : -1;
    int sy = py1 < py2 ? 1 : -1;
    int err = dx - dy;
    uint16_t *fb = hoco_framebuffer();

    for (;;) {
        put_pixel_raw(fb, px1, py1, renderer->draw_color);
        if (px1 == px2 && py1 == py2) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; px1 += sx; }
        if (e2 < dx)  { err += dx; py1 += sy; }
    }
    return 0;
}

int SDL_RenderDrawRect(SDL_Renderer *renderer, const SDL_Rect *rect) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    SDL_Rect r;
    if (rect) {
        r = map_rect_to_screen(renderer, rect);
    } else {
        r = renderer->viewport;
    }
    if (r.w <= 0 || r.h <= 0) return 0;
    uint16_t *fb = hoco_framebuffer();
    fill_rect_raw(fb, SCREEN_W, SCREEN_W, SCREEN_H, r.x, r.y, r.w, 1, renderer->draw_color);
    fill_rect_raw(fb, SCREEN_W, SCREEN_W, SCREEN_H, r.x, r.y + r.h - 1, r.w, 1, renderer->draw_color);
    fill_rect_raw(fb, SCREEN_W, SCREEN_W, SCREEN_H, r.x, r.y, 1, r.h, renderer->draw_color);
    fill_rect_raw(fb, SCREEN_W, SCREEN_W, SCREEN_H, r.x + r.w - 1, r.y, 1, r.h, renderer->draw_color);
    return 0;
}

int SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_Rect *rect) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return -1;
    }
    SDL_Rect r = rect ? map_rect_to_screen(renderer, rect) : renderer->viewport;
    fill_rect_raw(hoco_framebuffer(), SCREEN_W, SCREEN_W, SCREEN_H,
                  r.x, r.y, r.w, r.h, renderer->draw_color);
    return 0;
}

static int valid_texture_format(Uint32 format) {
    return format == SDL_PIXELFORMAT_RGB565 ||
           format == SDL_PIXELFORMAT_RGB555 ||
           format == SDL_PIXELFORMAT_RGB888 ||
           format == SDL_PIXELFORMAT_ARGB8888;
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *renderer, Uint32 format, int access, int w, int h) {
    if (renderer != &g_renderer || !g_renderer.active) {
        set_error("invalid renderer");
        return NULL;
    }
    if (!valid_texture_format(format) || w <= 0 || h <= 0) {
        set_error("unsupported texture format or size");
        return NULL;
    }
    /* TARGET works as STATIC: ports such as doomgeneric ask for it but never
     * render to the texture. */
    if (access != SDL_TEXTUREACCESS_STATIC &&
        access != SDL_TEXTUREACCESS_STREAMING &&
        access != SDL_TEXTUREACCESS_TARGET) {
        set_error("invalid texture access");
        return NULL;
    }
    /* Divide, because w * h may overflow. */
    if ((uint32_t)h > TEX_POOL_BYTES / 2u / (uint32_t)w) {
        set_error("texture exceeds pool size");
        return NULL;
    }
    uint32_t pixels = (uint32_t)w * (uint32_t)h;
    SDL_Texture *slot = NULL;
    for (uint32_t i = 0; i < MAX_TEXTURES; ++i) {
        if (!g_textures[i].active) {
            slot = &g_textures[i];
            break;
        }
    }
    if (!slot) {
        set_error("too many textures");
        return NULL;
    }
    uint32_t bytes = pixels * 2u;
    uint32_t aligned = (bytes + 15u) & ~15u;
    uint32_t offset = 0;
    if (pool_alloc(bytes, &offset) != 0) {
        set_error("texture pool exhausted");
        return NULL;
    }
    slot->active = 1;
    slot->format = format;
    slot->access = access;
    slot->w = w;
    slot->h = h;
    slot->offset = offset;
    slot->size = aligned;
    slot->pixels = (uint16_t *)(g_tex_pool + offset);
    zero_bytes(slot->pixels, bytes);
    return slot;
}

void SDL_DestroyTexture(SDL_Texture *texture) {
    if (!texture) return;
    for (uint32_t i = 0; i < MAX_TEXTURES; ++i) {
        if (&g_textures[i] == texture) {
            zero_bytes(texture, sizeof(*texture));
            return;
        }
    }
}

int SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch) {
    if (!texture || !texture->active || !pixels || pitch <= 0) {
        set_error("invalid texture update");
        return -1;
    }
    int rx = rect ? rect->x : 0;
    int ry = rect ? rect->y : 0;
    int rw = rect ? rect->w : texture->w;
    int rh = rect ? rect->h : texture->h;
    if (rx < 0 || ry < 0 || rw <= 0 || rh <= 0 ||
        rx + rw > texture->w || ry + rh > texture->h) {
        set_error("texture rect out of bounds");
        return -1;
    }

    const uint8_t *src_bytes = (const uint8_t *)pixels;
    for (int row = 0; row < rh; ++row) {
        uint16_t *dst = texture->pixels + (ry + row) * texture->w + rx;
        const uint8_t *srow = src_bytes + row * pitch;
        if (texture->format == SDL_PIXELFORMAT_RGB565) {
            const uint16_t *s16 = (const uint16_t *)srow;
            for (int col = 0; col < rw; ++col) {
                dst[col] = s16[col];
            }
        } else if (texture->format == SDL_PIXELFORMAT_RGB555) {
            const uint16_t *s16 = (const uint16_t *)srow;
            for (int col = 0; col < rw; ++col) {
                dst[col] = unpack_rgb555_to_565(s16[col]);
            }
        } else {
            const uint32_t *s32 = (const uint32_t *)srow;
            for (int col = 0; col < rw; ++col) {
                dst[col] = unpack_xrgb8888_to_565(s32[col]);
            }
        }
    }
    return 0;
}

int SDL_LockTexture(SDL_Texture *texture, const SDL_Rect *rect, void **pixels, int *pitch) {
    if (!texture || !texture->active || !pixels || !pitch) {
        set_error("invalid lock");
        return -1;
    }
    if (texture->format != SDL_PIXELFORMAT_RGB565) {
        set_error("LockTexture requires RGB565");
        return -1;
    }
    int rx = rect ? rect->x : 0;
    int ry = rect ? rect->y : 0;
    int rw = rect ? rect->w : texture->w;
    int rh = rect ? rect->h : texture->h;
    if (rx < 0 || ry < 0 || rw <= 0 || rh <= 0 ||
        rx + rw > texture->w || ry + rh > texture->h) {
        set_error("lock rect out of bounds");
        return -1;
    }
    *pixels = texture->pixels + ry * texture->w + rx;
    *pitch = texture->w * 2;
    return 0;
}

void SDL_UnlockTexture(SDL_Texture *texture) {
    (void)texture;
}

int SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture,
                   const SDL_Rect *srcrect, const SDL_Rect *dstrect) {
    if (renderer != &g_renderer || !g_renderer.active || !texture || !texture->active) {
        set_error("invalid render copy");
        return -1;
    }
    int sx = srcrect ? srcrect->x : 0;
    int sy = srcrect ? srcrect->y : 0;
    int sw = srcrect ? srcrect->w : texture->w;
    int sh = srcrect ? srcrect->h : texture->h;
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > texture->w) sw = texture->w - sx;
    if (sy + sh > texture->h) sh = texture->h - sy;
    if (sw <= 0 || sh <= 0) return 0;

    SDL_Rect dst = dstrect ? map_rect_to_screen(renderer, dstrect) : renderer->viewport;
    if (dst.w <= 0 || dst.h <= 0) return 0;

    int x0 = dst.x < 0 ? 0 : dst.x;
    int y0 = dst.y < 0 ? 0 : dst.y;
    int x1 = dst.x + dst.w;
    int y1 = dst.y + dst.h;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    if (y1 > SCREEN_H) y1 = SCREEN_H;
    if (x0 >= x1 || y0 >= y1) return 0;

    uint16_t *fb = hoco_framebuffer();
    if (sw == dst.w && sh == dst.h) {
        int off_x = x0 - dst.x;
        int off_y = y0 - dst.y;
        int copy_w = x1 - x0;
        for (int row = y0; row < y1; ++row) {
            const uint16_t *srow = texture->pixels + (sy + off_y + (row - y0)) * texture->w + (sx + off_x);
            uint16_t *drow = fb + row * SCREEN_W + x0;
            for (int col = 0; col < copy_w; ++col) {
                drow[col] = srow[col];
            }
        }
    } else {
        for (int row = y0; row < y1; ++row) {
            int ty = sy + (int)(((int32_t)(row - dst.y) * (int32_t)sh) / dst.h);
            const uint16_t *srow = texture->pixels + ty * texture->w;
            uint16_t *drow = fb + row * SCREEN_W;
            for (int col = x0; col < x1; ++col) {
                int tx = sx + (int)(((int32_t)(col - dst.x) * (int32_t)sw) / dst.w);
                drow[col] = srow[tx];
            }
        }
    }
    return 0;
}

void SDL_RenderPresent(SDL_Renderer *renderer) {
    if (renderer == &g_renderer && g_renderer.active) {
        hoco_present();
    }
}

/* --- Events & Keyboard --- */

int SDL_PollEvent(SDL_Event *event) {
    if (!g_initialized) return 0;
    pump_buttons();
    if (g_ev_head == g_ev_tail) return 0;
    if (event) copy_bytes(event, &g_events[g_ev_head], sizeof(*event));
    g_ev_head = (g_ev_head + 1u) % EVENT_QUEUE_CAP;
    return 1;
}

const Uint8 *SDL_GetKeyboardState(int *numkeys) {
    if (g_initialized) pump_buttons();
    if (numkeys) *numkeys = SDL_NUM_SCANCODES;
    return g_keystate;
}

/* --- Time --- */

Uint32 SDL_GetTicks(void) {
    return g_initialized ? hoco_ticks_ms() : 0u;
}

void SDL_Delay(Uint32 ms) {
    if (g_initialized) hoco_sleep_ms(ms);
}

/* --- Audio --- */

/* Both the app's callback and the queue play through the SDK's pull stream.
 * The SDK's own PCM queue can neither pause nor clear. The SDK calls this only
 * from its poll points, so nothing here needs locking. */
static void audio_stream_trampoline(int16_t *out, uint32_t count, void *user) {
    (void)user;
    if (g_audio_cb) {
        g_audio_cb(g_audio_userdata, (Uint8 *)out, (int)(count * 2u));
        return;
    }
    for (uint32_t i = 0; i < count; ++i) {
        out[i] = g_audio_queue_in == g_audio_queue_out
                     ? 0
                     : g_audio_queue[g_audio_queue_out++ % AUDIO_QUEUE_CAP];
    }
}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char *device, int iscapture,
                                      const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained,
                                      int allowed_changes) {
    (void)device;
    (void)allowed_changes;
    if (!g_initialized || iscapture || !desired || g_audio_open) {
        set_error("invalid audio open");
        return 0;
    }
    if (desired->format != AUDIO_S16SYS || desired->channels != 1 ||
        (desired->freq != 8000 && desired->freq != 16000)) {
        set_error("unsupported audio spec (need mono S16 8000/16000 Hz)");
        return 0;
    }
    if (hoco_audio_open((uint32_t)desired->freq) != 0) {
        set_error("hoco_audio_open failed");
        return 0;
    }
    g_audio_open = 1;
    g_audio_paused = 1;
    SDL_ClearQueuedAudio(1);
    g_audio_cb = desired->callback;
    g_audio_userdata = desired->userdata;
    if (obtained) {
        copy_bytes(obtained, desired, sizeof(*obtained));
        obtained->silence = 0;
        obtained->samples = desired->samples ? desired->samples : 256u;
        obtained->size = (Uint32)obtained->samples * 2u;
    }
    return 1u;
}

void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on) {
    if (dev != 1u || !g_audio_open) return;
    g_audio_paused = pause_on ? 1 : 0;
    hoco_audio_stream(g_audio_paused ? NULL : audio_stream_trampoline, NULL);
}

void SDL_LockAudioDevice(SDL_AudioDeviceID dev) {
    (void)dev;
}

void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) {
    (void)dev;
}

int SDL_QueueAudio(SDL_AudioDeviceID dev, const void *data, Uint32 len) {
    if (dev != 1u || !g_audio_open || g_audio_cb || !data || (len & 1u)) {
        set_error("invalid audio queue");
        return -1;
    }
    uint32_t count = len / 2u;
    if (count > AUDIO_QUEUE_CAP - (g_audio_queue_in - g_audio_queue_out)) {
        set_error("audio queue full"); /* all or nothing, never a partial write */
        return -1;
    }
    const int16_t *samples = (const int16_t *)data;
    for (uint32_t i = 0; i < count; ++i) {
        g_audio_queue[g_audio_queue_in++ % AUDIO_QUEUE_CAP] = samples[i];
    }
    return 0;
}

Uint32 SDL_GetQueuedAudioSize(SDL_AudioDeviceID dev) {
    if (dev != 1u || !g_audio_open || g_audio_cb) return 0;
    return (g_audio_queue_in - g_audio_queue_out) * 2u;
}

void SDL_ClearQueuedAudio(SDL_AudioDeviceID dev) {
    if (dev != 1u) return;
    g_audio_queue_in = 0;
    g_audio_queue_out = 0;
}

void SDL_CloseAudioDevice(SDL_AudioDeviceID dev) {
    if (dev != 1u || !g_audio_open) return;
    hoco_audio_stream(NULL, NULL);
    hoco_audio_close();
    g_audio_open = 0;
    g_audio_paused = 1;
    g_audio_cb = NULL;
    g_audio_userdata = NULL;
}
