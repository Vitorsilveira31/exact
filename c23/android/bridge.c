#include <string.h>
#include "dev_exact_c23_Native.h"
#include "exact.h"

static_assert(EX_COLUMN == dev_exact_c23_Native_COLUMN && EX_ROW == dev_exact_c23_Native_ROW &&
              EX_TEXT == dev_exact_c23_Native_TEXT && EX_BUTTON == dev_exact_c23_Native_BUTTON &&
              EX_INPUT == dev_exact_c23_Native_INPUT && EX_TOGGLE == dev_exact_c23_Native_TOGGLE);

JNIEXPORT void JNICALL Java_dev_exact_c23_Native_init(JNIEnv *, jclass) {
    ex_init();
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_count(JNIEnv *, jclass) {
    return ex_count();
}

#define INT_METHOD(name)                                                               \
    JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_##name(JNIEnv *, jclass, jint i) { \
        return ex_##name(i);                                                          \
    }

INT_METHOD(kind)
INT_METHOD(parent)
INT_METHOD(start)
INT_METHOD(width)
INT_METHOD(gap)
INT_METHOD(padding)
INT_METHOD(flex)
INT_METHOD(heading)
INT_METHOD(visible)
INT_METHOD(disabled)
INT_METHOD(checked)
INT_METHOD(press)

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_isSwitch(JNIEnv *, jclass, jint i) {
    return ex_switch(i);
}

static jbyteArray utf8(JNIEnv *env, const char *s) {
    jsize size = (jsize)strlen(s);
    jbyteArray bytes = (*env)->NewByteArray(env, size);
    if (bytes && size) (*env)->SetByteArrayRegion(env, bytes, 0, size, (const jbyte *)s);
    return bytes;
}

#define STRING_METHOD(name)                                                                    \
    JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_##name(JNIEnv *env, jclass, jint i) { \
        return utf8(env, ex_##name(i));                                                        \
    }

STRING_METHOD(text)
STRING_METHOD(label)
STRING_METHOD(placeholder)
STRING_METHOD(id)

JNIEXPORT jbyteArray JNICALL Java_dev_exact_c23_Native_buttonStyle(JNIEnv *env, jclass, jint i) {
    return utf8(env, ex_button_style(i));
}

JNIEXPORT jint JNICALL Java_dev_exact_c23_Native_input(JNIEnv *env, jclass, jint i, jbyteArray bytes) {
    char value[1024];
    jsize n = (*env)->GetArrayLength(env, bytes);
    if (n >= (jsize)sizeof(value)) return 0;
    (*env)->GetByteArrayRegion(env, bytes, 0, n, (jbyte *)value);
    if ((*env)->ExceptionCheck(env) || memchr(value, 0, n)) return 0;
    value[n] = 0;
    return ex_input(i, value);
}
