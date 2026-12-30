// engine/core-engine/src/input/frames.rs
#include "../core-engine.h"

#if (EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER
static struct plan_value frames_number(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value frames_bool(bool b) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = b};
}

// frames.rs:8-27
struct plan_value frames_navigation(struct bool_x3 state, struct slice_x5 texts) {
    struct slice url = texts.at[0], destination = texts.at[1], title = texts.at[2], error = texts.at[3],
                 message = texts.at[4];
    return plan_value_record(LIST_OF(
        struct plan_value_list, plan_value_str(url), plan_value_str(destination), frames_number(0.),
        plan_value_str(TEXT("")), plan_value_str(title), plan_value_list((struct plan_value_list){}),
        frames_bool(state.at[0]), frames_bool(state.at[1]), frames_bool(state.at[2]), frames_bool(false),
        plan_value_str(TEXT("")), plan_value_str(error), plan_value_str(message), frames_bool(false)));
}
#endif

#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE                  \
    && EXACT_ANDROID_FRAMES
// The first `count` pieces of `text` split at line breaks, as Rust's `splitn(count, '\n')` yields them.
static struct slice_list frames_splitn(struct slice text, uint32_t count) {
    struct slice_list pieces = {};
    struct slice rest = text;
    while (pieces.count + 1 < count) {
        struct slice before, after;
        if (!slice_split_once(rest, TEXT("\n"), &before, &after))
            break;
        PUSH(&pieces, before);
        rest = after;
    }
    if (pieces.count < count)
        PUSH(&pieces, rest);
    return pieces;
}
#endif

#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE                  \
    && EXACT_ANDROID_FRAMES
// frames.rs:34-72
struct verdict_option core_engine_core_engine_frame_event(struct core_engine_core_engine *self,
                                                          struct scene_target target, enum native_event kind,
                                                          struct slice value, struct api_write_list *writes) {
    uint64_t session = producer_session(&self->view.scene);
    if (kind == NATIVE_EVENT_INTRINSIC_SIZE) {
        struct slot_id_u32_pair_option resource =
            core_engine_core_engine_webview_target(self, session, target);
        if (!resource.some)
            return (struct verdict_option){};
        struct f32_f32_slice_triple_option fit_value = frames_fit(value);
        if (!fit_value.some)
            return (struct verdict_option){true, VERDICT_APP_REFUSED};
        bool fits =
            core_engine_core_engine_webview_source_matches(self, session, target, fit_value.value.third)
            && core_engine_core_engine_webview_size(self, session, target, resource.value.second,
                                                    fit_value.value.first, fit_value.value.second);
        return (struct verdict_option){true, fits ? VERDICT_ACCEPTED : VERDICT_DROPPED};
    }
    struct event_kind_slice_plan_value_triple_option parsed = {};
    switch (kind) {
    case NATIVE_EVENT_NAVIGATE:
        parsed = frames_report(value);
        break;
    case NATIVE_EVENT_MESSAGE:
        parsed = frames_message(value);
        break;
    default:
        return (struct verdict_option){};
    }
    struct slot_id_u32_pair_option found = core_engine_core_engine_webview_target(self, session, target);
    if (!found.some)
        return (struct verdict_option){};
    struct slot_id slot = found.value.first;
    if (!parsed.some)
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    enum event_kind event = parsed.value.first;
    struct slice source = parsed.value.second;
    if (!core_engine_core_engine_webview_source_matches(self, session, target, source)
        || !(self->session.some && state_session_handler(&self->session.value, slot, event).some))
        return (struct verdict_option){true, VERDICT_DROPPED};
    return (struct verdict_option){
        true, core_engine_core_engine_deliver_action(
                  self, slot, event, (struct plan_value_option){true, parsed.value.third}, writes)};
}
#endif

#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE                  \
    && EXACT_ANDROID_FRAMES
// frames.rs:78-82
struct f32_f32_slice_triple_option frames_fit(struct slice value) {
    struct slice width_text, rest, height_text, source;
    if (!slice_split_once(value, TEXT("\n"), &width_text, &rest))
        return (struct f32_f32_slice_triple_option){};
    if (!slice_split_once(rest, TEXT("\n"), &height_text, &source))
        return (struct f32_f32_slice_triple_option){};
    float width = 0.f, height = 0.f;
    if (!slice_f32(width_text, &width) || !slice_f32(height_text, &height))
        return (struct f32_f32_slice_triple_option){};
    return (struct f32_f32_slice_triple_option){true, {width, height, source}};
}
#endif

#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE                  \
    && EXACT_ANDROID_FRAMES
// frames.rs:86-91
struct event_kind_slice_plan_value_triple_option frames_message(struct slice value) {
    struct slice_list lines = frames_splitn(value, 4);
    if (lines.count < 4)
        return (struct event_kind_slice_plan_value_triple_option){};
    struct slice id = lines.at[0], origin = lines.at[1], source = lines.at[2], data = lines.at[3];
    struct plan_value record = plan_value_record(
        LIST_OF(struct plan_value_list, plan_value_str(data), plan_value_str(origin), plan_value_str(id)));
    return (struct event_kind_slice_plan_value_triple_option){true, {EVENT_KIND_MESSAGE, source, record}};
}
#endif

#if ((EXACT_NATIVE && EXACT_ANDROID_FRAMES) || CORE_ENGINE_DOCUMENT_READER) && EXACT_NATIVE                  \
    && EXACT_ANDROID_FRAMES
// frames.rs:96-106
struct event_kind_slice_plan_value_triple_option frames_report(struct slice value) {
    struct slice_list lines = frames_splitn(value, 8);
    if (lines.count < 8)
        return (struct event_kind_slice_plan_value_triple_option){};
    size_t index = 0;
    if (!slice_size(lines.at[0], &index) || index >= FRAME_EVENTS.count)
        return (struct event_kind_slice_plan_value_triple_option){};
    enum event_kind event = FRAME_EVENTS.at[index];
    uint8_t state = 0;
    if (!slice_u8(lines.at[1], &state))
        return (struct event_kind_slice_plan_value_triple_option){};
    struct bool_x3 bits = {{(state & 1) != 0, (state & 2) != 0, (state & 4) != 0}};
    struct slice_x5 texts = {{lines.at[2], lines.at[3], lines.at[4], lines.at[5], lines.at[6]}};
    struct plan_value record = frames_navigation(bits, texts);
    return (struct event_kind_slice_plan_value_triple_option){true, {event, lines.at[7], record}};
}
#endif
