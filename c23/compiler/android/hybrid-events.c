// android/hybrid/src/lib.rs, window.rs and jni.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "hybrid-dialogs.h"
#include "hybrid-window.h"
#include "../model/verdict.h"
#include "../api/scroll-input.h"
#include "../core-engine/controls.h"
#include "../core-engine/dialogs.h"
#include "../core-engine/preferences.h"
#include "../core-engine/scroll-input.h"

#if (EXACT_ANDROID_TOGGLES || EXACT_SELECT_CONTROL) && !CORE_ENGINE_FORM_CONTROLS
#error "Enable CORE_ENGINE_FORM_CONTROLS for Android toggles and select controls"
#endif

static uint64_t event_time(jlong ms) {
    return ms > 0 ? (uint64_t)ms : 0;
}

enum verdict hybrid_drain_engine(struct hybrid_session *s) {
    enum verdict last = VERDICT_IDLE;
    for (;;) {
        enum verdict turn = core_engine_core_engine_run(s->engine);
        if (turn == VERDICT_IDLE)
            return last;
        last = turn;
    }
}

static bool post_one(struct hybrid_session *s, struct api_event event, jlong ms) {
    if (core_engine_core_engine_post(s->engine, event) != VERDICT_QUEUED)
        return false;
    enum verdict turn = core_engine_core_engine_run(s->engine);
    hybrid_pump_loader(s, event_time(ms));
    return turn == VERDICT_ACCEPTED || turn == VERDICT_IDLE || turn == VERDICT_DROPPED;
}

#if EXACT_LOCAL_CALLS
static bool activates(const struct api_event *event) {
    if (event->kind == API_EVENT_PRESS || event->kind == API_EVENT_SUBMIT)
        return true;
    if (event->kind != API_EVENT_NATIVE)
        return false;
    return (EXACT_CONTEXT_EVENTS && event->native.kind == NATIVE_EVENT_CONTEXTMENU)
           || (EXACT_PRESS_DETAIL && event->native.kind == NATIVE_EVENT_ACTIVATE
               && event->native.value.length);
}
#endif

bool hybrid_run_displayed(struct hybrid_session *s, struct scene_target target, struct shown_input input,
                          jlong ms) {
    enum verdict post = core_engine_core_engine_post_shown(s->engine, s->shown_identity, target.revision,
                                                           target.generation, input);
    if (post != VERDICT_QUEUED)
        return false;
    enum verdict last = hybrid_drain_engine(s);
#if EXACT_LOCAL_CALLS
    if (last == VERDICT_ACCEPTED && activates(&input.event))
        hybrid_activate(s);
#endif
    hybrid_pump_loader(s, event_time(ms));
    return last == VERDICT_ACCEPTED || (last == VERDICT_IDLE && input.event.kind != API_EVENT_SUBMIT);
}

#if EXACT_SELECT_CONTROL
static const struct field_choice *shown_option(const struct desktop_choices *choices, struct slice shown) {
    struct slice row, rest, title, value;
    int64_t id;
    if (!slice_split_once(shown, TEXT("\0"), &row, &rest) || !slice_i64(row, &id)
        || !slice_split_once(rest, TEXT("\0"), &title, &value))
        return nullptr;
    // The title and value can survive a rebuilt menu. An unchanged mount can instead
    // match either one, but only after looking for an exact match in the whole menu.
    const struct field_choice *same_row = nullptr;
    EACH (option, choices->options) {
        if (!option->enabled)
            continue;
        bool same_title = slice_equal(option->title, title);
        bool same_value = slice_equal(option->value, value);
        if (same_title && same_value)
            return option;
        uint64_t key = ((uint64_t)option->generation << 32) | option->node;
        if (!same_row && key == (uint64_t)id && (same_title || same_value))
            same_row = option;
    }
    return same_row;
}
#endif

static bool press(struct hybrid_session *s, struct scene_target target, jlong ms) {
    if (!s || !snapshot_snapshot_accepts_target(&s->delta.snapshot, target))
        return false;
#if EXACT_DIALOGS
    struct bool_option handled = hybrid_dialog_press(s, target, TEXT(""), event_time(ms));
    if (handled.some)
        return handled.value;
#endif
    bool changed = false;
#if EXACT_ANDROID_TOGGLES
    const struct scene_item *item = snapshot_snapshot_item(&s->delta.snapshot, target.node);
    if (item && (item->node.kind == SCENE_KIND_CHECKBOX || item->node.kind == SCENE_KIND_SWITCH)) {
        hybrid_drain_engine(s);
        struct control_edit edit = {.kind = CONTROL_EDIT_TOGGLE};
        struct slice error = {};
        if (!core_engine_core_engine_edit_control(s->engine, target.node, edit, &changed, &error))
            changed = false;
#if EXACT_LOCAL_CALLS
        if (changed)
            hybrid_activate(s);
#endif
        hybrid_pump_loader(s, event_time(ms));
    }
#endif
    struct api_event event = {.kind = API_EVENT_PRESS, .press.node = target.node};
    return hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms) || changed;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_press(JNIEnv *, jclass, jlong handle, jlong revision,
                                                           jint node, jint generation, jlong ms) {
    HOST_CALL;
    return press(hybrid_get(handle), scene_target_new(revision, node, generation), ms);
}

#if EXACT_HREFS
JNIEXPORT jstring JNICALL Java_exact_android_HrefNative_pressOrExternalHref(
    JNIEnv *env, jclass, jlong handle, jlong revision, jint node, jint generation, jlong ms,
    [[maybe_unused]] jstring mouse) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    if (core_engine_core_engine_sync_auth_fence(s->engine)) {
        hybrid_pump_loader(s, event_time(ms));
        return nullptr;
    }
    if (core_engine_core_engine_seen_auth_epoch(s->engine) != s->snapshot_auth_epoch)
        return nullptr;
    struct scene_target target = scene_target_new(revision, node, generation);
#if EXACT_DIALOGS
    if (hybrid_dialog_blocks(s, target.node))
        return nullptr;
#endif
    struct external_href_outcome href = core_engine_core_engine_live_external_href(s->engine, target);
    if (href.kind == EXTERNAL_HREF_OUTCOME_EXTERNAL)
        return hybrid_string(env, href.external);
    if (href.kind != EXTERNAL_HREF_OUTCOME_NOT_EXTERNAL)
        return nullptr;
#if EXACT_PRESS_DETAIL
    struct slice detail = {};
    if (!hybrid_read_string(env, mouse, &detail))
        return nullptr;
    if (detail.length) {
        if (snapshot_snapshot_accepts_target(&s->delta.snapshot, target)) {
#if EXACT_DIALOGS
            if (hybrid_dialog_press(s, target, detail, event_time(ms)).some)
                return nullptr;
#endif
            struct api_event event = {
                .kind = API_EVENT_NATIVE,
                .native = {target, NATIVE_EVENT_ACTIVATE, 0, detail},
            };
            hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms);
        }
        return nullptr;
    }
#endif
    press(s, target, ms);
    return nullptr;
}
#endif

#if EXACT_ANDROID_OPEN_URL
JNIEXPORT jobjectArray JNICALL Java_exact_android_OpenUrlNative_take(JNIEnv *env, jclass, jlong handle,
                                                                     jlong epoch) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    bool current = core_engine_core_engine_seen_auth_epoch(s->engine) == (uint64_t)epoch;
    struct slice_list *urls = core_engine_core_engine_android_launches(s->engine);
    jobjectArray result = current && urls->count ? hybrid_strings(env, urls->at, urls->count) : nullptr;
    *urls = (struct slice_list){};
    return result;
}
#endif

#if EXACT_ANDROID_HAPTICS
static void haptic(void *context, uint8_t kind) {
    struct u8_list *kinds = context;
    PUSH(kinds, kind);
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_HapticNative_take(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct u8_list kinds = {};
    core_engine_core_engine_take_haptics(s->engine, haptic, &kinds);
    return kinds.count ? hybrid_bytes(env, kinds) : nullptr;
}
#endif

JNIEXPORT jboolean JNICALL Java_exact_android_Native_text(JNIEnv *env, jclass, jlong handle, jlong revision,
                                                          jint node, jint generation, jstring value,
                                                          jboolean secure, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct scene_target target = scene_target_new(revision, node, generation);
    struct slice text = {};
    if (!s || !value || !hybrid_read_string(env, value, &text))
        return false;
    if (!snapshot_snapshot_accepts_target(&s->delta.snapshot, target)) {
#if EXACT_DIALOGS
        hybrid_dialog_text(s, target.node, false);
#endif
        return false;
    }
#if EXACT_SELECT_CONTROL
    struct desktop_choices_option choices = desktop_choices_read(&s->delta.snapshot, target.node);
    if (choices.some) {
        const struct field_choice *choice = shown_option(&choices.value, text);
        if (!choice)
            return false;
        hybrid_drain_engine(s);
        bool changed = false;
        struct slice error = {};
        bool ok = core_engine_core_engine_choose(s->engine, target.node, choice, &changed, &error);
#if EXACT_LOCAL_CALLS
        if (ok && changed)
            hybrid_activate(s);
#endif
        hybrid_pump_loader(s, event_time(ms));
        return ok && changed;
    }
#endif
    bool accepted = hybrid_run_displayed(s, target, shown_input_text(target.node, text, secure != 0), ms);
#if EXACT_DIALOGS
    hybrid_dialog_text(s, target.node, accepted);
#endif
    return accepted;
}

#if EXACT_COMPOSITION
JNIEXPORT jboolean JNICALL Java_exact_android_CompositionNative_report(
    JNIEnv *env, jclass, jlong handle, jlong revision, jint node, jint generation, jboolean start,
    jstring value, jstring data, jboolean secure, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice segment, text;
    if (!s || !data || !value || !hybrid_read_string(env, data, &segment)
        || !hybrid_read_string(env, value, &text) || text.length > UINT32_MAX - segment.length)
        return false;
    struct scene_target target = scene_target_new(revision, node, generation);
    // The low bit retains capture-time privacy. The remaining bits count UTF-8 bytes.
    uint64_t request = ((uint64_t)segment.length << 1) | (secure != 0);
    enum native_event kind = start ? NATIVE_EVENT_COMPOSITION_START : NATIVE_EVENT_COMPOSITION_END;
    struct builder payload = {};
    put(&payload, segment);
    put(&payload, text);
    struct api_event event = {
        .kind = API_EVENT_NATIVE,
        .native = {target, kind, request, built(&payload)},
    };
    return hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms);
}
#endif

#if EXACT_KEY_ROUTES
JNIEXPORT jboolean JNICALL Java_exact_android_KeyNative_send(JNIEnv *env, jclass, jlong handle,
                                                             jlong revision, jint node, jint generation,
                                                             jstring key, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice text;
    if (!s || !key || !hybrid_read_string(env, key, &text))
        return false;
    struct scene_target target = scene_target_new(revision, node, generation);
    struct api_event event = {
        .kind = API_EVENT_NATIVE,
        .native = {target, NATIVE_EVENT_KEY, 0, text},
    };
    return hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms)
           && !core_engine_core_engine_native_decision(s->engine).allowed;
}
#endif

JNIEXPORT jboolean JNICALL Java_exact_android_Native_submit(JNIEnv *, jclass, jlong handle, jlong revision,
                                                            jint node, jint generation, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct scene_target target = scene_target_new(revision, node, generation);
    if (!s || !snapshot_snapshot_accepts_target(&s->delta.snapshot, target)
        || !snapshot_snapshot_field_accepts_submit(&s->delta.snapshot, target.node))
        return false;
    struct api_event event = {.kind = API_EVENT_SUBMIT, .submit.target = target};
    return hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_fieldEditQueued(JNIEnv *, jclass, jlong handle,
                                                                    jlong revision, jint node,
                                                                    jint generation) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct scene_target target = scene_target_new(revision, node, generation);
    return s && core_engine_core_engine_field_edit_queued(s->engine, target);
}

static bool scroll_ended(struct hybrid_session *s, uint32_t node, uint32_t generation,
                         struct slice value, jlong ms) {
    // Match the canvas's last float sample before widening to the engine's double.
    struct slice left, right;
    float offset, maximum;
    if (!slice_split_once(value, TEXT("/"), &left, &right)
        || !slice_f32(left, &offset) || !slice_f32(right, &maximum))
        return false;
    const struct scene_header *h = &s->delta.snapshot.header;
    struct scene_target target = scene_target_new(h->revision, node, generation);
    struct scene_observation_u8_list_pair sample =
        api_scroll_observation(h->session, h->generation, target, offset, maximum, true);
    struct api_event event = {.kind = API_EVENT_OBSERVED, .observed = {sample.first, sample.second}};
    return post_one(s, event, ms);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_nativeEvent(JNIEnv *env, jclass, jlong handle,
                                                                 jlong revision, jint node, jint generation,
                                                                 jint wire_kind, jstring value, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice payload = {};
    if (!s || wire_kind < 0 || !value || !hybrid_read_string(env, value, &payload))
        return false;
    enum { SCROLL_ENDED = 255, HIDDEN_TEXT = 1 << 8 };
    if (wire_kind == SCROLL_ENDED)
        return scroll_ended(s, node, generation, payload, ms);
    struct native_event_option kind = native_event_of(wire_kind & ~HIDDEN_TEXT);
    if (!kind.some)
        return false;
    struct scene_target target = scene_target_new(revision, node, generation);
#if EXACT_CONTEXT_EVENTS
    if (kind.value == NATIVE_EVENT_CONTEXTMENU)
        return hybrid_context_press(s, target, payload, ms);
#endif
#if EXACT_PRESS_DETAIL
    if (kind.value == NATIVE_EVENT_ACTIVATE && payload.length) {
        if (!snapshot_snapshot_accepts_target(&s->delta.snapshot, target))
            return false;
#if EXACT_DIALOGS
        struct bool_option handled = hybrid_dialog_press(s, target, payload, event_time(ms));
        if (handled.some)
            return handled.value;
#endif
    }
#endif
    [[maybe_unused]] bool image = false;
#if EXACT_CANVAS_IMAGES && (EXACT_ANDROID_IMAGE_EVENTS || !EXACT_CORE_PRODUCT)
    if (kind.value == NATIVE_EVENT_LOAD || kind.value == NATIVE_EVENT_IMAGE_ERROR) {
        // A replacement source can keep the same node generation.
        const struct scene_item *item = snapshot_snapshot_item(&s->delta.snapshot, target.node);
        image = item && item->node.kind == SCENE_KIND_IMAGE;
        if (image && (target.revision != s->delta.snapshot.header.revision || hybrid_pending(s)))
            return false;
    }
#endif
#if EXACT_ANDROID_CANVAS && EXACT_CANVAS_PANS && EXACT_DIALOGS
    if ((kind.value == NATIVE_EVENT_PAN || kind.value == NATIVE_EVENT_PAN_RELEASE)
        && (s->dialogs->deferred.count || hybrid_dialog_blocks(s, target.node))) {
        struct bool_option captured =
            core_engine_core_engine_pan_before_dialog(s->engine, target, kind.value, payload);
        if (!captured.some)
            return false;
        if (hybrid_dialog_blocks(s, target.node) || hybrid_invoker_changes_stack(s, event_time(ms))) {
            if (!captured.value)
                return false;
            kind.value = NATIVE_EVENT_PAN_CANCEL;
            payload = TEXT("");
        }
    }
#endif
    struct api_event event = {
        .kind = API_EVENT_NATIVE,
        .native = {target, kind.value, (wire_kind & HIDDEN_TEXT) != 0, payload},
    };
    struct shown_input input = shown_input_from_api_event(event);
#if EXACT_ANDROID_CANVAS && EXACT_DISPATCH_RECEIPT
    bool pan = (EXACT_CANVAS_PANS || !EXACT_CORE_PRODUCT)
               && (kind.value == NATIVE_EVENT_PAN || kind.value == NATIVE_EVENT_PAN_RELEASE
                   || kind.value == NATIVE_EVENT_PAN_CANCEL);
    if (image || pan) {
        enum verdict post = core_engine_core_engine_post_shown(s->engine, s->shown_identity,
                                                               target.revision, target.generation, input);
        // A preceding timer can be refused in the same turn as an accepted callback.
        bool accepted = post == VERDICT_QUEUED && hybrid_drain_engine(s) != VERDICT_IDLE
                        && core_engine_core_engine_last_dispatch_verdict(s->engine) == VERDICT_ACCEPTED;
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
        if (!image)
            core_engine_core_engine_set_pan_shows(s->engine, (struct u32_bool_pair_list){});
#endif
        if (post == VERDICT_QUEUED)
            hybrid_pump_loader(s, event_time(ms));
        return accepted;
    }
#endif
    bool accepted = hybrid_run_displayed(s, target, input, ms);
#if EXACT_DIALOGS
    if (kind.value == NATIVE_EVENT_CONTROL_CHANGE || kind.value == NATIVE_EVENT_MARKED_INPUT)
        hybrid_dialog_text(s, target.node, accepted);
#endif
    return accepted;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_scroll(JNIEnv *, jclass, jlong handle, jint node,
                                                            jfloat offset, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct api_event event = {
        .kind = API_EVENT_SCROLL,
        .scroll = {.node = (uint32_t)node, .motion = {.kind = SCROLL_MOTION_OFFSET, .offset = offset}},
    };
    return s && post_one(s, event, ms);
}

bool hybrid_quiet(struct hybrid_session *s, uint32_t node, float pair[2]) {
    struct f64_f64_pair_option quiet = core_engine_core_engine_scroll_quiet_interval(s->engine, node);
    if (!quiet.some)
        return false;
    // A float rounded outside the interval could suppress a required scroll update.
    float lo = (float)quiet.value.first;
    float hi = (float)quiet.value.second;
    pair[0] = lo < quiet.value.first ? nextafterf(lo, INFINITY) : lo;
    pair[1] = hi > quiet.value.second ? nextafterf(hi, -INFINITY) : hi;
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_quietInterval(JNIEnv *env, jclass, jlong handle,
                                                                   jint node, jfloatArray out) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !out || (*env)->GetArrayLength(env, out) < 2)
        return false;
    float pair[2];
    bool found = hybrid_quiet(s, node, pair);
    hybrid_sent_quiet(s, node, found ? pair : nullptr);
    if (!found)
        return false;
    (*env)->SetFloatArrayRegion(env, out, 0, 2, pair);
    return !(*env)->ExceptionCheck(env);
}

bool hybrid_back(struct hybrid_session *s, uint64_t now_ms, struct u64_option expected) {
    if (!s)
        return false;
#if EXACT_DIALOGS
    if (!hybrid_no_dialogs(s))
        return false;
#endif
    if (expected.some) {
        struct u64_option top = core_engine_core_engine_back_top_visit(s->engine);
        if (!top.some || top.value != expected.value)
            return false;
    }
    if (core_engine_core_engine_post_back_fenced(s->engine, expected) != VERDICT_QUEUED)
        return false;
    enum verdict last = hybrid_drain_engine(s);
#if EXACT_BACK_FENCE_ACTIVE
    last = core_engine_core_engine_last_dispatch_verdict(s->engine);
#endif
    hybrid_pump_loader(s, now_ms);
    return last == VERDICT_ACCEPTED;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_back(JNIEnv *, jclass, jlong handle, jlong ms,
                                                          jlong expected_visit) {
    HOST_CALL;
    struct u64_option expected = {expected_visit >= 0, (uint64_t)expected_visit};
    return hybrid_back(hybrid_get(handle), event_time(ms), expected);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_viewportCover(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return !s || core_engine_core_engine_viewport_cover(s->engine);
}

static bool resize_accepted(struct hybrid_session *s, struct slice name, enum verdict result,
                            bool preserve_error) {
    if (result == VERDICT_ACCEPTED || result == VERDICT_IDLE)
        return true;
    struct model_refusal_option why = core_engine_core_engine_resize_refusal(s->engine);
    struct slice detail = why.some ? why.value.detail : (struct slice){};
    if (!preserve_error || !s->error.length)
        s->error = format("{} refused: {} {}", name, session_verdict_debug(result), detail);
    return false;
}

#if EXACT_REDUCED_MOTION || EXACT_VIEWPORT_SCHEME || !EXACT_CORE_PRODUCT
bool hybrid_update_preferences(struct hybrid_session *s, uint32_t next, struct slice name, uint64_t now_ms) {
    enum verdict result = core_engine_core_engine_resize_preferences(s->engine, next);
    if (!resize_accepted(s, name, result, false))
        return false;
    hybrid_pump_loader(s, now_ms);
    return true;
}
#endif

static float resize_window(struct hybrid_session *s, struct api_viewport viewport,
                           struct safe_area_insets bars, float keyboard, jlong ms) {
    struct keyboard_policy_option policy = core_engine_core_engine_keyboard_policy(s->engine);
    bool safe = !core_engine_core_engine_viewport_cover(s->engine);
    float bottom = policy.some && policy.value != KEYBOARD_POLICY_RESIZE_CONTENT
                       ? bars.bottom
                       : fmaxf(bars.bottom, keyboard);
    float full_height = viewport.height;
    struct safe_area_insets edges = bars;
    if (safe) {
        viewport.width -= bars.left + bars.right;
        viewport.height -= bars.top + bottom;
        edges = (struct safe_area_insets){};
    } else if (!policy.some) {
        edges.bottom = bottom;
    } else if (policy.value == KEYBOARD_POLICY_RESIZE_CONTENT && keyboard > 0) {
        viewport.height -= keyboard;
        edges.bottom = fmaxf(bars.bottom - keyboard, 0);
    }
    if (viewport.width <= 0 || viewport.height <= 0)
        return NAN;
    enum verdict result;
    if (!policy.some) {
        result = core_engine_core_engine_resize_with_insets(s->engine, viewport, edges);
    } else {
        struct viewport_sample sample = core_engine_core_engine_viewport_sample(s->engine);
        sample.width = viewport.width;
        sample.height = viewport.height;
        sample.font = viewport.font;
        sample.safe_area = edges;
        sample.keyboard_height = keyboard;
        float gap = safe ? bottom : full_height - viewport.height;
        result = core_engine_core_engine_resize_placed(s->engine, sample, gap);
    }
    bool ok = resize_accepted(s, TEXT("resize"), result, true);
    hybrid_pump_loader(s, event_time(ms));
    return ok || !policy.some ? bottom : NAN;
}

JNIEXPORT jfloat JNICALL Java_exact_android_Native_resizeWindow(
    JNIEnv *env, jclass, jlong handle, jfloat width, jfloat height, hybrid_window_font value,
    jfloat top, jfloat right, jfloat bottom, jfloat left, jfloat keyboard, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct hybrid_font_sample font = {};
    if (!s || !hybrid_font_read(env, value, &font))
        return NAN;
    hybrid_font_stage(s->engine, &font);
    struct api_viewport viewport = {width, height, font.points};
    struct safe_area_insets bars = {top, right, bottom, left};
    float padding = resize_window(s, viewport, bars, keyboard, ms);
    hybrid_font_stage(s->engine, nullptr);
    return padding;
}

void hybrid_follow_app_scheme(struct hybrid_session *s) {
    uint8_t scheme = core_engine_core_engine_app_scheme(s->engine);
    bool dark = scheme == 2 || (scheme != 1 && s->system_dark);
    if (dark != s->dark) {
        s->dark = dark;
        if (s->delta.snapshot.roots.count)
            s->pending_theme_refresh = true;
    }
}

static bool set_dark(struct hybrid_session *s, bool dark, [[maybe_unused]] uint64_t now_ms) {
    if (!s || s->system_dark == dark)
        return false;
#if EXACT_VIEWPORT_SCHEME || !EXACT_CORE_PRODUCT
    const uint32_t dark_bit = 1u << 4;
    uint32_t next = core_engine_core_engine_viewport_sample(s->engine).preferences;
    next = (next & ~dark_bit) | (dark ? dark_bit : 0);
    if (!hybrid_update_preferences(s, next, TEXT("colour scheme"), now_ms))
        return false;
#endif
    s->system_dark = dark;
    hybrid_follow_app_scheme(s);
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_setDark(JNIEnv *, jclass, jlong handle, jboolean dark) {
    HOST_CALL;
    return set_dark(hybrid_get(handle), dark != 0, 0);
}

#if EXACT_VIEWPORT_SCHEME
JNIEXPORT jboolean JNICALL Java_exact_android_WindowScheme_setDark(JNIEnv *, jclass, jlong handle,
                                                                   jboolean dark, jlong ms) {
    HOST_CALL;
    return set_dark(hybrid_get(handle), dark != 0, event_time(ms));
}
#endif

#if EXACT_APP_SCHEME
JNIEXPORT jint JNICALL Java_exact_android_SchemeNative_take(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || s->pending_theme_refresh || (s->window_dark.some && s->window_dark.value == s->dark))
        return -1;
    s->window_dark = (struct bool_option){true, s->dark};
    return s->dark;
}
#endif
#endif
