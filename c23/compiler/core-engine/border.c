// engine/core-engine/src/border.rs
#include "core-engine.h"

uint32_t border_inset_color(struct u32_option color, bool shadowed);

// The four bytes of a colour, most significant first, as `to_be_bytes` gives them.
static struct u8_x4 border_be_bytes(uint32_t value) {
    return (struct u8_x4){
        {(uint8_t)(value >> 24), (uint8_t)(value >> 16), (uint8_t)(value >> 8), (uint8_t)value}};
}

static uint32_t border_from_be_bytes(struct u8_x4 bytes) {
    return (uint32_t)bytes.at[0] << 24 | (uint32_t)bytes.at[1] << 16 | (uint32_t)bytes.at[2] << 8
           | bytes.at[3];
}

// The bytes of a pattern word, least significant first, as `from_le_bytes` reads them.
static uint32_t border_from_le_bytes(struct u8_x4 bytes) {
    return (uint32_t)bytes.at[0] | (uint32_t)bytes.at[1] << 8 | (uint32_t)bytes.at[2] << 16
           | (uint32_t)bytes.at[3] << 24;
}

// border.rs:17-30
float border_linear(float v) {
    if (v <= 0.04045f)
        return v / 12.92f;
    float base = (v + 0.055f) / 1.055f;
    return powf(base, 2.4f);
}

// border.rs:37-47
uint32_t border_contrast_ink(uint32_t accent, bool dark) {
    struct u8_x4 bytes = border_be_bytes(accent);
    float a = (float)bytes.at[3] / 255.0f;
    float behind = dark ? 0.0f : 1.0f - a;
    float channel[3];
    for (uint32_t i = 0; i < 3; i++)
        channel[i] = border_linear((float)bytes.at[i] / 255.0f * a + behind);
    float y = 0.2126f * channel[0] + 0.7152f * channel[1] + 0.0722f * channel[2];
    if ((y + 0.05f) / 0.05f >= 1.05f / (y + 0.05f))
        return 0x000000ffu;
    return 0xffffffffu;
}

// One channel of a shade: the scaled value, clamped to a byte as Rust's `as u8` after `clamp` gives.
static uint8_t border_shade_channel(uint8_t channel, float scale) {
    float value = (float)channel / 255.0f * scale * 255.99998f;
    return (uint8_t)fminf(fmaxf(value, 0.0f), 255.0f);
}

// The `shift` of `border_inset_color`: moves the brightest channel by `delta` and keeps the others'
// ratio to it.
static struct u8_x4 border_shift(struct u8_x4 c, float delta) {
    uint8_t brightest = c.at[0];
    if (c.at[1] > brightest)
        brightest = c.at[1];
    if (c.at[2] > brightest)
        brightest = c.at[2];
    float v = (float)brightest / 255.0f;
    if (v == 0.0f)
        return delta > 0.0f ? (struct u8_x4){{0x54, 0x54, 0x54, c.at[3]}}
                            : (struct u8_x4){{0, 0, 0, c.at[3]}};
    float m = fminf(fmaxf(v + delta, 0.0f), 1.0f) / v;
    return (struct u8_x4){{border_shade_channel(c.at[0], m), border_shade_channel(c.at[1], m),
                           border_shade_channel(c.at[2], m), c.at[3]}};
}

// border.rs:49-80
uint32_t border_inset_color(struct u32_option color, bool shadowed) {
    struct u8_x4 c = border_be_bytes(color.some ? color.value : INSET_CURRENT_RGBA);
    float lum = 0.2126f * border_linear((float)c.at[0] / 255.0f)
                + 0.7152f * border_linear((float)c.at[1] / 255.0f)
                + 0.0722f * border_linear((float)c.at[2] / 255.0f);
    struct u8_x4 shade;
    if (lum <= 0.014443844f)
        shade = shadowed ? border_shift(c, 0.33f) : border_shift(border_shift(c, 0.33f), 0.33f);
    else if (shadowed)
        shade = border_shift(c, -0.33f);
    else if (lum > 0.83077f)
        shade = c;
    else
        shade = border_shift(c, 0.33f);
    return border_from_be_bytes(shade);
}

#if EXACT_SCENE_COLOURS
// A colour role by its number in a row; the message is the one Rust gives.
static bool border_role(uint8_t id, enum colour_role *out, struct slice *error) {
    struct colour_role_option role = colour_role_of(id);
    if (!role.some) {
        *error = TEXT("unknown scene colour role");
        return false;
    }
    *out = role.value;
    return true;
}
#endif

// The table of a scene side, which `publication_side` takes with the row.
static const struct side *border_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

#if EXACT_SCENE_COLOURS
static bool border_roles_set(struct u8_x5 roles) {
    for (uint32_t i = 0; i < 5; i++)
        if (roles.at[i] != 0)
            return true;
    return false;
}
#endif

static bool border_corners_set(struct f32_x2_x4 corners) {
    for (uint32_t i = 0; i < 4; i++)
        for (uint32_t j = 0; j < 2; j++)
            if (corners.at[i].at[j] != 0.0f)
                return true;
    return false;
}

// border.rs:87-213
bool border_paint(struct scene_sides *sides, uint32_t node, struct border_paint border,
                  const struct computed_style *style, const struct paint_inputs *paint, bool text,
                  bool symbol, bool native_button, struct scene_paint_option *out, struct slice *error) {
    // BORDERS is true in this program.
    float widths[4];
    bool widths_set = false;
    for (uint32_t i = 0; i < 4; i++) {
        widths[i] = bits_float(border.widths.at[i]);
        widths_set |= widths[i] != 0.0f;
    }
    struct u32_x2 background = paint ? paint->background : (struct u32_x2){};
    struct f32_x2_x4 corners = paint ? paint->corners : (struct f32_x2_x4){};
    struct u8_x5 roles = paint ? paint->roles : (struct u8_x5){};
    uint8_t ink = text_presentation_role_ink(style->text) ? (uint8_t)style->color : 0;
    bool drawn = roles.at[0] != 0 || widths_set || ((background.at[0] | background.at[1]) & 255) != 0
                 || (!native_button && border_corners_set(corners));
    uint8_t text_role = (uint8_t)(text && text_presentation_colour(style->text)) * ink;
    uint8_t symbol_role = (uint8_t)(symbol && text_presentation_colour(style->text)) * ink;
    if (!drawn && text_role == 0 && symbol_role == 0) {
        *out = (struct scene_paint_option){};
        return true;
    }
#if !EXACT_SCENE_COLOURS
    (void)error;
#endif
    struct u32_x2 colours[4] = {};
    struct u8_x4 patterns = {};
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_ANDROID)
    // A pair that stands for the accent keeps that fact where the pair itself is painted.
    uint32_t selected = paint ? paint->accent : 0;
    uint32_t accent = selected & 1;
#endif
#if !(EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    uint32_t inset = 0;
#endif
    for (uint32_t i = 0; i < 4; i++) {
        struct u32_x2 *slot = &colours[i];
        if (widths[i] == 0.0f) {
            roles.at[i + 1] = 0;
            continue;
        }
        struct kernel_border_style_option kind = kernel_border_style_of(style->border_style.at[i]);
        if (kind.some
            && (kind.value == KERNEL_BORDER_STYLE_DOTTED || kind.value == KERNEL_BORDER_STYLE_DASHED))
            patterns.at[i] = style->border_style.at[i];
        if (roles.at[i + 1] != 0) {
#if !(EXACT_IOS || EXACT_NO_SCENE_COLOURS)
            inset |= (uint32_t)(style->border_style.at[i] == KERNEL_BORDER_STYLE_INSET) << i;
#endif
            continue;
        }
        struct u32_x2_option color = paint ? paint->borders.at[i] : (struct u32_x2_option){};
        if (!color.some && (border.roles & (1u << i)) == 0) {
            // The core resolved this side: an inset shade or the box's colour.
            struct u32_u32_pair pair = border.colours.at[i];
            *slot = (struct u32_x2){{pair.first, pair.second}};
        } else if (style->border_style.at[i] == KERNEL_BORDER_STYLE_INSET) {
            for (uint32_t scheme = 0; scheme < 2; scheme++) {
                struct u32_option shade =
                    color.some ? (struct u32_option){true, color.value.at[scheme]} : (struct u32_option){};
                slot->at[scheme] = border_inset_color(shade, i == 0 || i == 3);
            }
        } else if (!color.some && ink != 0) {
            roles.at[i + 1] = ink;
            *slot = (struct u32_x2){};
        } else if (color.some) {
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_ANDROID)
            accent |= selected & (2u << i);
#endif
            *slot = color.value;
        } else {
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
            *slot = (struct u32_x2){{0x000000ffu, 0xffffffffu}};
#else
            roles.at[i + 1] = COLOUR_ROLE_CANVAS_TEXT;
            *slot = (struct u32_x2){};
#endif
        }
    }
#if EXACT_SCENE_COLOURS
    if (border_roles_set(roles) || text_role != 0 || symbol_role != 0) {
        struct colour_roles row = {.node = node, .inset = inset};
        TRY(border_role(roles.at[0], &row.background, error));
        TRY(border_role(roles.at[1], &row.top, error));
        TRY(border_role(roles.at[2], &row.right, error));
        TRY(border_role(roles.at[3], &row.bottom, error));
        TRY(border_role(roles.at[4], &row.left, error));
        TRY(border_role(text_role, &row.text, error));
        TRY(border_role(symbol_role, &row.symbol_tint, error));
        publication_side(border_side(SCENE_TABLE_COLOUR_ROLES), sides, &row);
    }
#endif
    if (!drawn) {
        *out = (struct scene_paint_option){};
        return true;
    }
    uint32_t styles = border_from_le_bytes(patterns);
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_ANDROID)
    styles |= accent << BORDER_PATTERN_ACCENT_SHIFT;
#endif
    if (styles != 0) {
        struct border_pattern pattern = border_pattern_new(node, styles);
        publication_side(border_side(SCENE_TABLE_BORDER_PATTERN), sides, &pattern);
    }
    struct scene_paint painted =
        scene_paint_new(node, background.at[0], background.at[1], widths[0], colours[0].at[0],
                        colours[0].at[1], widths[1], colours[1].at[0], colours[1].at[1], widths[2],
                        colours[2].at[0], colours[2].at[1], widths[3], colours[3].at[0], colours[3].at[1],
                        corners.at[0].at[0], corners.at[0].at[1], corners.at[1].at[0], corners.at[1].at[1],
                        corners.at[2].at[0], corners.at[2].at[1], corners.at[3].at[0], corners.at[3].at[1]);
    *out = (struct scene_paint_option){true, painted};
    return true;
}
