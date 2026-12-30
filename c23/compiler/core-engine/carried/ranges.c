// engine/core-engine/src/carried/ranges.rs
#include "../core-engine.h"

static struct f64_option ranges_range_number(struct set *set, enum generated_prop_id id);
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_SLIDER_NEUTRAL)
static uint32_t ranges_neutral_flags(const struct properties_properties *properties, double min, double max);
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
struct ranges_limit_bounds {
    enum scene_kind kind;
    struct set *set;
};
#endif

// Rust `as u32` from a float: NaN and negative values give 0, and large values saturate.
static uint32_t ranges_f64_to_u32(double x) {
    if (!(x > 0.0))
        return 0;
    return x >= 4294967295.0 ? UINT32_MAX : (uint32_t)x;
}

// `f64::clamp`, which keeps a NaN.
static double ranges_clamp(double x, double low, double high) {
    return x < low ? low : x > high ? high : x;
}

static double ranges_tidy(double x) {
    return round(x * 1e9) / 1e9;
}

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
static struct i64_option ranges_limit_bound(void *context, enum generated_prop_id id) {
    const struct ranges_limit_bounds *bounds = context;
    return controls_limit(bounds->kind, bounds->set, id);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
// An invalid authored value places the thumb at the nearest step to the midpoint.
// ranges.rs:6-19
double ranges_shown_range_value(double min, double max, struct f64_option step, struct slice text) {
    double value = min + (max - min) / 2.0;
    double parsed = 0;
    if (slice_f64(slice_trim(text), &parsed) && isfinite(parsed))
        value = parsed;
    return ranges_sanitize_range_value(min, max, step, value);
}

// ranges.rs:22-27
static struct f64_option ranges_range_number(struct set *set, enum generated_prop_id id) {
    const struct columns_value *value = set->get(set->self, (uint16_t)id);
    if (!value)
        return (struct f64_option){};
    if (value->kind != COLUMNS_VALUE_STR)
        return carried_number(set, id);
    double n = 0;
    bool ok = slice_f64(slice_trim(value->str.value), &n);
    return (struct f64_option){ok && isfinite(n), n};
}
#endif

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_SLIDER_NEUTRAL)
// Where a slider's fill starts, as a fraction of its track in 22 bits.
// ranges.rs:31-39
static uint32_t ranges_neutral_flags(const struct properties_properties *properties, double min, double max) {
    struct f64_option neutral = {};
    struct set *set = properties_properties_carried(properties);
    if (max > min && set)
        neutral = ranges_range_number(set, GENERATED_PROP_ID_NEUTRAL_VALUE);
    if (!neutral.some)
        return 0;
    double part = ranges_clamp((neutral.value - min) / (max - min), 0.0, 1.0);
    return (1u << 9) | (ranges_f64_to_u32(part * (double)((1 << 22) - 1) + 0.5) << 10);
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS
// ranges.rs:42-55
struct f64_f64_f64_option_triple ranges_range_bounds_from_props(
    const struct properties_properties *properties) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return (struct f64_f64_f64_option_triple){0.0, 100.0, {true, 1.0}};
    struct f64_option min_value = ranges_range_number(set, GENERATED_PROP_ID_MIN);
    double min = min_value.some ? min_value.value : 0.0;
    struct f64_option max_value = ranges_range_number(set, GENERATED_PROP_ID_MAX);
    double max = fmax(max_value.some ? max_value.value : 100.0, min);
    const struct scene_delta_text *step_text = carried_column_text(set, GENERATED_PROP_ID_STEP);
    bool is_any = step_text && slice_equal_ignore_case(slice_trim(step_text->value), TEXT("any"));
    struct f64_option step = {};
    if (!is_any) {
        struct f64_option n = ranges_range_number(set, GENERATED_PROP_ID_STEP);
        step = (struct f64_option){true, n.some && n.value > 0.0 ? n.value : 1.0};
    }
    return (struct f64_f64_f64_option_triple){min, max, step};
}

// Sanitize a range value using the HTML `input type="range"` algorithm (`kernel/style/src/control.rs`).
// ranges.rs:59-83
double ranges_sanitize_range_value(double min, double max, struct f64_option step, double value) {
    double clamped = ranges_clamp(value, min, max);
    if (!step.some)
        return clamped;
    double size = step.value;
    // Subtracting a nonzero minimum can put a decimal tie just below half a step.
    // Limit the correction to a small fraction of one step even at very large offsets.
    double ticks = (clamped - min) / size;
    double error = DBL_EPSILON * (fmax(fabs(clamped), fabs(min)) / size + ticks);
    double snapped = min + floor(ticks + 0.5 + fmin(error, 1e-7)) * size;
    if (snapped > max
        && (ranges_tidy(snapped) != max || ranges_tidy(min) != min || ranges_tidy(size) != size))
        snapped -= size;
    return ranges_clamp(ranges_tidy(snapped), min, max);
}
#endif

#if EXACT_NATIVE
// Shared form-control row and authored state for native controls
// (`LLP 1258.001` D1, `P11`). Emits nothing for unpresented `Radio`.
// ranges.rs:88-147
struct form_control_option ranges_form_control_row(uint32_t node, enum scene_kind kind,
                                                   const struct properties_properties *properties,
                                                   struct u32_u32_pair *authored_state) {
    switch (kind) {
    case SCENE_KIND_SELECT:
        if (bar_search_control(properties_properties_carried(properties)))
            return (struct form_control_option){true,
                                                form_control_new(node, 1u << 8, 0.0f, 0.0f, 0.0f, 0.0f)};
        return (struct form_control_option){};
    case SCENE_KIND_CHECKBOX:
    case SCENE_KIND_SWITCH: {
        struct form_state_option state = form_state_read(kind, properties);
        if (!state.some || state.value.kind != FORM_STATE_TOGGLE)
            return (struct form_control_option){};
        bool checked = state.value.toggle.checked;
        bool mixed = state.value.toggle.mixed;
        if (checked)
            authored_state->first |= STATE_CHECKED;
        uint32_t flags = (uint32_t)checked | ((uint32_t)mixed << 1);
        return (struct form_control_option){true, form_control_new(node, flags, 0.0f, 0.0f, 1.0f, 1.0f)};
    }
#if !EXACT_CORE_PRODUCT || EXACT_FILE_INPUT
    case SCENE_KIND_FILE: {
        struct bool_option multiple = properties_properties_flag(properties, GENERATED_PROP_ID_MULTIPLE);
        uint32_t m = multiple.some && multiple.value;
        return (struct form_control_option){true, form_control_new(node, m << 5, 0.0f, 0.0f, 0.0f, 0.0f)};
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT
    case SCENE_KIND_DATE:
    case SCENE_KIND_TIME:
    case SCENE_KIND_DATE_TIME_LOCAL: {
        struct set *set = properties_properties_carried(properties);
        if (!set)
            return (struct form_control_option){};
        struct ranges_limit_bounds bounds = {kind, set};
        return controls_bounds_row(node, kind, ranges_limit_bound, &bounds);
    }
#endif
    case SCENE_KIND_RANGE:
    case SCENE_KIND_STEPPER: {
        struct form_state_option state = form_state_read(kind, properties);
        if (!state.some || state.value.kind != FORM_STATE_RANGE)
            return (struct form_control_option){};
        double value = state.value.range.value;
        double min = state.value.range.min;
        double max = state.value.range.max;
        struct f64_option step = state.value.range.step;
        ranges_range_position(value, min, max, authored_state);
#if !EXACT_CORE_PRODUCT || EXACT_SLIDER_NEUTRAL
        uint32_t flags = (1u << 2) | ranges_neutral_flags(properties, min, max);
#else
        uint32_t flags = 1u << 2;
#endif
        return (struct form_control_option){
            true,
            form_control_new(node, flags, (float)value, (float)min, (float)max,
                             (float)(step.some ? step.value : 0.0)),
        };
    }
    default:
        return (struct form_control_option){};
    }
}
#endif

#if (!EXACT_CORE_PRODUCT || EXACT_NATIVE || CORE_ENGINE_FORM_CONTROLS)                                       \
    && (EXACT_NATIVE || CORE_ENGINE_PAINTED_RANGE)
// ranges.rs:150-156
void ranges_range_position(double value, double min, double max, struct u32_u32_pair *state) {
    double span = max - min;
    if (span > 0.0) {
        state->first |= STATE_VALUED;
        state->second = ranges_f64_to_u32(ranges_clamp((value - min) / span, 0.0, 1.0) * 1e6 + 0.5);
    }
}
#endif
