#ifndef EXACT_ANDROID_HYBRID_CALLBACK_H
#define EXACT_ANDROID_HYBRID_CALLBACK_H
#include "hybrid.h"

struct hybrid_callback {
    JavaVM *vm;
    jobject receiver;
    jmethodID method;
};

struct hybrid_callback *hybrid_callback(const void *owner, JNIEnv *env, jobject receiver,
                                        const char *name, const char *signature);
JNIEnv *hybrid_attach(const struct hybrid_callback *callback, bool *attached);
void hybrid_detach(const struct hybrid_callback *callback, bool attached);
#endif
