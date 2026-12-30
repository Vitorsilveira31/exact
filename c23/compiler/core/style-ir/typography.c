// engine/core/src/style_ir/typography.rs
#include "../core.h"

enum : uint16_t { FIRST_TYPOGRAPHY = 32826 };
#if EXACT_TYPOGRAPHY
static const struct style_prop_id ANCESTOR_DECORATION = {.value = 32764};
#endif

static bool computed_style_may_have_typography(const struct computed_style *self);

// typography.rs:5-10
struct body_font body_font_default(void) {
    return body_font_plain((struct ranged){16 * 64, 0});
}

// typography.rs:13-19
struct body_font body_font_plain(struct ranged size) {
#if EXACT_MATERIAL_TYPE
    return (struct body_font){size, {}};
#else
    return (struct body_font){size};
#endif
}

// typography.rs:21-24
bool body_font_at(float points, struct body_font_option *out, struct core_fault *error) {
    struct ranged size = {};
    if (!range_font_size(points, &size, error))
        return false;
    if (points > 0)
        *out = (struct body_font_option){true, body_font_plain(size)};
    else
        *out = (struct body_font_option){};
    return true;
}

// typography.rs:26-28
struct body_font_option body_font_from_points(float points) {
    struct body_font_option out = {};
    struct core_fault error = {};
    if (!body_font_at(points, &out, &error))
        return (struct body_font_option){};
    return out;
}

// typography.rs:29-31
float body_font_points(struct body_font self) {
    return range_points(self.size.units, self.size.precise);
}

// typography.rs:36-87
struct slice typography_apply_text_transform(struct slice text, uint8_t transform) {
    switch (transform) {
    case 1:
        return slice_upper(text);
    case 2:
        return slice_lower(text);
    case 3:
        break;
    default:
        return text;
    }
    struct builder out = {};
    bool at_word = true;
    uint32_t prev = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t ch = next_code_point(text, &i);
        // A word goes on through `_` and its kin (UAX #29 WB13a, WB13b), and
        // across an apostrophe or middle dot between two letters (WB6, WB7).
        // Browsers also end a word at Han, kana and Hangul.
        bool cjk = (prev >= 0x3040 && prev <= 0x9fff) || (prev >= 0xac00 && prev <= 0xd7a3);
        bool extend = ch == '_' || ch == 0x202f || ch == 0x203f || ch == 0x2040 || ch == 0x2054
                      || ch == 0xfe33 || ch == 0xfe34 || (ch >= 0xfe4d && ch <= 0xfe4f) || ch == 0xff3f;
        bool mid = ch == '\'' || ch == 0x2018 || ch == 0x2019 || ch == 0x2024 || ch == 0xfe52 || ch == 0xff07
                   || ch == 0xb7 || ch == 0x387 || ch == 0x55f || ch == 0x5f4 || ch == 0x2027 || ch == 0xfe13
                   || ch == 0x55a || ch == 0x5f3;
        bool next_alphabetic = false;
        if (mid && is_alphabetic(prev) && !cjk && i < text.length) {
            uint32_t peek = i;
            next_alphabetic = is_alphabetic(next_code_point(text, &peek));
        }
        bool joins = extend || (mid && is_alphabetic(prev) && !cjk && next_alphabetic);
        prev = ch;
        if (joins)
            put_code_point(&out, ch);
        else if (is_alphanumeric(ch)) {
            if (at_word) {
                put(&out, slice_upper(character_text(ch)));
                at_word = false;
            } else
                put_code_point(&out, ch);
        } else {
            put_code_point(&out, ch);
            at_word = true;
        }
    }
    return built(&out);
}

// typography.rs:113-115
uint8_t typography_rows_text_box_trim(struct typography_rows self) {
    return self.text_box & 3;
}

// typography.rs:117-119
uint8_t typography_rows_text_box_edge(struct typography_rows self) {
    return (self.text_box >> 2) & 7;
}

// typography.rs:121-123
uint8_t typography_rows_writing_mode(struct typography_rows self) {
    return self.text_box >> 5;
}

// typography.rs:129-133
struct typography_rows computed_style_typography(const struct computed_style *self) {
    struct typography_rows_option measured = computed_style_measurement_typography(self);
    struct typography_rows rows = measured.some ? measured.value : (struct typography_rows){};
    rows.decoration = computed_style_decoration(self);
    return rows;
}

// typography.rs:136-144
uint8_t computed_style_white_space(const struct computed_style *self) {
    switch (computed_style_typography(self).whitespace) {
    case 2:
        return 1;
    case 4:
        return 2;
    case 1:
        return 3;
    case 3:
        return 4;
    default:
        return 0;
    }
}

// typography.rs:146-148
uint8_t computed_style_text_overflow(const struct computed_style *self) {
    return computed_style_typography(self).overflow;
}

// typography.rs:150-152
uint8_t computed_style_text_decoration_line(const struct computed_style *self) {
    return computed_style_typography(self).decoration;
}

// typography.rs:154-159
uint8_t computed_style_text_transform(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_TEXT_TRANSFORM);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (uint8_t)value.value.keyword;
    return 0;
}

// typography.rs:165-169
static bool computed_style_may_have_typography(const struct computed_style *self) {
    struct u16_value_style_value_option_pair_list tokens = style_ir_tokens_deref(&self->tokens);
    const struct u16_value_style_value_option_pair *last = LAST(tokens);
    return last && last->first >= FIRST_TYPOGRAPHY;
}

// typography.rs:171-197
struct typography_rows_option computed_style_measurement_typography(const struct computed_style *self) {
    if (!computed_style_may_have_typography(self))
        return (struct typography_rows_option){};
    struct u16_value_style_value_option_pair_list tokens = style_ir_tokens_deref(&self->tokens);
    uint32_t start = 0;
    while (start < tokens.count && tokens.at[start].first < FIRST_TYPOGRAPHY)
        start++;
    struct typography_rows rows = {};
    for (uint32_t i = start; i < tokens.count; i++) {
        uint16_t id = tokens.at[i].first & 0x7fff;
        if (!tokens.at[i].second.some)
            continue;
        const struct value_style_value *value = &tokens.at[i].second.value;
        if (id == STYLE_PROP_ID_LETTER_SPACING.value && value->kind == VALUE_STYLE_VALUE_FACTOR)
            rows.spacing = value->factor;
        else if (id == STYLE_PROP_ID_LINE_CLAMP.value && value->kind == VALUE_STYLE_VALUE_INTEGER)
            rows.clamp = value->integer;
        else if (id == STYLE_PROP_ID_WHITE_SPACE.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.whitespace = (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_TEXT_OVERFLOW.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.overflow = (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_OVERFLOW_WRAP.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.overflow_wrap = (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_HYPHENS.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.hyphens = (uint8_t)(value->keyword + 1);
        else if (id == STYLE_PROP_ID_TEXT_WRAP_STYLE.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.text_wrap_style = (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_WRITING_MODE.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.text_box |= (uint8_t)((uint8_t)value->keyword << 5);
        else if (id == STYLE_PROP_ID_TEXT_BOX_TRIM.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.text_box |= (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_TEXT_BOX_EDGE.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.text_box |= (uint8_t)((uint8_t)value->keyword << 2);
        else if (id == STYLE_PROP_ID_TEXT_TRANSFORM.value && value->kind == VALUE_STYLE_VALUE_KEYWORD)
            rows.text_transform = (uint8_t)value->keyword;
        else if (id == STYLE_PROP_ID_LANGUAGE.value && value->kind == VALUE_STYLE_VALUE_LANGUAGE)
            rows.language = value->language;
    }
    if (typography_rows_equal(rows, (struct typography_rows){}))
        return (struct typography_rows_option){};
    return (struct typography_rows_option){true, rows};
}

// typography.rs:201-208
struct f32_option computed_style_text_fit(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_TEXT_FIT);
    if (!value.some || value.value.kind != VALUE_STYLE_VALUE_FACTOR)
        return (struct f32_option){};
    float limit = bits_float(value.value.factor);
    if (limit < 100)
        return (struct f32_option){true, limit};
    return (struct f32_option){};
}

// typography.rs:211-216
bool computed_style_measures_text_as(const struct computed_style *self, const struct computed_style *other) {
    struct f32_option fit = computed_style_text_fit(self);
    // Two line heights that agree at the authored size can differ at a smaller one.
    return typography_rows_option_equal(computed_style_measurement_typography(self),
                                        computed_style_measurement_typography(other))
           && f32_option_equal(fit, computed_style_text_fit(other))
           && (!fit.some || font_start_equal(self->text.start, other->text.start));
}

// typography.rs:218-223
uint8_t computed_style_decoration(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_TEXT_DECORATION);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (uint8_t)value.value.keyword;
    return 0;
}

#if EXACT_TYPOGRAPHY
// typography.rs:226-232
uint8_t computed_style_effective_decoration(const struct computed_style *self) {
    struct value_style_value_option ancestor = computed_style_extension(self, ANCESTOR_DECORATION);
    uint8_t lines = 0;
    if (ancestor.some && ancestor.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        lines = (uint8_t)ancestor.value.keyword;
    return computed_style_decoration(self) | lines;
}
#endif

// typography.rs:234-255
bool computed_style_typography_changes(const struct computed_style *self,
                                       const struct computed_style *other) {
    if (!computed_style_may_have_typography(self) && !computed_style_may_have_typography(other))
        return false;
#if EXACT_TYPOGRAPHY
    if (computed_style_effective_decoration(self) != computed_style_effective_decoration(other))
        return true;
#endif
    struct style_prop_id props[] = {
        STYLE_PROP_ID_LETTER_SPACING, STYLE_PROP_ID_WHITE_SPACE,     STYLE_PROP_ID_OVERFLOW_WRAP,
        STYLE_PROP_ID_HYPHENS,        STYLE_PROP_ID_TEXT_WRAP_STYLE, STYLE_PROP_ID_WRITING_MODE,
        STYLE_PROP_ID_TEXT_TRANSFORM, STYLE_PROP_ID_TEXT_BOX_EDGE,   STYLE_PROP_ID_LANGUAGE,
    };
    for (size_t i = 0; i < sizeof props / sizeof props[0]; i++) {
        if (!value_style_value_option_equal(computed_style_extension(self, props[i]),
                                            computed_style_extension(other, props[i])))
            return true;
    }
    return false;
}

// Whether a text inherits the property from its parent (`finish_typography`).
static bool inherited_prop(struct style_prop_id prop) {
    struct style_prop_id props[] = {
        STYLE_PROP_ID_LETTER_SPACING, STYLE_PROP_ID_WHITE_SPACE,     STYLE_PROP_ID_OVERFLOW_WRAP,
        STYLE_PROP_ID_HYPHENS,        STYLE_PROP_ID_TEXT_WRAP_STYLE, STYLE_PROP_ID_WRITING_MODE,
        STYLE_PROP_ID_TEXT_TRANSFORM, STYLE_PROP_ID_TEXT_BOX_EDGE,   STYLE_PROP_ID_LANGUAGE,
    };
    for (size_t i = 0; i < sizeof props / sizeof props[0]; i++) {
        if (prop.value == props[i].value)
            return true;
    }
    return false;
}

// typography.rs:257-320
bool computed_style_finish_typography(struct computed_style *self, const struct computed_style *parent,
                                      enum layout_kind kind, struct core_fault *error) {
    // typography.rs:264-274 asserts at compile time that the typography ids follow LETTER_SPACING.
    // The C ids are extern const values, so that assertion has no C form here.
    if (!parent || !computed_style_may_have_typography(parent))
        return true;
    struct u16_value_style_value_option_pair_list tokens = style_ir_tokens_deref(&parent->tokens);
    uint32_t start = 0;
    while (start < tokens.count && tokens.at[start].first < FIRST_TYPOGRAPHY)
        start++;
#if EXACT_TYPOGRAPHY
    uint8_t parent_dec = 0;
#endif
    for (uint32_t i = start; i < tokens.count; i++) {
        struct style_prop_id prop = {tokens.at[i].first & 0x7fff};
        struct value_style_value_option value = tokens.at[i].second;
        // Browsers start each text control with `letter-spacing: normal`.
        if (prop.value == STYLE_PROP_ID_LETTER_SPACING.value
            && (kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA))
            continue;
#if EXACT_TYPOGRAPHY
        if (value.some && inherited_prop(prop)) {
            if (!computed_style_extension(self, prop).some
                && !computed_style_set_extension(self, prop, value.value, error))
                return false;
        } else if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD
                   && (prop.value == STYLE_PROP_ID_TEXT_DECORATION.value
                       || prop.value == ANCESTOR_DECORATION.value))
            parent_dec |= (uint8_t)value.value.keyword;
#else
        if (value.some && inherited_prop(prop)) {
            if (!computed_style_extension(self, prop).some
                && !computed_style_set_extension(self, prop, value.value, error))
                return false;
        }
#endif
    }
#if EXACT_TYPOGRAPHY
    if (parent_dec != 0) {
        uint8_t ancestor = parent_dec & ~computed_style_decoration(self);
        if (ancestor != 0) {
            struct value_style_value lines = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = ancestor};
            if (!computed_style_set_extension(self, ANCESTOR_DECORATION, lines, error))
                return false;
        }
    }
#endif
    return true;
}
