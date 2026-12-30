// route/src/project.rs
#include "route.h"

static struct viewport_geometry viewport_geometry_from_width_class(enum width_class width);

// project.rs:83-85
struct viewport_geometry viewport_geometry_default(void) {
    return viewport_geometry_from_width_class(WIDTH_CLASS_COMPACT);
}

// project.rs:163-186
struct viewport_geometry viewport_geometry_with_separating_hinge(uint32_t width_px, bool dual_screen,
                                                                 bool separating, uint32_t hinge_x,
                                                                 uint32_t hinge_w) {
    struct viewport_geometry geom = viewport_geometry_new(width_px, dual_screen);
    uint32_t hinge_end = hinge_x > UINT32_MAX - hinge_w ? UINT32_MAX : hinge_x + hinge_w;
    if (dual_screen && (hinge_w > 0 || separating) && hinge_x > 0 && hinge_end < width_px)
        geom.hinge = (struct hinge_rect_option){true, {hinge_x, hinge_w}};
    return geom;
}

// project.rs:198-203
// Canonical geometry corresponding to a discrete `WidthClass`.
static struct viewport_geometry viewport_geometry_from_width_class(enum width_class width) {
    if (width == WIDTH_CLASS_COMPACT)
        return viewport_geometry_new(390, false);
    return viewport_geometry_new(1024, false);
}

// project.rs:350-354
bool active_split_layout_pane_hidden(const struct active_split_layout *self) {
    const struct column_rect *first = FIRST(self->columns);
    return first && !first->visible && first->width_px > 0;
}
