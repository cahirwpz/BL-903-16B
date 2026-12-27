/* One mono 16-bit audio device, fed by a callback or by SDL_QueueAudio(). */

#include "internal.h"

#include "hoco.h"
#include "SDL2/SDL.h"

#define AUDIO_QUEUE_CAP 2048u /* samples; a power of two */

static int g_audio_open;
static int g_audio_paused;
static SDL_AudioCallback g_audio_cb;
static void *g_audio_userdata;
static int16_t g_audio_queue[AUDIO_QUEUE_CAP];
static uint32_t g_audio_queue_in; /* free-running counters */
static uint32_t g_audio_queue_out;

void sdl2_audio_init(void) {
    g_audio_open = 0;
    g_audio_paused = 1;
    g_audio_cb = NULL;
    g_audio_userdata = NULL;
}

void sdl2_audio_quit(void) {
    SDL_CloseAudioDevice(1);
}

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
    if (!sdl2_initialized || iscapture || !desired || g_audio_open) {
        sdl2_set_error("invalid audio open");
        return 0;
    }
    if (desired->format != AUDIO_S16SYS || desired->channels != 1 ||
        (desired->freq != 8000 && desired->freq != 16000)) {
        sdl2_set_error("unsupported audio spec (need mono S16 8000/16000 Hz)");
        return 0;
    }
    if (hoco_audio_open((uint32_t)desired->freq) != 0) {
        sdl2_set_error("hoco_audio_open failed");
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
        sdl2_set_error("invalid audio queue");
        return -1;
    }
    uint32_t count = len / 2u;
    if (count > AUDIO_QUEUE_CAP - (g_audio_queue_in - g_audio_queue_out)) {
        sdl2_set_error("audio queue full"); /* all or nothing, never a partial write */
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
