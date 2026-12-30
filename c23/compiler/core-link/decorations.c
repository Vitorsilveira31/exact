// engine/core-link/src/decorations.rs
#include "core-link.h"

#define COLOUR_REPAIR TEXT("Use a literal colour or a `light-dark` pair.")

// decorations.rs:19-34
bool decorations_pair(const struct plan *plan, struct slice owner, struct color_value colour,
                      struct u32_x2 *out, struct slice *error) {
    struct u32_x2_option pair = {};
    switch (colour.kind) {
    case COLOR_VALUE_PROFILED: {
        struct profiled_value *profile = profiled(colour.profiled);
        if (!profile) {
            *error = TEXT("Unknown colour profile.");
            return false;
        }
        *error =
            format("A native app cannot use the profile colour `{}` in `{}`. Use a literal sRGB colour or a "
                   "`light-dark` pair.",
                   profile->text, owner);
        return false;
    }
    case COLOR_VALUE_ROLE:
        pair = style_resolve_role_pair(plan, colour.role);
        break;
    case COLOR_VALUE_WIDE:
    case COLOR_VALUE_PLATFORM:
        pair = style_literal_pair(color_value_fallback(colour));
        break;
    default:
        pair = style_literal_pair(colour);
        break;
    }
    if (!pair.some) {
        *error = format("`{}` has a colour that a native app cannot resolve. {}", owner, COLOUR_REPAIR);
        return false;
    }
    *out = pair.value;
    return true;
}

// decorations.rs:37-62
bool decorations_paint(const struct plan *plan, struct slice name, const struct style_props *style,
                       struct u32_x5 *out, struct slice *error) {
    struct slice owner = format("decoration {}", name);
    const struct ordinary_rows *rows = style_props_deref(style);
    if (text_shadow_shadow(&rows->text_shadow)) {
        *error = format("A native field cannot draw the `text-shadow` of its `decorations`. Remove it from "
                        "`decoration {}`.",
                        name);
        return false;
    }
    struct u32_x5 paint = {};
    bool foreground = style_mask_has(style->mask, GENERATED_STYLE_ID_TEXT_COLOR);
    if (foreground) {
        paint.at[0] |= 1;
        struct u32_x2 text = {};
        if (!decorations_pair(plan, owner, rows->text_color, &text, error))
            return false;
        paint.at[1] = text.at[0];
        paint.at[2] = text.at[1];
    }
    if (style_mask_has(style->mask, GENERATED_STYLE_ID_BACKGROUND_COLOR)) {
        paint.at[0] |= 2;
        if (rows->background_color.some) {
            struct u32_x2 background = {};
            if (!decorations_pair(plan, owner, rows->background_color.value, &background, error))
                return false;
            paint.at[3] = background.at[0];
            paint.at[4] = background.at[1];
        } else if (foreground) {
            paint.at[3] = paint.at[1];
            paint.at[4] = paint.at[2];
        } else {
            *error =
                format("`background-color=\"currentcolor\"` needs an explicit `color` on `decoration {}`. {}",
                       name, COLOUR_REPAIR);
            return false;
        }
    }
    if (style_mask_has(style->mask, GENERATED_STYLE_ID_TEXT_DECORATION_LINE))
        paint.at[0] |= 4 | (uint32_t)rows->text_decoration_line << 3;
    *out = paint;
    return true;
}

#if !EXACT_CORE_PRODUCT && EXACT_FIELD_DECORATIONS
// decorations.rs:66-70
struct u32_x5_option decorations_opened(const struct plan *plan, struct slice table, struct slice name) {
    struct declaration_scope profiles = style_bind_profiles(plan);
    struct theme_scope theme = theme_batch_bind(plan);
    struct u32_x5_option result = {};
    struct style_table decoded = {};
    struct slice error = {};
    if (style_table_decode(table, &decoded, &error)) {
        const struct style_props *style = style_table_get(&decoded, name);
        struct u32_x5 paint = {};
        if (style && decorations_paint(plan, name, style, &paint, &error))
            result = (struct u32_x5_option){true, paint};
    }
    theme_scope_drop(&theme);
    declaration_scope_drop(&profiles);
    return result;
}
#endif
