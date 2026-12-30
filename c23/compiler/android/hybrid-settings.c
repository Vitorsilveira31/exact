// android/hybrid/src/window/settings.rs and jni/window.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_ROOT_SETTINGS
#include "hybrid-callback.h"
#include "../base/file.h"
#include "../observe/observe.h"
#include <stdio.h>

static void warning(void *, struct slice message) {
    fprintf(stderr, "%.*s\n", (int)message.length, message.at);
}

static struct slice_option setting(const struct hybrid_callback *store, struct slice key,
                                   struct slice_option value) {
    struct slice_option read = {};
    bool attached;
    JNIEnv *env = hybrid_attach(store, &attached);
    if (!env)
        return read;
    jstring name = hybrid_string(env, key), text = nullptr, result = nullptr;
    if (name && !(*env)->ExceptionCheck(env)) {
        if (value.some)
            text = hybrid_string(env, value.value);
        if ((!value.some || text) && !(*env)->ExceptionCheck(env)) {
            result = (*env)->CallObjectMethod(env, store->receiver, store->method, name, text,
                                              (jint)PERSIST_LIMIT);
            if ((*env)->ExceptionCheck(env))
                result = nullptr;
            else if (result)
                read.some = hybrid_read_string(env, result, &read.value);
        }
    }
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        warning(nullptr, TEXT("Android preferences call failed. Check app storage."));
        read.some = false;
    }
    if (result)
        (*env)->DeleteLocalRef(env, result);
    if (text)
        (*env)->DeleteLocalRef(env, text);
    if (name)
        (*env)->DeleteLocalRef(env, name);
    hybrid_detach(store, attached);
    return read;
}

static struct plan_value_option load(void *store, const struct plan *plan, uint32_t id) {
    struct slice key = plan_str(plan, plan_slot(plan, id)->name);
    struct slice_option text = setting(store, key, (struct slice_option){});
    if (!text.some)
        return (struct plan_value_option){};
    return observe_restore_state(plan, id, bytes_of_text(text.value), warning, nullptr);
}

static void save(void *store, const struct plan *plan, uint32_t id, const struct plan_value *value) {
    const struct slots_row *slot = plan_slot(plan, id);
    struct slice key = plan_str(plan, slot->name);
    struct slice_option text = observe_save(plan, slot->ty, value);
    if (!text.some)
        warning(nullptr, observe_not_saved(key));
    else
        setting(store, key, text);
}

struct root_settings *hybrid_settings(JNIEnv *env, jobject preferences) {
    struct root_settings *store = NEW(struct root_settings);
    store->self = hybrid_callback(store, env, preferences, "setting",
                                  "(Ljava/lang/String;Ljava/lang/String;I)Ljava/lang/String;");
    store->load = load;
    store->save = save;
    return store->self ? store : nullptr;
}
#endif
