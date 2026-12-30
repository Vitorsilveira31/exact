// android/session/src/jni.rs, catalogue.rs and handles.rs (LLP 1172.017 E9).
#include "../base/flags.h"
#if EXACT_ANDROID
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include "../base/host.h"
#include "session.h"

#if ANDROID_SESSION_DELIVERY || ANDROID_SESSION_IBEX_CARRIER
#error "Use the Rust Android session for products that need delivery or the Ibex carrier"
#endif

#ifndef EXACT_ANDROID_CATALOGUE_FINGERPRINT
#error "Supply the fingerprint from config.h generated alongside this product's SceneGenerated.kt"
#endif

JNIEXPORT jlong JNICALL Java_dev_exact_core_SceneCatalogueJni_fingerprint(JNIEnv *, jclass) {
    return (jlong)EXACT_ANDROID_CATALOGUE_FINGERPRINT;
}

// JNI takes modified UTF-8. It encodes NUL with two bytes and a supplementary
// character as two three-byte UTF-16 units.
static const char *modified_utf8(struct slice text) {
    struct builder encoded = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (!code)
            put(&encoded, TEXT("\xc0\x80"));
        else if (code < 0x10000)
            put_code_point(&encoded, code);
        else {
            code -= 0x10000;
            put_code_point(&encoded, 0xd800 + (code >> 10));
            put_code_point(&encoded, 0xdc00 + (code & 1023));
        }
    }
    return built(&encoded).at;
}

static void report(JNIEnv *env, struct slice reason) {
    if ((*env)->ExceptionCheck(env))
        return;
    jclass problem = (*env)->FindClass(env, "java/lang/IllegalArgumentException");
    if (problem)
        (*env)->ThrowNew(env, problem, modified_utf8(reason));
}

static bool java_text(JNIEnv *env, jstring string, struct slice *out) {
    if (!string) {
        report(env, TEXT("supply a string"));
        return false;
    }
    jsize length = (*env)->GetStringLength(env, string);
    const jchar *units = (*env)->GetStringChars(env, string, nullptr);
    if (!units)
        return false;
    struct builder text = {};
    for (jsize i = 0; i < length; i++) {
        uint32_t code = units[i];
        if (code >= 0xd800 && code <= 0xdfff) {
            if (code > 0xdbff || i + 1 == length || units[i + 1] < 0xdc00 || units[i + 1] > 0xdfff) {
                (*env)->ReleaseStringChars(env, string, units);
                report(env, TEXT("supply a string with paired UTF-16 surrogates"));
                return false;
            }
            code = 0x10000 + ((code - 0xd800) << 10) + units[++i] - 0xdc00;
        }
        put_code_point(&text, code);
    }
    (*env)->ReleaseStringChars(env, string, units);
    *out = built(&text);
    return true;
}

static bool java_bytes(JNIEnv *env, jbyteArray source, struct u8_list *out) {
    if (!source) {
        report(env, TEXT("supply a byte array"));
        return false;
    }
    jsize length = (*env)->GetArrayLength(env, source);
    uint8_t *bytes = allocate(length);
    if (length)
        (*env)->GetByteArrayRegion(env, source, 0, length, (jbyte *)bytes);
    *out = (struct u8_list){bytes, length, length};
    return !(*env)->ExceptionCheck(env);
}

enum handle_kind { APP_HANDLE, SESSION_HANDLE, GESTURE_HANDLE };
struct handle {
    enum handle_kind kind;
    pthread_t owner;
    bool busy;
    void *state;
    struct handle *sessions;
};

static struct handle *issue(enum handle_kind kind, void *state) {
    struct handle *shell = heap_allocate(sizeof *shell);
    *shell = (struct handle){.kind = kind, .owner = pthread_self(), .state = state};
    return shell;
}

// The caller passes zero or an issued address. A session address expires at app destroy.
static struct handle *borrow(JNIEnv *env, jlong raw, enum handle_kind kind) {
    struct handle *shell = (struct handle *)(uintptr_t)raw;
    if (!shell || shell->kind != kind || !pthread_equal(shell->owner, pthread_self()))
        report(env, TEXT("use a handle of the requested kind on its creating thread"));
    else if (shell->busy)
        report(env, TEXT("finish the active call before reusing its handle"));
    else if (!shell->state)
        report(env, TEXT("create a new handle; this handle is closed"));
    else {
        shell->busy = true;
        return shell;
    }
    return nullptr;
}

static void end_borrow(struct handle **shell) {
    if (*shell)
        (*shell)->busy = false;
}

#define BORROW(kind) [[gnu::cleanup(end_borrow)]] struct handle *shell = borrow(env, raw, kind)

struct runnable {
    JavaVM *vm;
    jobject object;
    jmethodID run;
};

static void use_runnable(struct runnable *wake, bool release) {
    JavaVM *vm = wake->vm;
    JNIEnv *env = nullptr;
    jint status = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
    bool attach = status == JNI_EDETACHED;
    if (attach)
        status = (*vm)->AttachCurrentThread(vm, (void *)&env, nullptr);
    if (status != JNI_OK) {
        fprintf(stderr, "Android session wake: cannot attach thread (%d)\n", status);
        return;
    }
    if (release)
        (*env)->DeleteGlobalRef(env, wake->object);
    else {
        (*env)->CallVoidMethod(env, wake->object, wake->run);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionDescribe(env);
            (*env)->ExceptionClear(env);
        }
    }
    if (attach)
        (*vm)->DetachCurrentThread(vm);
}

static void invoke_runnable(void *context) {
    use_runnable(context, false);
}

static void release_runnable(void *context) {
    use_runnable(context, true);
    heap_release(context);
}

static bool session_wake(JNIEnv *env, jobject runnable, struct android_wake *out) {
    JavaVM *vm = nullptr;
    if ((*env)->GetJavaVM(env, &vm) != JNI_OK) {
        report(env, TEXT("create the session with a Java VM"));
        return false;
    }
    jclass type = (*env)->GetObjectClass(env, runnable);
    if (!type)
        return false;
    jmethodID run = (*env)->GetMethodID(env, type, "run", "()V");
    if (!run)
        return false;
    jobject object = (*env)->NewGlobalRef(env, runnable);
    if (!object)
        return false;
    struct runnable *wake = heap_allocate(sizeof *wake);
    *wake = (struct runnable){vm, object, run};
    *out = (struct android_wake){wake, invoke_runnable, release_runnable};
    return true;
}

JNIEXPORT jlong JNICALL Java_dev_exact_core_ExactJni_appCreate(JNIEnv *env, jclass, jbyteArray bytes,
                                                               jstring files, jstring cache) {
    HOST_CALL;
    struct u8_list plan = {};
    struct slice files_dir = {}, cache_dir = {}, error = {};
    if (!java_bytes(env, bytes, &plan) || !java_text(env, files, &files_dir)
        || !java_text(env, cache, &cache_dir))
        return 0;
    struct android_app *app = android_app_create(plan, files_dir, cache_dir, &error);
    if (!app) {
        report(env, error);
        return 0;
    }
    return (jlong)(uintptr_t)issue(APP_HANDLE, app);
}

JNIEXPORT void JNICALL Java_dev_exact_core_ExactJni_appDestroy(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(APP_HANDLE);
    if (!shell)
        return;
    for (struct handle *item = shell->sessions; item; item = item->sessions) {
        if (item->busy) {
            report(env, TEXT("finish the active call before reusing its handle"));
            return;
        }
    }
    while (shell->sessions) {
        struct handle *item = shell->sessions;
        shell->sessions = item->sessions;
        if (item->state)
            android_session_destroy(item->state);
        heap_release(item);
    }
    android_app_destroy(shell->state);
    // Keep the closed app's address valid for late calls.
    shell->state = nullptr;
}

JNIEXPORT jlong JNICALL Java_dev_exact_core_ExactJni_sessionCreate(JNIEnv *env, jclass, jlong raw, jlong id,
                                                                   jfloat width, jfloat height,
                                                                   jfloat density, jfloat font_scale,
                                                                   jintArray palette, jobject runnable) {
    HOST_CALL;
    BORROW(APP_HANDLE);
    if (!shell)
        return 0;
    if (!runnable || !palette || (*env)->GetArrayLength(env, palette) != 24) {
        report(env, TEXT("supply a runnable wake and 24 palette colours"));
        return 0;
    }
    uint32_t colors[24];
    (*env)->GetIntArrayRegion(env, palette, 0, 24, (jint *)colors);
    struct android_wake wake = {};
    if ((*env)->ExceptionCheck(env) || !session_wake(env, runnable, &wake))
        return 0;
    struct slice error = {};
    struct android_session *session =
        android_session_create(shell->state, id, width, height, density, font_scale, colors, wake, &error);
    if (!session) {
        report(env, error);
        return 0;
    }
    struct handle *child = issue(SESSION_HANDLE, session);
    child->sessions = shell->sessions;
    shell->sessions = child;
    return (jlong)(uintptr_t)child;
}

JNIEXPORT void JNICALL Java_dev_exact_core_ExactJni_sessionDestroy(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(SESSION_HANDLE);
    if (shell) {
        android_session_destroy(shell->state);
        shell->state = nullptr;
    }
}

static jobject read_only(JNIEnv *env, jobject buffer) {
    jclass order_type = (*env)->FindClass(env, "java/nio/ByteOrder");
    if (!order_type)
        return nullptr;
    jmethodID native = (*env)->GetStaticMethodID(env, order_type, "nativeOrder", "()Ljava/nio/ByteOrder;");
    if (!native)
        return nullptr;
    jobject order = (*env)->CallStaticObjectMethod(env, order_type, native);
    if ((*env)->ExceptionCheck(env) || !order)
        return nullptr;
    jclass type = (*env)->FindClass(env, "java/nio/ByteBuffer");
    if (!type)
        return nullptr;
    jmethodID as_read_only = (*env)->GetMethodID(env, type, "asReadOnlyBuffer", "()Ljava/nio/ByteBuffer;");
    if (!as_read_only)
        return nullptr;
    jobject view = (*env)->CallObjectMethod(env, buffer, as_read_only);
    if ((*env)->ExceptionCheck(env) || !view)
        return nullptr;
    jmethodID set_order =
        (*env)->GetMethodID(env, type, "order", "(Ljava/nio/ByteOrder;)Ljava/nio/ByteBuffer;");
    if (!set_order)
        return nullptr;
    jobject result = (*env)->CallObjectMethod(env, view, set_order, order);
    return (*env)->ExceptionCheck(env) ? nullptr : result;
}

// The JVM owns this copy. A failed allocation leaves the same drain ready to retry.
static jobject control_buffer(JNIEnv *env, struct u8_list bytes) {
    if (bytes.count > INT32_MAX) {
        report(env, TEXT("drain notifications before they exceed a direct buffer"));
        return nullptr;
    }
    jclass type = (*env)->FindClass(env, "java/nio/ByteBuffer");
    if (!type)
        return nullptr;
    jmethodID direct = (*env)->GetStaticMethodID(env, type, "allocateDirect", "(I)Ljava/nio/ByteBuffer;");
    if (!direct)
        return nullptr;
    jobject buffer = (*env)->CallStaticObjectMethod(env, type, direct, (jint)bytes.count);
    if ((*env)->ExceptionCheck(env) || !buffer)
        return nullptr;
    void *address = (*env)->GetDirectBufferAddress(env, buffer);
    if (!address) {
        report(env, TEXT("use a VM with direct byte buffer support"));
        return nullptr;
    }
    memcpy(address, bytes.at, bytes.count);
    return read_only(env, buffer);
}

JNIEXPORT jobject JNICALL Java_dev_exact_core_ExactJni_sessionDrain(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(SESSION_HANDLE);
    if (!shell)
        return nullptr;
    struct u8_list bytes = {};
    struct slice error = {};
    if (!android_session_drain(shell->state, &bytes, &error)) {
        report(env, error);
        return nullptr;
    }
    jobject view = control_buffer(env, bytes);
    if (view)
        android_session_drained(shell->state);
    return view;
}

// This view borrows the live revision until settlement or close.
JNIEXPORT jobject JNICALL Java_dev_exact_core_ExactJni_sessionRevisionRange(JNIEnv *env, jclass, jlong raw,
                                                                            jlong low, jlong high,
                                                                            jint array) {
    HOST_CALL;
    BORROW(SESSION_HANDLE);
    if (!shell)
        return nullptr;
    const uint8_t *address = nullptr;
    size_t length = 0;
    struct slice error = {};
    if (!android_session_range(shell->state, low, high, array, &address, &length, &error)) {
        report(env, error);
        return nullptr;
    }
    if (length > INT32_MAX) {
        report(env, TEXT("use a scene range that fits in a direct buffer"));
        return nullptr;
    }
    jobject direct = (*env)->NewDirectByteBuffer(env, (void *)address, (jlong)length);
    if (!direct) {
        report(env, TEXT("use a VM with direct byte buffer support"));
        return nullptr;
    }
    return read_only(env, direct);
}

JNIEXPORT jlong JNICALL Java_dev_exact_core_ExactJni_sessionAcknowledge(JNIEnv *env, jclass, jlong raw,
                                                                        jlong low, jlong high, jlong revision,
                                                                        jint generation, jlong micros,
                                                                        jboolean ok) {
    HOST_CALL;
    BORROW(SESSION_HANDLE);
    if (!shell)
        return 0;
    if (micros < 0) {
        report(env, TEXT("supply a nonnegative apply duration"));
        return 0;
    }
    struct slice error = {};
    uint64_t sequence;
    if (!android_session_acknowledge(shell->state, low, high, revision, generation, micros, ok, &sequence,
                                     &error)) {
        report(env, error);
        return 0;
    }
    return (jlong)sequence;
}

JNIEXPORT jlong JNICALL Java_dev_exact_core_ExactJni_sessionPostInput(JNIEnv *env, jclass, jlong raw,
                                                                      jbyteArray input) {
    HOST_CALL;
    BORROW(SESSION_HANDLE);
    if (!shell)
        return 0;
    if (!input || (*env)->GetArrayLength(env, input) > 5) {
        report(env, TEXT("send one Press or Back input record"));
        return 0;
    }
    struct u8_list bytes = {};
    if (!java_bytes(env, input, &bytes))
        return 0;
    struct slice error = {};
    uint64_t sequence;
    if (!android_session_post_input(shell->state, bytes, &sequence, &error)) {
        report(env, error);
        return 0;
    }
    return (jlong)sequence;
}

#if ANDROID_SESSION_GESTURES
#include "jni-gestures.h"
#endif
#endif
