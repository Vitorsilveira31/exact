// game/android/src/product.rs and pump.rs. Only the frame thread enters the game.
#include "host.h"
#include "../../base/outside.h"
#include "../../selection/vulkan-bundle.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof EXACT_VULKAN_BUNDLE_SHA256 == 65);
static_assert(sizeof EXACT_VULKAN_MANIFEST_SHA256 == 65);

static bool verified(struct slice bytes, const char *pin) {
    struct u8_x32 digest = sha256(bytes);
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof digest.at; i++) {
        uint8_t b = digest.at[i];
        if (hex[b >> 4] != pin[2 * i] || hex[b & 15] != pin[2 * i + 1])
            return false;
    }
    return true;
}

static bool read_asset(AAssetManager *manager, const char *name, bool optional, struct world_bytes *out) {
    AAsset *asset = AAssetManager_open(manager, name, AASSET_MODE_STREAMING);
    if (!asset)
        return optional;
    off64_t size = AAsset_getLength64(asset);
    uint8_t *data = size > 0 && size <= UINT32_MAX ? malloc((size_t)size) : nullptr;
    size_t count = 0;
    while (data && count < (size_t)size) {
        size_t left = size - count;
        int read = AAsset_read(asset, data + count, left > 1048576 ? 1048576 : left);
        if (read <= 0)
            break;
        count += read;
    }
    AAsset_close(asset);
    if (!data || count != (size_t)size) {
        free(data);
        return false;
    }
    *out = (struct world_bytes){data, count};
    return true;
}

void world_release(JNIEnv *env, struct world *w) {
    if (atomic_fetch_sub(&w->refs, 1) != 1)
        return;
    for (size_t i = 0; i < w->post_count; i++)
        free((void *)w->posts[i].text.data);
    if (w->host)
        (*env)->DeleteWeakGlobalRef(env, w->host);
    if (w->assets)
        (*env)->DeleteGlobalRef(env, w->assets);
    pthread_cond_destroy(&w->changed);
    pthread_mutex_destroy(&w->lock);
    free(w->files);
    free(w);
}

static void wait_for_frame(struct world *w, uint64_t next) {
    while (!w->destroyed && !w->pending && !w->failure) {
        if (next) {
            struct timespec deadline = {next / 1000000000, next % 1000000000};
            if (pthread_cond_timedwait(&w->changed, &w->lock, &deadline))
                break;
        } else {
            pthread_cond_wait(&w->changed, &w->lock);
        }
    }
    w->pending = false;
}

// Hand off the window reference only after Vulkan has stopped using it.
static void detach(struct world *w, void *game, ANativeWindow *window) {
    w->product->detach(game);
    ANativeWindow_release(window);
    pthread_mutex_lock(&w->lock);
    w->active = 0;
    pthread_cond_broadcast(&w->changed);
    pthread_mutex_unlock(&w->lock);
}

static const char *drive(struct world_context *ctx, void *game) {
    struct world *w = ctx->world;
    struct world_event events[WORLD_EVENTS];
    struct world_post posts[WORLD_POSTS];
    bool ready = false, mounted = false;
    ANativeWindow *window = nullptr;
    uint64_t revision = 0, next = 0;
    const char *failure = nullptr;
    for (;;) {
        pthread_mutex_lock(&w->lock);
        wait_for_frame(w, next);
        failure = w->failure;
        if (failure || w->destroyed) {
            pthread_mutex_unlock(&w->lock);
            break;
        }
        if (!mounted && !w->published) {
            // The first mount receives all edges reported before the first usable holder.
            pthread_mutex_unlock(&w->lock);
            continue;
        }
        if (window && (revision != w->revision || w->active != w->published)) {
            pthread_mutex_unlock(&w->lock);
            detach(w, game, window);
            window = nullptr;
            next = world_now(CLOCK_MONOTONIC);
            continue;
        }
        bool attach = !window && w->published;
        if (attach) {
            for (unsigned i = 0; i < WORLD_WINDOWS; i++) {
                if (w->windows[i].token == w->published) {
                    window = w->windows[i].window;
                    ANativeWindow_acquire(window);
                    break;
                }
            }
            if (!window) {
                pthread_mutex_unlock(&w->lock);
                return "The Android surface is unavailable.";
            }
            w->active = w->published;
            revision = w->revision;
        }
        struct world_view view = w->view;
        struct world_frame frame = {
            .wall_ns = world_wall(w), .input_ns = world_now(CLOCK_MONOTONIC),
            .events = events, .event_count = w->event_count, .posts = posts,
            .post_count = window ? w->post_count : 0, .attached = window != nullptr,
            .resumed = w->resumed, .focused = w->focused,
        };
        memcpy(events, w->events, frame.event_count * sizeof *events);
        w->event_count = 0;
        // Keep the batch charged against capacity until the game commits a prefix.
        memcpy(posts, w->posts, frame.post_count * sizeof *posts);
        pthread_mutex_unlock(&w->lock);

        if (attach) {
            failure = w->product->attach(game, window, &view);
            if (failure)
                break;
            mounted = true;
        }
        struct world_result result = {};
        failure = w->product->frame(game, &frame, &result);
        if (failure || result.ended)
            break;
        if (result.consumed > frame.post_count) {
            failure = "The game acknowledged more messages than it received.";
            break;
        }
        if (result.consumed) {
            pthread_mutex_lock(&w->lock);
            for (size_t i = 0; i < result.consumed; i++)
                free((void *)w->posts[i].text.data);
            w->post_count -= result.consumed;
            memmove(w->posts, w->posts + result.consumed, w->post_count * sizeof *w->posts);
            pthread_mutex_unlock(&w->lock);
        }
        if (result.presented && window && !ready) {
            ready = true;
            world_status(ctx, nullptr);
        }
        next = result.next_ns;
    }
    if (window)
        detach(w, game, window);
    return failure;
}

struct thermal {
    void *manager;
    void (*release)(void *);
    int (*remove)(void *, void (*)(void *, int), void *);
    pthread_mutex_t lock;
    struct world *world;
    bool received;
};

static void pressure(void *context, int status) {
    struct thermal *thermal = context;
    pthread_mutex_lock(&thermal->lock);
    if (thermal->world && status >= 0) {
        thermal->received = true;
        world_push(thermal->world, (struct world_event){
            .kind = WORLD_PRESSURE, .pressure = {UINT8_MAX, status > 3 ? 3 : status}});
    }
    pthread_mutex_unlock(&thermal->lock);
}

static void stop_thermal(struct thermal *t) {
    if (!t)
        return;
    pthread_mutex_lock(&t->lock);
    t->world = nullptr;
    pthread_mutex_unlock(&t->lock);
    // A failed unregister can leave the system holding the isolated listener context.
    if (t->remove(t->manager, pressure, t) != 0)
        return;
    t->release(t->manager);
    pthread_mutex_destroy(&t->lock);
    free(t);
}

static const char *start_thermal(struct world *w, struct thermal **out) {
    void *(*acquire)(void) = dlsym(RTLD_DEFAULT, "AThermal_acquireManager");
    void (*release)(void *) = dlsym(RTLD_DEFAULT, "AThermal_releaseManager");
    int (*status)(void *) = dlsym(RTLD_DEFAULT, "AThermal_getCurrentThermalStatus");
    int (*add)(void *, void (*)(void *, int), void *) =
        dlsym(RTLD_DEFAULT, "AThermal_registerThermalStatusListener");
    typeof(add) remove = dlsym(RTLD_DEFAULT, "AThermal_unregisterThermalStatusListener");
    if (!acquire || !release || !status || !add || !remove)
        return nullptr;
    struct thermal *t = calloc(1, sizeof *t);
    if (!t || pthread_mutex_init(&t->lock, nullptr)) {
        free(t);
        return "Cannot allocate the thermal listener.";
    }
    t->manager = acquire();
    t->world = w;
    t->remove = remove;
    t->release = release;
    if (!t->manager || add(t->manager, pressure, t)) {
        if (t->manager)
            release(t->manager);
        pthread_mutex_destroy(&t->lock);
        free(t);
        return "Cannot register the Android thermal listener.";
    }
    *out = t;
    int initial = status(t->manager);
    pthread_mutex_lock(&t->lock);
    if (!t->received && initial >= 0)
        world_push(w, (struct world_event){
            .kind = WORLD_PRESSURE, .pressure = {UINT8_MAX, initial > 3 ? 3 : initial}});
    bool known = t->received || initial >= 0;
    pthread_mutex_unlock(&t->lock);
    return known ? nullptr : "Cannot read the initial thermal status.";
}

void *world_run(void *owner) {
    struct world *w = owner;
    JavaVM *vm = w->vm;
    JNIEnv *env = nullptr;
    jint code = (*vm)->AttachCurrentThread(vm, &env, nullptr);
    pthread_mutex_lock(&w->lock);
    w->attached = code == JNI_OK;
    w->started = true;
    pthread_cond_broadcast(&w->changed);
    pthread_mutex_unlock(&w->lock);
    if (code != JNI_OK)
        return nullptr;

    struct world_context ctx = {w, env};
    struct world_callbacks host = world_callbacks(&ctx);
    struct world_bytes shaders = {}, assets = {};
    struct vulkan_bundle bundle = {};
    host.bundle = &bundle;
    struct thermal *thermal = nullptr;
    const char *failure = start_thermal(w, &thermal);
    if (!failure && !read_asset(w->manager, EXACT_WORLD_NAME ".shaders", false, &shaders))
        failure = "The packaged Vulkan shader bundle is missing.";
    struct slice bytes = {(const char *)shaders.data, (uint32_t)shaders.size};
    if (!failure && !verified(bytes, EXACT_VULKAN_BUNDLE_SHA256))
        failure = "The packaged Vulkan shader bundle does not match the game.";
    if (!failure)
        failure = vulkan_bundle_open(bytes, &bundle);
    if (!failure && !verified(bundle.manifest, EXACT_VULKAN_MANIFEST_SHA256))
        failure = "The packaged Vulkan manifest does not match the game.";
    if (!failure && !read_asset(w->manager, EXACT_WORLD_NAME ".assets", true, &assets))
        failure = "Cannot read the game's asset bundle.";
    void *game = nullptr;
    if (!failure)
        failure = w->product->open(&game, w->files, shaders, assets, &host);
    if (!failure)
        failure = drive(&ctx, game);
    if (game)
        w->product->close(game);
    vulkan_bundle_close(&bundle);
    stop_thermal(thermal);
    pthread_mutex_lock(&w->lock);
    w->closed = true;
    pthread_cond_broadcast(&w->changed);
    pthread_mutex_unlock(&w->lock);
    if (failure)
        world_status(&ctx, failure);
    free((void *)assets.data);
    free((void *)shaders.data);
    world_release(env, w);
    (*vm)->DetachCurrentThread(vm);
    return nullptr;
}
