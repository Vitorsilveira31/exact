// engine/core-engine/src/gesture_commit.rs
#include "core-engine.h"

#if EXACT_NATIVE
static bool gesture_commit_height_release_allowed(struct state_session *session, struct slot_id handle);
#endif
#if EXACT_NATIVE && EXACT_SNAP_CHANGES
static struct plan_value_option core_engine_core_engine_snap_target(struct core_engine_core_engine *self,
                                                                    struct slot_id slot);
#endif

#if EXACT_NATIVE
static struct plan_value gesture_number(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value gesture_bool(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

static uint32_t gesture_commas(struct slice s) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < s.length; i++)
        n += s.at[i] == ',';
    return n;
}

// `x as u32` of a float: it saturates, and NaN gives 0.
static uint32_t gesture_u32(double n) {
    if (n >= UINT32_MAX)
        return UINT32_MAX;
    return n > 0 ? (uint32_t)n : 0;
}

static bool gesture_pan_off_text(void *context, struct slice dataset) {
    (void)context;
    return presentation_pan_off(dataset);
}
#endif

#if EXACT_NATIVE
// gesture_commit.rs:5-24
// Recheck the mounted branch at action delivery. A queued release can outlive an id or style
// change.
static bool gesture_commit_height_release_allowed(struct state_session *session, struct slot_id handle) {
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, handle);
    if (!row.some)
        return false;
    struct set *columns = properties_properties_carried(&row.value.properties);
    if (!columns)
        return true;
    const struct columns_value *value = columns->get(columns->self, GENERATED_PROP_ID_HEIGHT_DRAG_FOR);
    if (!value)
        return true;
    if (value->kind == COLUMNS_VALUE_STR)
        return state_session_height_owner(session, handle).some;
    return false;
}
#endif

#if EXACT_NATIVE && !EXACT_CORE_PRODUCT
// gesture_commit.rs:29-34
bool gesture_commit_pan_off(const struct properties_properties *properties) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return false;
    const struct scene_delta_text *data = carried_column_text(set, GENERATED_PROP_ID_DATASET);
    return data && scene_delta_text_with_str_bool(data, gesture_pan_off_text, nullptr);
}
#endif

#if EXACT_NATIVE
// gesture_commit.rs:36-49
struct f64_list_option gesture_commit_parse_n(struct slice s, size_t expected) {
    if (s.length > 256)
        return (struct f64_list_option){};
    struct f64_list out = {};
    EACH (part, slice_split(s, TEXT(","))) {
        double v;
        if (!slice_f64(*part, &v) || !isfinite(v))
            return (struct f64_list_option){};
        PUSH(&out, v);
    }
    if (out.count != expected)
        return (struct f64_list_option){};
    return (struct f64_list_option){true, out};
}

// gesture_commit.rs:51-83
struct plan_value_option gesture_commit_mouse(struct slice value, struct f64_x2 edge) {
    // Four-field samples carry only the window point, modifiers and count.
    size_t count = gesture_commas(value) == 3 ? 4 : 6;
    struct f64_list_option parsed = gesture_commit_parse_n(value, count);
    if (!parsed.some)
        return (struct plan_value_option){};
    const double *nums = parsed.value.at;
    double x = nums[0], y = nums[1], flags = nums[2], detail = nums[3];
    struct f64_x2 offset = {};
    if (parsed.value.count == 6) {
        offset.at[0] = nums[4] - edge.at[0];
        offset.at[1] = nums[5] - edge.at[1];
    }
    if (!isfinite((float)x) || !isfinite((float)y) || !isfinite((float)offset.at[0])
        || !isfinite((float)offset.at[1]) || !(flags >= 0.0 && flags <= 15.0) || flags != trunc(flags)
        || detail < 1.0 || detail != (double)gesture_u32(detail))
        return (struct plan_value_option){};
    return (struct plan_value_option){true, actions_mouse_record((uint8_t)flags, x, y, detail, offset)};
}

// gesture_commit.rs:87-95
struct plan_value_x2_option gesture_commit_hover_args(bool entered, struct slice value) {
    double idle[5] = {};
    struct f64_list nums = {idle, 5, 5};
    if (value.length) {
        struct f64_list_option parsed = gesture_commit_parse_n(value, 5);
        if (!parsed.some)
            return (struct plan_value_x2_option){};
        nums = parsed.value;
    }
    struct plan_value_list record = {};
    for (uint32_t i = 0; i < 4; i++)
        PUSH(&record, gesture_number(nums.at[i]));
    PUSH(&record, plan_value_str(nums.at[4] == 1.0 ? TEXT("pen") : TEXT("mouse")));
    return (struct plan_value_x2_option){true, {{gesture_bool(entered), plan_value_record(record)}}};
}
#endif

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS)
// The arms of parse_core_gesture_commit for the pointer events: a PointerEvent record. A value of
// 9 numbers ends with the character's offsets, or -1 twice, when the host measures text.
static struct plan_value_list_option gesture_commit_pointer_args(enum native_event kind, struct slice value,
                                                                 bool names_primary, bool names_character) {
    struct f64_list nums = {};
    struct plan_value_option character = {};
    struct f64_list_option parsed = gesture_commit_parse_n(value, 7);
    if (parsed.some) {
        nums = parsed.value;
    } else {
        if (!(EXACT_MAC_CHARACTERS || EXACT_CONTEXT_EVENTS))
            return (struct plan_value_list_option){};
        struct f64_list_option with_character = gesture_commit_parse_n(value, 9);
        if (!with_character.some)
            return (struct plan_value_list_option){};
        nums = with_character.value;
        const double *range = nums.at + 7;
        bool named = range[0] >= 0 && range[0] < range[1];
        if (!(named || (range[0] == -1 && range[1] == -1)))
            return (struct plan_value_list_option){};
        if (names_character) {
            struct plan_value_list fields = {};
            PUSH(&fields, gesture_number(range[0]));
            PUSH(&fields, gesture_number(range[1]));
            struct plan_value named_value =
                named ? plan_value_some(plan_value_record(fields)) : PLAN_VALUE_NONE;
            character = (struct plan_value_option){true, named_value};
        }
    }
    double x = nums.at[0], y = nums.at[1], client_x = nums.at[2], client_y = nums.at[3];
    double pressure = nums.at[4], buttons = nums.at[5], flags_number = nums.at[6];
    if (!isfinite((float)x) || !isfinite((float)y) || !isfinite((float)client_x) || !isfinite((float)client_y)
        || !(pressure >= 0.0 && pressure <= 1.0) || !(flags_number >= 0.0 && flags_number <= 47.0)
        || flags_number != trunc(flags_number))
        return (struct plan_value_list_option){};
    // The modifiers take four bits, and the next two name a pointer without buttons.
    uint8_t flags = (uint8_t)flags_number;
    struct slice pointer = TEXT("pen");
    if ((flags >> 4) == 0)
        pointer = TEXT("mouse");
    else if ((flags >> 4) == 1)
        pointer = TEXT("touch");
    double button = 0;
    if (kind == NATIVE_EVENT_CONTEXTMENU && buttons == 0.0 && flags > 15)
        button = -1.0;
    else if (flags > 15)
        return (struct plan_value_list_option){};
    else if (((kind == NATIVE_EVENT_POINTER_DOWN || kind == NATIVE_EVENT_CONTEXTMENU) && buttons == 1.0)
             || (kind == NATIVE_EVENT_POINTER_UP && buttons == 0.0))
        button = 0.0;
    else if (kind == NATIVE_EVENT_POINTER_MOVE && (buttons == 0.0 || buttons == 1.0))
        button = -1.0;
    else if (kind == NATIVE_EVENT_CONTEXTMENU && buttons == 2.0)
        button = 2.0;
    else
        return (struct plan_value_list_option){};
    // As in a browser, only a pointer's own events have a primary pointer.
    struct plan_value_option primary = {};
    if (names_primary)
        primary = (struct plan_value_option){true, gesture_bool(kind != NATIVE_EVENT_CONTEXTMENU)};
    struct plan_value list_item = input_pointer_record(
        pointer, (struct f64_x2){.at = {x, y}}, (struct f64_x2){.at = {client_x, client_y}}, button, buttons,
        pressure, flags, (struct plan_value_option_x2){.at = {primary, character}});
    struct plan_value_list args = {};
    PUSH(&args, list_item);
    return (struct plan_value_list_option){true, args};
}

#endif

#if EXACT_NATIVE
// The arms for the events whose value is a list of numbers.
static struct plan_value_list_option gesture_commit_number_args(enum native_event kind, struct slice value,
                                                                struct f64_x2 edge) {
    uint32_t count = 0;
    if (kind == NATIVE_EVENT_PAN_RELEASE && gesture_commas(value) == 4)
        count = 5;
    else if (kind == NATIVE_EVENT_DOUBLE_TAP || kind == NATIVE_EVENT_PAN || kind == NATIVE_EVENT_PAN_RELEASE
             || kind == NATIVE_EVENT_DETENT_RELEASE || kind == NATIVE_EVENT_HEIGHT_RELEASE)
        count = 2;
    else if (kind == NATIVE_EVENT_TRANSFORM_GEOMETRY)
        count = 4;
    else if (kind == NATIVE_EVENT_TRANSFORM_RELEASE)
        count = 6;
    else
        return (struct plan_value_list_option){};
    struct f64_list_option parsed = gesture_commit_parse_n(value, count);
    if (!parsed.some)
        return (struct plan_value_list_option){};
    const double *nums = parsed.value.at;
    bool valid = true;
    if (kind == NATIVE_EVENT_DOUBLE_TAP || kind == NATIVE_EVENT_PAN) {
        for (uint32_t i = 0; i < count; i++)
            valid = valid && isfinite((float)nums[i]);
    } else if (kind == NATIVE_EVENT_DETENT_RELEASE) {
        valid = isfinite((float)nums[0]);
    } else if (kind == NATIVE_EVENT_HEIGHT_RELEASE) {
        valid = nums[0] >= 0.0 && nums[0] <= FLT_MAX;
    } else if (kind == NATIVE_EVENT_TRANSFORM_GEOMETRY) {
        for (uint32_t i = 0; i < count; i++)
            valid = valid && isfinite((float)nums[i]) && nums[i] >= 0.0;
    } else if (kind == NATIVE_EVENT_PAN_RELEASE) {
        valid = count < 5 || (nums[4] >= 0.0 && nums[4] == (double)gesture_u32(nums[4]));
    } else {
        valid = isfinite((float)nums[0]) && isfinite((float)nums[1]) && isfinite((float)nums[2])
                && (float)nums[2] > 0.0f;
    }
    if (!valid)
        return (struct plan_value_list_option){};
    double values_in[6] = {};
    for (uint32_t i = 0; i < count; i++)
        values_in[i] = nums[i];
    if (kind == NATIVE_EVENT_DOUBLE_TAP) {
        values_in[0] -= edge.at[0];
        values_in[1] -= edge.at[1];
    }
    // A double tap and a pan's release with its travel carry their last numbers in one record.
    bool in_record = kind == NATIVE_EVENT_DOUBLE_TAP || count == 5;
    uint32_t loose = !in_record ? count : kind == NATIVE_EVENT_DOUBLE_TAP ? 0 : 2;
    struct plan_value_list args = {};
    for (uint32_t i = 0; i < loose; i++)
        PUSH(&args, gesture_number(values_in[i]));
    if (in_record) {
        struct plan_value_list fields = {};
        for (uint32_t i = loose; i < count; i++)
            PUSH(&fields, gesture_number(values_in[i]));
        PUSH(&args, plan_value_record(fields));
    }
    return (struct plan_value_list_option){true, args};
}
#endif

#if EXACT_NATIVE
// gesture_commit.rs:97-204
struct plan_value_list_option gesture_commit_parse_core_gesture_commit(enum native_event kind,
                                                                       struct slice value, struct f64_x2 edge,
                                                                       struct bool_x2 arg3) {
    [[maybe_unused]] bool names_primary = arg3.at[0];
    [[maybe_unused]] bool names_character = arg3.at[1];
#if EXACT_HOST_APPKIT
    if (kind == NATIVE_EVENT_WHEEL) {
        struct plan_value_option wheel = wheel_record(value);
        if (!wheel.some)
            return (struct plan_value_list_option){};
        struct plan_value_list args = {};
        PUSH(&args, wheel.value);
        return (struct plan_value_list_option){true, args};
    }
#endif
    if (!value.length
        && (kind == NATIVE_EVENT_SWIPE_RIGHT || kind == NATIVE_EVENT_SWIPE_LEFT
            || kind == NATIVE_EVENT_DOUBLE_TAP || kind == NATIVE_EVENT_LONG_PRESS
            || kind == NATIVE_EVENT_PAN_CANCEL || kind == NATIVE_EVENT_CONTEXTMENU))
        return (struct plan_value_list_option){true, {}};
#if EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS
    if (kind == NATIVE_EVENT_POINTER_DOWN || kind == NATIVE_EVENT_POINTER_MOVE
        || kind == NATIVE_EVENT_POINTER_UP || kind == NATIVE_EVENT_CONTEXTMENU)
        return gesture_commit_pointer_args(kind, value, names_primary, names_character);
#endif
    return gesture_commit_number_args(kind, value, edge);
}
#endif

#if EXACT_NATIVE && EXACT_SCROLL_DRAGS
// gesture_commit.rs:217-252
enum verdict core_engine_core_engine_dispatch_scroll_drag_end(struct core_engine_core_engine *self,
                                                              struct scene_target target, uint64_t request,
                                                              struct slice value,
                                                              struct api_write_list *writes) {
    struct f64_list_option parsed = gesture_commit_parse_n(value, 5);
    if (!parsed.some)
        return VERDICT_APP_REFUSED;
    const double *nums = parsed.value.at;
    double vx = nums[0], vy = nums[1], left = nums[2], top = nums[3], settling = nums[4];
    if (request != 0 || !(settling == 0.0 || settling == 1.0))
        return VERDICT_APP_REFUSED;
    // Ends the drag that this scroller's start began, even when the page has since covered or disabled
    // the scroller.
    struct u32_u32_pair *drag = &self->receiver.scroll_drag.value;
    if (!self->receiver.scroll_drag.some || drag->first != target.node || drag->second != target.generation)
        return VERDICT_DROPPED;
    self->receiver.scroll_drag = (struct u32_u32_pair_option){};
    struct slot_id_option id = core_engine_core_engine_navigable(self, target, NATIVE_EVENT_SCROLL_DRAG_END);
    if (!id.some)
        return VERDICT_DROPPED;
    struct plan_value_list release = {};
    PUSH(&release, gesture_number(vx));
    PUSH(&release, gesture_number(vy));
    PUSH(&release, plan_value_some(gesture_number(left)));
    PUSH(&release, plan_value_some(gesture_number(top)));
    PUSH(&release, gesture_bool(settling == 1.0));
    return core_engine_core_engine_deliver_action(
        self, id.value, EVENT_KIND_SCROLLDRAGEND,
        (struct plan_value_option){true, plan_value_record(release)}, writes);
}
#endif

// Reads the next part of a comma-separated value as a `u32`. The part is consumed even when it does
// not parse.
#if EXACT_NATIVE && EXACT_SNAP_CHANGES
static bool gesture_snap_next(struct slice_list parts, uint32_t *at, uint32_t *n) {
    if (*at >= parts.count)
        return false;
    struct slice part = parts.at[(*at)++];
    return slice_u32(part, n);
}

static bool gesture_snap_axis(struct slice_list parts, uint32_t *at, struct u32_u32_pair *axis) {
    return gesture_snap_next(parts, at, &axis->first) && gesture_snap_next(parts, at, &axis->second);
}
#endif

#if EXACT_NATIVE && EXACT_SNAP_CHANGES
// gesture_commit.rs:257-282
enum verdict core_engine_core_engine_dispatch_snap_change(struct core_engine_core_engine *self,
                                                          struct scene_target target, uint64_t request,
                                                          struct slice value, struct api_write_list *writes) {
    struct slice_list parts = slice_split(value, TEXT(","));
    uint32_t at = 0;
    struct u32_u32_pair block = {}, inline_axis = {};
    // Both axes are read before any check, so a bad first axis still consumes the second.
    bool has_block = gesture_snap_axis(parts, &at, &block);
    bool has_inline = gesture_snap_axis(parts, &at, &inline_axis);
    if (!has_block || !has_inline || request != 0 || at < parts.count)
        return VERDICT_APP_REFUSED;
    struct slot_id_option id =
        core_engine_core_engine_navigable(self, target, NATIVE_EVENT_SCROLL_SNAP_CHANGE);
    if (!id.some)
        return VERDICT_DROPPED;
    struct u32_u32_pair axes[2] = {block, inline_axis};
    struct plan_value_list event = {};
    // An earlier event of this rest can have removed the element.
    for (size_t i = 0; i < 2; i++) {
        struct plan_value_option snapped = {};
        struct state_session_ref_slot_id_pair_option shown =
            core_engine_core_engine_shown_node(self, axes[i].first, axes[i].second);
        if (shown.some)
            snapped = core_engine_core_engine_snap_target(self, shown.value.second);
        PUSH(&event, snapped.some ? plan_value_some(snapped.value) : PLAN_VALUE_NONE);
    }
    return core_engine_core_engine_deliver_action(self, id.value, EVENT_KIND_SCROLLSNAPCHANGE,
                                                  (struct plan_value_option){true, plan_value_record(event)},
                                                  writes);
}

// gesture_commit.rs:286-295
// The element's authored `id` and the key of the innermost loop row around it.
static struct plan_value_option core_engine_core_engine_snap_target(struct core_engine_core_engine *self,
                                                                    struct slot_id slot) {
    if (!self->session.some)
        return (struct plan_value_option){};
    const struct core_session *core = state_session_core(&self->session.value);
    struct reader_projection reader = core_session_reader(core);
    struct text_node_option row = reader_projection_get(&reader, slot);
    if (!row.some)
        return (struct plan_value_option){};
    struct slice_option id = {};
    struct core_fault error = {};
    if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_ID, &id, &error))
        return (struct plan_value_option){};
    struct slice_option key = paint_loop_key(core, slot);
    struct plan_value_list fields = {};
    PUSH(&fields, plan_value_str(id.some ? id.value : TEXT("")));
    PUSH(&fields, key.some ? plan_value_some(plan_value_str(key.value)) : PLAN_VALUE_NONE);
    return (struct plan_value_option){true, plan_value_record(fields)};
}
#endif

#if EXACT_NATIVE
// gesture_commit.rs:348-352
// Whether the plan's pointer events have `isPrimary` and `characterRange`.
struct bool_x2 core_engine_core_engine_pointer_names(struct core_engine_core_engine *self) {
    bool sends = (EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS) && plan_names_primary(self->plan);
    bool measures = EXACT_MAC_CHARACTERS || EXACT_CONTEXT_EVENTS;
    return (struct bool_x2){{sends, measures && plan_names_character(self->plan)}};
}

#if EXACT_CANVAS_PANS
// gesture_commit.rs:373-387
static bool gesture_commit_pan_fits(struct core_engine_core_engine *self, struct state_session *session,
                                    struct scene_target target, enum native_event kind, struct slot_id id) {
    if (kind != NATIVE_EVENT_PAN && kind != NATIVE_EVENT_PAN_CANCEL && kind != NATIVE_EVENT_PAN_RELEASE)
        return true;
    struct reader_projection reader = state_session_reader(session);
    // Host checks precede due work. A timer or the last move can open or
    // close a surface before the corresponding dialog tail is acknowledged.
#if EXACT_DIALOGS
    if (core_engine_core_engine_dialog_interrupts_pan(self, target))
        return false;
#endif
    struct extended_option extended = reader_projection_extended(&reader, id);
    if (extended.some && extended.value.interactive.some && !extended.value.interactive.value)
        return false;
    struct slot_id_option navigable = core_engine_core_engine_navigable(self, target, kind);
    return navigable.some && slot_id_equal(navigable.value, id);
}

// The event and values that the host gets when a pan is interrupted: a `pancancel`, or a `panrelease` of zero travel.
// gesture_commit.rs:399-402
struct gesture_interruption {
    enum event_kind kind;
    struct plan_value_list values;
};

static struct gesture_interruption gesture_commit_interruption(struct state_session *session,
                                                               struct slot_id id) {
    if (state_session_handler(session, id, EVENT_KIND_PANCANCEL).some)
        return (struct gesture_interruption){EVENT_KIND_PANCANCEL, {}};
    struct gesture_interruption release = {EVENT_KIND_PANRELEASE, {}};
    PUSH(&release.values, gesture_number(0));
    PUSH(&release.values, gesture_number(0));
    return release;
}
#endif

// gesture_commit.rs:354-450
enum verdict core_engine_core_engine_dispatch_gesture(struct core_engine_core_engine *self,
                                                      struct scene_target target, enum native_event kind,
                                                      enum event_kind event_kind, struct slice value,
                                                      struct api_write_list *writes) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    struct f64_x2 edge = {};
    if (kind == NATIVE_EVENT_DOUBLE_TAP && value.length)
        edge = snapshot_snapshot_padding_edge(producer_snapshot(&self->view.scene), target.node);
    struct plan_value_list_option parsed = gesture_commit_parse_core_gesture_commit(
        kind, value, edge, core_engine_core_engine_pointer_names(self));
    if (!parsed.some)
        return VERDICT_APP_REFUSED;
    struct plan_value_list args = parsed.value;
    struct slot_id_option slot = core_engine_core_engine_live_native_slot(self, target, true);
#if EXACT_CANVAS_PANS
    if (slot.some && !gesture_commit_pan_fits(self, session, target, kind, slot.value))
        slot = (struct slot_id_option){};
#endif
    bool off = false;
#if !EXACT_CORE_PRODUCT
    if ((kind == NATIVE_EVENT_PAN || kind == NATIVE_EVENT_PAN_RELEASE) && slot.some) {
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, slot.value);
        off = row.some && gesture_commit_pan_off(&row.value.properties);
    }
#endif
    if (off && kind == NATIVE_EVENT_PAN)
        return VERDICT_DROPPED;
#if EXACT_CANVAS_PANS
    struct slot_id_option finishing = core_engine_core_engine_finishing_pan(self, target, kind);
    if (finishing.some) {
        struct slot_id finished = finishing.value;
        self->receiver.pan = (struct scene_target_slot_id_pair_option){};
        enum event_kind event = event_kind;
        struct plan_value_list values = args;
        if (!(slot.some && !off && event_kind != EVENT_KIND_PANCANCEL)) {
            struct gesture_interruption cut = gesture_commit_interruption(session, finished);
            event = cut.kind;
            values = cut.values;
        }
        if (!state_session_handler(session, finished, event).some)
            return VERDICT_ACCEPTED;
        return core_engine_core_engine_deliver_action_args(self, finished, event, values, writes);
    }
#endif
    if (!slot.some)
        return VERDICT_DROPPED;
    struct slot_id id = slot.value;
#if EXACT_CANVAS_PANS
    if (kind == NATIVE_EVENT_PAN_CANCEL
        || (kind == NATIVE_EVENT_PAN_RELEASE && state_session_handler(session, id, EVENT_KIND_PAN).some))
        return VERDICT_DROPPED;
#endif
    // The lift came before the host learned that the pan is off.
    if (off) {
        if (state_session_handler(session, id, EVENT_KIND_PANCANCEL).some) {
            event_kind = EVENT_KIND_PANCANCEL;
            args = (struct plan_value_list){};
        } else {
            event_kind = EVENT_KIND_PANRELEASE;
            args = (struct plan_value_list){};
            PUSH(&args, gesture_number(0));
            PUSH(&args, gesture_number(0));
        }
    }
    if (!state_session_handler(session, id, event_kind).some
        || (kind == NATIVE_EVENT_HEIGHT_RELEASE && !gesture_commit_height_release_allowed(session, id)))
        return VERDICT_DROPPED;
    enum verdict result = core_engine_core_engine_deliver_action_args(self, id, event_kind, args, writes);
#if EXACT_CANVAS_PANS
    if (kind == NATIVE_EVENT_PAN && result == VERDICT_ACCEPTED) {
        self->receiver.pan = (struct scene_target_slot_id_pair_option){true, {target, id}};
#if EXACT_DIALOGS
        self->view.dialogs.pan_interrupted = false;
#endif
    }
#endif
    return result;
}
#endif
