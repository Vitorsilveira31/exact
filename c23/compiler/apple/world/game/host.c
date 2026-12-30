// apple/world/src/rendered.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "../world.h"
#include "metal.h"
#include "store.h"
#include <math.h>
#if EXACT_WORLD_VECTOR_SWARM
#include "../../../surface/vector-swarm/host.h"
#define GAME(name) swarm_host_##name
typedef struct swarm_host game_host;
#elif EXACT_WORLD_PLANT_LIFE
#include "../../../surface/plant-life/host.h"
#include "../../../surface/plant-life/sound.h"
#define GAME(name) plant_host_##name
typedef struct plant_host game_host;
static const uint8_t assets[] = {
#embed EXACT_WORLD_ASSETS
};
#else
#include "../../../surface/chronobounce/host.h"

#define GAME(name) chrono_host_##name
typedef struct chrono_host game_host;
#endif

struct game {
    world_host *owner;
    game_host *session;
    struct game_store *store;
    uint64_t submission;
    bool loaded, indirect;
};

static void report(world_host *h, const char *error) {
    if (!error) return;
    world_refuse(h, error);
    world_signal(h);
}

static void publish(world_host *h, struct game *g) {
    struct game_text record = GAME(record)(g->session);
    if (record.length) world_publish(h, record.at, record.length);
#if EXACT_WORLD_PLANT_LIFE
    report(h, plant_host_record_error(g->session));
    struct plant_haptic cues[32];
    size_t count = plant_host_haptics(g->session, cues, 32);
    if (count) {
        pthread_mutex_lock(&h->mutex);
        for (size_t i = 0; i < count && h->haptic_count < 32; ++i)
            h->haptics[h->haptic_count++] = (ExactWorldHaptic){cues[i].kind, cues[i].intensity, cues[i].sharpness};
        pthread_mutex_unlock(&h->mutex);
        world_signal(h);
    }
#endif
}

static const char *mount_store(world_host *h, struct game *g) {
    if (!h->directory.bytes) return nullptr;
    if (memchr(h->directory.bytes, 0, h->directory.length))
        return "world save directory contains a null byte";
    const char *error = game_store_open(&g->store, h->directory.bytes, h->product->name);
    if (error) return error;
    uint8_t *bytes;
    size_t length;
    error = game_store_load(g->store, &bytes, &length);
    if (error || !bytes) return error;
    if (!GAME(load)(g->session, world_wall(h), bytes, length)) {
        report(h, "invalid hosted save envelope; keep the original aside and start fresh");
        report(h, game_store_aside(g->store, bytes, length));
    }
    free(bytes);
    return nullptr;
}

static const char *open_game(world_host *h, void **out) {
    struct game *g = heap_allocate(sizeof *g);
    *out = g;
    g->owner = h;
    g->session = GAME(new)();
    if (!g->session) return "could not open the game session";
    g->indirect = world_metal_indirect(h->metal);
#if EXACT_WORLD_VECTOR_SWARM
    swarm_host_indirect(g->session, g->indirect);
#elif EXACT_WORLD_PLANT_LIFE
    const char *failure = plant_host_assets(g->session, assets, sizeof assets, world_metal_astc(h->metal));
    if (failure) return failure;
#endif
    const char *error = mount_store(h, g);
    if (error) return error;
    g->loaded = true;
#if EXACT_WORLD_PLANT_LIFE
    struct plant_audio_stream *stream = plant_host_audio(g->session);
    if (stream) {
        ExactWorldAudioHandle *audio = heap_allocate(sizeof *audio);
        atomic_init(&audio->references, 1);
        audio->context = stream;
        audio->configure = plant_audio_configure;
        audio->render = plant_audio_render;
        audio->pause = plant_audio_pause;
        audio->drop = plant_audio_drop;
        pthread_mutex_lock(&h->mutex);
        h->audio = audio;
        audio->pause(stream, 2, !h->visible);
        audio->pause(stream, 4, h->suspended);
        pthread_mutex_unlock(&h->mutex);
        world_signal(h);
    }
#endif
    publish(h, g);
    return nullptr;
}

static void save_game(struct game *g, uint64_t wall) {
    if (!wall || !g->store || !g->loaded) return;
    uint8_t *bytes;
    size_t length;
    if (!GAME(save)(g->session, wall, &bytes, &length)) {
        report(g->owner, "could not encode the game's save");
        return;
    }
    report(g->owner, game_store_keep(g->store, bytes, length));
    free(bytes);
}

static void transition(world_host *h, void *state, bool hidden, uint64_t suspend, uint64_t wall) {
    (void)h;
    struct game *g = state;
    if (hidden) GAME(away)(g->session, wall);
    else GAME(return)(g->session, wall);
    if (suspend) save_game(g, suspend);
}

static void close_game(void *state) {
    struct game *g = state;
    pthread_mutex_lock(&g->owner->mutex);
    uint64_t closing = g->owner->closing;
    pthread_mutex_unlock(&g->owner->mutex);
    save_game(g, closing);
    game_store_close(g->store);
    if (g->session) GAME(drop)(g->session);
    heap_release(g);
}

static size_t occupancy(void *state, size_t *bytes) {
    return GAME(pending)(((struct game *)state)->session, bytes);
}

static void refused_command(world_host *h, struct game_text text) {
#if EXACT_WORLD_PLANT_LIFE
    (void)text;
    report(h, "input queue full; retry after a tick");
#else
    uint8_t origin;
    text = game_text_trim(game_read_origin(text, &origin));
#if EXACT_WORLD_VECTOR_SWARM
    static const char before[] = "unknown vector-swarm command \"";
    static const char after[] = "\"; use pulse, spawn, toggle_blur, or reset";
#else
    static const char before[] = "unknown chronobounce command \"";
    static const char after[] = "\"; use aim_left, aim_right, fire, rewind, or reset";
#endif
    char *out = heap_allocate(sizeof before + sizeof after + 6 * (size_t)text.length);
    size_t n = sizeof before - 1;
    memcpy(out, before, n);
    for (uint32_t i = 0; i < text.length; ++i) {
        uint8_t byte = text.at[i];
        if (byte == '\n' || byte == '\r' || byte == '\t' || !byte) {
            out[n++] = '\\';
            out[n++] = byte == '\n' ? 'n' : byte == '\r' ? 'r' : byte == '\t' ? 't' : '0';
        } else if (byte < 32 || byte == 127) {
            const char *digits = "0123456789abcdef";
            out[n++] = '\\';
            out[n++] = 'u';
            out[n++] = '{';
            if (byte >= 16) out[n++] = digits[byte >> 4];
            out[n++] = digits[byte & 15];
            out[n++] = '}';
        } else {
            if (byte == '"' || byte == '\\') out[n++] = '\\';
            out[n++] = byte;
        }
    }
    memcpy(out + n, after, sizeof after);
    world_refuse_text(h, (struct world_text){out, n + sizeof after - 1});
    world_signal(h);
#endif
}

#if EXACT_WORLD_VECTOR_SWARM
static int32_t units(double points) {
    double v = points * 64;
    double whole = floor(v);
    if (whole >= INT32_MAX) return INT32_MAX;
    if (whole < INT32_MIN) return INT32_MIN;
    return (int32_t)whole + (v - whole >= 0.5);
}
#endif

static void input(world_host *h, void *state, const struct world_event *event) {
    struct game *g = state;
    if (event->kind == WORLD_POST) {
        struct game_text text = {event->text.bytes, (uint32_t)event->text.length};
        if (!GAME(post)(g->session, event->stamp, text)) refused_command(h, text);
#if EXACT_WORLD_PLANT_LIFE
    } else if (event->kind == WORLD_HID) {
        struct game_text code = {event->text.bytes, (uint32_t)event->text.length};
        if (!plant_host_key(g->session, event->stamp, code, event->down))
            report(h, "input queue full; retry after a tick");
#endif
    } else if (event->kind == WORLD_FOCUS) {
        if (!GAME(focus)(g->session, event->stamp, event->down))
            report(h, "input queue full; retry after a tick");
        else if (!event->down) save_game(g, event->wall);
    } else if (event->kind == WORLD_POINTER && (!__builtin_isfinite(event->x) || !__builtin_isfinite(event->y))) {
        report(h, "supply finite pointer coordinates and scale for the mounted view");
#if EXACT_WORLD_VECTOR_SWARM
    } else if (event->kind == WORLD_POINTER) {
        pthread_mutex_lock(&h->mutex);
        struct world_view view = h->view;
        pthread_mutex_unlock(&h->mutex);
        struct game_pointer p = {
            .position = {units(event->x), units(event->y)},
            .view_size = {units(view.width / view.scale), units(view.height / view.scale)},
            .phase = event->phase,
        };
        if (!swarm_host_pointer(g->session, event->stamp, p)) report(h, "input queue full; retry after a tick");
#endif
    }
}

static const char *draw(world_host *h, void *state, const struct world_view *view, struct world_next *next) {
    struct game *g = state;
    struct game_view target = {
        .width = view->width, .height = view->height, .format = GAME_BGRA8_UNORM,
        .generation = 1, .submission = ++g->submission, .indirect = g->indirect,
    };
    GAME(scale)(&target, view->scale, view->thermal);
    struct game_frame frame = {};
    const char *error = GAME(frame)(g->session, &frame, target, view->uptime);
    if (!error) error = world_metal_frame(h->metal, &frame);
    game_frame_drop(&frame);
    if (error) return error;
    publish(h, g);
    next->frame = true;
    return nullptr;
}

const struct world_product world_game = {
    .name = "world",
    .open = open_game, .input = input, .draw = draw, .close = close_game,
    .transition = transition, .pending = occupancy,
};
#endif
