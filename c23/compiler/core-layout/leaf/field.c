// engine/core-layout/src/leaf/field.rs
#include "../core-layout.h"

#if EXACT_HOST_APPKIT
// `as i32` from a float: saturating, and NaN gives 0.
static int32_t field_to_i32(double n) {
    if (n != n)
        return 0;
    if (n >= 2147483648.0)
        return INT32_MAX;
    if (n <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)n;
}

// The room one side's border takes from the padding: a text area's padding that can hold the
// border's line replaces the system's inset.
static int32_t field_inside(bool multiline, int32_t border, int32_t padding) {
    if (multiline && padding >= 64)
        return border;
    return border < padding ? border : padding;
}

// field.rs:5-12
void core_leaf_set_field_padding(struct core_leaf *self, const struct computed_style *style) {
    struct i32_x2 padding = reservation_field_padding(self->kind, style);
    if (padding.at[0] != 0 || padding.at[1] != 0) {
        if (!self->extras)
            self->extras = NEW(struct leaf_extras);
        self->extras->field_padding = padding;
    }
}

// field.rs:16-48
bool core_leaf_field_in_border(struct core_leaf *self, struct measurement m, struct measure_font font,
                               bool (*ask)(void *context, bool, struct measure_font, struct measurement *out,
                                           enum leaf_failure *error),
                               void *context, struct measurement *out, enum leaf_failure *error) {
    bool multiline = self->kind == LAYOUT_KIND_TEXT_AREA;
    int32_t above = 0, below = 0;
    if (self->extras) {
        above = self->extras->field_padding.at[0];
        below = self->extras->field_padding.at[1];
    }
    int32_t inside[2] = {0, 0};
    if ((above != 0 || below != 0) && !font_size_is_bare_field(font.size)) {
        struct measure_font bare = font;
        bare.size = font_size_without_border(font.size);
        struct measurement line;
        if (!ask(context, multiline, bare, &line, error))
            return false;
        int32_t top = m.baseline - line.baseline;
        int32_t bottom = m.height - line.height - top;
        // Layout adds the padding to this height. A field's padding and border share their
        // room. A text area's padding replaces the system's inset, if it can hold the
        // border's line of 1 px.
        inside[0] = field_inside(multiline, top, above);
        inside[1] = field_inside(multiline, bottom, below);
    }
    struct f32_option rows = core_leaf_rows(self);
    if (rows.some) {
        struct measurement other;
        if (!ask(context, false, font, &other, error))
            return false;
        double line = (double)(m.height - other.height);
        m.height = field_to_i32((double)m.height + line * ((double)rows.value - 2.0) + 0.5);
    }
    m.height -= inside[0] + inside[1];
    m.baseline -= inside[0];
    return leaf_checked(m, out, error);
}
#endif
