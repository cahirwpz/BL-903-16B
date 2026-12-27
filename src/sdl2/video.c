/* Window, surface, renderer and textures, all drawn by the CPU in RGB565. */

#include "internal.h"

#include "hoco.h"
#include "SDL2/SDL.h"

#define SCREEN_W ((int)HOCO_WIDTH)
#define SCREEN_H ((int)HOCO_HEIGHT)
#define MAX_TEXTURES 16u
#define TEX_POOL_BYTES (512u * 1024u)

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

/* The given rectangle, or the whole w x h area if there is none. */
static SDL_Rect rect_or_all(const SDL_Rect *rect, int w, int h) {
    SDL_Rect all = { 0, 0, w, h };
    return rect ? *rect : all;
}

static int check_renderer(const SDL_Renderer *renderer) {
    if (renderer == &g_renderer && g_renderer.active) return 1;
    sdl2_set_error("invalid renderer");
    return 0;
}

static int check_window(const SDL_Window *window) {
    if (window == &g_window && g_window.active) return 1;
    sdl2_set_error("invalid window");
    return 0;
}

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

/* The renderer draws only inside its viewport, so that nothing spills into the
 * borders around a logical size. SDL_RenderClear() alone covers the screen. */
static SDL_Rect clip_to_viewport(const SDL_Renderer *r, const SDL_Rect *in) {
    const SDL_Rect *v = &r->viewport;
    int x0 = in->x > v->x ? in->x : v->x;
    int y0 = in->y > v->y ? in->y : v->y;
    int x1 = in->x + in->w < v->x + v->w ? in->x + in->w : v->x + v->w;
    int y1 = in->y + in->h < v->y + v->h ? in->y + in->h : v->y + v->h;
    SDL_Rect out = { x0, y0, x1 - x0, y1 - y0 }; /* empty if w or h <= 0 */
    return out;
}

static void draw_rect(const SDL_Renderer *r, int x, int y, int w, int h) {
    SDL_Rect rect = { x, y, w, h };
    SDL_Rect c = clip_to_viewport(r, &rect);
    fill_rect_raw(hoco_framebuffer(), SCREEN_W, SCREEN_W, SCREEN_H,
                  c.x, c.y, c.w, c.h, r->draw_color);
}

static void draw_pixel(const SDL_Renderer *r, uint16_t *fb, int x, int y) {
    const SDL_Rect *v = &r->viewport;
    if (x >= v->x && x < v->x + v->w && y >= v->y && y < v->y + v->h) {
        fb[y * SCREEN_W + x] = r->draw_color;
    }
}

void sdl2_video_init(void) {
    init_tex_pool();
    zero_bytes(&g_window, sizeof(g_window));
    zero_bytes(&g_renderer, sizeof(g_renderer));
    zero_bytes(g_textures, sizeof(g_textures));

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
}

void sdl2_video_quit(void) {
    zero_bytes(g_textures, sizeof(g_textures));
    g_renderer.active = 0;
    g_window.active = 0;
}

/* --- Window --- */

SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags) {
    (void)title;
    (void)x;
    (void)y;
    (void)flags;
    if (!sdl2_initialized) {
        sdl2_set_error("SDL not initialized");
        return NULL;
    }
    if (w <= 0 || h <= 0) {
        sdl2_set_error("invalid window size");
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
    if (!check_window(window)) return NULL;
    g_surface.pixels = hoco_framebuffer();
    return &g_surface;
}

int SDL_UpdateWindowSurface(SDL_Window *window) {
    if (!check_window(window)) return -1;
    if (hoco_present_checked() != 0) {
        sdl2_set_error("hoco_present failed");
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
        sdl2_set_error("invalid surface");
        return -1;
    }
    SDL_Rect r = rect_or_all(rect, dst->w, dst->h);
    fill_rect_raw((uint16_t *)dst->pixels, dst->pitch / 2, dst->w, dst->h,
                  r.x, r.y, r.w, r.h, (Uint16)color);
    return 0;
}

int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect,
                    SDL_Surface *dst, SDL_Rect *dstrect) {
    if (!src || !src->pixels || !dst || !dst->pixels) {
        sdl2_set_error("invalid surface");
        return -1;
    }
    SDL_Rect s = rect_or_all(srcrect, src->w, src->h);
    int sx = s.x, sy = s.y, sw = s.w, sh = s.h;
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
    if (!check_window(window)) return NULL;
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
    if (!check_renderer(renderer)) return -1;
    if (w < 0 || h < 0) {
        sdl2_set_error("invalid logical size");
        return -1;
    }
    renderer->logical_w = w;
    renderer->logical_h = h;
    update_viewport(renderer);
    return 0;
}

int SDL_RenderSetIntegerScale(SDL_Renderer *renderer, SDL_bool enable) {
    if (!check_renderer(renderer)) return -1;
    renderer->integer_scale = enable ? 1 : 0;
    update_viewport(renderer);
    return 0;
}

int SDL_SetRenderDrawColor(SDL_Renderer *renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a) {
    (void)a;
    if (!check_renderer(renderer)) return -1;
    renderer->draw_color = pack_rgb565(r, g, b);
    return 0;
}

int SDL_RenderClear(SDL_Renderer *renderer) {
    if (!check_renderer(renderer)) return -1;
    hoco_clear(renderer->draw_color);
    return 0;
}

int SDL_RenderDrawPoint(SDL_Renderer *renderer, int x, int y) {
    if (!check_renderer(renderer)) return -1;
    if (renderer->logical_w > 0 && renderer->logical_h > 0) {
        SDL_Rect r = { x, y, 1, 1 };
        SDL_Rect d = map_rect_to_screen(renderer, &r);
        if (d.w < 1) d.w = 1;
        if (d.h < 1) d.h = 1;
        draw_rect(renderer, d.x, d.y, d.w, d.h);
    } else {
        draw_pixel(renderer, hoco_framebuffer(), x, y);
    }
    return 0;
}

int SDL_RenderDrawLine(SDL_Renderer *renderer, int x1, int y1, int x2, int y2) {
    if (!check_renderer(renderer)) return -1;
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
        draw_pixel(renderer, fb, px1, py1);
        if (px1 == px2 && py1 == py2) break;
        int e2 = err * 2;
        if (e2 > -dy) { err -= dy; px1 += sx; }
        if (e2 < dx)  { err += dx; py1 += sy; }
    }
    return 0;
}

int SDL_RenderDrawRect(SDL_Renderer *renderer, const SDL_Rect *rect) {
    if (!check_renderer(renderer)) return -1;
    SDL_Rect r;
    if (rect) {
        r = map_rect_to_screen(renderer, rect);
    } else {
        r = renderer->viewport;
    }
    if (r.w <= 0 || r.h <= 0) return 0;
    draw_rect(renderer, r.x, r.y, r.w, 1);
    draw_rect(renderer, r.x, r.y + r.h - 1, r.w, 1);
    draw_rect(renderer, r.x, r.y, 1, r.h);
    draw_rect(renderer, r.x + r.w - 1, r.y, 1, r.h);
    return 0;
}

int SDL_RenderFillRect(SDL_Renderer *renderer, const SDL_Rect *rect) {
    if (!check_renderer(renderer)) return -1;
    SDL_Rect r = rect ? map_rect_to_screen(renderer, rect) : renderer->viewport;
    draw_rect(renderer, r.x, r.y, r.w, r.h);
    return 0;
}

static int valid_texture_format(Uint32 format) {
    return format == SDL_PIXELFORMAT_RGB565 ||
           format == SDL_PIXELFORMAT_RGB555 ||
           format == SDL_PIXELFORMAT_RGB888 ||
           format == SDL_PIXELFORMAT_ARGB8888;
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *renderer, Uint32 format, int access, int w, int h) {
    if (!check_renderer(renderer)) return NULL;
    if (!valid_texture_format(format) || w <= 0 || h <= 0) {
        sdl2_set_error("unsupported texture format or size");
        return NULL;
    }
    /* TARGET works as STATIC: ports such as doomgeneric ask for it but never
     * render to the texture. */
    if (access != SDL_TEXTUREACCESS_STATIC &&
        access != SDL_TEXTUREACCESS_STREAMING &&
        access != SDL_TEXTUREACCESS_TARGET) {
        sdl2_set_error("invalid texture access");
        return NULL;
    }
    /* Divide, because w * h may overflow. */
    if ((uint32_t)h > TEX_POOL_BYTES / 2u / (uint32_t)w) {
        sdl2_set_error("texture exceeds pool size");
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
        sdl2_set_error("too many textures");
        return NULL;
    }
    uint32_t bytes = pixels * 2u;
    uint32_t aligned = (bytes + 15u) & ~15u;
    uint32_t offset = 0;
    if (pool_alloc(bytes, &offset) != 0) {
        sdl2_set_error("texture pool exhausted");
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

/* The part of the texture to access; fails if it is not all inside. */
static int texture_area(const SDL_Texture *texture, const SDL_Rect *rect, SDL_Rect *area) {
    *area = rect_or_all(rect, texture->w, texture->h);
    if (area->x >= 0 && area->y >= 0 && area->w > 0 && area->h > 0 &&
        area->x + area->w <= texture->w && area->y + area->h <= texture->h) {
        return 1;
    }
    sdl2_set_error("texture rect out of bounds");
    return 0;
}

int SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch) {
    if (!texture || !texture->active || !pixels || pitch <= 0) {
        sdl2_set_error("invalid texture update");
        return -1;
    }
    SDL_Rect r;
    if (!texture_area(texture, rect, &r)) return -1;

    const uint8_t *src_bytes = (const uint8_t *)pixels;
    for (int row = 0; row < r.h; ++row) {
        uint16_t *dst = texture->pixels + (r.y + row) * texture->w + r.x;
        const uint8_t *srow = src_bytes + row * pitch;
        if (texture->format == SDL_PIXELFORMAT_RGB565) {
            const uint16_t *s16 = (const uint16_t *)srow;
            for (int col = 0; col < r.w; ++col) {
                dst[col] = s16[col];
            }
        } else if (texture->format == SDL_PIXELFORMAT_RGB555) {
            const uint16_t *s16 = (const uint16_t *)srow;
            for (int col = 0; col < r.w; ++col) {
                dst[col] = unpack_rgb555_to_565(s16[col]);
            }
        } else {
            const uint32_t *s32 = (const uint32_t *)srow;
            for (int col = 0; col < r.w; ++col) {
                dst[col] = unpack_xrgb8888_to_565(s32[col]);
            }
        }
    }
    return 0;
}

int SDL_LockTexture(SDL_Texture *texture, const SDL_Rect *rect, void **pixels, int *pitch) {
    if (!texture || !texture->active || !pixels || !pitch) {
        sdl2_set_error("invalid lock");
        return -1;
    }
    if (texture->format != SDL_PIXELFORMAT_RGB565) {
        sdl2_set_error("LockTexture requires RGB565");
        return -1;
    }
    SDL_Rect r;
    if (!texture_area(texture, rect, &r)) return -1;
    *pixels = texture->pixels + r.y * texture->w + r.x;
    *pitch = texture->w * 2;
    return 0;
}

void SDL_UnlockTexture(SDL_Texture *texture) {
    (void)texture;
}

int SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture,
                   const SDL_Rect *srcrect, const SDL_Rect *dstrect) {
    if (!check_renderer(renderer)) return -1;
    if (!texture || !texture->active) {
        sdl2_set_error("invalid texture");
        return -1;
    }
    SDL_Rect s = rect_or_all(srcrect, texture->w, texture->h);
    int sx = s.x, sy = s.y, sw = s.w, sh = s.h;
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > texture->w) sw = texture->w - sx;
    if (sy + sh > texture->h) sh = texture->h - sy;
    if (sw <= 0 || sh <= 0) return 0;

    SDL_Rect dst = dstrect ? map_rect_to_screen(renderer, dstrect) : renderer->viewport;
    if (dst.w <= 0 || dst.h <= 0) return 0;

    SDL_Rect visible = clip_to_viewport(renderer, &dst);
    int x0 = visible.x, y0 = visible.y;
    int x1 = x0 + visible.w, y1 = y0 + visible.h;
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
