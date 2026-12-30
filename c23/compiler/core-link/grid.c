// engine/core-link/src/grid.rs
#include "shared.h"

static struct slice_slice_pair_option grid_split_top_comma(struct slice s);
static struct templates_breadth_option grid_breadth(struct slice word);
static struct templates_breadth_option grid_simple_breadth(struct slice word);
static bool grid_configure_with(const struct plan *plan, struct layout_driver *driver,
                                bool (*installer)(struct layout_driver *, struct u32_templates_track_list_map,
                                                  struct layout_driver **out, struct slice *error),
                                struct layout_driver **out, struct slice *error);

// The count of a `repeat`, which Rust's `usize::from_str` reads: an optional `+`, then digits.
static bool grid_count(struct slice text, size_t *out) {
    struct slice digits = text;
    slice_strip_prefix(text, TEXT("+"), &digits);
    if (!digits.length)
        return false;
    size_t n = 0;
    for (uint32_t i = 0; i < digits.length; i++) {
        uint8_t c = digits.at[i];
        if (!is_ascii_digit(c))
            return false;
        size_t d = c - '0';
        if (n > (SIZE_MAX - d) / 10)
            return false;
        n = n * 10 + d;
    }
    *out = n;
    return true;
}

// grid.rs:7-9
struct templates_track_list_option grid_tracks(struct slice text) {
    struct grid_tracks_option parsed = grid_tracks_parse(text);
    if (!parsed.some)
        return (struct templates_track_list_option){};
    return grid_recipe(&parsed.value);
}

// grid.rs:11-19
struct templates_track_list_option grid_recipe(const struct grid_tracks *tracks) {
    struct slice css = grid_tracks_css(tracks);
    if (slice_is(css, "none"))
        return (struct templates_track_list_option){true, {}};
    struct templates_track_list result = {};
    bool has_auto = false;
    if (!grid_lower(css, &result, &has_auto))
        return (struct templates_track_list_option){};
    return (struct templates_track_list_option){true, result};
}

// grid.rs:21-86
bool grid_lower(struct slice text, struct templates_track_list *result, bool *has_auto) {
    uint32_t start = 0;
    int32_t depth = 0;
    // The end of the text acts as a space, so the last word is read too.
    for (uint32_t i = 0; i <= text.length; i++) {
        uint8_t c = i < text.length ? text.at[i] : ' ';
        switch (c) {
        case '(':
            depth++;
            break;
        case ')':
            depth--;
            break;
        case ' ': {
            if (depth != 0)
                break;
            struct slice word = {text.at + start, i - start};
            start = i + 1;
            if (!word.length)
                break;
            if (result->count >= GRID_TRACK_LIMIT)
                return false;
            struct slice_option args = grid_function(word, TEXT("repeat("));
            if (!args.some) {
                struct templates_track_option t = grid_track(word);
                if (!t.some)
                    return false;
                PUSH(result, t.value);
                break;
            }
            struct slice_slice_pair_option split = grid_split_top_comma(args.value);
            if (!split.some)
                return false;
            struct slice count = slice_trim(split.value.first);
            struct slice inner = slice_trim(split.value.second);
            size_t base = result->count;
            bool nested = true;
            if (slice_is(count, "auto-fill") || slice_is(count, "auto-fit")) {
                if (*has_auto)
                    return false;
                *has_auto = true;
                if (!grid_lower(inner, result, &nested))
                    return false;
                if (result->count == base)
                    return false;
                bool fit = slice_is(count, "auto-fit");
                for (uint32_t k = base; k < result->count; k++) {
                    struct templates_track *t = &result->at[k];
                    if (!fit && t->kind == TEMPLATES_TRACK_SIZE) {
                        *t = (struct templates_track){TEMPLATES_TRACK_AUTO_FILL,
                                                      .auto_fill = {.first = t->size, .second = {}}};
                    } else if (!fit && t->kind == TEMPLATES_TRACK_MIN_MAX) {
                        *t = (struct templates_track){
                            TEMPLATES_TRACK_AUTO_FILL,
                            .auto_fill = {.first = t->min_max.minimum, .second = {true, t->min_max.maximum}}};
                    } else if (fit && t->kind == TEMPLATES_TRACK_SIZE) {
                        *t = (struct templates_track){TEMPLATES_TRACK_AUTO_FIT,
                                                      .auto_fit = {.first = t->size, .second = {}}};
                    } else if (fit && t->kind == TEMPLATES_TRACK_MIN_MAX) {
                        *t = (struct templates_track){
                            TEMPLATES_TRACK_AUTO_FIT,
                            .auto_fit = {.first = t->min_max.minimum, .second = {true, t->min_max.maximum}}};
                    } else {
                        return false;
                    }
                }
            } else {
                size_t times = 0;
                if (!grid_count(count, &times))
                    return false;
                if (!grid_lower(inner, result, &nested))
                    return false;
                size_t group_len = result->count - base;
                if (times == 0) {
                    result->count = base;
                } else {
                    if (group_len && times - 1 > SIZE_MAX / group_len)
                        return false;
                    size_t extra = (times - 1) * group_len;
                    if (extra > GRID_TRACK_LIMIT - result->count)
                        return false;
                    for (size_t r = 1; r < times; r++) {
                        for (size_t k = base; k < base + group_len; k++) {
                            struct templates_track t = result->at[k];
                            PUSH(result, t);
                        }
                    }
                }
            }
            break;
        }
        default:
            break;
        }
    }
    return true;
}

// grid.rs:88-99
static struct slice_slice_pair_option grid_split_top_comma(struct slice s) {
    uint32_t depth = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        switch (s.at[i]) {
        case '(':
            depth++;
            break;
        case ')':
            if (depth == 0)
                return (struct slice_slice_pair_option){};
            depth--;
            break;
        case ',':
            if (depth == 0)
                return (struct slice_slice_pair_option){true, {{s.at, i}, {s.at + i + 1, s.length - i - 1}}};
            break;
        default:
            break;
        }
    }
    return (struct slice_slice_pair_option){};
}

// grid.rs:101-103
struct slice_option grid_function(struct slice word, struct slice prefix) {
    struct slice args = {};
    if (!slice_strip_prefix(word, prefix, &args))
        return (struct slice_option){};
    struct slice inner = {};
    if (!slice_strip_suffix(args, TEXT(")"), &inner))
        return (struct slice_option){};
    return (struct slice_option){true, inner};
}

// grid.rs:105-119
struct templates_track_option grid_track(struct slice word) {
    struct slice_option args = grid_function(word, TEXT("minmax("));
    if (args.some) {
        struct slice_slice_pair_option split = grid_split_top_comma(args.value);
        if (!split.some)
            return (struct templates_track_option){};
        struct templates_breadth_option minimum = grid_breadth(slice_trim(split.value.first));
        if (!minimum.some)
            return (struct templates_track_option){};
        struct templates_breadth_option maximum = grid_breadth(slice_trim(split.value.second));
        if (!maximum.some)
            return (struct templates_track_option){};
        return (struct templates_track_option){
            true, {TEMPLATES_TRACK_MIN_MAX, .min_max = {minimum.value, maximum.value}}};
    }
    args = grid_function(word, TEXT("fit-content("));
    if (args.some) {
        struct templates_breadth_option b = grid_breadth(slice_trim(args.value));
        if (!b.some)
            return (struct templates_track_option){};
        struct templates_breadth fitted = {};
        switch (b.value.kind) {
        case TEMPLATES_BREADTH_PX:
            fitted = (struct templates_breadth){TEMPLATES_BREADTH_FIT_PX, .fit_px = b.value.px};
            break;
        case TEMPLATES_BREADTH_REM:
            fitted = (struct templates_breadth){TEMPLATES_BREADTH_FIT_REM, .fit_rem = b.value.rem};
            break;
        case TEMPLATES_BREADTH_PERCENT:
            fitted =
                (struct templates_breadth){TEMPLATES_BREADTH_FIT_PERCENT, .fit_percent = b.value.percent};
            break;
        default:
            return (struct templates_track_option){};
        }
        return (struct templates_track_option){true, {TEMPLATES_TRACK_SIZE, .size = fitted}};
    }
    struct templates_breadth_option size = grid_breadth(word);
    if (!size.some)
        return (struct templates_track_option){};
    return (struct templates_track_option){true, {TEMPLATES_TRACK_SIZE, .size = size.value}};
}

// grid.rs:121-133, the `length` closure
static bool grid_length(struct slice word, struct templates_length *out) {
    struct templates_breadth_option simple = grid_simple_breadth(slice_trim(word));
    if (!simple.some)
        return false;
    switch (simple.value.kind) {
    case TEMPLATES_BREADTH_PX:
        *out = (struct templates_length){TEMPLATES_LENGTH_LENGTH_PX, .length_px = simple.value.px};
        return true;
    case TEMPLATES_BREADTH_REM:
        *out = (struct templates_length){TEMPLATES_LENGTH_LENGTH_REM, .length_rem = simple.value.rem};
        return true;
    case TEMPLATES_BREADTH_PERCENT:
        *out = (struct templates_length){TEMPLATES_LENGTH_LENGTH_PERCENT,
                                         .length_percent = simple.value.percent};
        return true;
    default:
        return false;
    }
}

// grid.rs:121-133
static struct templates_breadth_option grid_breadth(struct slice word) {
    struct slice_option args = grid_function(word, TEXT("min("));
    if (!args.some)
        return grid_simple_breadth(word);
    struct slice_slice_pair_option split = grid_split_top_comma(args.value);
    if (!split.some)
        return (struct templates_breadth_option){};
    struct templates_length minimum = {};
    struct templates_length maximum = {};
    if (!grid_length(split.value.first, &minimum) || !grid_length(split.value.second, &maximum))
        return (struct templates_breadth_option){};
    return (struct templates_breadth_option){
        true, {TEMPLATES_BREADTH_MIN, .min = {.first = minimum, .second = maximum}}};
}

// grid.rs:135-160
static struct templates_breadth_option grid_simple_breadth(struct slice word) {
    struct slice_option inner = grid_function(word, TEXT("calc("));
    if (inner.some)
        word = slice_trim(inner.value);
    struct slice rest = {};
    float n = 0;
    if (slice_is(word, "auto"))
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_AUTO}};
    if (slice_is(word, "min-content"))
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_MIN_CONTENT}};
    if (slice_is(word, "max-content"))
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_MAX_CONTENT}};
    if (slice_is(word, "0"))
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_PX, .px = 0.0f}};
    if (slice_ends(word, TEXT("fr"))) {
        if (!slice_strip_suffix(word, TEXT("fr"), &rest) || !slice_f32(rest, &n) || !isfinite(n) || n < 0)
            return (struct templates_breadth_option){};
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_FR, .fr = n}};
    }
    if (slice_ends(word, TEXT("rem"))) {
        if (!slice_strip_suffix(word, TEXT("rem"), &rest) || !slice_f32(rest, &n) || !isfinite(n) || n < 0)
            return (struct templates_breadth_option){};
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_REM, .rem = n}};
    }
    if (slice_ends(word, TEXT("px"))) {
        if (!slice_strip_suffix(word, TEXT("px"), &rest) || !slice_f32(rest, &n) || !isfinite(n) || n < 0)
            return (struct templates_breadth_option){};
        return (struct templates_breadth_option){true, {TEMPLATES_BREADTH_PX, .px = n}};
    }
    if (slice_ends(word, TEXT("%"))) {
        if (!slice_strip_suffix(word, TEXT("%"), &rest) || !slice_f32(rest, &n) || !isfinite(n) || n < 0)
            return (struct templates_breadth_option){};
        double units = round((double)n * 100.0);
        if (units > (double)INT32_MAX || (float)(units / 100.0) != n)
            return (struct templates_breadth_option){};
        return (struct templates_breadth_option){true,
                                                 {TEMPLATES_BREADTH_PERCENT, .percent = (int32_t)units}};
    }
    return (struct templates_breadth_option){};
}

// The track count of one template word, for the `tracks` member of the link.
static struct size_option grid_link_word_count(struct slice word) {
    struct templates_track_list_option tracks = grid_tracks(word);
    if (!tracks.some)
        return (struct size_option){};
    return (struct size_option){true, tracks.value.count};
}

bool grid_link_guard(const struct plan *plan, struct u32_option arm, uint32_t owner) {
    return style_selection_grid_guard_in_scope(true, plan, arm, owner);
}

struct size_option grid_link_tracks(const struct plan *plan, struct bindings_row b) {
    return style_selection_grid_track_count(plan, b, grid_link_word_count);
}

bool grid_link_configure(const struct plan *plan, struct layout_driver *driver, struct layout_driver **out,
                         struct slice *error) {
    return grid_configure_with(plan, driver, templates_install, out, error);
}

static bool grid_link_configure_terminal(const struct plan *plan, struct layout_driver *driver,
                                         struct layout_driver **out, struct slice *error) {
    return grid_configure_with(plan, driver, terminal_install_grid_templates, out, error);
}

// grid.rs:176-180
const struct grid_link GRID_LINK = {
    .guard_in_scope = grid_link_guard,
    .configure = grid_link_configure,
    .tracks = grid_link_tracks,
};

// grid.rs:182-185
const struct grid_link TERMINAL_LINK = {
    .guard_in_scope = grid_link_guard,
    .configure = grid_link_configure_terminal,
    .tracks = grid_link_tracks,
};

// grid.rs:187-207
static bool grid_configure_with(const struct plan *plan, struct layout_driver *driver,
                                bool (*installer)(struct layout_driver *, struct u32_templates_track_list_map,
                                                  struct layout_driver **out, struct slice *error),
                                struct layout_driver **out, struct slice *error) {
    struct u32_templates_track_list_map templates = {};
    EACH (b, plan->bindings) {
        struct u32_slice_pair_list words = style_selection_grid_templates(plan, *b);
        EACH (pair, words) {
            if (u32_templates_track_list_map_has(templates, pair->first))
                continue;
            struct templates_track_list_option tracks = grid_tracks(pair->second);
            if (!tracks.some) {
                *error = TEXT("unsupported grid template");
                return false;
            }
            u32_templates_track_list_map_put(&templates, pair->first, tracks.value);
        }
    }
    if (!templates.count) {
        *out = driver;
        return true;
    }
    return installer(driver, templates, out, error);
}
