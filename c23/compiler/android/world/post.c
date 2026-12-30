// android/shell/src/post.rs and android/world_surface.rs
#include "host.h"
#include <stdlib.h>
#include <string.h>

struct world_bytes world_string(JNIEnv *env, jstring text) {
    struct world_bytes result = {};
    if (!text || (*env)->PushLocalFrame(env, 5) != JNI_OK)
        return result;
    jclass cls = (*env)->GetObjectClass(env, text);
    jmethodID method = cls ? (*env)->GetMethodID(env, cls, "getBytes", "(Ljava/lang/String;)[B") : nullptr;
    jstring utf = method ? (*env)->NewStringUTF(env, "UTF-8") : nullptr;
    jbyteArray raw = utf ? (*env)->CallObjectMethod(env, text, method, utf) : nullptr;
    if (raw && !(*env)->ExceptionCheck(env)) {
        jsize size = (*env)->GetArrayLength(env, raw);
        uint8_t *data = malloc((size_t)size + 1);
        if (data) {
            (*env)->GetByteArrayRegion(env, raw, 0, size, (jbyte *)data);
            data[size] = 0;
            if ((*env)->ExceptionCheck(env))
                free(data);
            else
                result = (struct world_bytes){data, (size_t)size};
        }
    }
    (*env)->PopLocalFrame(env, nullptr);
    return result;
}

// Java's NewStringUTF takes modified UTF-8. The game sends standard UTF-8 including supplementary glyphs.
static jstring string(JNIEnv *env, struct world_bytes value) {
    if (value.size > INT32_MAX || (value.size && !value.data))
        return nullptr;
    jclass cls = (*env)->FindClass(env, "java/lang/String");
    jmethodID init = cls ? (*env)->GetMethodID(env, cls, "<init>", "([BLjava/lang/String;)V") : nullptr;
    jstring utf = init ? (*env)->NewStringUTF(env, "UTF-8") : nullptr;
    jbyteArray bytes = utf ? (*env)->NewByteArray(env, value.size) : nullptr;
    if (!bytes)
        return nullptr;
    if (value.size)
        (*env)->SetByteArrayRegion(env, bytes, 0, value.size, (const jbyte *)value.data);
    return (*env)->ExceptionCheck(env) ? nullptr : (*env)->NewObject(env, cls, init, bytes, utf);
}

static jobject begin(struct world_context *ctx) {
    JNIEnv *env = ctx->env;
    if ((*env)->PushLocalFrame(env, 10) == JNI_OK) {
        jobject host = (*env)->NewLocalRef(env, ctx->world->host);
        if (host)
            return host;
        (*env)->PopLocalFrame(env, nullptr);
    }
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    return nullptr;
}

static void end(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, nullptr);
}

void world_status(struct world_context *ctx, const char *failure) {
    JNIEnv *env = ctx->env;
    jobject host = begin(ctx);
    if (!host)
        return;
    jstring reason = nullptr;
    if (failure)
        reason = string(env, (struct world_bytes){(const uint8_t *)failure, strlen(failure)});
    if (!failure || reason)
        (*env)->CallVoidMethod(env, host, ctx->world->status, reason);
    end(env);
}

static void record(void *opaque, struct world_bytes data) {
    struct world_context *ctx = opaque;
    JNIEnv *env = ctx->env;
    jobject host = begin(ctx);
    if (!host)
        return;
    jstring json = string(env, data);
    if (json)
        (*env)->CallVoidMethod(env, host, ctx->world->record, json);
    end(env);
}

typedef void (*recipient)(void *, struct world_bytes);

static bool transfer(JNIEnv *env, jbyteArray bytes, void *out, recipient accept) {
    bool ok = false;
    if (!(*env)->ExceptionCheck(env) && bytes) {
        jsize count = (*env)->GetArrayLength(env, bytes);
        jbyte *data = (*env)->GetByteArrayElements(env, bytes, nullptr);
        if (data) {
            accept(out, (struct world_bytes){(const uint8_t *)data, (size_t)count});
            (*env)->ReleaseByteArrayElements(env, bytes, data, JNI_ABORT);
            ok = true;
        }
    }
    end(env);
    return ok;
}

static bool shape(void *opaque, struct world_bytes text, float size, bool bold, void *out, recipient accept) {
    struct world_context *ctx = opaque;
    JNIEnv *env = ctx->env;
    jobject host = begin(ctx);
    if (!host)
        return false;
    jstring value = string(env, text);
    jbyteArray bytes = value ? (*env)->CallObjectMethod(env, host, ctx->world->shape, value, size, bold)
                             : nullptr;
    return transfer(env, bytes, out, accept);
}

static bool glyph(void *opaque, uint32_t face, uint16_t gid, float size, void *out, recipient accept) {
    struct world_context *ctx = opaque;
    JNIEnv *env = ctx->env;
    jobject host = begin(ctx);
    if (!host)
        return false;
    jbyteArray bytes = (*env)->CallObjectMethod(env, host, ctx->world->glyph, (jint)face, (jint)gid, size);
    return transfer(env, bytes, out, accept);
}

static void haptics(void *opaque, const struct world_haptic *cues, size_t count) {
    struct world_context *ctx = opaque;
    struct world *w = ctx->world;
    pthread_mutex_lock(&w->lock);
    size_t space = WORLD_CUES - w->cue_count;
    if (count > space)
        count = space;
    if (count)
        memcpy(w->cues + w->cue_count, cues, sizeof *cues * count);
    w->cue_count += count;
    pthread_mutex_unlock(&w->lock);
    if (count) {
        jobject host = begin(ctx);
        if (host) {
            (*ctx->env)->CallVoidMethod(ctx->env, host, w->haptics);
            end(ctx->env);
        }
    }
}

static void wake(void *opaque) {
    struct world *w = ((struct world_context *)opaque)->world;
    pthread_mutex_lock(&w->lock);
    world_signal(w);
    pthread_mutex_unlock(&w->lock);
}

struct world_callbacks world_callbacks(struct world_context *ctx) {
    return (struct world_callbacks){ctx, wake, record, haptics, shape, glyph, nullptr};
}

jint world_post(JNIEnv *env, jclass, jlong handle, jstring text) {
    struct world *w = (struct world *)handle;
    if (!w)
        return POST_CLOSED;
    if (!text || (*env)->GetStringLength(env, text) > 65536)
        return POST_OVERSIZED;
    struct world_bytes bytes = world_string(env, text);
    jint result;
    pthread_mutex_lock(&w->lock);
    if (w->closed || w->destroyed)
        result = POST_CLOSED;
    else if (!bytes.data || bytes.size > 65536)
        result = POST_OVERSIZED;
    else if (w->post_count == WORLD_POSTS)
        result = POST_FULL;
    else {
        w->posts[w->post_count++] = (struct world_post){world_now(CLOCK_MONOTONIC), bytes};
        world_signal(w);
        result = POST_ACCEPTED;
    }
    pthread_mutex_unlock(&w->lock);
    if (result != POST_ACCEPTED)
        free((void *)bytes.data);
    return result;
}

jint world_haptics(JNIEnv *env, jclass, jlong handle, jbyteArray kinds, jfloatArray amplitudes,
                    jfloatArray edges) {
    struct world *w = (struct world *)handle;
    if (!w || !kinds || !amplitudes || !edges)
        return 0;
    jsize cap = (*env)->GetArrayLength(env, kinds);
    jsize a = (*env)->GetArrayLength(env, amplitudes);
    jsize b = (*env)->GetArrayLength(env, edges);
    if (cap > a)
        cap = a;
    if (cap > b)
        cap = b;
    jbyte kind[WORLD_CUES];
    jfloat amp[WORLD_CUES], sharp[WORLD_CUES];
    pthread_mutex_lock(&w->lock);
    jsize n = cap < (jsize)w->cue_count ? cap : (jsize)w->cue_count;
    for (jsize i = 0; i < n; i++) {
        kind[i] = w->cues[i].kind;
        amp[i] = w->cues[i].intensity;
        sharp[i] = w->cues[i].sharpness;
    }
    w->cue_count -= n;
    memmove(w->cues, w->cues + n, sizeof *w->cues * w->cue_count);
    pthread_mutex_unlock(&w->lock);
    if (n) {
        (*env)->SetByteArrayRegion(env, kinds, 0, n, kind);
        if (!(*env)->ExceptionCheck(env))
            (*env)->SetFloatArrayRegion(env, amplitudes, 0, n, amp);
        if (!(*env)->ExceptionCheck(env))
            (*env)->SetFloatArrayRegion(env, edges, 0, n, sharp);
    }
    return n;
}
