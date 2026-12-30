// scene/src/symbol.rs
#include "scene.h"

#if EXACT_CANVAS_IMAGES
// symbol.rs:5-40
struct image_style_option image_style_for_image(uint32_t node, uint32_t fit, uint32_t extend,
                                                struct u32_x2_option tint, uint32_t symbol_ink,
                                                uint32_t rendering, struct u32_x3_list palette) {
    if (fit == 0 && extend == 0 && !tint.some && symbol_ink == 0 && rendering == 0)
        return (struct image_style_option){};
    struct u32_x2 colours = tint.some ? tint.value : (struct u32_x2){};
    struct image_style row = {
        .node = node,
        .fit = fit,
        .extend = extend,
        .tint = (uint32_t)tint.some,
        .light = colours.at[0],
        .dark = colours.at[1],
        .symbol_ink = symbol_ink,
        .symbol_rendering = rendering,
        .palette_count = palette.count,
    };
    if (palette.count >= 1) {
        row.palette_1_light = palette.at[0].at[0];
        row.palette_1_dark = palette.at[0].at[1];
        row.palette_1_role = palette.at[0].at[2];
    }
    if (palette.count >= 2) {
        row.palette_2_light = palette.at[1].at[0];
        row.palette_2_dark = palette.at[1].at[1];
        row.palette_2_role = palette.at[1].at[2];
    }
    if (palette.count == 3) {
        row.palette_3_light = palette.at[2].at[0];
        row.palette_3_dark = palette.at[2].at[1];
        row.palette_3_role = palette.at[2].at[2];
    }
    return (struct image_style_option){true, row};
}
#endif
