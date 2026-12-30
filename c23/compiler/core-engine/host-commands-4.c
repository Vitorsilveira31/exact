// engine/core-engine/src/host_commands.rs
#include "scene-commands.h"
#include "media.h"

#if EXACT_MAC_TEXT_EXPORT
// The text of a value that is a string, `as_str`.
static bool text_export_str(const struct plan_value *value, struct slice *out) {
    if (value->kind != PLAN_VALUE_STR)
        return false;
    *out = value->str;
    return true;
}

// A character that a file name cannot hold: the reserved punctuation, or a control character.
static bool text_export_bad_char(uint32_t c) {
    switch (c) {
    case '<':
    case '>':
    case ':':
    case '"':
    case '/':
    case '\\':
    case '|':
    case '?':
    case '*':
        return true;
    default:
        return is_control(c);
    }
}

// The suffixes of the files that a text export writes.
static bool text_export_suffix(struct slice ext) {
    return slice_equal_ignore_case(ext, TEXT("txt")) || slice_equal_ignore_case(ext, TEXT("md"))
           || slice_equal_ignore_case(ext, TEXT("tsv")) || slice_equal_ignore_case(ext, TEXT("json"));
}

// host_commands.rs:332-353
struct slice_slice_pair *host_commands_text_export(struct plan_value_list args) {
    if (args.count != 4 || args.at[1].kind != PLAN_VALUE_OPTION || args.at[1].option)
        return nullptr;
    struct slice id = {}, name = {}, text = {};
    if (!text_export_str(&args.at[0], &id) || !text_export_str(&args.at[2], &name)
        || !text_export_str(&args.at[3], &text))
        return nullptr;
    struct slice stem = {}, ext = {};
    if (!slice_rsplit_once(name, TEXT("."), &stem, &ext))
        return nullptr;
    if (name.length > 255 || slice_trim(stem).length == 0 || slice_starts(name, TEXT("."))
        || !text_export_suffix(ext))
        return nullptr;
    for (uint32_t i = 0; i < name.length;) {
        if (text_export_bad_char(next_code_point(name, &i)))
            return nullptr;
    }
    if (text.length > 64 * 1024)
        return nullptr;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == 0)
            return nullptr;
    }
    struct slice_list parts = LIST_OF(struct slice_list, name, id);
    return BOX(((struct slice_slice_pair){slice_join(parts, TEXT("\0")), text}));
}
#endif

// The alignment that a value names, or the default when it names none (`align` of host_commands.rs).
static uint8_t host_commands_align(const struct plan_value *value, uint8_t fallback) {
    if (value->kind != PLAN_VALUE_STR)
        return fallback;
    if (slice_is(value->str, "start"))
        return 0;
    if (slice_is(value->str, "center"))
        return 1;
    if (slice_is(value->str, "end"))
        return 2;
    if (slice_is(value->str, "nearest"))
        return 3;
    return fallback;
}

// host_commands.rs:389-398
struct u8_x2 host_commands_alignment(const struct plan_value *block, const struct plan_value *inline_) {
    return (struct u8_x2){{host_commands_align(block, 0), host_commands_align(inline_, 3)}};
}

// The position of an aligned reveal, from its block, inline and behavior values.
static struct reveal_position host_commands_reveal_position(const struct plan_value *block,
                                                            const struct plan_value *inline_,
                                                            const struct plan_value *behavior) {
    struct u8_x2 align = host_commands_alignment(block, inline_);
    bool smooth = behavior->kind == PLAN_VALUE_STR && slice_is(behavior->str, "smooth");
    return (struct reveal_position){.kind = REVEAL_POSITION_ALIGN,
                                    .align = {align.at[0], align.at[1], smooth}};
}

// host_commands.rs:400-447
struct host_command_slice_reveal_target_option host_commands_reveal(struct state_session *session,
                                                                    struct plan_value_list args) {
    struct reveal_target target = {};
    struct reveal_position position = {};
    if (args.count == 4) {
        if (args.at[0].kind != PLAN_VALUE_STR)
            return (struct host_command_slice_reveal_target_option){};
        target = (struct reveal_target){.kind = REVEAL_TARGET_ELEMENT, .element = args.at[0].str};
        position = host_commands_reveal_position(&args.at[1], &args.at[2], &args.at[3]);
    } else if (args.count == 7) {
        const struct plan_value *name = &args.at[0];
        const struct plan_value *key = &args.at[1];
        const struct plan_value *block = &args.at[2];
        const struct plan_value *inline_ = &args.at[3];
        const struct plan_value *behavior = &args.at[4];
        const struct plan_value *outer =
            args.at[5].kind == PLAN_VALUE_OPTION && !args.at[5].option ? nullptr : &args.at[5];
        const struct plan_value *offset = &args.at[6];
        if (offset->kind == PLAN_VALUE_NUMBER && isfinite(offset->number)
            && isfinite((float)offset->number)) {
            position = (struct reveal_position){.kind = REVEAL_POSITION_OFFSET,
                                                .offset = float_bits((float)offset->number)};
        } else if (offset->kind == PLAN_VALUE_OPTION && !offset->option) {
            position = host_commands_reveal_position(block, inline_, behavior);
        } else {
            return (struct host_command_slice_reveal_target_option){};
        }
        bool smooth = position.kind == REVEAL_POSITION_ALIGN && position.align.smooth;
        struct slice block_text = block->kind == PLAN_VALUE_STR ? block->str : TEXT("start");
        if (name->kind != PLAN_VALUE_STR)
            return (struct host_command_slice_reveal_target_option){};
        struct f64_option number = {};
        if (offset->kind == PLAN_VALUE_NUMBER)
            number = (struct f64_option){true, offset->number};
        struct slot_id_f64_option_pair_option row = {};
        struct action_fault_u32_event_error_trap fault = {};
        if (!state_session_reveal_row(session, name->str, key, block_text, outer, number, smooth, &row,
                                      &fault)
            || !row.some)
            return (struct host_command_slice_reveal_target_option){};
        if (row.value.second.some)
            position = (struct reveal_position){.kind = REVEAL_POSITION_OFFSET,
                                                .offset = float_bits((float)row.value.second.value)};
        target = (struct reveal_target){.kind = REVEAL_TARGET_ROW, .row = row.value.first};
    } else {
        return (struct host_command_slice_reveal_target_option){};
    }
    struct host_command_slice_reveal_target command = {
        .kind = HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL,
        .reveal = {target, position},
    };
    return (struct host_command_slice_reveal_target_option){true, command};
}

#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS || EXACT_ANDROID_FRAMES || EXACT_MEDIA_SEEK                   \
    || EXACT_MOTION_TRANSACTION || EXACT_VIDEO_PICTURE
// Whether `take_scene_commands` delivers a command now: the arms of its `extract_if`.
static bool host_command_delivered_now(const struct host_command *command) {
    switch (command->kind) {
#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
    case HOST_COMMAND_FRAME:
        return true;
#endif
#if EXACT_MEDIA_SEEK
    case HOST_COMMAND_SEEK_MEDIA:
        return true;
#endif
#if EXACT_VIDEO_PICTURE
    case HOST_COMMAND_FLOAT_VIDEO:
        return true;
#endif
#if EXACT_MOTION_TRANSACTION
    case HOST_COMMAND_STILL_TRANSITIONS:
        return true;
#endif
    case HOST_COMMAND_REVEAL:
    case HOST_COMMAND_REVEAL_INSETS:
        return EXACT_LIST_REVEALS;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_REVEAL_TICKET:
        return EXACT_LIST_REVEALS;
#endif
#if EXACT_FIELD_COMMANDS
    case HOST_COMMAND_FOCUS:
    case HOST_COMMAND_BLUR:
    case HOST_COMMAND_BLUR_FIELD:
        return true;
#endif
    default:
        return false;
    }
}

// host_commands.rs:462-483
// Deliver reveals, focus and frame commands in action order. URLs still wait for acknowledgement
// and the account check.
void core_engine_core_engine_take_scene_commands(struct core_engine_core_engine *self,
                                                 struct acknowledgement shown,
                                                 struct host_command_list *out) {
    if (!self->window.in_flight_host_commands.some)
        return;
    if (!acknowledgement_equal(self->window.in_flight_host_commands.value.first, shown))
        return;
    struct host_command_list *commands = &self->window.in_flight_host_commands.value.second;
    struct host_command_list kept = {};
    EACH (command, *commands) {
        if (host_command_delivered_now(command))
            PUSH(out, *command);
        else
            PUSH(&kept, *command);
    }
    *commands = kept;
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_LEVEL
// host_commands.rs:840-847
// The id of a mounted element, for a host that keeps it beside its own copy of the element.
struct scene_delta_text_option core_engine_core_engine_element_id(struct core_engine_core_engine *self,
                                                                 uint32_t node, uint32_t generation) {
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, node, generation);
    if (!shown.some)
        return (struct scene_delta_text_option){};
    struct reader_projection reader = state_session_reader(shown.value.first);
    struct text_node_option row = reader_projection_get(&reader, shown.value.second);
    if (!row.some)
        return (struct scene_delta_text_option){};
    return properties_properties_string(&row.value.properties, STRING_PROPERTY_ID);
}
#endif

#if CORE_ENGINE_APP_MODULES && EXACT_HOST_APPKIT
// host_commands.rs:870-877
struct content_owner_id core_engine_core_engine_named_origin(struct core_engine_core_engine *self,
                                                             struct slice id) {
    uint32_t node = UINT32_MAX;
    uint32_t generation = 0;
    const struct command_target *target =
        slice_command_target_map_get(core_engine_core_engine_command_targets(self), id);
    if (target && target->unique) {
        struct u32_option found = core_engine_core_engine_node_generation(self, target->node);
        if (found.some) {
            node = target->node;
            generation = found.value;
        }
    }
    return (struct content_owner_id){node, generation};
}
#endif
