#ifndef EXACT_ANDROID_HYBRID_WINDOW_H
#define EXACT_ANDROID_HYBRID_WINDOW_H
#include <jni.h>
#include "../base/common.h"

struct hybrid_session;
bool hybrid_wake_window(struct hybrid_session *s, uint64_t now);
jobjectArray hybrid_strings(JNIEnv *env, const struct slice *items, size_t count);
#if EXACT_REDUCED_MOTION
bool hybrid_reduced_motion(JNIEnv *env, bool *reduced);
#endif
#endif
