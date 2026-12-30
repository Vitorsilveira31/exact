// kernel/schema/src/text.rs
#include "schema.h"

static const enum generated_style_id SCHEMA_TEXT_TEXT_STYLE_ROWS_1[] = {
    GENERATED_STYLE_ID_FONT_SIZE,
    GENERATED_STYLE_ID_FONT_WEIGHT,
    GENERATED_STYLE_ID_FONT_STYLE,
    GENERATED_STYLE_ID_FONT_STRETCH,
    GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS,
    GENERATED_STYLE_ID_FONT_OPTICAL_SIZING,
    GENERATED_STYLE_ID_FONT_FAMILY,
    GENERATED_STYLE_ID_LINE_HEIGHT,
    GENERATED_STYLE_ID_LETTER_SPACING,
    GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC,
    GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES,
    GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS,
};
const struct generated_style_id_list SCHEMA_TEXT_TEXT_STYLE_ROWS = {(void *)SCHEMA_TEXT_TEXT_STYLE_ROWS_1, 12,
                                                                    0};

// text.rs:35-40
struct text_offer text_offer_definite(float width, float height) {
    return (struct text_offer){
        .width = {.kind = AXIS_OFFER_DEFINITE, .definite = width},
        .height = {.kind = AXIS_OFFER_DEFINITE, .definite = height},
    };
}

// The subtag rule of `Language::parse`: one to eight ASCII letters or digits.
static bool text_language_subtag(struct slice part) {
    if (part.length < 1 || part.length > 8)
        return false;
    for (uint32_t i = 0; i < part.length; i++)
        if (!is_ascii_alphanumeric((uint8_t)part.at[i]))
            return false;
    return true;
}

// text.rs:200-220
struct text_language text_language_parse(struct slice tag) {
    struct slice rest = tag;
    size_t kept = 0, end = 0;
    for (;;) {
        struct slice part = rest;
        bool more = slice_split_once(rest, TEXT("-"), &part, &rest);
        if (!text_language_subtag(part))
            return (struct text_language){};
        end += part.length;
        // A singleton only introduces the subtag after it.
        if (end <= TEXT_LANGUAGE_ROOM && part.length > 1)
            kept = end;
        end += 1;
        if (!more)
            break;
    }
    struct u8_x11 bytes = {};
    memcpy(bytes.at, tag.at, kept);
    return (struct text_language){bytes};
}

// text.rs:223-226
struct slice text_language_tag(struct text_language self) {
    uint32_t end = 0;
    while (end < TEXT_LANGUAGE_ROOM && self.value.at[end])
        end++;
    struct slice tag = {(const char *)self.value.at, end};
    return text_is_utf8(tag) ? slice_copy(tag) : (struct slice){};
}

// text.rs:229-231
struct u8_x11 text_language_bytes(struct text_language self) {
    return self.value;
}

// text.rs:234-236
struct text_language text_language_from_bytes(struct u8_x11 bytes) {
    return (struct text_language){bytes};
}

// text.rs:294-311
struct schema_text_text_style schema_text_text_style_initial(void) {
    return (struct schema_text_text_style){
        .font_size = 16.0f,
        .font_weight = 400,
        .font_style = FONT_STYLE_NORMAL,
        .font_stretch = 100.0f,
        .font_variations = FONT_VARIATIONS_DEFAULT,
        .font_optical_sizing = FONT_OPTICAL_SIZING_AUTO,
        .font_family = 0,
        .line_height = {},
        .letter_spacing = 0.0f,
        .font_variant_numeric = 0,
        .font_variant_ligatures = 0,
        .font_features = FONT_FEATURES_DEFAULT,
        .bold_text = false,
        .language = text_language_from_bytes((struct u8_x11){}),
    };
}

// text.rs:387-404
struct paragraph paragraph_initial(struct schema_text_text_style strut) {
    return (struct paragraph){
        .markup = MARKUP_NONE,
        .strut = strut,
        .direction = GENERATED_DIRECTION_LTR,
        .text_align = TEXT_ALIGN_LEFT,
        .line_clamp = 0,
        .text_overflow = TEXT_OVERFLOW_CLIP,
        .overflow_wrap = OVERFLOW_WRAP_NORMAL,
        .white_space = WHITE_SPACE_NORMAL,
        .writing_mode = WRITING_MODE_HORIZONTAL_TB,
        .text_wrap_style = TEXT_WRAP_STYLE_AUTO,
        .text_indent = 0.0f,
        .hyphens = HYPHENS_MANUAL,
        .text_box_trim = TEXT_BOX_TRIM_NONE,
        .text_box_edge = TEXT_BOX_EDGE_AUTO,
    };
}
