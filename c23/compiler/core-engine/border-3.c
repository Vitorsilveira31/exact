// engine/core-engine/src/border.rs
#include "core-engine.h"

// border.rs:12-14
uint32_t border_inset_rgba(uint32_t rgba, bool shadowed) {
    return border_inset_color((struct u32_option){true, rgba}, shadowed);
}

// The table of a scene side, which `publication_side` takes with the row.
static const struct side *border_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

static bool border_corners_set(struct f32_x2_x4 corners) {
    for (uint32_t i = 0; i < 4; i++)
        for (uint32_t j = 0; j < 2; j++)
            if (corners.at[i].at[j] != 0.0f)
                return true;
    return false;
}

#if !(EXACT_IOS || EXACT_NO_SCENE_COLOURS)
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

static bool border_roles_set(struct u8_x5 roles) {
    for (uint32_t i = 0; i < 5; i++)
        if (roles.at[i] != 0)
            return true;
    return false;
}
#endif

// border.rs:87-213
bool border_paint_false(struct scene_sides *sides, uint32_t node, struct border_paint border,
                        const struct computed_style *style, const struct paint_inputs *paint, bool text,
                        bool symbol, bool native_button, struct scene_paint_option *out,
                        struct slice *error) {
    // BORDERS is false in this program: every width is zero, so the sides are skipped below.
    (void)border;
    struct u32_x2 background = paint ? paint->background : (struct u32_x2){};
    struct f32_x2_x4 corners = paint ? paint->corners : (struct f32_x2_x4){};
    struct u8_x5 roles = paint ? paint->roles : (struct u8_x5){};
    uint8_t ink = text_presentation_role_ink(style->text) ? (uint8_t)style->color : 0;
    bool drawn = roles.at[0] != 0 || ((background.at[0] | background.at[1]) & 255) != 0
                 || (!native_button && border_corners_set(corners));
    uint8_t text_role = (uint8_t)(text && text_presentation_colour(style->text)) * ink;
    uint8_t symbol_role = (uint8_t)(symbol && text_presentation_colour(style->text)) * ink;
    if (!drawn && text_role == 0 && symbol_role == 0) {
        *out = (struct scene_paint_option){};
        return true;
    }
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_ANDROID)
    // A pair that stands for the accent keeps that fact where the pair itself is painted.
    uint32_t selected = paint ? paint->accent : 0;
    uint32_t accent = selected & 1;
#endif
    // Each side has a width of zero, so it is skipped after its role is cleared.
    for (uint32_t i = 0; i < 4; i++)
        roles.at[i + 1] = 0;
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
    (void)error;
#else
    if (border_roles_set(roles) || text_role != 0 || symbol_role != 0) {
        struct colour_roles row = {.node = node};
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
    uint32_t styles = 0;
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_ANDROID)
    styles |= accent << BORDER_PATTERN_ACCENT_SHIFT;
#endif
    if (styles != 0) {
        struct border_pattern pattern = border_pattern_new(node, styles);
        publication_side(border_side(SCENE_TABLE_BORDER_PATTERN), sides, &pattern);
    }
    struct scene_paint painted =
        scene_paint_new(node, background.at[0], background.at[1], 0.0f, 0, 0, 0.0f, 0, 0, 0.0f, 0, 0, 0.0f, 0,
                        0, corners.at[0].at[0], corners.at[0].at[1], corners.at[1].at[0], corners.at[1].at[1],
                        corners.at[2].at[0], corners.at[2].at[1], corners.at[3].at[0], corners.at[3].at[1]);
    *out = (struct scene_paint_option){true, painted};
    return true;
}
