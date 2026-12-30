// engine/core-engine/src/input/controls.rs
#include "../core-engine.h"

enum : int64_t { DAY = 1440 };
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
static const struct generated_prop_id_u32_u32_triple BOUNDS_1[] = {{GENERATED_PROP_ID_MIN, 3, 10},
                                                                   {GENERATED_PROP_ID_MAX, 4, 21}};
static const struct generated_prop_id_u32_u32_triple_list BOUNDS = {(void *)BOUNDS_1, 2, 0};
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_FILE_INPUT || CORE_ENGINE_FORM_CONTROLS                                 \
        || (EXACT_NATIVE && (EXACT_PASTE || EXACT_MAC_FILE_DROPS)))
static bool controls_picked_path(struct slice path);
#endif
#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
static bool controls_simple_color(struct slice text);
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)
static struct plan_value controls_str_value(void *context, struct slice text) {
    (void)context;
    return plan_value_str(text);
}
#endif

#if EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS
// controls.rs:5-7
struct plan_value controls_control_event(const struct plan_value *value, bool checked) {
    return core_plan_input_record(value, checked, (struct size_x2){}, TEXT("none"), TEXT(""),
                                  (struct slice_option){}, false);
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)
// controls.rs:10-16
struct plan_value controls_own_value(const struct properties_properties *props) {
    // An explicit empty value stays empty. Only an omitted value defaults to "on".
    struct scene_delta_text_option text = properties_properties_string(props, STRING_PROPERTY_VALUE);
    if (!text.some)
        return plan_value_str(TEXT("on"));
    return scene_delta_text_with_str_plan_value(&text.value, controls_str_value, nullptr);
}

// controls.rs:19-21
struct plan_value controls_toggle_event(const struct properties_properties *props, bool checked) {
    struct plan_value value = controls_own_value(props);
    return controls_control_event(&value, checked);
}
#endif

#if !EXACT_CORE_PRODUCT
static bool controls_text_is(void *context, struct slice text) {
    return slice_equal(text, *(const struct slice *)context);
}

struct controls_range_context {
    const struct properties_properties *props;
};

static double controls_shown_range(void *context, struct slice text) {
    const struct controls_range_context *range = context;
    struct f64_f64_f64_option_triple bounds = ranges_range_bounds_from_props(range->props);
    return ranges_shown_range_value(bounds.first, bounds.second, bounds.third, text);
}

// controls.rs:26-43
bool controls_shows(enum scene_kind kind, const struct properties_properties *props,
                    const struct plan_value *payload) {
    switch (kind) {
    case SCENE_KIND_RADIO: {
        struct bool_option checked = properties_properties_flag(props, GENERATED_PROP_ID_CHECKED);
        return checked.some && checked.value;
    }
    case SCENE_KIND_CHECKBOX:
    case SCENE_KIND_SWITCH: {
        struct bool_option checked = properties_properties_flag(props, GENERATED_PROP_ID_CHECKED);
        if (!checked.some)
            return false;
        struct plan_value shown = {.kind = PLAN_VALUE_BOOL, .bool_ = checked.value};
        return plan_value_equal(&shown, payload);
    }
    case SCENE_KIND_SELECT: {
        struct scene_delta_text_option value = properties_properties_string(props, STRING_PROPERTY_VALUE);
        struct slice_option text = plan_value_as_str(payload);
        if (!value.some || !text.some)
            return false;
        return scene_delta_text_with_str_bool(&value.value, controls_text_is, &text.value);
    }
    case SCENE_KIND_RANGE:
    case SCENE_KIND_STEPPER: {
        struct scene_delta_text_option value = properties_properties_string(props, STRING_PROPERTY_VALUE);
        if (!value.some)
            return false;
        struct controls_range_context range = {props};
        double shown = scene_delta_text_with_str_f64(&value.value, controls_shown_range, &range);
        struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = shown};
        return plan_value_equal(&number, payload);
    }
    default:
        return false;
    }
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)
// controls.rs:50-91
struct plan_value_plan_value_pair_option controls_control_args(
    struct scene_kind_option node_kind, struct slice value,
    struct properties_properties_option (*properties)(void *context), void *context) {
    if (node_kind.some && (node_kind.value == SCENE_KIND_CHECKBOX || node_kind.value == SCENE_KIND_SWITCH)) {
        struct slice trimmed = slice_trim(value);
        bool checked = slice_is(trimmed, "1") || slice_equal_ignore_case(trimmed, TEXT("true"))
                       || slice_equal_ignore_case(trimmed, TEXT("on"));
        struct properties_properties_option row = properties(context);
        if (!row.some)
            return (struct plan_value_plan_value_pair_option){};
        struct plan_value state = {.kind = PLAN_VALUE_BOOL, .bool_ = checked};
        struct plan_value record = controls_toggle_event(&row.value, checked);
        return (struct plan_value_plan_value_pair_option){.some = true, .value = {state, record}};
    }
#if !EXACT_CORE_PRODUCT || EXACT_FILE_INPUT || CORE_ENGINE_FORM_CONTROLS
    // The open picker holds the count. The input can turn single before the files arrive.
    if (node_kind.some && node_kind.value == SCENE_KIND_FILE) {
        struct plan_value_option files = controls_picked_files(value, true);
        if (!files.some)
            return (struct plan_value_plan_value_pair_option){};
        struct plan_value empty = plan_value_str(TEXT(""));
        struct plan_value record = controls_control_event(&empty, false);
        return (struct plan_value_plan_value_pair_option){.some = true, .value = {files.value, record}};
    }
#endif
    if (node_kind.some && (node_kind.value == SCENE_KIND_RANGE || node_kind.value == SCENE_KIND_STEPPER)) {
        double parsed;
        if (!slice_f64(slice_trim(value), &parsed) || !isfinite(parsed))
            return (struct plan_value_plan_value_pair_option){};
        double sanitized = parsed;
        struct properties_properties_option row = properties(context);
        if (row.some) {
            struct f64_f64_f64_option_triple bounds = ranges_range_bounds_from_props(&row.value);
            sanitized = ranges_sanitize_range_value(bounds.first, bounds.second, bounds.third, parsed);
        }
        if (sanitized == 0.0)
            sanitized = 0.0;
        struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = sanitized};
        struct plan_value text = plan_value_str(format("{}", sanitized));
        struct plan_value record = controls_control_event(&text, false);
        return (struct plan_value_plan_value_pair_option){.some = true, .value = {number, record}};
    }
    struct plan_value text = plan_value_str(value);
    struct plan_value record = controls_control_event(&text, false);
    return (struct plan_value_plan_value_pair_option){.some = true, .value = {text, record}};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_FILE_INPUT || CORE_ENGINE_FORM_CONTROLS                                 \
        || (EXACT_NATIVE && EXACT_MAC_FILE_DROPS))
// controls.rs:102-129
struct plan_value_option controls_picked_files(struct slice wire, bool multiple) {
    struct slice_list fields = slice_split(wire, TEXT("\0"));
    struct plan_value_list files = {};
    for (uint32_t at = 0; at < fields.count;) {
        struct slice path = fields.at[at++];
        if (fields.count - at < 3)
            return (struct plan_value_option){};
        struct slice name = fields.at[at];
        struct slice mime = fields.at[at + 1];
        uint64_t size;
        if (!slice_u64(fields.at[at + 2], &size))
            return (struct plan_value_option){};
        at += 3;
        if (!controls_picked_path(path) || !name.length || slice_contains(name, TEXT("/")) || !mime.length
            || size > (UINT64_C(1) << 53) - 1 || (!multiple && files.count))
            return (struct plan_value_option){};
        struct plan_value number = {.kind = PLAN_VALUE_NUMBER, .number = (double)size};
        struct plan_value file = plan_value_record(
            LIST_OF(struct plan_value_list, plan_value_str(path), plan_value_str(name), plan_value_str(mime),
                    number, PLAN_VALUE_NONE, PLAN_VALUE_NONE, PLAN_VALUE_NONE));
        PUSH(&files, file);
    }
    return (struct plan_value_option){.some = true, .value = plan_value_list(files)};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_FILE_INPUT || CORE_ENGINE_FORM_CONTROLS                                 \
        || (EXACT_NATIVE && (EXACT_PASTE || EXACT_MAC_FILE_DROPS)))
// controls.rs:137-140
static bool controls_picked_path(struct slice path) {
    struct slice tail;
    if (!slice_strip_prefix(path, TEXT("app:/tmp/picked/"), &tail))
        return false;
    struct slice_list parts = slice_split(tail, TEXT("/"));
    EACH (part, parts) {
        if (slice_in(*part, "", ".", ".."))
            return false;
    }
    return true;
}
#endif

#if EXACT_NATIVE && EXACT_PASTE
// controls.rs:144-154
struct plan_value_option controls_clipboard_event(struct slice wire) {
    struct slice paths, text;
    if (!slice_split_once(wire, TEXT("\0"), &paths, &text))
        return (struct plan_value_option){};
    struct slice_list lines = slice_lines(paths);
    EACH (line, lines) {
        if (!controls_picked_path(*line))
            return (struct plan_value_option){};
    }
    struct plan_value_list values = {};
    EACH (line, lines) {
        PUSH(&values, plan_value_str(*line));
    }
    struct plan_value record =
        plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(text), plan_value_list(values)));
    return (struct plan_value_option){.some = true, .value = record};
}
#endif

#if EXACT_NATIVE && EXACT_PASTE_HTML
// Whether `at` is a character boundary of the text, as `str::get` requires.
static bool controls_is_boundary(struct slice a, uint32_t at) {
    return at == a.length || (a.at[at] & 0xC0) != 0x80;
}

// controls.rs:159-182
struct plan_value_option controls_clipboard_html_event(struct slice wire, uint64_t bytes, bool field) {
    uint32_t nul = slice_find(wire, TEXT("\0"), 0);
    if (nul == NONE)
        return (struct plan_value_option){};
    uint32_t at = nul + 1;
    if (bytes > wire.length - at)
        return (struct plan_value_option){};
    uint32_t end = at + (uint32_t)bytes;
    if (!controls_is_boundary(wire, end))
        return (struct plan_value_option){};
    struct slice html = slice_range(wire, at, end);
    struct slice_list parts = LIST_OF(struct slice_list, slice_to(wire, at), slice_from(wire, end));
    struct plan_value_option event = controls_clipboard_event(slice_join(parts, TEXT("")));
    if (!event.some)
        return (struct plan_value_option){};
    if (!field)
        return event;
    struct plan_value html_value = html.length ? plan_value_some(plan_value_str(html)) : PLAN_VALUE_NONE;
    struct plan_value_list fields = plan_value_list_clone(event.value.record);
    PUSH(&fields, html_value);
    return (struct plan_value_option){.some = true, .value = plan_value_record(fields)};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
// controls.rs:186-189
bool controls_settles_text(enum scene_kind kind) {
    return kind == SCENE_KIND_DATE || kind == SCENE_KIND_TIME || kind == SCENE_KIND_DATE_TIME_LOCAL
           || (COLOR_WELLS && kind == SCENE_KIND_COLOR);
}

// controls.rs:193-197
// `#rrggbb`, the value of a colour input.
static bool controls_simple_color(struct slice text) {
    struct slice hex;
    if (!slice_strip_prefix(text, TEXT("#"), &hex) || hex.length != 6)
        return false;
    for (uint32_t i = 0; i < hex.length; i++) {
        uint8_t b = hex.at[i];
        if (!((b >= '0' && b <= '9') || (b >= 'a' && b <= 'f')))
            return false;
    }
    return true;
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
// The kind and the carried columns of the properties that a bound reads.
struct controls_bound_source {
    enum scene_kind kind;
    struct set *carried;
};

static struct i64_option controls_bound_limit(void *context, enum generated_prop_id id) {
    const struct controls_bound_source *source = context;
    if (!source->carried)
        return (struct i64_option){};
    return controls_limit(source->kind, source->carried, id);
}

#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
// controls.rs:200-214
bool controls_valid_settled_text(enum scene_kind kind, struct slice text,
                                 const struct properties_properties *properties) {
    if (COLOR_WELLS && kind == SCENE_KIND_COLOR)
        return controls_simple_color(text);
#if !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT
    struct controls_bound_source source = {kind,
                                           properties ? properties_properties_carried(properties) : nullptr};
    return controls_accepts_time(kind, text, controls_bound_limit, &source);
#else
    (void)properties;
    return false;
#endif
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
struct controls_limit_context {
    enum scene_kind kind;
    enum generated_prop_id id;
};

static struct i64_option controls_limit_text(void *context, struct slice text) {
    const struct controls_limit_context *limit = context;
    if (limit->id != GENERATED_PROP_ID_STEP)
        return controls_time_units(limit->kind, text);
#if !EXACT_NATIVE
    return (struct i64_option){};
#endif
    if (limit->kind == SCENE_KIND_DATE)
        return (struct i64_option){};
    uint32_t seconds;
    if (!slice_u32(text, &seconds))
        return (struct i64_option){};
    // A time has no step above one day.
    if (limit->kind == SCENE_KIND_TIME && seconds > 86400)
        return (struct i64_option){};
    // The whole minutes among steps of 90 seconds are 3 minutes apart.
    uint32_t shared = 1;
    for (uint32_t n = 60; n > 0; n--) {
        if (seconds % n == 0 && 60 % n == 0) {
            shared = n;
            break;
        }
    }
    if (seconds <= shared)
        return (struct i64_option){};
    // The scene row holds the step as a float, which is exact up to 2^24.
    int64_t minutes = seconds / shared;
    if (minutes > 1 << 24)
        minutes = 1 << 24;
    return (struct i64_option){.some = true, .value = minutes};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
// controls.rs:219-240
struct i64_option controls_limit(enum scene_kind kind, struct set *set, enum generated_prop_id id) {
    const struct scene_delta_text *text = carried_column_text(set, id);
    if (!text)
        return (struct i64_option){};
    struct controls_limit_context limit = {kind, id};
    return scene_delta_text_with_str_i64_option(text, controls_limit_text, &limit);
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)
// controls.rs:257-268
struct i64_option controls_time_units(enum scene_kind kind, struct slice value) {
    switch (kind) {
    case SCENE_KIND_DATE:
        return time_iso_day(value);
    case SCENE_KIND_TIME: {
        struct u16_option minutes = sites_clock_minutes(value);
        if (!minutes.some)
            return (struct i64_option){};
        return (struct i64_option){.some = true, .value = minutes.value};
    }
    case SCENE_KIND_DATE_TIME_LOCAL: {
        struct slice day, time;
        if (!slice_split_once(value, TEXT("T"), &day, &time))
            return (struct i64_option){};
        struct u16_option minutes = sites_clock_minutes(time);
        if (!minutes.some)
            return (struct i64_option){};
        struct i64_option days = time_iso_day(day);
        if (!days.some)
            return (struct i64_option){};
        return (struct i64_option){.some = true, .value = days.value * DAY + minutes.value};
    }
    default:
        return (struct i64_option){};
    }
}

// controls.rs:275-293
bool controls_accepts_time(enum scene_kind kind, struct slice text,
                           struct i64_option (*bound)(void *context, enum generated_prop_id), void *context) {
    if (!text.length)
        return true;
    struct i64_option units = controls_time_units(kind, text);
    if (!units.some)
        return false;
    int64_t value = units.value;
    struct i64_option min = bound(context, GENERATED_PROP_ID_MIN);
    struct i64_option max = bound(context, GENERATED_PROP_ID_MAX);
    // Steps count from `min`, or from midnight.
    struct i64_option step = bound(context, GENERATED_PROP_ID_STEP);
    if (step.some && (value - (min.some ? min.value : 0)) % step.value != 0)
        return false;
    // Only a wall time can wrap through midnight.
    if (min.some && max.some && min.value > max.value)
        return value >= min.value || (kind == SCENE_KIND_TIME && value <= max.value);
    return (!min.some || value >= min.value) && (!max.some || value <= max.value);
}
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
static int64_t controls_rem_euclid(int64_t a, int64_t b) {
    int64_t r = a % b;
    return r < 0 ? r + b : r;
}

static int64_t controls_div_euclid(int64_t a, int64_t b) {
    int64_t q = a / b;
    return a % b < 0 ? q - 1 : q;
}

// controls.rs:299-322
struct form_control_option controls_bounds_row(uint32_t node, enum scene_kind kind,
                                               struct i64_option (*bound)(void *context,
                                                                          enum generated_prop_id),
                                               void *context) {
    struct form_control row = form_control_new(node, 0, 0.f, 0.f, 0.f, 0.f);
    EACH (flag_row, BOUNDS) {
        struct i64_option found = bound(context, flag_row->first);
        if (!found.some)
            continue;
        int64_t units = found.value;
        if (kind == SCENE_KIND_DATE_TIME_LOCAL) {
            row.flags |= (uint32_t)controls_rem_euclid(units, DAY) << flag_row->third;
            units = controls_div_euclid(units, DAY);
        }
        row.flags |= 1u << flag_row->second;
        float *target = flag_row->first == GENERATED_PROP_ID_MIN ? &row.min : &row.max;
        *target = (float)units;
    }
    struct i64_option step = bound(context, GENERATED_PROP_ID_STEP);
    row.step = step.some ? (float)step.value : 0.f;
    if (row.flags == 0 && row.step == 0.f)
        return (struct form_control_option){};
    return (struct form_control_option){.some = true, .value = row};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && EXACT_DYNAMIC_HOST
static bool controls_text_is_dialog(void *context, struct slice text) {
    (void)context;
    return slice_is(text, "dialog");
}

static bool controls_text_is_alertdialog(void *context, struct slice text) {
    (void)context;
    return native_tables_is_alertdialog_role(text);
}

// controls.rs:347-358
bool controls_is_dialog(const struct properties_properties *props) {
    struct scene_delta_text_option tag = properties_properties_string(props, STRING_PROPERTY_SEMANTIC_TAG);
    bool dialog = tag.some && scene_delta_text_with_str_bool(&tag.value, controls_text_is_dialog, nullptr);
    struct scene_delta_text_option role = properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
    bool alert =
        role.some && scene_delta_text_with_str_bool(&role.value, controls_text_is_alertdialog, nullptr);
    struct set *carried = properties_properties_carried(props);
    bool popover = carried && carried->get(carried->self, GENERATED_PROP_ID_POPOVER) != nullptr;
    return dialog_target_accepts(DIALOG_TARGET_MODAL, dialog, alert, popover);
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
// controls.rs:365-370
struct bool_bool_pair core_engine_core_engine_control_events(struct core_engine_core_engine *self,
                                                             struct slot_id id, bool commit) {
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    bool listens_input = state_session_handler(session, id, EVENT_KIND_INPUT).some;
    bool listens_change = commit && state_session_handler(session, id, EVENT_KIND_CHANGE).some;
    return (struct bool_bool_pair){listens_input, listens_change};
}
#endif
