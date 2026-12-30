// kernel/schema/src/detents.rs
#include "schema.h"

// Orders by height as `route_order` does: maximum stops last, and scaled heights by their share when the
// units agree (`comparable`, the context).
static int route_order_by(void *context, const void *left, const void *right) {
    const struct size_detent_pair *a = left;
    const struct size_detent_pair *b = right;
    struct height x = detent_height(a->second);
    struct height y = detent_height(b->second);
    if (x.kind == HEIGHT_MAXIMUM && y.kind == HEIGHT_MAXIMUM)
        return 0;
    if (x.kind == HEIGHT_MAXIMUM)
        return 1;
    if (y.kind == HEIGHT_MAXIMUM)
        return -1;
    // The shares are finite and above zero, where `total_cmp` is the usual order.
    bool comparable = *(bool *)context;
    if (x.kind == HEIGHT_SCALED && y.kind == HEIGHT_SCALED && comparable) {
        if (x.scaled.factor < y.scaled.factor)
            return -1;
        return x.scaled.factor > y.scaled.factor ? 1 : 0;
    }
    return 0;
}

// detents.rs:72-93
struct size_detent_pair_list detents_route_order(struct slice_list words) {
    struct size_detent_pair_list stops = {};
    for (uint32_t i = 0; i < words.count; i++) {
        struct detent_option parsed = detent_parse(words.at[i]);
        if (parsed.some)
            PUSH(&stops, {(size_t)i, parsed.value});
    }
    // The units of the non-maximum heights; the scaled ones compare only when they all share one.
    bool comparable = true;
    bool first_set = false;
    enum detents_unit first = DETENTS_UNIT_POINTS;
    EACH (stop, stops) {
        struct height height = detent_height(stop->second);
        if (height.kind == HEIGHT_MAXIMUM)
            continue;
        enum detents_unit unit = height.kind == HEIGHT_CONTENT ? DETENTS_UNIT_CONTENT : height.scaled.unit;
        if (!first_set) {
            first = unit;
            first_set = true;
        } else if (unit != first) {
            comparable = false;
        }
    }
    SORT_WITH(&stops, route_order_by, &comparable);
    return stops;
}
