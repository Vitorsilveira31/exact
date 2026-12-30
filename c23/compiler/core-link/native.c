// engine/core-link/src/native.rs
#include "core-link.h"

static struct style_unit native_android_unit(uint32_t rows, bool preview, struct style_unit base);

// native.rs:163-171
static struct style_unit native_android_unit(uint32_t rows, bool preview, struct style_unit base) {
    base.parse = open_colours_android;
    base.paint = BOX(paint_unit_picture_filters(links_loader_paint(rows, preview)));
    return base;
}

// native.rs:183-190
struct core_plan_links native_android_target(void) {
    struct core_plan_links base = links_dynamic_images(METRICS_COLUMN_WEB);
    base.styles = BOX(native_android_unit(IMAGE_ROWS, false, *base.styles));
    return base;
}
