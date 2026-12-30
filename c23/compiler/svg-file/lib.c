// host/svg-file/src/lib.rs
#include "svg-file.h"

static bool svg_file_parse_with_styles(struct slice text,
                                       void (*observe)(void *context, uint32_t, enum generated_style_id,
                                                       const struct style_value *),
                                       void *context, struct document *out, struct svg_file_error *error);

// lib.rs:24-29
struct svg_file_error svg_file_error_at(size_t line, struct slice message) {
    return (struct svg_file_error){line, message};
}

// lib.rs:33-35
void svg_file_error_put(struct builder *b, const struct svg_file_error *self) {
    put_format(b, "line {}: {}", self->line, self->message);
}

// lib.rs:58-63: the value of the first attribute with the name.
static bool attribute_get(struct slice_slice_pair_list attrs, struct slice name, struct slice *value) {
    EACH (attr, attrs)
        if (slice_equal(attr->first, name)) {
            *value = attr->second;
            return true;
        }
    return false;
}

// lib.rs:64-73: four numbers split at whitespace and commas, with an area.
static struct f32_x4_option view_box_read(struct slice text) {
    struct f32_list n = {};
    struct slice_list pieces = slice_split_whitespace(slice_replace(text, TEXT(","), TEXT(" ")));
    EACH (piece, pieces) {
        double number = 0;
        struct parse_float_error error;
        if (num_parse_f64(*piece, &number, &error))
            PUSH(&n, (float)number);
    }
    if (n.count != 4 || !(n.at[2] > 0.0f) || !(n.at[3] > 0.0f))
        return (struct f32_x4_option){};
    for (uint32_t i = 0; i < 4; i++)
        if (!isfinite(n.at[i]))
            return (struct f32_x4_option){};
    return (struct f32_x4_option){true, {{n.at[0], n.at[1], n.at[2], n.at[3]}}};
}

// lib.rs:57-79
struct natural natural_read(struct slice_slice_pair_list attrs) {
    struct natural out = {};
    struct slice value;
    if (attribute_get(attrs, TEXT("viewBox"), &value))
        out.view_box = view_box_read(value);
    if (attribute_get(attrs, TEXT("width"), &value))
        out.width = svg_file_absolute_length(value);
    if (attribute_get(attrs, TEXT("height"), &value))
        out.height = svg_file_absolute_length(value);
    return out;
}

// lib.rs:105-107
struct f32_option svg_file_absolute_length(struct slice text) {
    struct f32_option px = svg_file_length_pixels(text, true);
    if (px.some && px.value > 0.0f)
        return px;
    return (struct f32_option){};
}

// lib.rs:109-133
struct f32_option svg_file_length_pixels(struct slice text, bool initial_font) {
    text = slice_trim(text);
    // The longest prefix that is a number: `2em` is 2 and `em`, not `2e` and `m`.
    double parsed = 0;
    uint32_t split = 0;
    for (uint32_t end = text.length; end > 0; end--) {
        struct parse_float_error error;
        if (slice_is_boundary(text, end) && num_parse_f64(slice_to(text, end), &parsed, &error)) {
            split = end;
            break;
        }
    }
    if (!split)
        return (struct f32_option){};
    float n = (float)parsed;
    if (!isfinite(n) || n < 0.0f)
        return (struct f32_option){};
    struct slice unit = slice_ascii_lower(slice_trim(slice_from(text, split)));
    float per;
    if (slice_in(unit, "", "px"))
        per = 1.0f;
    else if (slice_is(unit, "pt"))
        per = 4.0f / 3.0f;
    else if (slice_is(unit, "pc"))
        per = 16.0f;
    else if (slice_is(unit, "mm"))
        per = 96.0f / 25.4f;
    else if (slice_is(unit, "cm"))
        per = 96.0f / 2.54f;
    else if (slice_is(unit, "in"))
        per = 96.0f;
    else if (slice_is(unit, "q"))
        per = 96.0f / 101.6f;
    else if (initial_font && slice_in(unit, "em", "rem"))
        per = 16.0f;
    else
        return (struct f32_option){};
    float pixels = n * per;
    if (!isfinite(pixels))
        return (struct f32_option){};
    return (struct f32_option){true, pixels};
}

// lib.rs:234: the observer of `parse`, which takes no style.
static void observe_nothing(void *context, uint32_t id, enum generated_style_id style,
                            const struct style_value *value) {
    (void)context;
    (void)id;
    (void)style;
    (void)value;
}

// lib.rs:233-235
bool svg_file_parse(struct slice text, struct document *out, struct svg_file_error *error) {
    return svg_file_parse_with_styles(text, observe_nothing, nullptr, out, error);
}

// lib.rs:238-243
// Observe cascaded style literals for hosts compiling static vector records.
static bool svg_file_parse_with_styles(struct slice text,
                                       void (*observe)(void *context, uint32_t, enum generated_style_id,
                                                       const struct style_value *),
                                       void *context, struct document *out, struct svg_file_error *error) {
    struct xml_tokens tokens = {};
    if (!xml_tokenize(text, &tokens, error))
        return false;
    return lower(tokens.events, observe, context, out, error);
}
