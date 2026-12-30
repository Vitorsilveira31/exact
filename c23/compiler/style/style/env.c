// kernel/style/src/style/env.rs
#include "../style.h"

enum : uint8_t { SEGMENT_VAR_MAX_INDEX = 15 };
static const enum env_edge ENV_EDGE_ALL_1[] = {ENV_EDGE_TOP, ENV_EDGE_RIGHT, ENV_EDGE_BOTTOM, ENV_EDGE_LEFT};
const struct env_edge_list ENV_EDGE_ALL = {(void *)ENV_EDGE_ALL_1, 4, 0};
static const enum region REGION_ALL_1[] = {
    REGION_SAFE_AREA_CORNERS, REGION_LAYOUT_MARGINS,           REGION_LAYOUT_MARGINS_CORNERS,
    REGION_READABLE_CONTENT,  REGION_READABLE_CONTENT_CORNERS,
};
const struct region_list REGION_ALL = {(void *)REGION_ALL_1, 5, 0};
static const enum segment_var SEGMENT_VAR_ALL_1[] = {
    SEGMENT_VAR_WIDTH, SEGMENT_VAR_HEIGHT, SEGMENT_VAR_TOP,
    SEGMENT_VAR_LEFT,  SEGMENT_VAR_BOTTOM, SEGMENT_VAR_RIGHT,
};
const struct segment_var_list SEGMENT_VAR_ALL = {(void *)SEGMENT_VAR_ALL_1, 6, 0};
static const enum title_bar_var TITLE_BAR_VAR_ALL_1[] = {TITLE_BAR_VAR_X, TITLE_BAR_VAR_Y,
                                                         TITLE_BAR_VAR_WIDTH, TITLE_BAR_VAR_HEIGHT};
const struct title_bar_var_list TITLE_BAR_VAR_ALL = {(void *)TITLE_BAR_VAR_ALL_1, 4, 0};
thread_local struct hooks_option ENV_LINKED = {};
static const struct slice_slice_pair ENV_NAMES_1[] = {
    {TEXT("safe-area-inset-"), TEXT("css CSS Environment Variables 1")},
    {TEXT("viewport-segment-"), TEXT("css CSS Environment Variables 1")},
    {TEXT("-exact-safe-area-corners-inset-"), TEXT("exact LLP 1123 D10")},
    {TEXT("-exact-layout-margins-inset-"), TEXT("exact LLP 1123 D10")},
    {TEXT("-exact-layout-margins-corners-inset-"), TEXT("exact LLP 1123 D10")},
    {TEXT("-exact-readable-content-inset-"), TEXT("exact LLP 1123 D10")},
    {TEXT("-exact-readable-content-corners-inset-"), TEXT("exact LLP 1123 D10")},
    {TEXT("titlebar-area-"), TEXT("css Window Controls Overlay")},
};
static const struct slice_slice_pair_list ENV_NAMES = {(void *)ENV_NAMES_1, 8, 0};
static const struct slice BAR_INSETS_1[] = {TEXT("--exact-bar-inset-start"), TEXT("--exact-bar-inset-end")};
const struct slice_list BAR_INSETS = {(void *)BAR_INSETS_1, 2, 0};
static thread_local struct bool_option STRICT = {};
#ifndef NDEBUG
static thread_local bool WARNED = false;
#endif

static struct f64_option env_resolve_segment(enum segment_var var, uint8_t x, uint8_t y,
                                             const struct env_env *env);
static void env_segment_css(enum segment_var var, uint8_t x, uint8_t y, float plus, struct builder *out);
static struct dimension_option env_decode_segment(uint8_t kind, float plus, uint8_t x, uint8_t y);
static bool env_segment_term(struct slice tail, struct slice_list indices, struct dimension *out,
                             enum env_refusal *error);

// env.rs:29-36
struct slice env_edge_name(enum env_edge self) {
    switch (self) {
    case ENV_EDGE_TOP:
        return TEXT("top");
    case ENV_EDGE_RIGHT:
        return TEXT("right");
    case ENV_EDGE_BOTTOM:
        return TEXT("bottom");
    case ENV_EDGE_LEFT:
        return TEXT("left");
    }
    UNREACHABLE("env edge");
}

// env.rs:39-41
struct env_edge_option env_edge_from_name(struct slice name) {
    EACH (edge, ENV_EDGE_ALL) {
        if (slice_equal(env_edge_name(*edge), name))
            return (struct env_edge_option){true, *edge};
    }
    return (struct env_edge_option){};
}

// env.rs:86-94
struct slice region_prefix(enum region self) {
    switch (self) {
    case REGION_SAFE_AREA_CORNERS:
        return TEXT("-exact-safe-area-corners-inset-");
    case REGION_LAYOUT_MARGINS:
        return TEXT("-exact-layout-margins-inset-");
    case REGION_LAYOUT_MARGINS_CORNERS:
        return TEXT("-exact-layout-margins-corners-inset-");
    case REGION_READABLE_CONTENT:
        return TEXT("-exact-readable-content-inset-");
    case REGION_READABLE_CONTENT_CORNERS:
        return TEXT("-exact-readable-content-corners-inset-");
    }
    UNREACHABLE("region");
}

// env.rs:103-109
struct region_env_edge_pair_option region_from_name(struct slice name) {
    EACH (r, REGION_ALL) {
        struct slice edge_name;
        if (!slice_strip_prefix(name, region_prefix(*r), &edge_name))
            continue;
        struct env_edge_option edge = env_edge_from_name(edge_name);
        if (edge.some)
            return (struct region_env_edge_pair_option){true, {*r, edge.value}};
    }
    return (struct region_env_edge_pair_option){};
}

// env.rs:146-155
struct slice segment_var_name(enum segment_var self) {
    switch (self) {
    case SEGMENT_VAR_WIDTH:
        return TEXT("width");
    case SEGMENT_VAR_HEIGHT:
        return TEXT("height");
    case SEGMENT_VAR_TOP:
        return TEXT("top");
    case SEGMENT_VAR_LEFT:
        return TEXT("left");
    case SEGMENT_VAR_BOTTOM:
        return TEXT("bottom");
    case SEGMENT_VAR_RIGHT:
        return TEXT("right");
    }
    UNREACHABLE("segment variable");
}

// env.rs:158-160
struct segment_var_option segment_var_from_name(struct slice name) {
    EACH (v, SEGMENT_VAR_ALL) {
        if (slice_equal(segment_var_name(*v), name))
            return (struct segment_var_option){true, *v};
    }
    return (struct segment_var_option){};
}

// env.rs:163-165
struct segment_var_option segment_var_from_index(uint8_t i) {
    if (i >= SEGMENT_VAR_ALL.count)
        return (struct segment_var_option){};
    return (struct segment_var_option){true, SEGMENT_VAR_ALL.at[i]};
}

// env.rs:168-177
float segment_var_of(enum segment_var self, struct rect rect) {
    switch (self) {
    case SEGMENT_VAR_WIDTH:
        return rect.width;
    case SEGMENT_VAR_HEIGHT:
        return rect.height;
    case SEGMENT_VAR_TOP:
        return rect.y;
    case SEGMENT_VAR_LEFT:
        return rect.x;
    case SEGMENT_VAR_BOTTOM:
        return rect.y + rect.height;
    case SEGMENT_VAR_RIGHT:
        return rect.x + rect.width;
    }
    UNREACHABLE("segment variable");
}

// env.rs:195-202
struct rect rect_new(float x, float y, float width, float height) {
    return (struct rect){x, y, width, height};
}

// env.rs:242-249
struct slice title_bar_var_name(enum title_bar_var self) {
    switch (self) {
    case TITLE_BAR_VAR_X:
        return TEXT("x");
    case TITLE_BAR_VAR_Y:
        return TEXT("y");
    case TITLE_BAR_VAR_WIDTH:
        return TEXT("width");
    case TITLE_BAR_VAR_HEIGHT:
        return TEXT("height");
    }
    UNREACHABLE("title bar variable");
}

// env.rs:252-255
struct title_bar_var_option title_bar_var_from_name(struct slice name) {
    struct slice tail;
    if (!slice_strip_prefix(name, TITLE_BAR_VAR_PREFIX, &tail))
        return (struct title_bar_var_option){};
    EACH (v, TITLE_BAR_VAR_ALL) {
        if (slice_equal(title_bar_var_name(*v), tail))
            return (struct title_bar_var_option){true, *v};
    }
    return (struct title_bar_var_option){};
}

// env.rs:263-270
float title_bar_var_of(enum title_bar_var self, struct rect rect) {
    switch (self) {
    case TITLE_BAR_VAR_X:
        return rect.x;
    case TITLE_BAR_VAR_Y:
        return rect.y;
    case TITLE_BAR_VAR_WIDTH:
        return rect.width;
    case TITLE_BAR_VAR_HEIGHT:
        return rect.height;
    }
    UNREACHABLE("title bar variable");
}

// env.rs:355-357
struct env_env env_env_default(void) {
    return env_env_new(0.0f, 0.0f, 0.0f, 0.0f);
}

// env.rs:362-385
struct env_env env_env_new(float top, float right, float bottom, float left) {
    return (struct env_env){
        .top = top,
        .right = right,
        .bottom = bottom,
        .left = left,
        .cols = 1,
        .rows = 1,
        .root_font_size = MEDIUM,
    };
}

// env.rs:392-400
float env_env_local_inset(const struct env_env *self, enum env_edge edge) {
    if (self->local.some)
        return self->local.value.at[edge];
    env_misread(edge);
    return env_env_root_inset(self, edge);
}

// env.rs:404-407
float env_env_root_inset(const struct env_env *self, enum env_edge edge) {
    if (self->root_local.some)
        return self->root_local.value.at[edge];
    return env_env_inset(self, edge);
}

// env.rs:410-417
float env_env_inset(const struct env_env *self, enum env_edge edge) {
    switch (edge) {
    case ENV_EDGE_TOP:
        return self->top;
    case ENV_EDGE_RIGHT:
        return self->right;
    case ENV_EDGE_BOTTOM:
        return self->bottom;
    case ENV_EDGE_LEFT:
        return self->left;
    }
    UNREACHABLE("env edge");
}

// env.rs:421-424
float env_env_region_inset(const struct env_env *self, enum region region, enum env_edge edge) {
    if (self->regions.some)
        return self->regions.value.at[region].at[edge];
    return env_env_inset(self, edge);
}

// env.rs:466-472
struct rect_option env_env_segment(const struct env_env *self, uint8_t x, uint8_t y) {
    if (x >= self->cols || y >= self->rows)
        return (struct rect_option){};
    size_t index = (size_t)y * self->cols + x;
    if (index >= self->segments.count)
        return (struct rect_option){};
    return (struct rect_option){true, self->segments.at[index]};
}

// env.rs:528-530
struct f32_option env_env_titlebar(const struct env_env *self, enum title_bar_var var) {
    if (!self->titlebar_area.some)
        return (struct f32_option){};
    return (struct f32_option){true, title_bar_var_of(var, self->titlebar_area.value)};
}

// env.rs:563-571
struct slice env_refusal_reason(enum env_refusal self) {
    switch (self) {
    case ENV_REFUSAL_INDEX_COUNT:
        return TEXT(
            "env(viewport-segment-*) takes exactly two indices, x then y: env(viewport-segment-width 0 0)");
    case ENV_REFUSAL_INDEX_FORM:
        return TEXT("a viewport segment index is a non-negative integer");
    case ENV_REFUSAL_INDEX_RANGE:
        return TEXT("a viewport segment index is at most 15");
    case ENV_REFUSAL_UNKNOWN_VARIABLE:
        return TEXT("env() names safe-area-inset-top/right/bottom/left, "
                    "viewport-segment-width/height/top/left/bottom/right x y, "
                    "titlebar-area-x/y/width/height, or a layout region's inset, "
                    "-exact-<region>-inset-top/right/bottom/left "
                    "for safe-area-corners, layout-margins, layout-margins-corners, readable-content or "
                    "readable-content-corners");
    case ENV_REFUSAL_UNLINKED:
        return TEXT("env(viewport-segment-*) is not linked into this artifact (LLP 1078 D3; linked by use, "
                    "LLP 1047 D2)");
    }
    UNREACHABLE("env refusal");
}

// env.rs:593-600
void env_link(void) {
    if (ENV_LINKED.some)
        return;
    ENV_LINKED = (struct hooks_option){
        .some = true,
        .value =
            {
                .term = env_segment_term,
                .resolve = env_resolve_segment,
                .css = env_segment_css,
                .decode = env_decode_segment,
            },
    };
}

// env.rs:609-616
struct dimension env_resolve_inset(struct dimension d, const struct env_env *env) {
    float base, plus;
    switch (d.kind) {
    case DIMENSION_ENV:
        base = env_env_inset(env, d.env.edge);
        plus = d.env.fallback;
        break;
    case DIMENSION_REGION:
        base = env_env_region_inset(env, d.region.first, d.region.second);
        plus = d.region.third;
        break;
    default:
        return d;
    }
    return (struct dimension){.kind = DIMENSION_POINTS, .points = calc_narrow((double)base + (double)plus)};
}

// env.rs:621-625
struct dimension env_resolve(enum segment_var var, uint8_t x, uint8_t y, float plus,
                             const struct env_env *env) {
    struct f64_option base = env_resolve_wide(var, x, y, env);
    if (!base.some)
        return (struct dimension){.kind = DIMENSION_AUTO};
    return (struct dimension){.kind = DIMENSION_POINTS, .points = calc_narrow(base.value + (double)plus)};
}

// env.rs:628-630
struct f64_option env_resolve_wide(enum segment_var var, uint8_t x, uint8_t y, const struct env_env *env) {
    if (!ENV_LINKED.some)
        return (struct f64_option){};
    return ENV_LINKED.value.resolve(var, x, y, env);
}

// env.rs:646-653
static struct f64_option env_resolve_segment(enum segment_var var, uint8_t x, uint8_t y,
                                             const struct env_env *env) {
    struct rect_option segment = env_env_segment(env, x, y);
    if (!segment.some)
        return (struct f64_option){};
    struct rect rect = segment.value;
    switch (var) {
    case SEGMENT_VAR_RIGHT:
        return (struct f64_option){true, (double)rect.x + (double)rect.width};
    case SEGMENT_VAR_BOTTOM:
        return (struct f64_option){true, (double)rect.y + (double)rect.height};
    default:
        return (struct f64_option){true, (double)segment_var_of(var, rect)};
    }
}

// env.rs:655-665
static void env_segment_css(enum segment_var var, uint8_t x, uint8_t y, float plus, struct builder *out) {
    put(out, plus == 0.0f ? TEXT("env(") : TEXT("calc(env("));
    put(out, TEXT("viewport-segment-"));
    put(out, segment_var_name(var));
    put_format(out, " {} {})", x, y);
    if (plus != 0.0f) {
        put(out, plus < 0.0f ? TEXT(" - ") : TEXT(" + "));
        shortest_put(out, (struct shortest){(double)fabsf(plus)});
        put(out, TEXT("px)"));
    }
}

// env.rs:667-673
static struct dimension_option env_decode_segment(uint8_t kind, float plus, uint8_t x, uint8_t y) {
    if (kind < 8)
        return (struct dimension_option){};
    struct segment_var_option var = segment_var_from_index((uint8_t)(kind - 8));
    if (!var.some || x > SEGMENT_VAR_MAX_INDEX || y > SEGMENT_VAR_MAX_INDEX)
        return (struct dimension_option){};
    struct dimension d = {.kind = DIMENSION_SEGMENT, .segment = {var.value, x, y, plus}};
    return (struct dimension_option){true, d};
}

// A viewport segment index: CSS's integer, digits with a `+` before them allowed.
static bool env_segment_index(struct slice s, uint8_t *out, enum env_refusal *error) {
    struct slice digits = s;
    slice_strip_prefix(s, TEXT("+"), &digits);
    if (!digits.length) {
        *error = ENV_REFUSAL_INDEX_FORM;
        return false;
    }
    for (uint32_t i = 0; i < digits.length; i++) {
        if (!is_ascii_digit((uint8_t)digits.at[i])) {
            *error = ENV_REFUSAL_INDEX_FORM;
            return false;
        }
    }
    uint32_t n;
    if (!slice_u32(digits, &n) || n > SEGMENT_VAR_MAX_INDEX) {
        *error = ENV_REFUSAL_INDEX_RANGE;
        return false;
    }
    *out = (uint8_t)n;
    return true;
}

// env.rs:676-699
// `viewport-segment-<var> <x> <y>`: the variable's tail and its indices.
static bool env_segment_term(struct slice tail, struct slice_list indices, struct dimension *out,
                             enum env_refusal *error) {
    struct segment_var_option var = segment_var_from_name(tail);
    if (!var.some) {
        *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
        return false;
    }
    if (indices.count != 2) {
        *error = ENV_REFUSAL_INDEX_COUNT;
        return false;
    }
    uint8_t x, y;
    if (!env_segment_index(indices.at[0], &x, error) || !env_segment_index(indices.at[1], &y, error))
        return false;
    *out = (struct dimension){.kind = DIMENSION_SEGMENT, .segment = {var.value, x, y, 0.0f}};
    return true;
}

// env.rs:727-729
bool env_reads_bar_inset(struct slice text) {
    EACH (name, BAR_INSETS) {
        if (slice_contains(text, *name))
            return true;
    }
    return false;
}

// env.rs:752-767
struct inline_inset_bool_pair_option inline_inset_parse(struct slice name) {
    struct slice prefix;
    bool end;
    if (slice_strip_suffix(name, TEXT("start"), &prefix)) {
        end = false;
    } else {
        if (!slice_strip_suffix(name, TEXT("end"), &prefix))
            return (struct inline_inset_bool_pair_option){};
        end = true;
    }
    struct inline_inset sources[] = {
        {.kind = INLINE_INSET_SAFE_AREA},
        {.kind = INLINE_INSET_WINDOW, .window = {.screen = false}},
        {.kind = INLINE_INSET_WINDOW, .window = {.screen = true}},
        {.kind = INLINE_INSET_REGION, .region = REGION_SAFE_AREA_CORNERS},
        {.kind = INLINE_INSET_REGION, .region = REGION_LAYOUT_MARGINS},
        {.kind = INLINE_INSET_REGION, .region = REGION_LAYOUT_MARGINS_CORNERS},
        {.kind = INLINE_INSET_REGION, .region = REGION_READABLE_CONTENT},
        {.kind = INLINE_INSET_REGION, .region = REGION_READABLE_CONTENT_CORNERS},
    };
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        if (slice_equal(prefix, inline_inset_prefix(sources[i])))
            return (struct inline_inset_bool_pair_option){true, {sources[i], end}};
    }
    return (struct inline_inset_bool_pair_option){};
}

// env.rs:770-777
struct slice inline_inset_prefix(struct inline_inset self) {
    switch (self.kind) {
    case INLINE_INSET_SAFE_AREA:
        return slice_from(LOCAL_PREFIX, 2);
    case INLINE_INSET_REGION:
        return slice_from(region_prefix(self.region), 1);
    case INLINE_INSET_WINDOW:
        return slice_from(self.window.screen ? SCREEN_PREFIX : WINDOW_PREFIX, 2);
    }
    UNREACHABLE("inline inset");
}

// env.rs:781-788
struct bool_env_edge_pair_option env_window_inset(struct slice name) {
    struct slice prefixes[] = {WINDOW_PREFIX, SCREEN_PREFIX};
    for (uint32_t i = 0; i < 2; i++) {
        struct slice edge_name;
        if (!slice_strip_prefix(name, prefixes[i], &edge_name))
            continue;
        struct env_edge_option edge = env_edge_from_name(edge_name);
        if (edge.some)
            return (struct bool_env_edge_pair_option){true, {i == 1, edge.value}};
    }
    return (struct bool_env_edge_pair_option){};
}

// env.rs:791-793
bool env_reads_window_insets(struct slice text) {
    return slice_contains(text, WINDOW_PREFIX) || slice_contains(text, SCREEN_PREFIX);
}

// env.rs:796-802
bool env_reads_local_region(struct slice text) {
    const struct slice exact = TEXT("--exact-");
    uint32_t start = slice_find(text, exact, 0);
    while (start != NONE) {
        struct slice rest = slice_from(text, start + 1);
        EACH (r, REGION_ALL) {
            if (slice_starts(rest, region_prefix(*r)))
                return true;
        }
        start = slice_find(text, exact, start + exact.length);
    }
    return false;
}

// env.rs:804-824
bool env_term(struct slice inner, struct dimension *out, enum env_refusal *error) {
    inner = slice_trim(inner);
    struct slice body;
    if (!slice_strip_prefix(inner, TEXT("env("), &body) || !slice_strip_suffix(body, TEXT(")"), &body)) {
        *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
        return false;
    }
    body = slice_trim(body);
    struct slice_list words = slice_split_whitespace(body);
    if (!words.count) {
        *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
        return false;
    }
    // At most three indices follow the name; any further words are dropped.
    uint32_t end = words.count < 4 ? words.count : 4;
    return env_named(words.at[0], SUBLIST(words, 1, end), out, error);
}

// env.rs:827-855
bool env_named(struct slice name, struct slice_list indices, struct dimension *out, enum env_refusal *error) {
    struct slice edge_name;
    if (slice_strip_prefix(name, ENV_NAMES.at[0].first, &edge_name)) {
        struct env_edge_option edge = env_edge_from_name(edge_name);
        if (!edge.some || indices.count) {
            *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
            return false;
        }
        *out = (struct dimension){.kind = DIMENSION_ENV, .env = {edge.value, 0.0f}};
        return true;
    }
    struct title_bar_var_option title_bar = title_bar_var_from_name(name);
    if (title_bar.some) {
        if (indices.count) {
            *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
            return false;
        }
        *out = calc_lone_env((struct env_term){.kind = ENV_TERM_TITLE_BAR, .title_bar = title_bar.value});
        return true;
    }
    struct region_env_edge_pair_option region = region_from_name(name);
    if (region.some) {
        if (indices.count) {
            *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
            return false;
        }
        *out = (struct dimension){.kind = DIMENSION_REGION,
                                  .region = {region.value.first, region.value.second, 0.0f}};
        return true;
    }
    struct slice tail;
    if (!slice_strip_prefix(name, ENV_NAMES.at[1].first, &tail)) {
        *error = ENV_REFUSAL_UNKNOWN_VARIABLE;
        return false;
    }
    if (!ENV_LINKED.some) {
        *error = ENV_REFUSAL_UNLINKED;
        return false;
    }
    return ENV_LINKED.value.term(tail, indices, out, error);
}

// env.rs:864-870
bool env_parse(struct slice text, struct dimension_option *out, enum env_refusal *error) {
    struct slice t = slice_trim(text);
    if (!slice_starts(t, TEXT("env("))) {
        *out = (struct dimension_option){};
        return true;
    }
    struct dimension d;
    if (!env_term(t, &d, error))
        return false;
    *out = (struct dimension_option){true, d};
    return true;
}

// env.rs:1027-1032
static struct slice env_misread_message(enum env_edge edge) {
    return format("var(--exact-safe-area-inset-{}) resolved against the document's environment: "
                  "resolve a box's lengths with NodeArena::env_of or Kernel::env_of (LLP 1123 D9)",
                  env_edge_name(edge));
}

// env.rs:1021-1040
void env_misread(enum env_edge edge) {
    if (!STRICT.some) {
        struct slice_option value = environment(TEXT("EXACT_STRICT_LOCAL_INSETS"));
        STRICT = (struct bool_option){true, value.some && slice_equal(value.value, TEXT("1"))};
    }
    if (STRICT.value)
        panic(env_misread_message(edge));
#ifndef NDEBUG
    if (!WARNED) {
        WARNED = true;
        print_error(format("exact: {}; the session root's inset stands in\n", env_misread_message(edge)));
    }
#endif
}
