// android/hybrid/src/deadlines.rs and lib.rs
#ifndef EXACT_ANDROID_HYBRID_EVENTS_H
#define EXACT_ANDROID_HYBRID_EVENTS_H
#include <jni.h>
#include "../core-engine/core-engine.h"

struct hybrid_session;
struct hybrid_clock;

jbyteArray hybrid_take_delta(JNIEnv *env, struct hybrid_session *s);
#if ANDROID_CLIPBOARD_WRITER
void hybrid_close_clipboard(struct hybrid_session *s);
#endif

#if EXACT_GEOMETRY_OBSERVERS
struct hybrid_size {
    uint32_t generation;
    float width, height;
};
MAP(hybrid_size_map, uint32_t, struct hybrid_size, u32_order);
struct hybrid_sizes {
    struct hybrid_size_map heard;
    uint64_t now_ms;
};
void hybrid_report_sizes(struct hybrid_session *s);
#endif

void hybrid_clock_start(struct hybrid_session *s);
#if EXACT_WALL_CLOCK
double hybrid_elapsed_ms(struct hybrid_session *s);
#endif
#if EXACT_SOUNDS
double hybrid_sound_clock_ms(struct hybrid_session *s);
#endif
enum verdict hybrid_drain_engine(struct hybrid_session *s);
bool hybrid_back(struct hybrid_session *s, uint64_t now_ms, struct u64_option expected_visit);
bool hybrid_run_displayed(struct hybrid_session *s, struct scene_target target, struct shown_input input,
                          jlong ms);
#if EXACT_CONTEXT_EVENTS
bool hybrid_context_press(struct hybrid_session *s, struct scene_target hit, struct slice value, jlong ms);
#endif
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
bool hybrid_invoker_changes_stack(struct hybrid_session *s, uint64_t now_ms);
#endif
void hybrid_follow_app_scheme(struct hybrid_session *s);
bool hybrid_quiet(struct hybrid_session *s, uint32_t node, float pair[2]);
#if EXACT_REDUCED_MOTION || EXACT_VIEWPORT_SCHEME || !EXACT_CORE_PRODUCT
bool hybrid_update_preferences(struct hybrid_session *s, uint32_t next, struct slice name, uint64_t now_ms);
#endif
#endif
