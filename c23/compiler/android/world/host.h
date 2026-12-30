#ifndef EXACT_ANDROID_WORLD_HOST_H
#define EXACT_ANDROID_WORLD_HOST_H
#include "product.h"
#include <android/asset_manager.h>
#include <android/input.h>
#include <jni.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>

enum { WORLD_WINDOWS = 4, WORLD_EVENTS = 128, WORLD_POSTS = 128, WORLD_CUES = 32 };
enum { POST_ACCEPTED, POST_FULL, POST_OVERSIZED, POST_CLOSED };
struct world_holder {
    jlong token;
    ANativeWindow *window;
    uint32_t width, height;
};

struct world {
    JavaVM *vm;
    jweak host;
    jobject assets;
    AAssetManager *manager;
    char *files;
    jmethodID status, record, haptics, shape, glyph;
    const struct exact_world_product *product;
    const AInputEvent *(*motion)(JNIEnv *, jobject), *(*key)(JNIEnv *, jobject);
    void (*release_event)(const AInputEvent *);
    int32_t pointers[16];
    float last[16][2];
    uint64_t launch;
    atomic_uint refs;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    bool started, attached, destroyed, closed, pending, observed, resumed, focused;
    const char *failure;
    struct world_holder windows[WORLD_WINDOWS];
    jlong staged, published, active;
    uint64_t revision;
    uint32_t safe[4];
    struct world_view view;
    struct world_event events[WORLD_EVENTS];
    size_t event_count;
    uint8_t memory, thermal;
    struct world_post posts[WORLD_POSTS];
    size_t post_count;
    struct world_haptic cues[WORLD_CUES];
    size_t cue_count;
};

static inline uint64_t world_now(clockid_t clock) {
    struct timespec time;
    clock_gettime(clock, &time);
    return (uint64_t)time.tv_sec * 1000000000 + time.tv_nsec;
}

static inline uint64_t world_wall(struct world *w) {
    return w->launch + world_now(CLOCK_BOOTTIME);
}

static inline void world_signal(struct world *w) {
    w->pending = true;
    pthread_cond_broadcast(&w->changed);
}

struct world_context {
    struct world *world;
    JNIEnv *env;
};

struct world_bytes world_string(JNIEnv *env, jstring text);
struct world_callbacks world_callbacks(struct world_context *ctx);
void world_status(struct world_context *ctx, const char *failure);
void world_release(JNIEnv *env, struct world *w);
void *world_run(void *owner);
void world_inputs(struct world *w);
bool world_push(struct world *w, struct world_event event);
jint world_post(JNIEnv *, jclass, jlong, jstring);
jint world_haptics(JNIEnv *, jclass, jlong, jbyteArray, jfloatArray, jfloatArray);
jboolean world_key(JNIEnv *, jclass, jlong, jobject);
jboolean world_touch(JNIEnv *, jclass, jlong, jobject);
jboolean world_motion(JNIEnv *, jclass, jlong, jobject);
void world_pad_removed(JNIEnv *, jclass, jlong, jint);
#endif
