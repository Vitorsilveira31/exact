// Android signed updates (LLP 1030.006, LLP 1172.014 E1–E5).
#include "../../base/flags.h"
#if EXACT_ANDROID && EXACT_DELIVERY
#include "../../base/host.h"
#include "../../base/file.h"
#include "../../base/outside.h"
#include "../host.h"
#include <jni.h>
#include <pthread.h>

struct updates {
    struct delivery_host *host;
    struct delivery_marker_slot *marker;
    int64_t opened;
    pthread_mutex_t lock;
    bool staged;
    struct delivery_id id;
};

static uint64_t now_ms(const struct updates *updates) {
    return (uint64_t)(clock_monotonic() - updates->opened) / 1000000;
}

static uint64_t unix_secs(void) {
    int64_t now = clock_now();
    return now < 0 ? 0 : (uint64_t)now / 1000000000;
}

// ThrowNew takes modified UTF-8. Encode each UTF-16 code unit separately.
static void put_unit(struct builder *out, uint32_t unit) {
    if (unit >= 0x800) {
        put_byte(out, 0xe0 | (unit >> 12));
        put_byte(out, 0x80 | ((unit >> 6) & 63));
        put_byte(out, 0x80 | (unit & 63));
    } else if (unit == 0 || unit >= 0x80) {
        put_byte(out, 0xc0 | (unit >> 6));
        put_byte(out, 0x80 | (unit & 63));
    } else {
        put_byte(out, unit);
    }
}

static void refuse(JNIEnv *env, struct slice error) {
    if ((*env)->ExceptionCheck(env)) return;
    jclass type = (*env)->FindClass(env, "java/lang/IllegalStateException");
    if (!type) return;
    if (!error.length) error = TEXT("The signed update was refused.");
    struct builder message = {};
    for (uint32_t i = 0; i < error.length;) {
        uint32_t cp = next_code_point(error, &i);
        if (cp >= 0x10000) {
            cp -= 0x10000;
            put_unit(&message, 0xd800 + (cp >> 10));
            cp = 0xdc00 + (cp & 1023);
        }
        put_unit(&message, cp);
    }
    put_byte(&message, 0);
    (*env)->ThrowNew(env, type, built(&message).at);
    (*env)->DeleteLocalRef(env, type);
}

static bool read_text(JNIEnv *env, jstring value, struct slice *out) {
    if (!value) {
        refuse(env, TEXT("Missing delivery string"));
        return false;
    }
    jsize length = (*env)->GetStringLength(env, value);
    if ((*env)->ExceptionCheck(env)) return false;
    const jchar *units = (*env)->GetStringChars(env, value, nullptr);
    if (!units) return false;
    struct builder text = {};
    for (jsize i = 0; i < length; i++) {
        uint32_t cp = units[i];
        if (cp >= 0xd800 && cp <= 0xdfff) {
            if (cp >= 0xdc00 || i + 1 == length || units[i+1] < 0xdc00 || units[i+1] > 0xdfff) {
                (*env)->ReleaseStringChars(env, value, units);
                refuse(env, TEXT("Invalid UTF-16 delivery string"));
                return false;
            }
            cp = 0x10000 + ((cp - 0xd800) << 10) + units[++i] - 0xdc00;
        }
        put_code_point(&text, cp);
    }
    (*env)->ReleaseStringChars(env, value, units);
    *out = built(&text);
    return true;
}

static bool read_bytes(JNIEnv *env, jbyteArray array, uint32_t limit, struct slice *out) {
    if (!array) {
        refuse(env, TEXT("Missing delivery bytes"));
        return false;
    }
    jsize count = (*env)->GetArrayLength(env, array);
    if ((*env)->ExceptionCheck(env)) return false;
    if ((uint32_t)count > limit) {
        if (limit == DELIVERY_BOOTSTRAP_LIMIT)
            refuse(env, format("invalid delivery bootstrap: delivery.json ({} bytes) exceeds {} bytes",
                               count, limit));
        else
            refuse(env, format("signed update metadata ({} bytes) exceeds limit ({} bytes)", count, limit));
        return false;
    }
    char *bytes = count ? allocate((size_t)count) : nullptr;
    if (count) (*env)->GetByteArrayRegion(env, array, 0, count, (jbyte *)bytes);
    if ((*env)->ExceptionCheck(env)) return false;
    *out = count ? (struct slice){bytes, (uint32_t)count} : TEXT("");
    return true;
}

static jbyteArray java_bytes(JNIEnv *env, struct slice bytes) {
    if (bytes.length > INT32_MAX) {
        refuse(env, TEXT("Delivery file exceeds the Java array size limit"));
        return nullptr;
    }
    jsize count = (jsize)bytes.length;
    jbyteArray result = (*env)->NewByteArray(env, count);
    if (result && count)
        (*env)->SetByteArrayRegion(env, result, 0, count, (const jbyte *)bytes.at);
    return (*env)->ExceptionCheck(env) ? nullptr : result;
}

static struct updates *lock_session(JNIEnv *env, jlong handle) {
    struct updates *updates = (void *)(uintptr_t)handle;
    if (!updates || pthread_mutex_lock(&updates->lock)) {
        refuse(env, TEXT("Invalid delivery handle"));
        return nullptr;
    }
    return updates;
}

static void unlock_session(struct updates **updates) {
    if (*updates) pthread_mutex_unlock(&(*updates)->lock);
}

#define LOCK_SESSION(env, handle) \
    [[gnu::cleanup(unlock_session)]] struct updates *updates = lock_session(env, handle)

JNIEXPORT jlong JNICALL Java_exact_android_DeliveryNative_open(
    JNIEnv *env, jclass, jbyteArray bootstrap, jbyteArray embedded, jstring root,
    jlong prior, jlong crashed) {
    HOST_CALL;
    struct slice config, assets, directory;
    if (!read_bytes(env, bootstrap, DELIVERY_BOOTSTRAP_LIMIT, &config)
        || !read_bytes(env, embedded, INT32_MAX, &assets)
        || !read_text(env, root, &directory))
        return 0;
    if (!assets.length || !directory.length || slice_contains(directory, TEXT("\0"))) {
        refuse(env, TEXT("Expected the embedded asset index and an app-private delivery directory"));
        return 0;
    }
    struct slice domain, channel, error = {};
    if (!delivery_bootstrap_stream(config, &domain, &channel, &error)) {
        refuse(env, error);
        return 0;
    }
    // Replacing the APK can switch channels. Each stream has an independent store.
    struct slice stream = json_print(JSON_LIST(json_text(domain), json_text(channel)));
    struct u8_x32 digest = sha256(stream);
    struct slice store = path_join(directory, hex_text(digest.at, sizeof digest.at));
    struct slice apk = path_join(directory, TEXT("apk"));
    struct file_error io;
    if (!directory_make_all(apk, &io)) {
        refuse(env, io.text);
        return 0;
    }
    struct updates *updates = NEW(struct updates);
    if (pthread_mutex_init(&updates->lock, nullptr)) {
        refuse(env, TEXT("Cannot initialize the delivery session lock"));
        return 0;
    }
    struct delivery_prior termination = crashed < 0
        ? delivery_prior_from_boot_id((uint64_t)prior)
        : delivery_prior_crash((uint64_t)prior, (uint64_t)crashed);
    if (!delivery_host_launch_bootstrap_assets_json(config, store, apk, assets, termination,
                                                    &updates->host, &error)) {
        pthread_mutex_destroy(&updates->lock);
        refuse(env, error);
        return 0;
    }
    updates->marker = delivery_host_crash_marker_slot(updates->host);
    if (!updates->marker) {
        delivery_host_close(updates->host);
        pthread_mutex_destroy(&updates->lock);
        refuse(env, TEXT("Cannot retain the delivery crash marker"));
        return 0;
    }
    updates->opened = clock_monotonic();
    // One handle and its crash marker remain valid for the life of this app process.
    return (jlong)(uintptr_t)hold(updates);
}

JNIEXPORT jlong JNICALL Java_exact_android_DeliveryNative_boot(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    return updates ? (jlong)delivery_host_boot_id(updates->host) : 0;
}

JNIEXPORT jobjectArray JNICALL Java_exact_android_DeliveryNative_files(
    JNIEnv *env, jclass, jlong handle, jstring names) {
    HOST_CALL;
    struct slice text;
    if (!read_text(env, names, &text)) return nullptr;
    struct slice_list paths = slice_lines(text);
    LOCK_SESSION(env, handle);
    if (!updates || !delivery_host_active_release(updates->host).installed) return nullptr;
    jclass bytes_type = (*env)->FindClass(env, "[B");
    if (!bytes_type) return nullptr;
    if (paths.count > INT32_MAX) {
        refuse(env, TEXT("Too many delivery files for a Java array"));
        return nullptr;
    }
    jobjectArray files = (*env)->NewObjectArray(env, (jsize)paths.count, bytes_type, nullptr);
    (*env)->DeleteLocalRef(env, bytes_type);
    if (!files) return nullptr;
    for (uint32_t i = 0; i < paths.count; i++) {
        struct u8_list bytes = {};
        struct slice error = {};
        bool missing = false;
        if (!delivery_host_open_asset(updates->host, paths.at[i], &bytes, &missing, &error)) {
            if (missing) continue;
            refuse(env, error);
            return nullptr;
        }
        jbyteArray file = java_bytes(env, text_of_bytes(bytes));
        if (!file) return nullptr;
        (*env)->SetObjectArrayElement(env, files, (jsize)i, file);
        (*env)->DeleteLocalRef(env, file);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return files;
}

JNIEXPORT void JNICALL Java_exact_android_DeliveryNative_refuse(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    struct delivery_active selected;
    struct slice error = {};
    if (updates && !delivery_host_reject_launch(updates->host, &selected, &error))
        refuse(env, error);
}

JNIEXPORT void JNICALL Java_exact_android_DeliveryNative_shown(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    struct slice error = {};
    if (updates && !delivery_host_mark_first_pixel(updates->host, now_ms(updates), &error))
        refuse(env, error);
}

JNIEXPORT void JNICALL Java_exact_android_DeliveryNative_healthy(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    struct slice error = {};
    if (updates && !delivery_host_mark_healthy(updates->host, now_ms(updates), &error))
        refuse(env, error);
}

JNIEXPORT jboolean JNICALL Java_exact_android_DeliveryNative_crashed(JNIEnv *, jclass, jlong handle) {
    // A fault may interrupt a thread holding the session or heap lock.
    const struct updates *updates = (const void *)(uintptr_t)handle;
    return updates && delivery_marker_mark(updates->marker, now_ms(updates));
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_DeliveryNative_stage(
    JNIEnv *env, jclass, jlong handle, jbyteArray metadata) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    if (!updates) return nullptr;
    updates->staged = false;
    struct slice message, error = {};
    if (!read_bytes(env, metadata, DELIVERY_METADATA_LIMIT, &message)) return nullptr;
    struct delivery_blob_list missing = {};
    if (!delivery_host_stage_metadata_json(updates->host, message, unix_secs(),
                                           &updates->id, &missing, &error)) {
        refuse(env, error);
        return nullptr;
    }
    updates->staged = true;
    struct delivery_blob_map assets = delivery_host_embedded_assets(updates->host);
    struct builder lines = {};
    EACH (blob, missing) {
        put_format(&lines, "{} {}", delivery_hex(blob->sha256), blob->bytes);
        EACH (asset, assets) {
            if (asset->value.bytes == blob->bytes
                && delivery_digest_equal(asset->value.sha256, blob->sha256)) {
                put_format(&lines, " {}", asset->key);
                break;
            }
        }
        put_byte(&lines, '\n');
    }
    return java_bytes(env, built(&lines));
}

static bool staged(JNIEnv *env, const struct updates *updates) {
    if (!updates) return false;
    if (updates->staged) return true;
    refuse(env, TEXT("release is no longer staged; discard its late completion"));
    return false;
}

JNIEXPORT void JNICALL Java_exact_android_DeliveryNative_blob(
    JNIEnv *env, jclass, jlong handle, jstring digest, jstring file) {
    HOST_CALL;
    struct slice hex, path;
    if (!read_text(env, digest, &hex) || !read_text(env, file, &path)) return;
    struct delivery_digest expected;
    if (!delivery_unhex(hex, &expected)) {
        refuse(env, DELIVERY_BLOB_DIGEST);
        return;
    }
    LOCK_SESSION(env, handle);
    if (!staged(env, updates)) return;
    struct file_error io;
    int32_t fd;
    if (!file_open(path, (struct file_options){.read = true}, &fd, &io)) {
        refuse(env, io.text);
        return;
    }
    struct slice error = {};
    bool ok = delivery_host_stage_blob_reader(updates->host, updates->id, expected, fd, &error);
    file_close(fd);
    if (!ok) refuse(env, error);
}

JNIEXPORT void JNICALL Java_exact_android_DeliveryNative_activate(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    if (!staged(env, updates)) return;
    updates->staged = false;
    struct slice error = {};
    if (!delivery_host_activate(updates->host, updates->id, unix_secs, &error))
        refuse(env, error);
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_DeliveryNative_status(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    LOCK_SESSION(env, handle);
    return updates ? java_bytes(env, delivery_host_status_json(updates->host)) : nullptr;
}
#endif
