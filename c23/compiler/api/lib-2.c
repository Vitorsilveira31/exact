// engine/api/src/lib.rs
#include "scroll-input.h"

// lib.rs:30-56
// A completed report carries the actual resting offset. Only intermediate changes may be
// coalesced across frames by the engine worker.
struct scene_observation_u8_list_pair api_scroll_observation(uint64_t session, uint32_t generation,
                                                             struct scene_target target, double offset,
                                                             double maximum, bool completed) {
    // Keep the native range and its position in the same coalesced observation.
    struct u8_list value = bytes_of_text(format("{}/{}", offset, maximum));
    struct scene_observation record = {
        .session = session,
        .generation = generation,
        .revision = target.revision,
        .node = target.node,
        .node_generation = target.generation,
        .kind = SCENE_OBSERVED_SCROLL,
        .phase = completed ? SCENE_PHASE_COMPLETED : SCENE_PHASE_CHANGED,
        .value_count = value.count,
    };
    return (struct scene_observation_u8_list_pair){record, value};
}

#if EXACT_NATIVE
// lib.rs:63-89
// A host's answer to a list's placement request, or with sequence 0 the input epoch a gesture
// began (LLP 1172.002.001 D2). `applied` is the run's total the host has applied, and `offset`
// its observed position.
struct scene_observation_u8_list_pair api_placement_observation(uint64_t session, uint32_t generation,
                                                                struct scene_target target,
                                                                struct u32_x3 arg3, double applied,
                                                                double offset, bool cancelled) {
    struct u8_list value = bytes_of_text(format("{} {} {} {} {} {}", arg3.at[0], arg3.at[1], arg3.at[2],
                                                applied, offset, (uint32_t)cancelled));
    struct scene_observation record = {
        .session = session,
        .generation = generation,
        .revision = target.revision,
        .node = target.node,
        .node_generation = target.generation,
        .kind = SCENE_OBSERVED_PLACEMENT,
        .phase = SCENE_PHASE_COMPLETED,
        .value_count = value.count,
    };
    return (struct scene_observation_u8_list_pair){record, value};
}
#endif

// lib.rs:397-402
struct slice_slice_option_pair field_choice_lines(const struct field_choice *self) {
    struct slice title, line;
    if (slice_split_once(self->title, TEXT("\t\n"), &title, &line))
        return (struct slice_slice_option_pair){title, {true, line}};
    return (struct slice_slice_option_pair){self->title, {}};
}

// lib.rs:1007-1018
struct u32_option api_event_text_edit_node(const struct api_event *self) {
    switch (self->kind) {
    case API_EVENT_TEXT:
        return (struct u32_option){true, self->text.node};
#if EXACT_NATIVE
    case API_EVENT_NATIVE:
        if (self->native.kind == NATIVE_EVENT_MARKED_INPUT)
            return (struct u32_option){true, self->native.target.node};
        break;
#endif
    default:
        break;
    }
    return (struct u32_option){};
}

#if EXACT_NATIVE
// lib.rs:1031-1036
struct shown_input shown_input_text(uint32_t node, struct slice text, bool secure_at_capture) {
    return (struct shown_input){
        .event = {.kind = API_EVENT_TEXT, .text = {node, text}},
        .secure_at_capture = secure_at_capture,
    };
}
#endif

#if EXACT_NATIVE
// lib.rs:1054-1059
struct shown_input shown_input_observation(struct scene_observation record, struct u8_list value,
                                           bool secure_at_capture) {
    return (struct shown_input){
        .event = {.kind = API_EVENT_OBSERVED, .observed = {record, value}},
        .secure_at_capture = secure_at_capture,
    };
}
#endif

// lib.rs:1062-1064
struct api_event_bool_pair shown_input_into_parts(struct shown_input self) {
    return (struct api_event_bool_pair){self.event, self.secure_at_capture};
}

// lib.rs:1068-1073
struct shown_input shown_input_from_api_event(struct api_event event) {
    return (struct shown_input){.event = event, .secure_at_capture = false};
}
