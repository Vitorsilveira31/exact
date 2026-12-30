// layout/block/src/bands.rs
#include "layout-block.h"

// bands.rs:318-321
bool float_index_is_only_gap(const struct float_index *self, struct exclusion_rect_list rects,
                             struct layout_unit top, struct layout_unit bottom) {
    struct exclusion_rect *last = LAST(rects);
    return (!last || layout_unit_compare(last->rect.y, bottom) < 0)
           && bands_edges_equal(
               bands_edges(&self->bands, top, layout_unit_add_add(top, layout_unit_from_raw(1))),
               bands_edges(&self->bands, top, bottom));
}

// bands.rs:325-370
struct layout_unit_layout_unit_pair_list float_index_line_gaps(
    const struct float_index *self, struct exclusion_rect_list rects, struct layout_point origin,
    struct layout_unit_x2 arg3, const struct lines_settings *settings, struct layout_unit_option from_top,
    size_t most) {
    struct layout_unit top = arg3.at[0], bottom = arg3.at[1];
    struct layout_unit width = settings->width;
    struct layout_unit y = layout_unit_add_add(origin.y, top);
    bottom = layout_unit_add_add(origin.y, bottom);
    struct bands_edges band = bands_edges(&self->bands, y, bottom);
    struct layout_unit_layout_unit_pair widest = bands_edges_clipped(band, origin.x, LAYOUT_UNIT_ZERO, width);
    struct layout_unit_layout_unit_pair_list out = {};
    if (layout_unit_equal(width, LAYOUT_UNIT_ZERO)) {
        struct layout_unit start = settings->direction == TYPES_DIRECTION_LTR ? widest.first : widest.second;
        PUSH(&out, ((struct layout_unit_layout_unit_pair){start, start}));
        return out;
    }
    struct exclusion_rect *last = LAST(rects);
    bool later = last && layout_unit_compare(last->rect.y, bottom) >= 0;
    if (!later || layout_unit_compare(widest.first, widest.second) > 0
        || !float_starts_can_narrow(&self->starts, band)) {
        PUSH(&out, widest);
        return out;
    }
    struct layout_rect area = {
        .x = origin.x,
        .y = y,
        .width = width,
        .height = layout_unit_sub_sub(bottom, y),
    };
    struct layout_unit required = LAYOUT_UNIT_ZERO;
    while (out.count < most) {
        struct bands_edges_option found = float_index_opening(self, rects, area, required, band, from_top);
        if (!found.some) {
            return out;
        }
        struct bands_edges edges = found.value;
        struct layout_unit_layout_unit_pair gap =
            bands_edges_clipped(edges, origin.x, LAYOUT_UNIT_ZERO, width);
        if ((layout_unit_equal(gap.first, widest.first) && layout_unit_equal(gap.second, widest.second))
            || layout_unit_compare(layout_unit_sub_sub(gap.second, gap.first), required) < 0) {
            break;
        }
        PUSH(&out, gap);
        required = layout_unit_add_add(layout_unit_sub_sub(gap.second, gap.first), layout_unit_from_raw(1));
    }
    PUSH(&out, widest);
    return out;
}
