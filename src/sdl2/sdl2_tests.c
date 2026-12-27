/* Host unit tests for the SDL2 shim using an in-memory <hoco.h> mock. */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "hoco.h"
#include "SDL2/SDL.h"
#include "SDL2/sdl2_hoco_keymap.h"

/* --- Synthetic <hoco.h> mock --- */

static uint16_t mock_fb[HOCO_WIDTH * HOCO_HEIGHT];
static int mock_init_rc;
static int mock_init_calls;
static uint16_t mock_button_mask;
static int mock_present_calls;
static uint32_t mock_ticks;
static uint16_t mock_buttons;
static int mock_audio_open_rate;
static int mock_audio_open_rc;
static int mock_audio_closed;
static hoco_audio_fill mock_stream_cb;
static void *mock_stream_user;

static void mock_reset(void) {
    memset(mock_fb, 0, sizeof(mock_fb));
    mock_init_rc = 0;
    mock_init_calls = 0;
    mock_button_mask = 0xffffu;
    mock_present_calls = 0;
    mock_ticks = 0;
    mock_buttons = 0;
    mock_audio_open_rate = 0;
    mock_audio_open_rc = 0;
    mock_audio_closed = 0;
    mock_stream_cb = NULL;
    mock_stream_user = NULL;
}

int bl903_board_init(void) {
    ++mock_init_calls;
    return mock_init_rc;
}

uint16_t bl903_board_button_mask(void) { return mock_button_mask; }

uint16_t *hoco_framebuffer(void) { return mock_fb; }

void hoco_clear(uint16_t color) {
    for (unsigned i = 0; i < HOCO_WIDTH * HOCO_HEIGHT; ++i) mock_fb[i] = color;
}

int hoco_present_checked(void) {
    ++mock_present_calls;
    return 0;
}

void hoco_present(void) { (void)hoco_present_checked(); }

uint32_t hoco_ticks_ms(void) { return mock_ticks; }

void hoco_sleep_ms(uint32_t ms) { mock_ticks += ms; }

uint16_t hoco_buttons(void) { return mock_buttons; }

int hoco_audio_open(uint32_t sample_rate) {
    if (mock_audio_open_rc) return mock_audio_open_rc;
    mock_audio_open_rate = (int)sample_rate;
    return 0;
}

void hoco_audio_close(void) {
    ++mock_audio_closed;
    mock_audio_open_rate = 0;
}

void hoco_audio_stream(hoco_audio_fill fill, void *user) {
    mock_stream_cb = fill;
    mock_stream_user = user;
}

/* --- Tests --- */

static void test_lifecycle_and_surface(void) {
    mock_reset();
    mock_init_rc = BL903_ERR_BOARD;
    assert(SDL_Init(SDL_INIT_VIDEO) == -1);
    assert(strcmp(SDL_GetError(), "unsupported board") == 0);
    mock_init_calls = 0;
    mock_init_rc = -1;
    assert(SDL_Init(SDL_INIT_VIDEO) == -1);
    assert(SDL_GetError()[0] != '\0');

    mock_init_rc = 0;
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    assert(SDL_Init(SDL_INIT_VIDEO) == 0); /* idempotent */
    assert(mock_init_calls == 2);

    assert(SDL_SetHint("SDL_RENDER_SCALE_QUALITY", "0") == SDL_TRUE);
    assert(SDL_ShowCursor(SDL_DISABLE) == 0);
    assert(SDL_ShowCursor(SDL_QUERY) == 0);
    assert(SDL_ShowCursor(SDL_ENABLE) == 1);

    SDL_Window *win = SDL_CreateWindow("test", SDL_WINDOWPOS_UNDEFINED,
                                       SDL_WINDOWPOS_UNDEFINED, 320, 240,
                                       SDL_WINDOW_SHOWN);
    assert(win != NULL);
    SDL_SetWindowTitle(win, "renamed");

    SDL_Surface *surf = SDL_GetWindowSurface(win);
    assert(surf != NULL && surf->w == 320 && surf->h == 240 && surf->pitch == 640);

    Uint32 green = SDL_MapRGB(surf->format, 0, 255, 0);
    assert(green == 0x07E0u);
    SDL_Rect r = { -2, -2, 4, 4 };
    assert(SDL_FillRect(surf, &r, green) == 0);
    assert(mock_fb[0] == 0x07E0u);
    assert(mock_fb[1] == 0x07E0u);
    assert(mock_fb[2] == 0x0000u);
    assert(mock_fb[320 + 1] == 0x07E0u);
    assert(mock_fb[2 * 320] == 0x0000u);

    uint16_t src_px[4] = { 0x001Fu, 0xF800u, 0xFFFFu, 0x07E0u };
    SDL_Surface src = { 0, surf->format, 2, 2, 4, src_px };
    SDL_Rect dst_r = { 10, 20, 0, 0 };
    assert(SDL_BlitSurface(&src, NULL, surf, &dst_r) == 0);
    assert(mock_fb[20 * 320 + 10] == 0x001Fu);
    assert(mock_fb[21 * 320 + 11] == 0x07E0u);

    assert(SDL_UpdateWindowSurface(win) == 0);
    assert(mock_present_calls == 1);

    SDL_DestroyWindow(win);
    SDL_Quit();
}

static void test_renderer_textures_and_scaling(void) {
    mock_reset();
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Window *win = SDL_CreateWindow("doom", 0, 0, 320, 240, 0);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    assert(ren != NULL);

    /* Clear, primitives */
    assert(SDL_SetRenderDrawColor(ren, 0, 0, 255, 255) == 0);
    assert(SDL_RenderClear(ren) == 0);
    assert(mock_fb[0] == 0x001Fu);

    assert(SDL_SetRenderDrawColor(ren, 255, 255, 255, 255) == 0);
    assert(SDL_RenderDrawLine(ren, 0, 0, 3, 3) == 0);
    assert(mock_fb[0 * 320 + 0] == 0xFFFFu);
    assert(mock_fb[3 * 320 + 3] == 0xFFFFu);

    SDL_Rect box = { 10, 10, 4, 4 };
    assert(SDL_RenderDrawRect(ren, &box) == 0);
    assert(mock_fb[10 * 320 + 10] == 0xFFFFu);
    assert(mock_fb[11 * 320 + 11] == 0x001Fu); /* interior untouched */

    /* RGB888 + TARGET texture (exact doomgeneric_sdl.c path) + logical 320x200 */
    assert(SDL_RenderSetLogicalSize(ren, 320, 200) == 0);
    SDL_Texture *t888 = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888,
                                          SDL_TEXTUREACCESS_TARGET, 2, 2);
    assert(t888 != NULL);
    uint32_t px888[4] = { 0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0x00FFFFFFu };
    assert(SDL_UpdateTexture(t888, NULL, px888, 8) == 0);
    assert(SDL_SetRenderDrawColor(ren, 0, 0, 0, 255) == 0);
    assert(SDL_RenderClear(ren) == 0);
    assert(SDL_RenderCopy(ren, t888, NULL, NULL) == 0);
    /* Centered 320x200 inside 320x240 => y in [20, 220), top-left = red, bottom-right = white */
    assert(mock_fb[19 * 320 + 0] == 0x0000u);
    assert(mock_fb[20 * 320 + 0] == 0xF800u);
    assert(mock_fb[20 * 320 + 319] == 0x07E0u);
    assert(mock_fb[219 * 320 + 319] == 0xFFFFu);
    assert(mock_fb[220 * 320 + 0] == 0x0000u);

    /* RGB555 texture (Peanut-GB path) + LockTexture on RGB565 + pool reuse */
    SDL_Texture *t555 = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB555,
                                          SDL_TEXTUREACCESS_STREAMING, 2, 1);
    assert(t555 != NULL);
    uint16_t px555[2] = { 0x03E0u, 0x001Fu }; /* pure green, pure blue in 555 */
    assert(SDL_UpdateTexture(t555, NULL, px555, 4) == 0);
    assert(SDL_RenderSetLogicalSize(ren, 0, 0) == 0);
    SDL_Rect dst555 = { 0, 0, 2, 1 };
    assert(SDL_RenderCopy(ren, t555, NULL, &dst555) == 0);
    assert(mock_fb[0] == 0x07E0u);
    assert(mock_fb[1] == 0x001Fu);

    SDL_DestroyTexture(t888);
    SDL_Texture *t565 = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565,
                                          SDL_TEXTUREACCESS_STREAMING, 320, 240);
    assert(t565 != NULL);
    void *locked = NULL;
    int pitch = 0;
    assert(SDL_LockTexture(t565, NULL, &locked, &pitch) == 0);
    assert(pitch == 640);
    ((uint16_t *)locked)[0] = 0x1234u;
    SDL_UnlockTexture(t565);
    assert(SDL_RenderCopy(ren, t565, NULL, NULL) == 0);
    assert(mock_fb[0] == 0x1234u);

    SDL_RenderPresent(ren);
    assert(mock_present_calls == 1);

    /* 65537 * 65536 wraps to a small number in 32 bits. */
    assert(!SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, 65537, 65536));

    SDL_DestroyTexture(t555);
    SDL_DestroyTexture(t565);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
}

static uint16_t pixel(int x, int y) { return mock_fb[y * HOCO_WIDTH + x]; }

static unsigned count_pixels(uint16_t color) {
    unsigned n = 0;
    for (unsigned i = 0; i < HOCO_WIDTH * HOCO_HEIGHT; ++i) n += mock_fb[i] == color;
    return n;
}

static void test_fill_point_and_viewport(void) {
    const uint16_t white = 0xffffu;
    mock_reset();
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Renderer *ren = SDL_CreateRenderer(SDL_CreateWindow("", 0, 0, 320, 240, 0), -1, 0);
    assert(SDL_SetRenderDrawColor(ren, 255, 255, 255, 255) == 0);

    /* No logical size: screen pixels, clipped at the edges. */
    SDL_Rect corner = { 318, 238, 10, 10 };
    assert(SDL_RenderFillRect(ren, &corner) == 0);
    assert(count_pixels(white) == 4 && pixel(318, 238) == white);
    assert(SDL_RenderDrawPoint(ren, 5, 6) == 0);
    assert(SDL_RenderDrawPoint(ren, -1, 0) == 0);
    assert(SDL_RenderDrawPoint(ren, 0, 240) == 0);
    assert(count_pixels(white) == 5 && pixel(5, 6) == white);

    /* Wide: 160x100 scales by 2, with 20 rows free above and below. */
    memset(mock_fb, 0, sizeof(mock_fb));
    assert(SDL_RenderSetLogicalSize(ren, 160, 100) == 0);
    assert(SDL_RenderDrawPoint(ren, 1, 1) == 0);
    assert(count_pixels(white) == 4 && pixel(2, 22) == white && pixel(3, 23) == white);
    assert(SDL_RenderFillRect(ren, NULL) == 0);
    assert(count_pixels(white) == 320 * 200 && pixel(0, 19) == 0 && pixel(0, 220) == 0);

    /* Tall: 100x120 scales by 2, with 60 columns free at each side. */
    memset(mock_fb, 0, sizeof(mock_fb));
    assert(SDL_RenderSetLogicalSize(ren, 100, 120) == 0);
    assert(SDL_RenderFillRect(ren, NULL) == 0);
    assert(count_pixels(white) == 200 * 240 && pixel(59, 0) == 0 && pixel(60, 0) == white);

    /* 128x96 fills the screen at 2.5x, or 256x192 with whole pixels only. */
    memset(mock_fb, 0, sizeof(mock_fb));
    assert(SDL_RenderSetLogicalSize(ren, 128, 96) == 0);
    assert(SDL_RenderSetIntegerScale(ren, SDL_TRUE) == 0);
    assert(SDL_RenderFillRect(ren, NULL) == 0);
    assert(count_pixels(white) == 256 * 192 && pixel(32, 24) == white && pixel(31, 24) == 0);
    assert(SDL_RenderSetIntegerScale(ren, SDL_FALSE) == 0);
    assert(SDL_RenderFillRect(ren, NULL) == 0);
    assert(count_pixels(white) == 320 * 240);

    /* An empty rectangle draws nothing. */
    memset(mock_fb, 0, sizeof(mock_fb));
    SDL_Rect empty = { 10, 10, 0, 5 };
    assert(SDL_RenderFillRect(ren, &empty) == 0 && SDL_RenderDrawRect(ren, &empty) == 0);
    assert(count_pixels(white) == 0);
    assert(SDL_RenderDrawRect(ren, NULL) == 0);
    assert(count_pixels(white) == 2 * 320 + 2 * 238);
    SDL_Quit();
}

/* Drawing must not spill into the borders around the logical area. */
static void test_borders_stay_clear(void) {
    static const struct { int w, h; SDL_Rect inside; } cases[] = {
        { 320, 200, { 0, 20, 320, 200 } },  /* borders above and below */
        { 100, 120, { 60, 0, 200, 240 } },  /* borders left and right */
    };
    mock_reset();
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Renderer *ren = SDL_CreateRenderer(SDL_CreateWindow("", 0, 0, 320, 240, 0), -1, 0);
    SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, 2, 2);
    uint16_t px[4] = { 0xffffu, 0xffffu, 0xffffu, 0xffffu };
    assert(SDL_UpdateTexture(t, NULL, px, 4) == 0);

    for (unsigned c = 0; c < 2; ++c) {
        int w = cases[c].w, h = cases[c].h;
        SDL_Rect big = { -10, -10, w + 20, h + 20 };
        SDL_Rect in = cases[c].inside;
        assert(SDL_RenderSetLogicalSize(ren, w, h) == 0);
        for (int op = 0; op < 5; ++op) {
            assert(SDL_SetRenderDrawColor(ren, 0, 0, 0, 255) == 0 && SDL_RenderClear(ren) == 0);
            assert(SDL_SetRenderDrawColor(ren, 255, 255, 255, 255) == 0);
            switch (op) {
            case 0: assert(SDL_RenderFillRect(ren, &big) == 0); break;
            case 1: assert(SDL_RenderCopy(ren, t, NULL, &big) == 0); break;
            case 2: assert(SDL_RenderDrawLine(ren, -10, -10, w + 10, h + 10) == 0); break;
            case 3: assert(SDL_RenderDrawRect(ren, &big) == 0); break;
            default:
                assert(SDL_RenderDrawPoint(ren, -1, -1) == 0);
                assert(SDL_RenderDrawPoint(ren, w, h) == 0);
            }
            unsigned drawn = 0;
            for (int y = in.y; y < in.y + in.h; ++y) {
                for (int x = in.x; x < in.x + in.w; ++x) drawn += pixel(x, y) != 0;
            }
            assert(count_pixels(0) == 320 * 240 - drawn); /* none outside */
            if (op < 2) assert(drawn == (unsigned)(in.w * in.h));
            if (op == 2) assert(drawn > 0);
            if (op > 2) assert(drawn == 0);
        }
    }

    /* Clearing covers the borders too, as on the desktop. */
    assert(SDL_RenderClear(ren) == 0);
    assert(count_pixels(0xffffu) == 320 * 240);
    SDL_Quit();
}

static void test_texture_limits(void) {
    mock_reset();
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    SDL_Renderer *ren = SDL_CreateRenderer(SDL_CreateWindow("", 0, 0, 320, 240, 0), -1, 0);
    const Uint32 rgb565 = SDL_PIXELFORMAT_RGB565;

    assert(!SDL_CreateTexture(ren, 0, SDL_TEXTUREACCESS_STATIC, 1, 1));
    assert(!SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 0, 1));
    assert(!SDL_CreateTexture(ren, rgb565, 99, 1, 1));
    assert(!SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 1024, 257));

    /* The pool holds 512 KiB; freeing a texture makes its space usable. */
    SDL_Texture *half = SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 512, 256);
    SDL_Texture *rest = SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 512, 256);
    assert(half && rest);
    assert(!SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 1, 1));
    SDL_DestroyTexture(half);
    assert(SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 512, 256));

    /* Destroying the renderer frees every texture; 16 fit at once. */
    SDL_DestroyRenderer(ren);
    ren = SDL_CreateRenderer(SDL_CreateWindow("", 0, 0, 320, 240, 0), -1, 0);
    SDL_Texture *t = NULL;
    for (int i = 0; i < 16; ++i) {
        t = SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STREAMING, 4, 4);
        assert(t);
    }
    assert(!SDL_CreateTexture(ren, rgb565, SDL_TEXTUREACCESS_STATIC, 1, 1));

    /* Partial updates and locks; rectangles must lie inside the texture. */
    uint16_t px[2] = { 0x1111u, 0x2222u };
    SDL_Rect inside = { 1, 2, 2, 1 }, outside = { 3, 0, 2, 1 };
    void *locked = NULL;
    int pitch = 0;
    assert(SDL_UpdateTexture(t, &inside, px, 4) == 0);
    assert(SDL_LockTexture(t, &inside, &locked, &pitch) == 0);
    assert(pitch == 8 && ((uint16_t *)locked)[0] == 0x1111u && ((uint16_t *)locked)[1] == 0x2222u);
    assert(SDL_UpdateTexture(t, &outside, px, 4) == -1);
    assert(SDL_LockTexture(t, &outside, &locked, &pitch) == -1);
    assert(SDL_UpdateTexture(t, NULL, NULL, 4) == -1);

    /* Copy with a clipped source and an off-screen destination. */
    SDL_Rect src = { 1, 2, 9, 1 }, dst = { -1, 0, 3, 1 };
    assert(SDL_RenderCopy(ren, t, &src, &dst) == 0);
    assert(pixel(0, 0) == 0x2222u);
    src.x = 4;
    assert(SDL_RenderCopy(ren, t, &src, &dst) == 0); /* nothing left to copy */
    SDL_DestroyTexture(t);
    t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, 4, 4);
    assert(t && SDL_LockTexture(t, NULL, &locked, &pitch) == -1);
    SDL_Quit();
}

static void test_invalid_use(void) {
    mock_reset();
    SDL_Rect r = { 0, 0, 1, 1 };
    assert(!SDL_CreateWindow("", 0, 0, 320, 240, 0)); /* before SDL_Init */
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    assert(!SDL_CreateWindow("", 0, 0, 0, 240, 0));
    assert(!SDL_GetWindowSurface(NULL) && SDL_UpdateWindowSurface(NULL) == -1);
    assert(!SDL_CreateRenderer(NULL, -1, 0));
    assert(SDL_FillRect(NULL, NULL, 0) == -1 && SDL_BlitSurface(NULL, NULL, NULL, NULL) == -1);

    /* A destroyed renderer is refused everywhere. */
    SDL_Renderer *ren = SDL_CreateRenderer(SDL_CreateWindow("", 0, 0, 320, 240, 0), -1, 0);
    SDL_DestroyRenderer(ren);
    assert(SDL_RenderSetLogicalSize(ren, 1, 1) == -1);
    assert(SDL_RenderSetIntegerScale(ren, SDL_TRUE) == -1);
    assert(SDL_SetRenderDrawColor(ren, 0, 0, 0, 0) == -1);
    assert(SDL_RenderClear(ren) == -1);
    assert(SDL_RenderDrawPoint(ren, 0, 0) == -1);
    assert(SDL_RenderDrawLine(ren, 0, 0, 1, 1) == -1);
    assert(SDL_RenderDrawRect(ren, &r) == -1);
    assert(SDL_RenderFillRect(ren, &r) == -1);
    assert(!SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, 1, 1));
    assert(SDL_RenderCopy(ren, NULL, NULL, NULL) == -1);
    SDL_RenderPresent(ren);
    assert(mock_present_calls == 0);

    SDL_PixelFormat rgb888 = { .format = SDL_PIXELFORMAT_RGB888 };
    assert(SDL_MapRGB(&rgb888, 0x12, 0x34, 0x56) == 0x123456u);

    /* Audio needs a supported format, one open device and whole samples. */
    SDL_AudioSpec spec = { 8000, AUDIO_S16SYS, 1, 0, 0, 0, 0, NULL, NULL };
    mock_audio_open_rc = -1;
    assert(SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0) == 0);
    mock_audio_open_rc = 0;
    assert(SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0) == 1u);
    assert(SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0) == 0);
    assert(SDL_QueueAudio(1, &spec, 3) == -1);
    SDL_Quit(); /* closes the device */
    assert(mock_audio_closed == 1);
}

static void test_events_keymap_and_time(void) {
    mock_reset();
    assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) == 0);

    mock_ticks = 100;
    assert(SDL_GetTicks() == 100u);
    SDL_Delay(16);
    assert(SDL_GetTicks() == 116u);

    /* Custom remap: HOCO_A -> SDLK_LCTRL (Doom fire) */
    sdl2_hoco_set_button_key(HOCO_A, SDLK_LCTRL, SDL_SCANCODE_LCTRL);
    mock_buttons = HOCO_UP | HOCO_A;

    SDL_Event ev;
    assert(SDL_PollEvent(&ev) == 1);
    assert(ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_UP);
    assert(SDL_PollEvent(&ev) == 1);
    assert(ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_LCTRL);
    assert(SDL_PollEvent(&ev) == 0);

    int numkeys = 0;
    const Uint8 *ks = SDL_GetKeyboardState(&numkeys);
    assert(numkeys == SDL_NUM_SCANCODES);
    assert(ks[SDL_SCANCODE_UP] == 1 && ks[SDL_SCANCODE_LCTRL] == 1);

    /* Release + quit button */
    mock_buttons = HOCO_ON_VOL;
    assert(SDL_PollEvent(&ev) == 1 && ev.type == SDL_KEYUP && ev.key.keysym.sym == SDLK_UP);
    assert(SDL_PollEvent(&ev) == 1 && ev.type == SDL_KEYUP && ev.key.keysym.sym == SDLK_LCTRL);
    assert(SDL_PollEvent(&ev) == 1 && ev.type == SDL_QUIT);
    assert(SDL_PollEvent(&ev) == 0);

    /* A pin that is not a button on this board must not quit the app. */
    mock_buttons = 0;
    assert(SDL_PollEvent(&ev) == 0);
    mock_button_mask = (uint16_t)(0xffffu & ~(unsigned)HOCO_ON_VOL);
    mock_buttons = HOCO_ON_VOL;
    assert(SDL_PollEvent(&ev) == 0);

    /* The app may choose other quit buttons. */
    sdl2_hoco_set_quit_mask(HOCO_SELECT);
    mock_buttons = HOCO_SELECT;
    assert(SDL_PollEvent(&ev) == 1 && ev.type == SDL_QUIT);

    SDL_Quit();
}

static void test_audio_cb(void *userdata, Uint8 *stream, int len) {
    int16_t fill = *(int16_t *)userdata;
    int16_t *out = (int16_t *)stream;
    for (int i = 0; i < len / 2; ++i) out[i] = fill;
}

static void test_audio(void) {
    mock_reset();
    assert(SDL_Init(SDL_INIT_AUDIO) == 0);

    /* Reject unsupported rate */
    SDL_AudioSpec bad = { 44100, AUDIO_S16SYS, 1, 0, 256, 0, 0, NULL, NULL };
    assert(SDL_OpenAudioDevice(NULL, 0, &bad, NULL, 0) == 0);

    /* Queue mode */
    SDL_AudioSpec qspec = { 16000, AUDIO_S16SYS, 1, 0, 256, 0, 0, NULL, NULL };
    SDL_AudioSpec got;
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &qspec, &got, 0);
    assert(dev == 1u && got.freq == 16000 && mock_audio_open_rate == 16000);
    int16_t pcm[4] = { 10, -20, 30, -40 };
    assert(SDL_QueueAudio(dev, pcm, sizeof(pcm)) == 0);
    assert(SDL_GetQueuedAudioSize(dev) == 8u);

    /* The device opens paused, and plays the queue in order, then silence. */
    assert(mock_stream_cb == NULL);
    SDL_PauseAudioDevice(dev, 0);
    int16_t played[6] = { 1, 1, 1, 1, 1, 1 };
    mock_stream_cb(played, 3, mock_stream_user);
    assert(played[0] == 10 && played[1] == -20 && played[2] == 30);
    assert(SDL_GetQueuedAudioSize(dev) == 2u);
    mock_stream_cb(played, 6, mock_stream_user);
    assert(played[0] == -40 && played[1] == 0 && played[5] == 0);
    assert(SDL_GetQueuedAudioSize(dev) == 0u);

    /* A write that does not fit fails whole. Fill across the wrap point. */
    static int16_t block[2048];
    for (int i = 0; i < 2048; ++i) block[i] = (int16_t)(i + 1);
    assert(SDL_QueueAudio(dev, block, sizeof(block)) == 0);
    assert(SDL_QueueAudio(dev, pcm, 2) == -1);
    assert(strcmp(SDL_GetError(), "audio queue full") == 0);
    assert(SDL_GetQueuedAudioSize(dev) == sizeof(block));
    static int16_t wrapped[2048];
    mock_stream_cb(wrapped, 2048, mock_stream_user);
    assert(memcmp(wrapped, block, sizeof(block)) == 0);

    /* Pausing keeps the queue; clearing empties it. */
    assert(SDL_QueueAudio(dev, pcm, sizeof(pcm)) == 0);
    SDL_PauseAudioDevice(dev, 1);
    assert(mock_stream_cb == NULL && SDL_GetQueuedAudioSize(dev) == 8u);
    SDL_ClearQueuedAudio(dev);
    assert(SDL_GetQueuedAudioSize(dev) == 0u);
    SDL_LockAudioDevice(dev);
    SDL_UnlockAudioDevice(dev);
    SDL_CloseAudioDevice(dev);
    assert(mock_audio_closed == 1);

    /* Callback stream mode */
    int16_t tone = 1234;
    SDL_AudioSpec cspec = { 8000, AUDIO_S16SYS, 1, 0, 128, 0, 0, test_audio_cb, &tone };
    dev = SDL_OpenAudioDevice(NULL, 0, &cspec, NULL, 0);
    assert(dev == 1u && mock_stream_cb == NULL);
    SDL_PauseAudioDevice(dev, 0);
    assert(mock_stream_cb != NULL);
    int16_t out[8] = { 0 };
    mock_stream_cb(out, 8, mock_stream_user);
    assert(out[0] == 1234 && out[7] == 1234);
    SDL_PauseAudioDevice(dev, 1);
    assert(mock_stream_cb == NULL);
    SDL_CloseAudioDevice(dev);

    SDL_Quit();
}

int main(void) {
    test_lifecycle_and_surface();
    test_renderer_textures_and_scaling();
    test_fill_point_and_viewport();
    test_borders_stay_clear();
    test_texture_limits();
    test_invalid_use();
    test_events_keymap_and_time();
    test_audio();
    puts("sdl2_tests: all passed");
    return 0;
}
