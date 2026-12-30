// android/hybrid/src/lib.rs and jni.rs
#ifndef EXACT_ANDROID_HYBRID_H
#define EXACT_ANDROID_HYBRID_H

#include "hybrid-text.h"
#include "../base/host.h"
#include "hybrid-delta.h"
#include "hybrid-events.h"
#include "hybrid-colours.h"
#if EXACT_DIALOGS
#include "hybrid-dialogs.h"
#endif

struct hybrid_session {
    struct core_engine_core_engine *engine;
    struct exact_app *app;
    struct host_inputs host;
    struct shown_identity shown_identity;
    struct hybrid_clock *clock;
#if EXACT_SOUNDS
    struct voices voices;
#endif
#if EXACT_WALL_CLOCK
    struct host_facts wall_clock;
#endif
    struct hybrid_http *http;
#if ANDROID_IBEX_CARRIER
    struct hybrid_ibex *ibex;
#elif EXACT_RUST_SOURCES
    struct hybrid_sources *sources;
#endif
#if EXACT_APP_HTTP
    struct hybrid_app_http *app_http;
#endif
#if EXACT_LOCAL_CALLS
    struct hybrid_local_calls *local_calls;
#endif
    struct hybrid_waker *waker;
    struct hybrid_colours *colours;
    struct hybrid_delta delta;
    struct slice error;
    bool dark;
    bool system_dark;
    bool pending_theme_refresh;
#if ANDROID_CLIPBOARD_WRITER
    struct hybrid_clipboard *clipboard;
#endif
#if EXACT_DIALOGS
    struct hybrid_dialogs *dialogs;
    bool dialog_commands_enabled;
#endif
#if EXACT_APP_SCHEME
    struct bool_option window_dark;
#endif
#if EXACT_HREFS
    uint64_t snapshot_auth_epoch;
#endif
#if EXACT_GEOMETRY_OBSERVERS
    struct hybrid_sizes sizes;
#endif
};

// The owner serializes calls and retires each handle once, after its last call.
static inline struct hybrid_session *hybrid_get(jlong handle) {
    return (struct hybrid_session *)(uintptr_t)handle;
}

#if EXACT_ROOT_SETTINGS || EXACT_ANDROID_DELIVERY
struct hybrid_app {
    struct exact_app *app;
#if EXACT_ROOT_SETTINGS
    struct root_settings *settings;
#endif
#if EXACT_ANDROID_DELIVERY
    uint64_t release_sequence;
#endif
};

static inline struct hybrid_app *hybrid_app_options(jlong handle) {
    return (struct hybrid_app *)(uintptr_t)handle;
}
#endif

static inline struct exact_app *hybrid_app_get(jlong handle) {
#if EXACT_ROOT_SETTINGS || EXACT_ANDROID_DELIVERY
    return handle ? hybrid_app_options(handle)->app : nullptr;
#else
    return (struct exact_app *)(uintptr_t)handle;
#endif
}

#if EXACT_ROOT_SETTINGS
struct root_settings *hybrid_settings(JNIEnv *env, jobject preferences);
#endif

static inline bool hybrid_picker(uint32_t kind) {
    return (EXACT_DATE_INPUT
            && (kind == SCENE_KIND_DATE || kind == SCENE_KIND_TIME || kind == SCENE_KIND_DATE_TIME_LOCAL))
           || (EXACT_SELECT_CONTROL && kind == SCENE_KIND_SELECT);
}

#if EXACT_SELECT_CONTROL
struct slice hybrid_chosen_title(const struct hybrid_session *s, uint32_t id);
void hybrid_changed_selects(const struct hybrid_session *s, struct hybrid_patch *patch);
#endif
void hybrid_field_hints(struct hybrid_session *s, const struct scene_node *node, bool dark);
enum colour_role hybrid_caret_role(const struct hybrid_session *s, uint32_t id);
bool hybrid_http_pending(const struct hybrid_session *s);
void hybrid_http_request(struct u8_list *frame, uint64_t id, const struct api_work_unit *r, uint32_t limit);
bool hybrid_http_headers(struct u8_list frame, struct slice_slice_pair_list *out, struct slice *error);
void hybrid_pump_loader(struct hybrid_session *s, uint64_t now_ms);
#if EXACT_LOCAL_CALLS
bool hybrid_dispatch_local(struct hybrid_session *s);
void hybrid_activate(struct hybrid_session *s);
uint64_t hybrid_issue_local(struct hybrid_session *s, const struct data_capability *cap, struct slice package,
                            struct slice name, struct u8_list args, uint64_t activation);
#if ANDROID_IBEX_CARRIER
void hybrid_close_local(struct hybrid_session *s);
#endif
#endif
void hybrid_close_loader(struct hybrid_session *s);
struct slice hybrid_open_error(struct slice url, const struct model_refusal *error);
struct slice hybrid_url_named(struct slice url);
struct slice hybrid_url_scheme(struct slice url);
void hybrid_refuse(JNIEnv *env, struct slice error);
jstring hybrid_string(JNIEnv *env, struct slice text);
bool hybrid_read_string(JNIEnv *env, jstring value, struct slice *out);
jbyteArray hybrid_bytes(JNIEnv *env, struct u8_list bytes);
bool hybrid_read_bytes(JNIEnv *env, jbyteArray bytes, struct u8_list *out);
#endif
