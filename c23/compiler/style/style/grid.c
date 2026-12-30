// kernel/style/src/style/grid.rs
#include "../style.h"

static bool grid_tracks_valid(struct grid_track_component_list components, struct slice_list_list line_names,
                              struct slice css);
static bool grid_component_valid(const struct grid_track_component *value);
static struct slice grid_template_css(struct grid_track_component_list components,
                                      struct slice_list_list line_names);
static struct slice grid_track_list_css(struct grid_track_component_list components,
                                        struct slice_list_list line_names);
static struct slice grid_component_css(const struct grid_track_component *value);
static struct slice grid_line_names_css(struct slice_list names);
static bool grid_component_is_fixed(const struct grid_track_component *value);
static bool grid_track_is_fixed(struct grid_track value);
static bool grid_track_finite(struct grid_track value);
static bool grid_track_valid(struct grid_track value);
static struct slice grid_track_css(const struct grid_track *value);
static struct slice grid_min_css(struct grid_track_min value);
static struct slice grid_max_css(struct grid_track_max value);

// grid.rs:171-183
struct grid_tracks grid_tracks_default(void) {
    return (struct grid_tracks){
#if EXACT_WASM
        .css = TEXT("none"), .finite = true, .valid = true
#else
        .css = TEXT("none")
#endif
    };
}

// grid.rs:217-219
struct grid_tracks_option grid_tracks_parse(struct slice text) {
    return grid_tracks_parse_with(text, false);
}

// grid.rs:226-233
struct grid_tracks_option grid_tracks_parse_with(struct slice text, bool canonical) {
#if EXACT_WASM
    if (!GRID_LINKED.some)
        return (struct grid_tracks_option){};
    return GRID_LINKED.value.tracks(text, canonical);
#else
    return grid_tracks_check(text, canonical);
#endif
}

#if EXACT_WASM
// grid.rs:406-411
static bool grid_component_finite(const struct grid_track_component *value) {
    if (value->kind == GRID_TRACK_COMPONENT_SINGLE)
        return grid_track_finite(value->single);
    EACH (track, value->repeat.tracks)
        if (!grid_track_finite(*track))
            return false;
    return true;
}
#endif

// grid.rs:235-260
struct grid_tracks_option grid_tracks_check(struct slice text, bool canonical) {
    struct slice_list_option words = grid_parse_css_idents(text);
    if (words.some && words.value.count == 1 && slice_equal_ignore_case(words.value.at[0], TEXT("none")))
        return (struct grid_tracks_option){true, grid_tracks_default()};
    struct parsed_tracks_option parsed = parse_tracks(text, canonical);
    if (!parsed.some)
        return (struct grid_tracks_option){};
    struct grid_track_component_list components = parsed.value.tracks;
    struct slice_list_list line_names = parsed.value.line_names;
    struct slice css = grid_template_css(components, line_names);
#if EXACT_WASM
    bool finite = true;
    EACH (component, components)
        if (!grid_component_finite(component)) {
            finite = false;
            break;
        }
#endif
    if (!grid_tracks_valid(components, line_names, css))
        return (struct grid_tracks_option){};
#if EXACT_WASM
    return (struct grid_tracks_option){true, {.css = css, .finite = finite, .valid = true}};
#else
    return (struct grid_tracks_option){true, {components, line_names, css}};
#endif
}

// grid.rs:263-265
struct slice grid_tracks_css(const struct grid_tracks *self) {
    return self->css;
}

// grid.rs:362-404
static bool grid_tracks_valid(struct grid_track_component_list components, struct slice_list_list line_names,
                              struct slice css) {
    if (!components.count)
        return slice_equal_ignore_case(css, TEXT("none"));
    if (line_names.count != (size_t)components.count + 1)
        return false;
    EACH (names, line_names)
        EACH (name, *names)
            if (!grid_valid_grid_ident(*name))
                return false;
    EACH (component, components)
        if (!grid_component_valid(component))
            return false;
    uint64_t explicit_tracks = 0;
    EACH (component, components) {
        uint64_t count = 1;
        if (component->kind == GRID_TRACK_COMPONENT_REPEAT) {
            count = component->repeat.tracks.count;
            if (component->repeat.count.kind == GRID_REPEAT_COUNT_COUNT)
                count *= component->repeat.count.count;
        }
        explicit_tracks += count;
        if (explicit_tracks > MAX_GRID_TRACKS)
            return false;
    }
    uint32_t auto_repeats = 0;
    EACH (component, components)
        if (component->kind == GRID_TRACK_COMPONENT_REPEAT
            && component->repeat.count.kind != GRID_REPEAT_COUNT_COUNT)
            auto_repeats++;
    if (auto_repeats == 0)
        return true;
    if (auto_repeats > 1)
        return false;
    EACH (component, components)
        if (!grid_component_is_fixed(component))
            return false;
    return true;
}

// grid.rs:413-428
static bool grid_component_valid(const struct grid_track_component *value) {
    if (value->kind == GRID_TRACK_COMPONENT_SINGLE)
        return grid_track_valid(value->single);
    const struct grid_repeat *repeat = &value->repeat;
    if (!repeat->tracks.count || repeat->line_names.count != (size_t)repeat->tracks.count + 1)
        return false;
    EACH (names, repeat->line_names)
        EACH (name, *names)
            if (!grid_valid_grid_ident(*name))
                return false;
    if (repeat->count.kind == GRID_REPEAT_COUNT_COUNT && repeat->count.count == 0)
        return false;
    EACH (track, repeat->tracks)
        if (!grid_track_valid(*track))
            return false;
    return true;
}

// grid.rs:430-435
static struct slice grid_template_css(struct grid_track_component_list components,
                                      struct slice_list_list line_names) {
    if (!components.count)
        return TEXT("none");
    return grid_track_list_css(components, line_names);
}

// grid.rs:437-449
static struct slice grid_track_list_css(struct grid_track_component_list components,
                                        struct slice_list_list line_names) {
    struct slice_list parts = {};
    for (uint32_t index = 0; index < components.count; index++) {
        if (index < line_names.count && line_names.at[index].count)
            PUSH(&parts, grid_line_names_css(line_names.at[index]));
        PUSH(&parts, grid_component_css(&components.at[index]));
    }
    struct slice_list *last = LAST(line_names);
    if (last && last->count)
        PUSH(&parts, grid_line_names_css(*last));
    return slice_join(parts, TEXT(" "));
}

// grid.rs:451-472
static struct slice grid_component_css(const struct grid_track_component *value) {
    if (value->kind == GRID_TRACK_COMPONENT_SINGLE)
        return grid_track_css(&value->single);
    const struct grid_repeat *repeat = &value->repeat;
    struct slice count = {};
    switch (repeat->count.kind) {
    case GRID_REPEAT_COUNT_COUNT:
        count = format("{}", repeat->count.count);
        break;
    case GRID_REPEAT_COUNT_AUTO_FILL:
        count = TEXT("auto-fill");
        break;
    case GRID_REPEAT_COUNT_AUTO_FIT:
        count = TEXT("auto-fit");
        break;
    }
    struct grid_track_component_list components = {};
    EACH (track, repeat->tracks)
        PUSH(&components, {.kind = GRID_TRACK_COMPONENT_SINGLE, .single = *track});
    return format("repeat({}, {})", count, grid_track_list_css(components, repeat->line_names));
}

// grid.rs:474-484
static struct slice grid_line_names_css(struct slice_list names) {
    struct builder out = {};
    put_byte(&out, '[');
    for (uint32_t index = 0; index < names.count; index++) {
        if (index)
            put_byte(&out, ' ');
        css_put_identifier(&out, names.at[index]);
    }
    put_byte(&out, ']');
    return built(&out);
}

// grid.rs:486-491
static bool grid_component_is_fixed(const struct grid_track_component *value) {
    if (value->kind == GRID_TRACK_COMPONENT_SINGLE)
        return grid_track_is_fixed(value->single);
    EACH (track, value->repeat.tracks)
        if (!grid_track_is_fixed(*track))
            return false;
    return true;
}

// grid.rs:493-511
static bool grid_track_is_fixed(struct grid_track value) {
    switch (value.kind) {
    case GRID_TRACK_POINTS:
    case GRID_TRACK_PERCENT:
    case GRID_TRACK_CALC:
        return true;
    case GRID_TRACK_MIN_MAX: {
        enum grid_track_min_kind min = value.min_max.minimum.kind;
        enum grid_track_max_kind max = value.min_max.maximum.kind;
        return min == GRID_TRACK_MIN_POINTS || min == GRID_TRACK_MIN_PERCENT || min == GRID_TRACK_MIN_CALC
               || max == GRID_TRACK_MAX_POINTS || max == GRID_TRACK_MAX_PERCENT || max == GRID_TRACK_MAX_CALC;
    }
    case GRID_TRACK_FR:
    case GRID_TRACK_AUTO:
    case GRID_TRACK_MIN_CONTENT:
    case GRID_TRACK_MAX_CONTENT:
    case GRID_TRACK_FIT_CONTENT:
        return false;
    }
    UNREACHABLE("every grid track kind is listed");
}

// grid.rs:524-534
static bool grid_track_finite(struct grid_track value) {
    switch (value.kind) {
    case GRID_TRACK_FR:
        return isfinite(value.fr);
    case GRID_TRACK_POINTS:
        return isfinite(value.points);
    case GRID_TRACK_PERCENT:
        return isfinite(value.percent);
    case GRID_TRACK_FIT_CONTENT:
        return value.fit_content.kind == GRID_FIT_CONTENT_POINTS ? isfinite(value.fit_content.points)
                                                                 : isfinite(value.fit_content.percent);
    case GRID_TRACK_MIN_MAX:
        return grid_min_finite(value.min_max.minimum) && grid_max_finite(value.min_max.maximum);
    case GRID_TRACK_CALC:
        return calc_comparison_is_length_percentage(&value.calc);
    case GRID_TRACK_AUTO:
    case GRID_TRACK_MIN_CONTENT:
    case GRID_TRACK_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("every grid track kind is listed");
}

// grid.rs:536-547
static bool grid_track_valid(struct grid_track value) {
    if (!grid_track_finite(value))
        return false;
    switch (value.kind) {
    case GRID_TRACK_FR:
        return value.fr >= 0;
    case GRID_TRACK_POINTS:
        return value.points >= 0;
    case GRID_TRACK_PERCENT:
        return value.percent >= 0;
    case GRID_TRACK_FIT_CONTENT:
        return value.fit_content.kind == GRID_FIT_CONTENT_POINTS ? value.fit_content.points >= 0
                                                                 : value.fit_content.percent >= 0;
    case GRID_TRACK_MIN_MAX:
        return grid_min_nonnegative(value.min_max.minimum) && grid_max_nonnegative(value.min_max.maximum);
    case GRID_TRACK_CALC:
    case GRID_TRACK_AUTO:
    case GRID_TRACK_MIN_CONTENT:
    case GRID_TRACK_MAX_CONTENT:
        return true;
    }
    UNREACHABLE("every grid track kind is listed");
}

// grid.rs:549-551
struct slice grid_scalar(float value, struct slice suffix) {
    return format("{}{}", shortest32_text((struct shortest32){value}), suffix);
}

static struct slice grid_calc_css(const struct calc_comparison *value) {
    struct builder css = {};
    calc_comparison_css(value, &css);
    return built(&css);
}

// grid.rs:553-574
static struct slice grid_track_css(const struct grid_track *value) {
    switch (value->kind) {
    case GRID_TRACK_FR:
        return grid_scalar(value->fr, TEXT("fr"));
    case GRID_TRACK_POINTS:
        return grid_scalar(value->points, TEXT("px"));
    case GRID_TRACK_PERCENT:
        return grid_scalar(value->percent, TEXT("%"));
    case GRID_TRACK_CALC:
        return grid_calc_css(&value->calc);
    case GRID_TRACK_AUTO:
        return TEXT("auto");
    case GRID_TRACK_MIN_CONTENT:
        return TEXT("min-content");
    case GRID_TRACK_MAX_CONTENT:
        return TEXT("max-content");
    case GRID_TRACK_FIT_CONTENT:
        if (value->fit_content.kind == GRID_FIT_CONTENT_POINTS)
            return format("fit-content({})", grid_scalar(value->fit_content.points, TEXT("px")));
        return format("fit-content({})", grid_scalar(value->fit_content.percent, TEXT("%")));
    case GRID_TRACK_MIN_MAX:
        return format("minmax({}, {})", grid_min_css(value->min_max.minimum),
                      grid_max_css(value->min_max.maximum));
    }
    UNREACHABLE("every grid track kind is listed");
}

// grid.rs:576-589
static struct slice grid_min_css(struct grid_track_min value) {
    switch (value.kind) {
    case GRID_TRACK_MIN_POINTS:
        return grid_scalar(value.points, TEXT("px"));
    case GRID_TRACK_MIN_PERCENT:
        return grid_scalar(value.percent, TEXT("%"));
    case GRID_TRACK_MIN_CALC:
        return grid_calc_css(&value.calc);
    case GRID_TRACK_MIN_AUTO:
        return TEXT("auto");
    case GRID_TRACK_MIN_MIN_CONTENT:
        return TEXT("min-content");
    case GRID_TRACK_MIN_MAX_CONTENT:
        return TEXT("max-content");
    }
    UNREACHABLE("every grid minimum kind is listed");
}

// grid.rs:591-605
static struct slice grid_max_css(struct grid_track_max value) {
    switch (value.kind) {
    case GRID_TRACK_MAX_FR:
        return grid_scalar(value.fr, TEXT("fr"));
    case GRID_TRACK_MAX_POINTS:
        return grid_scalar(value.points, TEXT("px"));
    case GRID_TRACK_MAX_PERCENT:
        return grid_scalar(value.percent, TEXT("%"));
    case GRID_TRACK_MAX_CALC:
        return grid_calc_css(&value.calc);
    case GRID_TRACK_MAX_AUTO:
        return TEXT("auto");
    case GRID_TRACK_MAX_MIN_CONTENT:
        return TEXT("min-content");
    case GRID_TRACK_MAX_MAX_CONTENT:
        return TEXT("max-content");
    }
    UNREACHABLE("every grid maximum kind is listed");
}
