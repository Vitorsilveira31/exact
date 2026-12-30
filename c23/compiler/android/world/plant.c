// game/android/surface-ffi/src/{aaudio,stream}.rs and game/host/src/output.rs
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include <aaudio/AAudio.h>
#include <stdatomic.h>
#include <stdlib.h>

enum { CHUNK = 512, PAUSE_OS_AUDIO = 8, INITIAL_RETRY = 100000000, MAX_RETRY = 2000000000 };

struct plant_sound {
    const struct world_callbacks *host;
    struct plant_audio_stream *mixer;
    AAudioStream *stream;
    uint32_t rate;
    float left[CHUNK], right[CHUNK];
    atomic_bool disconnected;
    bool started;
    uint64_t retry_at, backoff;
};

static aaudio_data_callback_result_t render(AAudioStream *, void *context, void *audio, int32_t frames) {
    struct plant_sound *s = context;
    float *out = audio;
    while (frames > 0) {
        uint32_t n = frames < CHUNK ? frames : CHUNK;
        if (plant_audio_render(s->mixer, s->left, s->right, n, s->rate))
            atomic_store_explicit(&s->disconnected, true, memory_order_release);
        for (uint32_t i = 0; i < n; i++) {
            *out++ = s->left[i];
            *out++ = s->right[i];
        }
        frames -= n;
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void disconnected(AAudioStream *, void *context, aaudio_result_t) {
    struct plant_sound *s = context;
    atomic_store_explicit(&s->disconnected, true, memory_order_release);
    s->host->wake(s->host->context);
}

static bool connect_stream(struct plant_sound *s) {
    AAudioStreamBuilder *builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK)
        return false;
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setDataCallback(builder, render, s);
    AAudioStreamBuilder_setErrorCallback(builder, disconnected, s);
    AAudioStream *stream = nullptr;
    aaudio_result_t status = AAudioStreamBuilder_openStream(builder, &stream);
    AAudioStreamBuilder_delete(builder);
    if (status != AAUDIO_OK)
        return false;
    s->stream = stream;
    s->rate = AAudioStream_getSampleRate(stream);
    return plant_audio_configure(s->mixer, s->rate);
}

static void close_stream(struct plant_sound *s) {
    plant_audio_pause(s->mixer, PAUSE_OS_AUDIO, true);
    if (s->stream) {
        AAudioStream_requestStop(s->stream);
        // AAudio joins the callbacks before this state can be reused or freed.
        AAudioStream_close(s->stream);
        s->stream = nullptr;
    }
    s->started = false;
    atomic_store_explicit(&s->disconnected, false, memory_order_release);
}

struct plant_sound *plant_sound_open(struct plant_host *simulation, const struct world_callbacks *host) {
    struct plant_sound *s = calloc(1, sizeof *s);
    if (s) {
        s->host = host;
        s->mixer = plant_host_audio(simulation);
        s->backoff = INITIAL_RETRY;
        plant_audio_pause(s->mixer, PAUSE_OS_AUDIO, true);
    }
    return s;
}

void plant_sound_poll(struct plant_sound *s, bool foreground, uint64_t now) {
    if (atomic_load_explicit(&s->disconnected, memory_order_acquire)) {
        close_stream(s);
        s->backoff = INITIAL_RETRY;
        s->retry_at = 0;
    }
    if (!foreground) {
        if (s->started) {
            plant_audio_pause(s->mixer, PAUSE_OS_AUDIO, true);
            AAudioStream_requestPause(s->stream);
            s->started = false;
        }
        return;
    }
    if (s->started || now < s->retry_at)
        return;
    if (s->stream || connect_stream(s)) {
        plant_audio_pause(s->mixer, PAUSE_OS_AUDIO, false);
        if (AAudioStream_requestStart(s->stream) == AAUDIO_OK) {
            s->started = true;
            s->backoff = INITIAL_RETRY;
            s->retry_at = 0;
            return;
        }
    }
    close_stream(s);
    s->retry_at = now + s->backoff;
    s->backoff = s->backoff * 2 > MAX_RETRY ? MAX_RETRY : s->backoff * 2;
}

void plant_sound_close(struct plant_sound *s) {
    if (!s)
        return;
    close_stream(s);
    plant_audio_drop(s->mixer);
    free(s);
}

// game/android/src/{keys,input}.rs
static const struct game_text physical[] = {
    [7] = GAME_TEXT("Digit0"),
    GAME_TEXT("Digit1"),
    GAME_TEXT("Digit2"),
    GAME_TEXT("Digit3"),
    GAME_TEXT("Digit4"),
    GAME_TEXT("Digit5"),
    GAME_TEXT("Digit6"),
    GAME_TEXT("Digit7"),
    GAME_TEXT("Digit8"),
    GAME_TEXT("Digit9"),
    [19] = GAME_TEXT("ArrowUp"),
    GAME_TEXT("ArrowDown"),
    GAME_TEXT("ArrowLeft"),
    GAME_TEXT("ArrowRight"),
    [29] = GAME_TEXT("KeyA"),
    GAME_TEXT("KeyB"),
    GAME_TEXT("KeyC"),
    GAME_TEXT("KeyD"),
    GAME_TEXT("KeyE"),
    GAME_TEXT("KeyF"),
    GAME_TEXT("KeyG"),
    GAME_TEXT("KeyH"),
    GAME_TEXT("KeyI"),
    GAME_TEXT("KeyJ"),
    GAME_TEXT("KeyK"),
    GAME_TEXT("KeyL"),
    GAME_TEXT("KeyM"),
    GAME_TEXT("KeyN"),
    GAME_TEXT("KeyO"),
    GAME_TEXT("KeyP"),
    GAME_TEXT("KeyQ"),
    GAME_TEXT("KeyR"),
    GAME_TEXT("KeyS"),
    GAME_TEXT("KeyT"),
    GAME_TEXT("KeyU"),
    GAME_TEXT("KeyV"),
    GAME_TEXT("KeyW"),
    GAME_TEXT("KeyX"),
    GAME_TEXT("KeyY"),
    GAME_TEXT("KeyZ"),
    [57] = GAME_TEXT("AltLeft"),
    GAME_TEXT("AltRight"),
    GAME_TEXT("ShiftLeft"),
    GAME_TEXT("ShiftRight"),
    GAME_TEXT("Tab"),
    GAME_TEXT("Space"),
    [66] = GAME_TEXT("Enter"),
    GAME_TEXT("Backspace"),
    [111] = GAME_TEXT("Escape"),
    [113] = GAME_TEXT("ControlLeft"),
    GAME_TEXT("ControlRight"),
};

const char *plant_key(struct plant_keys *keys, struct plant_host *simulation, const struct world_event *event,
                      bool focused) {
    int32_t code = event->key.code;
    if ((uint32_t)code >= sizeof physical / sizeof *physical || !physical[code].at)
        return nullptr;
    size_t holds = 0, index = keys->count;
    for (size_t i = 0; i < keys->count; i++) {
        struct plant_contact c = keys->items[i];
        if (c.code == code) {
            holds++;
            if (c.device == event->device && c.scan == event->key.scan)
                index = i;
        }
    }
    // A key remains down until the last keyboard that pressed it releases it.
    bool down = event->key.phase == WORLD_DOWN;
    if (down) {
        if (!focused || index < keys->count)
            return nullptr;
        if (!holds && plant_host_pending(simulation, nullptr) + keys->held + 2 > 64)
            return nullptr;
        if (keys->count == keys->capacity) {
            if (keys->capacity > SIZE_MAX / 2 / sizeof *keys->items)
                return "Too many Android key contacts.";
            size_t capacity = keys->capacity ? keys->capacity * 2 : 8;
            void *items = realloc(keys->items, capacity * sizeof *keys->items);
            if (!items)
                return "Cannot reserve the Android key contacts.";
            keys->items = items;
            keys->capacity = capacity;
        }
        keys->items[keys->count++] = (struct plant_contact){code, event->device, event->key.scan};
        if (holds)
            return nullptr;
        keys->held++;
    } else {
        if (index == keys->count)
            return nullptr;
        keys->items[index] = keys->items[--keys->count];
        if (holds > 1)
            return nullptr;
        keys->held--;
    }
    return plant_host_key(simulation, event->input_ns, physical[code], down)
               ? nullptr
               : "Cannot queue an Android keyboard event.";
}

void plant_publish(struct plant_host *simulation, const struct world_callbacks *host) {
    struct plant_haptic cues[32];
    struct world_haptic out[32];
    size_t count = plant_host_haptics(simulation, cues, 32);
    for (size_t i = 0; i < count; i++)
        out[i] = (struct world_haptic){cues[i].kind, cues[i].intensity, cues[i].sharpness};
    if (count)
        host->haptics(host->context, out, count);
}
#endif
