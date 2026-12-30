// motion/src/color/css.rs
#include "../motion.h"

const struct rgba RGBA_BLACK = {.r = 0, .g = 0, .b = 0, .a = 1.0};
// Null until `css_link_wide`.
static thread_local struct motion_property_value_option (*WIDE_VALUE)(struct wide);

static struct motion_property_value_option css_wide_value(struct wide w);

// css.rs:138-140
void css_link_wide(void) {
    if (!WIDE_VALUE)
        WIDE_VALUE = css_wide_value;
}

// css.rs:147-149
struct motion_property_value_option css_motion_value(struct wide w) {
    return WIDE_VALUE ? WIDE_VALUE(w) : (struct motion_property_value_option){};
}

// css.rs:159-167
// A wide colour in premultiplied Oklab, unclipped: a modern colour interpolates there (CSS Color
// 4 §12.1; LLP 1100 D2).
static struct motion_property_value_option css_wide_value(struct wide w) {
    // `oklab()` as written, so the keyframe rule reads back exactly.
    struct f64_x3 lab = w.space == SPACE_OKLAB ? w.c : color_linear_to_oklab(wide_linear_srgb(&w));
    bool admitted = !space_is_hdr(w.space) && w.space != SPACE_DISPLAY_P3_LINEAR;
    if (!admitted)
        return (struct motion_property_value_option){};
    return (struct motion_property_value_option){
        true, motion_property_value_oklab(lab.at[0], lab.at[1], lab.at[2], w.alpha)};
}
