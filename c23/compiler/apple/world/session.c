// apple/world/src/{ffi,lib,host}.rs and game/surface/src/lib.rs
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL || EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "world.h"
#include "metal.h"
#include <math.h>
#include <stdio.h>
#include <time.h>

static const struct world_product *find_surface(const uint8_t *name, size_t length) {
    const struct world_product *table[] = {
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
        &world_game,
#endif
#if EXACT_WORLD_METER
        &world_meter,
#endif
#if EXACT_WORLD_TERMINAL
        &world_terminal,
#endif
    };
    for (size_t i = 0; i < sizeof table / sizeof *table; ++i) {
        if (strlen(table[i]->name) == length && !memcmp(name, table[i]->name, length)) return table[i];
    }
    return nullptr;
}

static bool dimensions(uint32_t width, uint32_t height, float scale, struct world_view *view) {
    view->scale = scale > 0 && isfinite(scale) ? scale : 1;
    view->width = width > 8192 ? 8192 : width ? width : 1;
    view->height = height > 8192 ? 8192 : height ? height : 1;
    return isfinite(view->width / view->scale) && isfinite(view->height / view->scale);
}

void exact_world_resize(world_host *h, uint32_t width, uint32_t height, float scale) {
    struct world_view view;
    if (!h || !h->metal || !pthread_main_np() || !dimensions(width, height, scale, &view)) return;
    world_metal_resize(h->metal, view.width, view.height);
    pthread_mutex_lock(&h->mutex);
    h->view.width = view.width;
    h->view.height = view.height;
    h->view.scale = view.scale;
    world_request_locked(h);
    pthread_mutex_unlock(&h->mutex);
}

void exact_world_set_safe_area(world_host *h, float top, float right, float bottom, float left) {
    if (!h) return;
    float insets[] = {top, right, bottom, left};
    pthread_mutex_lock(&h->mutex);
    for (unsigned i = 0; i < 4; ++i)
        h->view.safe[i] = insets[i] > 0 && isfinite(insets[i]) ? insets[i] : 0;
    world_request_locked(h);
    pthread_mutex_unlock(&h->mutex);
}

uint64_t world_wall(const world_host *h) {
    uint64_t continuous = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
    uint64_t elapsed = continuous > h->launch_continuous ? continuous - h->launch_continuous : 0;
    return UINT64_MAX - elapsed < h->launch_wall ? UINT64_MAX : elapsed + h->launch_wall;
}

static void visibility(world_host *h, bool visible, bool interrupted) {
    if (!h) return;
    pthread_mutex_lock(&h->mutex);
    if (!visible && h->visible && !h->suspended) h->away = world_wall(h);
    if (interrupted && !visible && !h->suspended) h->suspend_save = world_wall(h);
    if (interrupted) h->suspended = !visible;
    else h->visible = visible;
    h->hidden_since_draw |= !visible;
    world_request_locked(h);
    pthread_mutex_unlock(&h->mutex);
    ExactWorldAudioHandle *audio = exact_world_audio_retain(h);
    if (audio) {
        audio->pause(audio->context, interrupted ? 4 : 2, !visible);
        exact_world_audio_release(audio);
    }
}

void exact_world_set_visible(world_host *h, bool visible) {
    visibility(h, visible, false);
}

void exact_world_set_suspended(world_host *h, bool suspended) {
    visibility(h, !suspended, true);
}

bool exact_world_set_pressure(world_host *h, uint8_t memory, uint8_t thermal) {
    if (!h || memory > 3 || thermal > 3) return false;
    pthread_mutex_lock(&h->mutex);
    bool live = !h->closed && !h->ended;
    if (live) {
        h->view.thermal = thermal;
        h->pressure = memory > thermal ? memory : thermal;
        world_request_locked(h);
    }
    pthread_mutex_unlock(&h->mutex);
    return live;
}

void world_request(void *context) {
    world_host *h = context;
    pthread_mutex_lock(&h->mutex);
    world_request_locked(h);
    pthread_mutex_unlock(&h->mutex);
}

uint64_t exact_world_frame_count(world_host *h) {
    if (!h) return 0;
    pthread_mutex_lock(&h->mutex);
    uint64_t frames = h->frames;
    pthread_mutex_unlock(&h->mutex);
    return frames;
}

bool exact_world_ended(world_host *h) {
    if (!h) return false;
    pthread_mutex_lock(&h->mutex);
    bool ended = h->ended && !h->message_count;
    pthread_mutex_unlock(&h->mutex);
    return ended;
}

// Swift and the frame thread hold one reference each. Neither waits for the other.
static void release_host(world_host *h) {
    if (atomic_fetch_sub(&h->references, 1) != 1) return;
    if (h->metal) world_metal_close(h->metal);
    exact_world_audio_release(h->audio);
    world_dispose_batch(&h->batch);
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
    for (size_t i = 0; i < h->key_count; ++i) heap_release(h->keys[i].bytes);
    heap_release(h->keys);
    heap_release(h->published.bytes);
#endif
    for (size_t i = 0; i < h->message_count; ++i) heap_release(h->messages[i].bytes);
    for (size_t i = 0; i < h->refusal_count; ++i) heap_release(h->refusals[i].bytes);
    heap_release(h->directory.bytes);
    heap_release(h->args.bytes);
    heap_release(h->description.bytes);
    heap_release(h->record.bytes);
    if (h->release) h->release(h->context);
    pthread_cond_destroy(&h->changed);
    pthread_mutex_destroy(&h->mutex);
    heap_release(h);
}

void exact_world_close(world_host *h) {
    if (!h) return;
    pthread_mutex_lock(&h->mutex);
    h->closing = world_wall(h);
    h->closed = true;
    pthread_cond_signal(&h->changed);
    pthread_mutex_unlock(&h->mutex);
    release_host(h);
}

struct timeline {
    uint64_t first, previous;
    struct world_next next;
    bool read;
};

static uint64_t uptime(void) {
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

// Retake the input and view snapshots after each wake. Pressure can change while a draw is due.
static bool wait_for_work(world_host *h, const struct timeline *time) {
    while (!h->closed) {
        uint64_t now = uptime();
        bool hidden = !h->visible || h->suspended;
        bool immediate = h->requested || h->batch.count;
        if (!immediate && (hidden || (!time->next.frame && !time->next.due))) {
            pthread_cond_wait(&h->changed, &h->mutex);
            continue;
        }
        unsigned hz = h->pressure == 3 ? 15 : h->pressure == 2 ? 30 : 120;
        uint64_t due = time->previous + 1000000000 / hz;
        if (!immediate && !time->next.frame && time->first + time->next.due > due)
            due = time->first + time->next.due;
        if (hidden || now >= due) return true;
        uint64_t ns = due - now;
        struct timespec interval = {.tv_sec = ns / 1000000000, .tv_nsec = ns % 1000000000};
        pthread_cond_timedwait_relative_np(&h->changed, &h->mutex, &interval);
    }
    return false;
}

static const char *run(world_host *h) {
    struct timeline time = {};
    pthread_mutex_lock(&h->mutex);
    h->ready = true;
    if (h->product->pending)
        h->pending_count = h->product->pending(h->state, &h->pending_bytes);
    while (true) {
        bool closing = !wait_for_work(h, &time);
        if (closing && !h->product->transition) break;
        struct world_view view = h->view;
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
        struct world_text args = {};
        if (h->fresh) args = world_copy(h->args.bytes, h->args.length);
#endif
        bool hidden = !h->visible || h->suspended;
        bool release_held = h->hidden_since_draw;
        uint64_t away = h->away;
        uint64_t save = h->suspend_save;
        h->suspend_save = 0;
        bool due = h->requested;
        struct world_batch batch = h->batch;
        h->batch = (struct world_batch){};
        h->pending_count += batch.count;
        h->pending_bytes += batch.bytes;
        h->hidden_since_draw = h->requested = h->fresh = false;
        if (!hidden && h->stopped_reading) {
            if (time.read && view.read) {
                view.read = false;
                h->requested = true;
            }
            h->stopped_reading = false;
        }
        pthread_mutex_unlock(&h->mutex);

        const char *error = nullptr;
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
        if (args.bytes) error = world_apply_args(h, args);
        heap_release(args.bytes);
#endif
        due |= world_take_batch(h, &batch, hidden, release_held);
        world_dispose_batch(&batch);
        if (error) return error;
        if (h->product->transition) {
            if (release_held || hidden) h->product->transition(h, h->state, true, save, away);
            if (!hidden) h->product->transition(h, h->state, false, 0, world_wall(h));
        }
        if (closing) return nullptr;
        uint64_t now = uptime();
        bool scheduled = time.next.frame || (time.next.due && now - time.first >= time.next.due);
        bool presented = false;
        if (!hidden && h->argued && (due || scheduled)) {
            if (!time.first) time.first = now;
            time.previous = now;
            time.read = view.read;
            view.now = now - time.first;
            view.uptime = now;
            time.next = (struct world_next){};
            error = h->product->draw(h, h->state, &view, &time.next);
            if (error) return error;
            presented = world_metal_presented(h->metal);
            if (!presented) time.next.frame = true;
        }
        pthread_mutex_lock(&h->mutex);
        h->pending_count = h->pending_bytes = 0;
        if (h->product->pending)
            h->pending_count = h->product->pending(h->state, &h->pending_bytes);
        if (presented) ++h->frames;
    }
    pthread_mutex_unlock(&h->mutex);
    return nullptr;
}

static void *worker(void *context) {
    pthread_setname_np("exact-world");
    world_host *h = context;
    const char *error = h->product->open(h, &h->state);
    if (!error) error = run(h);
    if (error) world_refuse(h, error);
    if (h->state) h->product->close(h->state);
    pthread_mutex_lock(&h->mutex);
    h->ended = true;
    bool wake = !h->closed;
    pthread_mutex_unlock(&h->mutex);
    if (wake) world_signal(h);
    release_host(h);
    return nullptr;
}

static world_host *refused(world_host *h, const char *message) {
    world_refuse(h, message);
    h->ended = true;
    h->product = nullptr;
    return h;
}

world_host *exact_world_mount(const uint8_t *name, size_t length, const uint8_t *dir, size_t dir_length,
                              void *layer, uint32_t width, uint32_t height, float scale, uintptr_t context,
                              ExactWorldWakeFn signal, ExactWorldWakeFn release) {
    world_host *h = heap_allocate(sizeof *h);
    atomic_init(&h->references, 1);
    pthread_mutex_init(&h->mutex, nullptr);
    pthread_cond_init(&h->changed, nullptr);
    h->context = context;
    h->signal = signal;
    h->release = release;
    h->focus = h->visible = true;
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
    h->focused = true;
    h->origin = 3;
#endif
    h->launch_wall = clock_gettime_nsec_np(CLOCK_REALTIME);
    h->launch_continuous = clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
    if (!name || !valid_utf8((const char *)name, length))
        return refused(h, "world surface name is null or not valid UTF-8");
    if (dir && !valid_utf8((const char *)dir, dir_length))
        return refused(h, "world save directory is not valid UTF-8");
    h->product = find_surface(name, length);
    if (!h->product) {
        static const char prefix[] = "the world table names no surface \"";
        size_t n = sizeof prefix + length;
        char *why = heap_allocate(n + 1);
        memcpy(why, prefix, sizeof prefix - 1);
        memcpy(why + sizeof prefix - 1, name, length);
        why[n - 1] = '"';
        world_refuse_text(h, (struct world_text){why, n});
        h->ended = true;
        return h;
    }
    h->argued = h->requested = h->product->count == 0;
    if (dir && h->product->transition) h->directory = world_copy(dir, dir_length);
    if (!dimensions(width, height, scale, &h->view)) return refused(h, "invalid world drawable size or scale");
    if (!layer) return refused(h, "this build has no headless host; fix: mount the world on a CAMetalLayer");
    if (!pthread_main_np()) return refused(h, "CAMetalLayer must be mounted on the main thread");
    const char *reason = world_metal_open(&h->metal, layer, h->view.width, h->view.height);
    if (reason) {
        char *message;
        if (asprintf(&message, "Metal host layer setup failed: %s", reason) < 0) return refused(h, reason);
        refused(h, message);
        free(message);
        return h;
    }
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_t thread;
    atomic_fetch_add(&h->references, 1);
    int result = pthread_create(&thread, &attr, worker, h);
    pthread_attr_destroy(&attr);
    if (result) {
        atomic_fetch_sub(&h->references, 1);
        char message[256];
        snprintf(message, sizeof message, "failed to spawn world thread: %s (os error %d)", strerror(result), result);
        return refused(h, message);
    }
    return h;
}
#endif
