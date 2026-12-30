// engine/core-link/src/open_colours.rs
#include "core-link.h"

// open_colours.rs:65-89
struct computed_declaration_option open_colours_android(const struct plan *plan, struct bindings_row binding,
                                                        const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_STR && bindings_row_is_style(binding, GENERATED_STYLE_ID_CARET_COLOR)) {
        struct slice word = value->str;
        struct u8_option role = open_colours_caret_role(plan, word);
        if (role.some && core_plan_supports_colour_roles((struct metrics_column_option){}))
            return (struct computed_declaration_option){
                true, {.kind = COMPUTED_DECLARATION_PAINT, .paint = paint_op_caret_role(role.value)}};
        if (slice_starts(slice_trim_start(word), TEXT("-exact-platform-color("))) {
            struct style_props patch = {};
            enum generated_style_id key = {};
            if (!style_set_binding_style(&patch, binding, value, plan, &key))
                return (struct computed_declaration_option){};
            struct color_value_option caret = style_props_deref(&patch)->caret_color;
            if (!caret.some || caret.value.kind != COLOR_VALUE_PLATFORM)
                return (struct computed_declaration_option){};
            struct platform_color *platform = roles_platform(caret.value.platform);
            if (!platform)
                return (struct computed_declaration_option){};
            struct u32_x2_option pair = style_literal_pair(platform->fallback);
            if (!pair.some)
                return (struct computed_declaration_option){};
            return (struct computed_declaration_option){
                true, {.kind = COMPUTED_DECLARATION_PAINT, .paint = paint_op_caret_color(pair)}};
        }
    }
    struct computed_declaration_option parsed =
        style_parse_in_column(plan, binding, value, METRICS_COLUMN_WEB);
    if (!parsed.some)
        return (struct computed_declaration_option){};
    struct computed_declaration declaration = parsed.value;
    // The canvas blurs a picture. It draws no shadow of what a picture covers.
    bool shadow = false;
    if (bindings_row_is_style(binding, GENERATED_STYLE_ID_FILTER)) {
        struct computed_declaration_list modes = computed_declaration_in_modes(&declaration);
        EACH (d, modes) {
            if (d->kind == COMPUTED_DECLARATION_SHADOWS) {
                shadow = true;
                break;
            }
        }
    }
    if (shadow)
        return (struct computed_declaration_option){};
    return (struct computed_declaration_option){true, declaration};
}

// open_colours.rs:91-96
struct u8_option open_colours_caret_role(const struct plan *plan, struct slice word) {
    struct slice_option themed = style_theme_colour_value(plan, word);
    struct slice name = themed.some ? themed.value : word;
    struct u8_option id = roles_role(name);
    if (!id.some)
        return (struct u8_option){};
    const struct color_role *role = roles_role_of(id.value);
    if (!role)
        return (struct u8_option){};
    if (style_fixed_role_pair(plan, role->name).some)
        return (struct u8_option){};
    return (struct u8_option){true, (uint8_t)(id.value + 1)};
}
