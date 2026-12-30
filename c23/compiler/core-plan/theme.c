// engine/core-plan/src/theme.rs
#include "core-plan.h"

enum : size_t { SEARCHED = 16 };

static const struct theme_row *theme_entry_of(const struct plan *p, struct slice name,
                                              bool (*kind)(void *context, uint8_t), void *context);
static struct slice theme_row_name(const struct plan *p, const struct theme_row *row);
static struct u32_option theme_accent_row(const struct core_plan_links *links, const struct plan *p);
static bool theme_is_hex(struct slice s);

// theme.rs:15-17
const struct theme_row *theme_entry(const struct plan *p, struct slice name) {
    EACH (row, p->theme) {
        if (slice_equal(theme_row_name(p, row), name))
            return row;
    }
    return nullptr;
}

// theme.rs:21-24
// The `entry` of a kind that `kind` accepts. The compiler gives a name to one row, so a row of
// another kind is passed without reading its name.
static const struct theme_row *theme_entry_of(const struct plan *p, struct slice name,
                                              bool (*kind)(void *context, uint8_t), void *context) {
    EACH (row, p->theme) {
        if (kind(context, row->kind) && slice_equal(theme_row_name(p, row), name))
            return row;
    }
    return nullptr;
}

// theme.rs:26-30
static struct slice theme_row_name(const struct plan *p, const struct theme_row *row) {
    return plan_str(p, row->name);
}

// The kinds that the `entry_of` calls of this file accept (`|k| k == 0` and the like).
static bool theme_kind_colour(void *context, uint8_t kind) {
    (void)context;
    return kind == 0;
}

static bool theme_kind_scalar(void *context, uint8_t kind) {
    (void)context;
    return kind == 1 || kind == 2;
}

static bool theme_kind_number(void *context, uint8_t kind) {
    (void)context;
    return kind == 2;
}

static bool theme_kind_family(void *context, uint8_t kind) {
    (void)context;
    return kind == 6;
}

// A `colour_with` reader that accepts no CSS literal (`|_| false`).
static bool theme_accepts_nothing(void *context, struct slice css) {
    (void)context;
    (void)css;
    return false;
}

// theme.rs:47-56
struct session_theme_option session_theme_of(const struct core_plan_links *links, const struct plan *p) {
    if (!links->theme.some || p->theme.count == 0)
        return (struct session_theme_option){};
    struct session_theme theme = links->theme.value.open(p);
    theme.accent = theme_accent_row(links, p);
    return (struct session_theme_option){true, theme};
}

// theme.rs:59-75
struct session_theme session_theme_open(const struct plan *p) {
    struct u32_list order = {};
    if (p->theme.count >= SEARCHED) {
        for (uint32_t i = 0; i < p->theme.count; i++) {
            struct slice name = theme_row_name(p, &p->theme.at[i]);
            uint32_t lo = 0, hi = order.count;
            while (lo < hi) {
                uint32_t mid = lo + (hi - lo) / 2;
                if (slice_compare(theme_row_name(p, &p->theme.at[order.at[mid]]), name) <= 0)
                    lo = mid + 1;
                else
                    hi = mid;
            }
            INSERT(&order, lo, i);
        }
    }
    return (struct session_theme){.resolve = theme_resolve, .order = order};
}

// theme.rs:77-79
struct plan_value session_theme_themed(const struct session_theme *self, const struct plan *p,
                                       struct properties_field field, struct plan_value v) {
    struct plan_value_option themed = session_theme_resolve(self, p, field, &v);
    return themed.some ? themed.value : v;
}

// theme.rs:81-90
struct plan_value_option session_theme_resolve(const struct session_theme *self, const struct plan *p,
                                               struct properties_field field, const struct plan_value *v) {
    if (self->accent.some) {
        struct slice_option text = plan_value_as_str(v);
        if (text.some && slice_equal(text.value, theme_row_name(p, &p->theme.at[self->accent.value])))
            return (struct plan_value_option){};
    }
    return self->resolve(p, self->order, field, v);
}

// theme.rs:96-100
// The row that gives `AccentColor` the design's colour, where the links leave that role to the
// engine: it takes the nearest `accent-color`, and the design's colour outside every one.
static struct u32_option theme_accent_row(const struct core_plan_links *links, const struct plan *p) {
    if (!core_plan_links_accent_pairs(links).call)
        return (struct u32_option){};
    for (uint32_t i = 0; i < p->theme.count; i++) {
        if (slice_equal_ignore_case(plan_str(p, p->theme.at[i].role), TEXT("AccentColor")))
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}

// theme.rs:103-105
struct str_id_option theme_accent_name(const struct core_plan_links *links, const struct plan *p) {
    struct u32_option row = theme_accent_row(links, p);
    if (!row.some)
        return (struct str_id_option){};
    return (struct str_id_option){true, p->theme.at[row.value].name};
}

// theme.rs:108-116
bool theme_follows_accent(const struct core_plan_links *links, const struct plan *p, struct slice name) {
    struct u32_option row = theme_accent_row(links, p);
    return row.some && slice_equal(theme_row_name(p, &p->theme.at[row.value]), name);
}

// theme.rs:120-125
const struct theme_row *theme_find(const struct plan *p, struct u32_list order, struct slice name) {
    if (order.count == 0)
        return theme_entry(p, name);
    return theme_search(p, order, name);
}

// theme.rs:129-134
const struct theme_row *theme_search(const struct plan *p, struct u32_list order, struct slice name) {
    uint32_t lo = 0, hi = order.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (slice_compare(theme_row_name(p, &p->theme.at[order.at[mid]]), name) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo >= order.count)
        return nullptr;
    const struct theme_row *found = &p->theme.at[order.at[lo]];
    return slice_equal(theme_row_name(p, found), name) ? found : nullptr;
}

// theme.rs:140-143
static bool theme_is_hex(struct slice s) {
    struct slice hex;
    if (!slice_strip_prefix(s, TEXT("#"), &hex) || (hex.length != 6 && hex.length != 8))
        return false;
    for (uint32_t i = 0; i < hex.length; i++) {
        if (!is_ascii_hex((uint8_t)hex.at[i]))
            return false;
    }
    return true;
}

// theme.rs:148-150
struct slice_option theme_colour(const struct plan *p, struct slice name) {
    return theme_colour_with(p, name, theme_accepts_nothing, nullptr);
}

// theme.rs:153-171
struct slice_option theme_colour_with(const struct plan *p, struct slice name,
                                      bool (*accepts)(void *context, struct slice), void *context) {
    // A row is named by an identifier, or by a function over tokens such as `light-dark(ink, #fff)`.
    if (p->theme.count == 0 || slice_starts(name, TEXT("#")))
        return (struct slice_option){};
    const struct theme_row *row = theme_entry_of(p, name, theme_kind_colour, nullptr);
    if (!row)
        return (struct slice_option){};
    struct slice_option fixed = theme_fixed_colour(p, row);
    if (fixed.some)
        return fixed;
    struct slice css = plan_str(p, row->value);
    if (modes_follows(p, row))
        return (struct slice_option){};
    bool accepted = row->slices.len == 0 && plan_str(p, row->role).length == 0 && accepts(context, css);
    return accepted ? (struct slice_option){true, css} : (struct slice_option){};
}

// theme.rs:189-202
struct slice_option theme_fixed_colour(const struct plan *p, const struct theme_row *row) {
    if (modes_follows(p, row))
        return (struct slice_option){};
    struct slice value = plan_str(p, row->value);
    bool literal = theme_is_hex(value);
    if (!literal) {
        struct slice inner, light, dark;
        literal = slice_strip_prefix(value, TEXT("light-dark("), &inner)
                  && slice_strip_suffix(inner, TEXT(")"), &inner)
                  && slice_split_once(inner, TEXT(","), &light, &dark) && theme_is_hex(slice_trim(light))
                  && theme_is_hex(slice_trim(dark));
    }
    return row->kind == 0 && literal ? (struct slice_option){true, value} : (struct slice_option){};
}

// theme.rs:205-207
struct u16_option theme_family(const struct plan *p, struct slice name) {
    const struct theme_row *row = theme_entry_of(p, name, theme_kind_family, nullptr);
    if (!row)
        return (struct u16_option){};
    return theme_fixed_family(p, row);
}

// theme.rs:209-214
struct u16_option theme_fixed_family(const struct plan *p, const struct theme_row *row) {
    if (row->kind != 6 || row->slices.len != 0 || plan_str(p, row->role).length != 0)
        return (struct u16_option){};
    return theme_font_family_stack(p, plan_str(p, row->value));
}

// theme.rs:217-220
struct u8_slice_pair_option theme_fixed_scalar(const struct plan *p, struct slice name) {
    const struct theme_row *row = theme_entry_of(p, name, theme_kind_scalar, nullptr);
    if (!row)
        return (struct u8_slice_pair_option){};
    struct slice_option text = theme_fixed_style(p, row, true);
    if (!text.some)
        return (struct u8_slice_pair_option){};
    return (struct u8_slice_pair_option){true, {.first = row->kind, .second = text.value}};
}

// theme.rs:223-244
struct slice_option theme_fixed_style(const struct plan *p, const struct theme_row *row, bool allow_scale) {
    if (row->slices.len != 0 || plan_str(p, row->role).length != 0)
        return (struct slice_option){};
    struct slice value = slice_trim(plan_str(p, row->value));
    struct slice number = value, rest;
    switch (row->kind) {
    case 1:
        if (slice_strip_suffix(value, TEXT("px"), &rest) || slice_strip_suffix(value, TEXT("rem"), &rest)
            || slice_strip_suffix(value, TEXT("em"), &rest) || slice_strip_suffix(value, TEXT("%"), &rest))
            number = rest;
        break;
    case 2:
        break;
    // The style link parses the layers and light/dark inks at build time.
    // The product needs the same choice key as the inline declaration.
    case 3:
        if (value.length == 0)
            return (struct slice_option){};
        return (struct slice_option){true, value};
    default:
        return (struct slice_option){};
    }
    float parsed;
    bool literal = slice_f32(number, &parsed) && isfinite(parsed);
    bool base_length = row->kind == 1 && allow_scale && slice_list_has(BASE_LENGTHS, value);
    return literal || base_length ? (struct slice_option){true, value} : (struct slice_option){};
}

// theme.rs:246-248
struct u8_slice_pair_option theme_token(const struct plan *p, struct slice name, bool contextual) {
    const struct theme_row *row = theme_entry(p, name);
    if (!row)
        return (struct u8_slice_pair_option){};
    return theme_read_token(p, row, contextual);
}

// theme.rs:250-264
struct u8_slice_pair_option theme_read_token(const struct plan *p, const struct theme_row *row,
                                             bool contextual) {
    // A colour with a value for each mode reaches its reader by name.
    if (modes_follows(p, row))
        return (struct u8_slice_pair_option){};
    struct slice text;
    if (contextual) {
        text = plan_str(p, row->value);
    } else if (row->kind == 0) {
        struct slice_option colour = theme_fixed_colour(p, row);
        if (!colour.some)
            return (struct u8_slice_pair_option){};
        text = colour.value;
    } else {
        struct slice_option style = theme_fixed_style(p, row, true);
        if (!style.some)
            return (struct u8_slice_pair_option){};
        text = style.value;
    }
    return (struct u8_slice_pair_option){true, {.first = row->kind, .second = text}};
}

// theme.rs:273-278
// Font weight accepts text and line height has its own reader. A length row
// would read a bare number as pixels, so it must still receive the text.
bool theme_takes_number(uint16_t id) {
    return id == GENERATED_STYLE_ID_FLEX_GROW || id == GENERATED_STYLE_ID_OPACITY
           || id == GENERATED_STYLE_ID_PRESS_OPACITY || id == GENERATED_STYLE_ID_PRESS_OPACITY_TO
           || id == GENERATED_STYLE_ID_PRESS_SCALE;
}

// theme.rs:280-287
struct literal_literal theme_literal(struct u8_slice_pair arg0, bool number) {
    if (arg0.first == 2 && number) {
        double n;
        struct parse_float_error error;
        if (num_parse_f64(slice_trim(arg0.second), &n, &error))
            return (struct literal_literal){.kind = LITERAL_LITERAL_NUMBER, .number = n};
    }
    return (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = arg0.second};
}

// theme.rs:289-294
struct plan_value theme_value(struct u8_slice_pair token, bool number) {
    struct literal_literal literal = theme_literal(token, number);
    if (literal.kind == LITERAL_LITERAL_NUMBER)
        return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = literal.number};
    return plan_value_str(token.second);
}

// theme.rs:297-300
// Read only number entries when a binding has no generated guard.
struct f64_option theme_fixed_number(const struct plan *p, struct slice name) {
    const struct theme_row *row = theme_entry_of(p, name, theme_kind_number, nullptr);
    if (!row)
        return (struct f64_option){};
    struct slice_option text = theme_fixed_style(p, row, false);
    if (!text.some)
        return (struct f64_option){};
    double n;
    struct parse_float_error error;
    if (!num_parse_f64(text.value, &n, &error))
        return (struct f64_option){};
    return (struct f64_option){true, n};
}

// theme.rs:309-315
// Product admission excludes sliced tokens. Development mounts their default
// number, so the paint parser and the choice index need that same value.
struct u8_slice_pair_option theme_paint_token(const struct plan *p, uint16_t id, struct slice name) {
    if (id == GENERATED_STYLE_ID_COLOR_SCHEME)
        return (struct u8_slice_pair_option){};
    const struct theme_row *row = theme_entry(p, name);
    if (!row)
        return (struct u8_slice_pair_option){};
    return theme_read_token(p, row, row->kind == 2 && theme_takes_number(id));
}
