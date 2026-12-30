// engine/core/src/style_ir/named.rs
#include "../core.h"

#if EXACT_MATERIAL_TYPE
// named.rs:519-527
struct body_font_option body_font_material(struct f32_x11 dp) {
    for (uint32_t i = 0; i < MATERIAL_SP.count; i++)
        if (!body_font_from_points(dp.at[i]).some)
            return (struct body_font_option){};
    for (uint32_t i = 0; i + 1 < MATERIAL_SP.count; i++)
        if (dp.at[i] > dp.at[i + 1])
            return (struct body_font_option){};
    struct body_font_option body = body_font_from_points(dp.at[BODY_SP]);
    if (!body.some)
        return (struct body_font_option){};
    struct u32_x11 bits = {};
    for (uint32_t i = 0; i < MATERIAL_SP.count; i++)
        memcpy(&bits.at[i], &dp.at[i], sizeof bits.at[i]);
    body.value.material = (struct u32_x11_option){true, bits};
    return body;
}
#endif
