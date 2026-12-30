// text/android/src/jni.rs and android/hybrid/src/jni/tier2.rs
#include "../base/flags.h"
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
#include "hybrid-text-tier2.h"

static void finish(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    (*env)->PopLocalFrame(env, nullptr);
}

static JNIEnv *begin(JavaVM *vm) {
    JNIEnv *env = nullptr;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK || !env)
        return nullptr;
    if ((*env)->PushLocalFrame(env, 8) == JNI_OK)
        return env;
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionClear(env);
    return nullptr;
}

static jint sdk_version(JNIEnv *env) {
    jclass cls = (*env)->FindClass(env, "android/os/Build$VERSION");
    jfieldID field = cls ? (*env)->GetStaticFieldID(env, cls, "SDK_INT", "I") : nullptr;
    jint sdk = field ? (*env)->GetStaticIntField(env, cls, field) : 0;
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return 29;
    }
    return sdk > 0 ? sdk : 29;
}

bool android_bind_shaper(JNIEnv *env, JavaVM *vm, jobject measurer, struct android_shaper_bridge *bridge) {
    if ((*env)->PushLocalFrame(env, 8) != JNI_OK)
        return false;
    bridge->vm = vm;
    bridge->version = format("Android-API-{}", sdk_version(env));
    jclass type = (*env)->GetObjectClass(env, measurer);
    if (!type)
        goto done;
    jfieldID field = (*env)->GetFieldID(env, type, "tier2Shaper", "Ljava/lang/Object;");
    if (!field)
        goto done;
    jobject instance = (*env)->GetObjectField(env, measurer, field);
    if (!instance || (*env)->ExceptionCheck(env))
        goto done;
    jclass cls = (*env)->GetObjectClass(env, instance);
    if (!cls)
        goto done;
    bridge->shape = (*env)->GetMethodID(env, cls, "shapeRun",
        "(Ljava/lang/String;IILjava/lang/String;FIZLjava/lang/String;)[B");
    if (!bridge->shape)
        goto done;
    bridge->metrics = (*env)->GetMethodID(env, cls, "fontMetrics", "(Ljava/lang/String;FI)[F");
    if (!bridge->metrics)
        goto done;
    bridge->words = (*env)->GetMethodID(env, cls, "wordBoundaries", "(Ljava/lang/String;Ljava/lang/String;)[I");
    if (bridge->words)
        bridge->shaper = (*env)->NewGlobalRef(env, instance);
done:
    finish(env);
    return bridge->shaper != nullptr;
}

// Tier2Shaper packs fields without alignment padding in little-endian order.
static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
static uint32_t word(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}
static uint16_t half(const uint8_t *bytes) {
    uint16_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static struct android_host_glyphs decode(struct u8_list bytes) {
    struct android_host_glyphs empty = {}, glyphs = {};
    if (bytes.count < 8)
        return empty;
    // Layout uses each glyph's advance. The first word is the total.
    uint32_t count = word(bytes.at + 4), cursor = 8;
    if (count > UINT16_MAX + 1u || count > (bytes.count - cursor) / 2)
        return empty;
    struct slice *faces = allocate(count * sizeof *faces);
    for (uint32_t i = 0; i < count; i++) {
        if (bytes.count - cursor < 2)
            return empty;
        uint16_t length = half(bytes.at + cursor);
        cursor += 2;
        const char *key = (const char *)(bytes.at + cursor);
        if (length > bytes.count - cursor || !valid_utf8(key, length))
            return empty;
        faces[i] = (struct slice){key, length};
        cursor += length;
    }
    if (bytes.count - cursor < 4)
        return empty;
    uint32_t n = word(bytes.at + cursor);
    cursor += 4;
    if (n > (bytes.count - cursor) / 22)
        return empty;
    glyphs.at = allocate(n * sizeof *glyphs.at);
    glyphs.count = glyphs.room = n;
    EACH (g, glyphs) {
        const uint8_t *at = bytes.at + cursor;
        uint16_t face = half(at + 4);
        if (face >= count)
            return empty;
        g->face = faces[face];
        g->glyph = (struct glyph){word(at), bits_float(word(at + 6)), bits_float(word(at + 10)),
                                  bits_float(word(at + 14)), 0};
        g->unit = word(at + 18);
        cursor += 22;
    }
    return glyphs;
}

struct android_host_glyphs android_shape_run(struct android_shaper_bridge *bridge, struct slice context,
                                            uint32_t start, uint32_t length, struct slice face, float size,
                                            uint16_t weight, bool rtl, struct slice tag) {
    struct android_host_glyphs result = {};
    JNIEnv *env = begin(bridge->vm);
    if (!env)
        return result;
    jstring text = hybrid_string(env, context);
    jstring key = text ? hybrid_string(env, face) : nullptr;
    jstring language = key ? hybrid_string(env, tag) : nullptr;
    if (language) {
        jvalue args[] = {{.l = text}, {.i = (jint)start}, {.i = (jint)length}, {.l = key},
                         {.f = size}, {.i = weight}, {.z = rtl}, {.l = language}};
        jbyteArray packed = (*env)->CallObjectMethodA(env, bridge->shaper, bridge->shape, args);
        struct u8_list bytes = {};
        if (!(*env)->ExceptionCheck(env) && packed && hybrid_read_bytes(env, packed, &bytes))
            result = decode(bytes);
    }
    finish(env);
    return result;
}

struct font_metrics android_font_metrics(struct android_shaper_bridge *bridge, struct slice face,
                                         float size, uint16_t weight) {
    float values[] = {size * .82f, size * .22f, 0.f, size * .50f};
    JNIEnv *env = begin(bridge->vm);
    if (env) {
        jstring key = hybrid_string(env, face);
        if (key) {
            jvalue args[] = {{.l = key}, {.f = size}, {.i = weight}};
            jfloatArray array = (*env)->CallObjectMethodA(env, bridge->shaper, bridge->metrics, args);
            if (!(*env)->ExceptionCheck(env) && array) {
                jfloat out[4] = {};
                if ((*env)->GetArrayLength(env, array) >= 4)
                    (*env)->GetFloatArrayRegion(env, array, 0, 4, out);
                if (!(*env)->ExceptionCheck(env))
                    memcpy(values, out, sizeof out);
            }
        }
        finish(env);
    }
    return (struct font_metrics){values[0], values[1], values[2], values[3], 0.f, -values[1], values[0]};
}

struct segmentation_option android_word_boundaries(struct android_shaper_bridge *bridge, struct slice text,
                                                     struct slice tag) {
    struct segmentation_option result = {};
    JNIEnv *env = begin(bridge->vm);
    if (!env)
        return result;
    jstring value = hybrid_string(env, text);
    jstring language = value ? hybrid_string(env, tag) : nullptr;
    if (language) {
        jvalue args[] = {{.l = value}, {.l = language}};
        jintArray array = (*env)->CallObjectMethodA(env, bridge->shaper, bridge->words, args);
        if (!(*env)->ExceptionCheck(env) && array) {
            jsize n = (*env)->GetArrayLength(env, array);
            jint *raw = allocate((size_t)n * sizeof *raw);
            if (n)
                (*env)->GetIntArrayRegion(env, array, 0, n, raw);
            if (!(*env)->ExceptionCheck(env)) {
                struct size_list bytes = {};
                for (jsize i = 0; i < n; i++)
                    if ((uint32_t)raw[i] <= text.length && slice_is_boundary(text, raw[i]))
                        PUSH(&bytes, (size_t)raw[i]);
                SORT(&bytes, size_order);
                uint32_t kept = 0;
                EACH (byte, bytes)
                    if (!kept || bytes.at[kept - 1] != *byte)
                        bytes.at[kept++] = *byte;
                bytes.count = kept;
                result = (struct segmentation_option){true, {bytes, TEXT("AndroidICUBreakIterator"),
                                                              bridge->version}};
            }
        }
    }
    finish(env);
    return result;
}
#endif
