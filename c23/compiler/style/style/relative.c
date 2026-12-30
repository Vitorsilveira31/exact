// kernel/style/src/style/relative.rs
#include "../style.h"

static bool relative_same_role(struct slice written, struct slice name);
static bool relative_is_concentric_name(struct slice text);

// relative.rs:82-109
float relative_unit_basis(const struct relative_unit *self, float root, float reference, float device,
                          const struct env_env *env) {
    switch (self->kind) {
    case RELATIVE_UNIT_REM:
        return root;
    case RELATIVE_UNIT_VIEWPORT:
        return viewport_unit_basis(self->viewport, env) / 100.0f;
    case RELATIVE_UNIT_EM:
        return reference;
    case RELATIVE_UNIT_FONT_MATH: {
        // The calculation reads the row's root font size, which may differ from the kernel's.
        struct env_env adjusted;
        const struct env_env *scope = env;
        if (env->root_font_size != root) {
            adjusted = *env;
            adjusted.root_font_size = root;
            scope = &adjusted;
        }
        struct f32_option value =
            calc_comparison_value(&self->font_math, scope, (struct f32_option){true, reference});
        return fmaxf(value.some ? value.value : 0.0f, 0.0f);
    }
    case RELATIVE_UNIT_TEXT_STYLE:
        return metrics_text_style_size(self->text_style, root);
    case RELATIVE_UNIT_HAIRLINE:
        return device;
    case RELATIVE_UNIT_SYSTEM:
        return BETWEEN_BOXES;
    case RELATIVE_UNIT_CONCENTRIC:
    case RELATIVE_UNIT_LINE_GAP:
        return 1.0f;
    case RELATIVE_UNIT_RAMP:
        if (self->ramp < LENGTH_RAMPS.count)
            return metrics_ramp(LENGTH_RAMPS.at[self->ramp].second, root);
        return 0.0f;
    case RELATIVE_UNIT_TEXT_STYLE_AT_MOST:
        return metrics_text_style_size(self->text_style_at_most, root);
    }
    UNREACHABLE("relative unit kind");
}

// relative.rs:124-129
float relative_unit_px(const struct relative_unit *self, float n, float root, float reference, float device,
                       const struct env_env *env) {
    float basis = relative_unit_basis(self, root, reference, device, env);
    if (self->kind == RELATIVE_UNIT_TEXT_STYLE_AT_MOST)
        return fminf(basis, n);
    return n * basis;
}

// relative.rs:141-157
struct relative_unit_option relative_named_length(struct slice name) {
    struct slice text = slice_trim_of(name, TEXT("\t\n\f\r "));
    if (text.length < 7 || !slice_equal_ignore_case(slice_range(text, 0, 7), TEXT("-exact-")))
        return (struct relative_unit_option){};
    struct slice exact = slice_range(text, 7, text.length);
    EACH (named, NAMED_LENGTHS) {
        if (slice_equal_ignore_case(exact, *named))
            return (struct relative_unit_option){true, {.kind = RELATIVE_UNIT_HAIRLINE}};
    }
    for (uint32_t i = 0; i < LENGTH_RAMPS.count; i++) {
        if (slice_equal_ignore_case(exact, LENGTH_RAMPS.at[i].first))
            return (struct relative_unit_option){true, {.kind = RELATIVE_UNIT_RAMP, .ramp = (uint8_t)i}};
    }
    return (struct relative_unit_option){};
}

// relative.rs:160-163
bool relative_is_system(struct slice text) {
    return slice_equal(slice_trim_of(text, TEXT("\t\n\f\r ")), SPACING_NAME);
}

// relative.rs:169-182
struct u8_option relative_text_style(struct slice name) {
    struct slice text = slice_trim_of(name, TEXT("\t\n\f\r "));
    bool has_exact = text.length >= 7 && slice_equal_ignore_case(slice_range(text, 0, 7), TEXT("-exact-"));
    struct slice exact = has_exact ? slice_range(text, 7, text.length) : (struct slice){};
    for (uint32_t i = 0; i < TEXT_STYLES.count; i++) {
        const struct schema_generated_text_style *style = &TEXT_STYLES.at[i];
        if ((has_exact && relative_same_role(exact, style->name))
            || (style->alias.length && slice_equal_ignore_case(text, style->alias)))
            return (struct u8_option){true, (uint8_t)i};
    }
    return (struct u8_option){};
}

// relative.rs:186-194
// Whether `written` is the role `name`, or `name` with a hyphen before its last digit (`title-1`
// for `title1`).
static bool relative_same_role(struct slice written, struct slice name) {
    if (slice_equal_ignore_case(written, name))
        return true;
    struct slice stem, number;
    if (!slice_rsplit_once(written, TEXT("-"), &stem, &number))
        return false;
    return number.length == 1 && name.length == stem.length + 1 && slice_ends(name, number)
           && slice_equal_ignore_case(slice_range(name, 0, stem.length), stem);
}

// relative.rs:221-223
bool relative_is_empty(const struct relative *self) {
    return self->value.count == 0;
}

// relative.rs:226-231
struct relative_unit_f32_pair_option relative_get(const struct relative *self, enum generated_style_id id) {
    EACH (row, self->value) {
        if (row->first == id)
            return (struct relative_unit_f32_pair_option){true,
                                                          {relative_unit_clone(&row->second), row->third}};
    }
    return (struct relative_unit_f32_pair_option){};
}

// relative.rs:240-252
void relative_put(struct relative *self, enum generated_style_id id,
                  struct relative_unit_f32_pair_option value) {
    uint32_t i = 0;
    while (i < self->value.count && self->value.at[i].first < id)
        i++;
    bool found = i < self->value.count;
    bool here = found && self->value.at[i].first == id;
    if (value.some) {
        struct generated_style_id_relative_unit_f32_triple row = {id, value.value.first, value.value.second};
        if (!found)
            PUSH(&self->value, row);
        else if (here)
            self->value.at[i] = row;
        else
            INSERT(&self->value, i, row);
    } else if (here) {
        REMOVE(&self->value, i, 1);
    }
}

// relative.rs:257-267
void relative_copy(struct relative *self, const struct relative *from, struct style_mask mask) {
    if (self->value.count == 0 && from->value.count == 0)
        return;
    RETAIN(row, &self->value, !style_mask_has(mask, row->first));
    EACH (row, from->value) {
        if (style_mask_has(mask, row->first))
            relative_put(self, row->first,
                         (struct relative_unit_f32_pair_option){
                             true, {relative_unit_clone(&row->second), row->third}});
    }
}

// relative.rs:301-320
bool relative_admits_relative(enum generated_style_id id) {
    enum style_codec codec = generated_style_id_codec(id);
    if (codec == STYLE_CODEC_DIMENSION || codec == STYLE_CODEC_LINE_HEIGHT)
        return true;
    switch (id) {
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_TEXT_INDENT:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_OUTLINE_WIDTH:
    case GENERATED_STYLE_ID_OUTLINE_OFFSET:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_SHAPE_MARGIN:
    case GENERATED_STYLE_ID_BORDER_SPACING:
        return true;
    default:
        return false;
    }
}

// relative.rs:324-330
bool relative_pixels_only(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_STROKE_WIDTH:
    case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
    case GENERATED_STYLE_ID_TRANSLATE_Z:
    case GENERATED_STYLE_ID_PERSPECTIVE:
    case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
        return true;
    default:
        return false;
    }
}

// relative.rs:333-370
struct relative_unit_f32_pair_option relative_parse(struct slice text) {
    struct u8_option style = relative_text_style(text);
    if (style.some)
        return (struct relative_unit_f32_pair_option){
            true, {{.kind = RELATIVE_UNIT_TEXT_STYLE, .text_style = style.value}, 1.0f}};
    struct relative_unit_f32_pair_option capped = relative_text_style_at_most(text);
    if (capped.some)
        return capped;
    struct relative_unit_option named = relative_named_length(text);
    if (named.some)
        return (struct relative_unit_f32_pair_option){true, {named.value, 1.0f}};
    if (relative_is_system(text))
        return (struct relative_unit_f32_pair_option){true, {{.kind = RELATIVE_UNIT_SYSTEM}, 1.0f}};
    struct f32_option least = relative_concentric(text);
    if (least.some)
        return (struct relative_unit_f32_pair_option){true,
                                                      {{.kind = RELATIVE_UNIT_CONCENTRIC}, least.value}};
    struct f32_option gap = relative_line_gap(text);
    if (gap.some)
        return (struct relative_unit_f32_pair_option){true, {{.kind = RELATIVE_UNIT_LINE_GAP}, gap.value}};
    struct slice t = slice_trim_of(text, TEXT("\t\n\f\r "));
    struct dimension_option parsed = viewport_parse(t);
    if (parsed.some && parsed.value.kind == DIMENSION_VIEWPORT)
        return (struct relative_unit_f32_pair_option){
            true,
            {{.kind = RELATIVE_UNIT_VIEWPORT, .viewport = parsed.value.viewport.unit},
             parsed.value.viewport.value}};
    struct relative_unit unit;
    struct slice number;
    if (t.length >= 3 && slice_equal_ignore_case(slice_range(t, t.length - 3, t.length), TEXT("rem"))) {
        unit = (struct relative_unit){.kind = RELATIVE_UNIT_REM};
        number = slice_range(t, 0, t.length - 3);
    } else if (t.length >= 2 && slice_equal_ignore_case(slice_range(t, t.length - 2, t.length), TEXT("em"))) {
        unit = (struct relative_unit){.kind = RELATIVE_UNIT_EM};
        number = slice_range(t, 0, t.length - 2);
    } else {
        return (struct relative_unit_f32_pair_option){};
    }
    // A number with no sign or digit before the unit (`rem`, `-em`) is none.
    struct f32_option px = style_parse_pixel_length(format("{}px", number));
    if (!px.some || number.length == 0 || !isfinite(px.value))
        return (struct relative_unit_f32_pair_option){};
    return (struct relative_unit_f32_pair_option){true, {unit, px.value}};
}

// relative.rs:373-386
struct relative_unit_f32_pair_option relative_text_style_at_most(struct slice text) {
    struct slice t = slice_trim_of(text, TEXT("\t\n\f\r "));
    if (!(t.length >= 4 && slice_equal_ignore_case(slice_range(t, 0, 4), TEXT("min(")))
        || !slice_ends(t, TEXT(")")))
        return (struct relative_unit_f32_pair_option){};
    struct slice a, b;
    if (!slice_split_once(slice_range(t, 4, t.length - 1), TEXT(","), &a, &b))
        return (struct relative_unit_f32_pair_option){};
    a = slice_trim(a);
    b = slice_trim(b);
    struct u8_option sa = relative_text_style(a);
    struct u8_option sb = relative_text_style(b);
    if (sa.some == sb.some)
        return (struct relative_unit_f32_pair_option){};
    uint8_t style = sa.some ? sa.value : sb.value;
    struct slice cap = sa.some ? b : a;
    struct f32_option px = style_parse_pixel_length(cap);
    if (!px.some || !isfinite(px.value) || !(px.value > 0.0f))
        return (struct relative_unit_f32_pair_option){};
    return (struct relative_unit_f32_pair_option){
        true, {{.kind = RELATIVE_UNIT_TEXT_STYLE_AT_MOST, .text_style_at_most = style}, px.value}};
}

// relative.rs:397-411
// The least radius of `-exact-concentric`: zero, or the length of `max(<px length>, -exact-concentric)`,
// in either order.
struct f32_option relative_concentric(struct slice text) {
    struct slice t = slice_trim_of(text, TEXT("\t\n\f\r "));
    if (relative_is_concentric_name(t))
        return (struct f32_option){true, 0.0f};
    if (!(t.length >= 4 && slice_equal_ignore_case(slice_range(t, 0, 4), TEXT("max(")))
        || !slice_ends(t, TEXT(")")))
        return (struct f32_option){};
    struct slice a, b;
    if (!slice_split_once(slice_range(t, 4, t.length - 1), TEXT(","), &a, &b))
        return (struct f32_option){};
    bool a_name = relative_is_concentric_name(a);
    bool b_name = relative_is_concentric_name(b);
    struct slice least;
    if (!a_name && b_name)
        least = a;
    else if (a_name && !b_name)
        least = b;
    else
        return (struct f32_option){};
    struct f32_option px = style_parse_pixel_length(slice_trim(least));
    if (!px.some || !isfinite(px.value) || !(px.value >= 0.0f))
        return (struct f32_option){};
    return px;
}

static bool relative_is_concentric_name(struct slice text) {
    return slice_equal_ignore_case(slice_trim(text), TEXT("-exact-concentric"));
}
