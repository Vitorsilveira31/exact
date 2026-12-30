// kernel/style/src/style/wide.rs
#include "../style.h"

// What this host can show, when not every colour (LLP 1100 D1): others are refused as invalid.
static thread_local bool (*AVAILABLE)(const struct wide *);

static bool parsed_half_is_modern(const struct parsed_half *self);
static bool parsed_half_is_unrounded(const struct parsed_half *self);

// wide.rs:23-28
struct wide wide_value_half(const struct wide_value *self, bool dark) {
    if (dark && self->dark.some)
        return self->dark.value;
    return self->light;
}

// `(v * 255.0).round() as u8`: the rounded byte, saturated, NaN as zero.
static uint8_t wide_unit_byte(double v) {
    double rounded = round(v * 255.0);
    if (!(rounded > 0))
        return 0;
    return rounded >= 255 ? 255 : (uint8_t)rounded;
}

static struct style_color wide_clip(struct wide w) {
    struct rgba8 c = wide_srgb8(&w);
    return style_color_rgba(c.r, c.g, c.b, wide_unit_byte(c.a));
}

// wide.rs:31-40
struct color_value wide_value_fallback(const struct wide_value *self) {
    if (self->dark.some)
        return (struct color_value){.kind = COLOR_VALUE_LIGHT_DARK,
                                    .light_dark = {wide_clip(self->light), wide_clip(self->dark.value)}};
    return (struct color_value){.kind = COLOR_VALUE_FIXED, .fixed = wide_clip(self->light)};
}

// wide.rs:54-56
bool wide_limited(void) {
    return AVAILABLE;
}

// wide.rs:63-69
struct wide_value *wide(uint16_t id) {
    struct reclaim_table *table;
    if (!reclaim_table(&table))
        return nullptr;
    struct wide_value *found = reclaim_table_get(table, id);
    if (!found)
        reclaim_stale(id);
    return found;
}

// wide.rs:110-116
struct wide wide_bytes(struct rgba8 c) {
    return wide_new(SPACE_SRGB, (struct f64_x3){{c.r / 255.0, c.g / 255.0, c.b / 255.0}}, c.a);
}

// wide.rs:119-129
void wide_write_hex(struct builder *out, struct rgba8 c) {
    put_format(out, "#{:02x}{:02x}{:02x}{:02x}", c.r, c.g, c.b, wide_unit_byte(c.a));
}

// wide.rs:141-159
struct parsed_half_option parsed_half_parse(struct slice text, bool as_written) {
    struct color_parsed_option parsed = color_parse(text);
    if (!parsed.some)
        return (struct parsed_half_option){};
    struct color_parsed p = parsed.value;
    switch (p.kind) {
    case COLOR_PARSED_WIDE:
        return (struct parsed_half_option){true, {.kind = PARSED_HALF_WIDE, .wide = p.wide}};
    case COLOR_PARSED_LEGACY: {
        bool missing = false;
        for (int i = 0; i < 4; i++)
            missing |= p.legacy.wide.missing.at[i];
        if (!as_written && missing)
            return (struct parsed_half_option){true, {.kind = PARSED_HALF_WIDE, .wide = p.legacy.wide}};
        struct wide bytes = wide_bytes(p.legacy.srgb);
        bool unrounded = !wide_equal(&p.legacy.wide, &bytes);
        struct parsed_half half = {.kind = PARSED_HALF_LEGACY,
                                   .legacy = {p.legacy.srgb, p.legacy.wide, unrounded}};
        return (struct parsed_half_option){true, half};
    }
    case COLOR_PARSED_CURRENT:
        return (struct parsed_half_option){};
    }
    UNREACHABLE("color parsed");
}

// wide.rs:161-163
static bool parsed_half_is_modern(const struct parsed_half *self) {
    return self->kind == PARSED_HALF_WIDE && self->wide.space != SPACE_HSL && self->wide.space != SPACE_HWB;
}

// wide.rs:165-173
static bool parsed_half_is_unrounded(const struct parsed_half *self) {
    return self->kind == PARSED_HALF_LEGACY && self->legacy.unrounded;
}

// wide.rs:175-179
struct wide parsed_half_wide(const struct parsed_half *self) {
    return self->kind == PARSED_HALF_WIDE ? self->wide : self->legacy.wide;
}

// wide.rs:181-197
void parsed_half_write_css(const struct parsed_half *self, struct slice raw, struct builder *out) {
    if (self->kind == PARSED_HALF_WIDE)
        put(out, wide_css(&self->wide));
    else if (!self->legacy.unrounded)
        wide_write_hex(out, self->legacy.rgba);
    else
        put(out, slice_ascii_lower(raw));
}

// wide.rs:205-207
struct color_value_option wide_parse_written(struct slice text) {
    return wide_intern(text, true);
}

// wide.rs:210-212
struct color_value_option wide_parse_wide(struct slice text) {
    return wide_intern(text, false);
}

static struct wide_value wide_made(void *context, struct slice text) {
    struct wide_value value = *(const struct wide_value *)context;
    value.text = text;
    return value;
}

// wide.rs:215-268
struct color_value_option wide_intern(struct slice text, bool legacy) {
    text = slice_trim(text);
    struct slice canonical;
    struct wide light;
    struct wide_option dark = {};
    struct bool_x2 modern;
    struct slice_option inner = color_light_dark_args(text);
    if (inner.some) {
        struct size_option comma = color_top_level_comma(inner.value);
        if (!comma.some)
            return (struct color_value_option){};
        struct slice a = slice_trim(slice_to(inner.value, comma.value));
        struct slice b = slice_trim(slice_from(inner.value, comma.value + 1));
        struct parsed_half_option pa = parsed_half_parse(a, legacy);
        if (!pa.some)
            return (struct color_value_option){};
        struct parsed_half_option pb = parsed_half_parse(b, legacy);
        if (!pb.some)
            return (struct color_value_option){};
        bool wanted = legacy ? parsed_half_is_unrounded(&pa.value) || parsed_half_is_unrounded(&pb.value)
                             : pa.value.kind == PARSED_HALF_WIDE || pb.value.kind == PARSED_HALF_WIDE;
        if (!wanted)
            return (struct color_value_option){};
        struct builder css = {};
        put(&css, TEXT("light-dark("));
        parsed_half_write_css(&pa.value, a, &css);
        put(&css, TEXT(", "));
        parsed_half_write_css(&pb.value, b, &css);
        put_byte(&css, ')');
        canonical = built(&css);
        light = parsed_half_wide(&pa.value);
        dark = (struct wide_option){true, parsed_half_wide(&pb.value)};
        modern = (struct bool_x2){{parsed_half_is_modern(&pa.value), parsed_half_is_modern(&pb.value)}};
    } else {
        struct parsed_half_option parsed = parsed_half_parse(text, legacy);
        if (!parsed.some)
            return (struct color_value_option){};
        light = parsed_half_wide(&parsed.value);
        if (parsed.value.kind == PARSED_HALF_WIDE && !legacy) {
            canonical = wide_css(&light);
            bool is_modern = parsed_half_is_modern(&parsed.value);
            modern = (struct bool_x2){{is_modern, is_modern}};
        } else if (legacy && parsed_half_is_unrounded(&parsed.value)) {
            canonical = slice_ascii_lower(text);
            modern = (struct bool_x2){};
        } else {
            return (struct color_value_option){};
        }
    }
    if (AVAILABLE && (!AVAILABLE(&light) || (dark.some && !AVAILABLE(&dark.value))))
        return (struct color_value_option){};
    struct reclaim_table *table;
    if (!reclaim_table(&table))
        return (struct color_value_option){};
    struct wide_value made = {.light = light, .dark = dark, .modern = modern};
    struct u16_option interned = reclaim_table_intern_by(table, canonical, wide_made, &made);
    return interned.some ? (struct color_value_option){true, {.kind = COLOR_VALUE_WIDE, .wide = interned.value}}
                         : (struct color_value_option){};
}
