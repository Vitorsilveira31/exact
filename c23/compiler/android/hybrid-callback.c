// android/hybrid/src/jni/window.rs
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_ROOT_SETTINGS || EXACT_APP_HTTP || EXACT_RUST_SOURCES)
#include "hybrid-callback.h"
#include <stdlib.h>

JNIEnv *hybrid_attach(const struct hybrid_callback *callback, bool *attached) {
    JavaVM *vm = callback->vm;
    JNIEnv *env = nullptr;
    jint result = (*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6);
    *attached = result == JNI_EDETACHED;
    if (*attached)
        result = (*vm)->AttachCurrentThread(vm, (void *)&env, nullptr);
    return result == JNI_OK ? env : nullptr;
}

void hybrid_detach(const struct hybrid_callback *callback, bool attached) {
    if (attached)
        (*callback->vm)->DetachCurrentThread(callback->vm);
}

static void release_callback(void *object) {
    struct hybrid_callback *callback = object;
    bool attached;
    JNIEnv *env = hybrid_attach(callback, &attached);
    if (env) {
        (*env)->DeleteGlobalRef(env, callback->receiver);
        hybrid_detach(callback, attached);
    }
    free(callback);
}

struct hybrid_callback *hybrid_callback(const void *owner, JNIEnv *env, jobject receiver,
                                        const char *name, const char *signature) {
    JavaVM *vm = nullptr;
    if (!receiver || (*env)->GetJavaVM(env, &vm) != JNI_OK)
        return nullptr;
    jclass type = (*env)->GetObjectClass(env, receiver);
    jmethodID method = type ? (*env)->GetMethodID(env, type, name, signature) : nullptr;
    if (type)
        (*env)->DeleteLocalRef(env, type);
    jobject ref = method ? (*env)->NewGlobalRef(env, receiver) : nullptr;
    if (!ref) {
        (*env)->ExceptionClear(env);
        return nullptr;
    }
    // The release runs after the collected owner is gone.
    struct hybrid_callback *callback = malloc(sizeof *callback);
    if (!callback) {
        (*env)->DeleteGlobalRef(env, ref);
        return nullptr;
    }
    *callback = (struct hybrid_callback){vm, ref, method};
    owns(owner, release_callback, callback);
    return callback;
}
#endif
