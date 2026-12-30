// android/sound/src/output.rs, speaker.rs and game/android/surface-ffi/src/stream.rs
#include "mixer.h"
#include <aaudio/AAudio.h>
#include <errno.h>
#include <jni.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

struct speaker {
    bool anchored;
    int64_t frame;
    double at;
};

struct sound_output {
    struct sound_mixer mixer;
    struct speaker speaker;
    AAudioStream *stream;
    atomic_bool failed;
};

static double heard_at(struct speaker *speaker, AAudioStream *stream, double rate, double now) {
    int64_t first = AAudioStream_getFramesWritten(stream);
    int64_t frame, nanos;
    bool stamped = AAudioStream_getTimestamp(stream, CLOCK_MONOTONIC, &frame, &nanos) == AAUDIO_OK;
    double steady = speaker->at + (first - speaker->frame) * 1000. / rate;
    double read = stamped ? nanos / 1e6 + (first - frame) * 1000. / rate : 0.;
    bool valid = stamped && now <= read && read < now + 2000.;
    // Preserve the spacing between two hits when a new stamp only jitters.
    if (speaker->anchored && now <= steady && steady < now + 2000. && (!valid || fabs(steady - read) <= 2.))
        return steady;
    double heard = valid ? read : now + AAudioStream_getBufferSizeInFrames(stream) * 1000. / rate;
    *speaker = (struct speaker){true, first, heard};
    return heard;
}

static aaudio_data_callback_result_t render(AAudioStream *stream, void *context, void *audio,
                                            int32_t frames) {
    struct sound_output *output = context;
    if (!output || !audio || frames <= 0)
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    struct timespec t = {};
    double rate = AAudioStream_getSampleRate(stream);
    clock_gettime(CLOCK_MONOTONIC, &t);
    double now = t.tv_sec * 1e3 + t.tv_nsec / 1e6;
    double heard = heard_at(&output->speaker, stream, rate, now);
    sound_render(&output->mixer, audio, frames, rate, heard, now);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static void disconnected(AAudioStream *, void *context, aaudio_result_t) {
    struct sound_output *output = context;
    atomic_store_explicit(&output->failed, true, memory_order_release);
}

static void stop(struct sound_output *output) {
    if (!output->stream)
        return;
    AAudioStream_requestStop(output->stream);
    // Before Android 12 the device can issue one more callback after the stop.
    struct timespec delay = {.tv_nsec = 10000000};
    while (nanosleep(&delay, &delay) && errno == EINTR) {}
    AAudioStream_close(output->stream);
    output->stream = nullptr;
    output->speaker = (struct speaker){};
    sound_clear(&output->mixer);
}

static void destroy(struct sound_output *output) {
    stop(output);
    for (size_t i = 0; i < output->mixer.clip_count; i++)
        free(output->mixer.clips[i].samples);
    free(output->mixer.clips);
    free(output);
}

static void fail(JNIEnv *env, const char *reason) {
    if ((*env)->ExceptionCheck(env))
        return;
    jclass cls = (*env)->FindClass(env, "java/lang/IllegalStateException");
    if (cls)
        (*env)->ThrowNew(env, cls, reason);
}

static struct sound_output *get(JNIEnv *env, jlong handle) {
    if (!handle)
        fail(env, "sound handle is null");
    return (struct sound_output *)(uintptr_t)handle;
}

JNIEXPORT jlong JNICALL Java_exact_android_SoundOutput_open(JNIEnv *env, jclass, jobjectArray files) {
    if (!files) {
        fail(env, "sound files are missing");
        return 0;
    }
    jsize count = (*env)->GetArrayLength(env, files);
    struct sound_output *output = calloc(1, sizeof(*output));
    if (!output) {
        fail(env, "cannot allocate sound output");
        return 0;
    }
    struct sound_mixer *m = &output->mixer;
    m->clips = calloc(count, sizeof(*m->clips));
    if (count && !m->clips) {
        destroy(output);
        fail(env, "cannot allocate sound clips");
        return 0;
    }
    m->clip_count = count;
    for (jsize i = 0; i < count; i++) {
        jbyteArray file = (*env)->GetObjectArrayElement(env, files, i);
        if (!file) {
            destroy(output);
            fail(env, "sound file is null");
            return 0;
        }
        jsize length = (*env)->GetArrayLength(env, file);
        if (length) {
            jbyte *bytes = (*env)->GetByteArrayElements(env, file, nullptr);
            if (!bytes) {
                destroy(output);
                fail(env, "cannot read sound bytes");
                return 0;
            }
            m->clips[i] = sound_read_wav((const uint8_t *)bytes, length);
            (*env)->ReleaseByteArrayElements(env, file, bytes, JNI_ABORT);
        }
        (*env)->DeleteLocalRef(env, file);
    }
    return (jlong)(uintptr_t)output;
}

static void stream_error(JNIEnv *env, const char *action, int32_t code) {
    char message[128];
    snprintf(message, sizeof message, "%s (%d)", action, code);
    fail(env, message);
}

JNIEXPORT void JNICALL Java_exact_android_SoundOutput_start(JNIEnv *env, jclass, jlong handle, jint usage) {
    struct sound_output *output = get(env, handle);
    if (!output || output->stream)
        return;
    AAudioStreamBuilder *builder = nullptr;
    aaudio_result_t result = AAudio_createStreamBuilder(&builder);
    if (result != AAUDIO_OK || !builder) {
        stream_error(env, "AAudio_createStreamBuilder failed", result);
        return;
    }
    atomic_store_explicit(&output->failed, false, memory_order_release);
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(builder, usage);
    AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setDataCallback(builder, render, output);
    AAudioStreamBuilder_setErrorCallback(builder, disconnected, output);
    AAudioStream *stream = nullptr;
    result = AAudioStreamBuilder_openStream(builder, &stream);
    AAudioStreamBuilder_delete(builder);
    if (result != AAUDIO_OK || !stream) {
        stream_error(env, "AAudioStreamBuilder_openStream failed", result);
        return;
    }
    int32_t rate = AAudioStream_getSampleRate(stream);
    if (rate <= 0) {
        AAudioStream_close(stream);
        stream_error(env, "AAudioStream_getSampleRate returned invalid rate", rate);
        return;
    }
    output->stream = stream;
    result = AAudioStream_requestStart(stream);
    if (result != AAUDIO_OK) {
        stop(output);
        stream_error(env, "AAudioStream_requestStart failed", result);
    }
}

JNIEXPORT jboolean JNICALL Java_exact_android_SoundOutput_send(JNIEnv *env, jclass, jlong handle,
                                                               jbyteArray operations) {
    struct sound_output *output = get(env, handle);
    if (!output || !operations) {
        fail(env, "sound operations are missing");
        return false;
    }
    jsize length = (*env)->GetArrayLength(env, operations);
    if (!length)
        return true;
    jbyte *bytes = (*env)->GetByteArrayElements(env, operations, nullptr);
    if (!bytes)
        return false;
    bool sent = sound_send(&output->mixer, (const uint8_t *)bytes, length);
    (*env)->ReleaseByteArrayElements(env, operations, bytes, JNI_ABORT);
    return sent;
}

JNIEXPORT jboolean JNICALL Java_exact_android_SoundOutput_busy(JNIEnv *env, jclass, jlong handle) {
    const struct sound_output *output = get(env, handle);
    return output && sound_busy(&output->mixer);
}

JNIEXPORT jboolean JNICALL Java_exact_android_SoundOutput_failed(JNIEnv *env, jclass, jlong handle) {
    const struct sound_output *output = get(env, handle);
    return output && output->stream && atomic_load_explicit(&output->failed, memory_order_acquire);
}

JNIEXPORT jint JNICALL Java_exact_android_SoundOutput_dropped(JNIEnv *env, jclass, jlong handle) {
    struct sound_output *output = get(env, handle);
    return output ? (jint)atomic_exchange_explicit(&output->mixer.dropped, 0, memory_order_relaxed) : 0;
}

JNIEXPORT void JNICALL Java_exact_android_SoundOutput_stop(JNIEnv *env, jclass, jlong handle) {
    struct sound_output *output = get(env, handle);
    if (output)
        stop(output);
}

JNIEXPORT void JNICALL Java_exact_android_SoundOutput_close(JNIEnv *env, jclass, jlong handle) {
    struct sound_output *output = get(env, handle);
    if (output)
        destroy(output);
}
