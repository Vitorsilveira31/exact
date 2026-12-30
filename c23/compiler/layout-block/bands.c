// layout/block/src/bands.rs
#include "layout-block.h"

static struct bands_edges band_tree_query_at(const struct band_tree *self, size_t idx, int64_t start,
                                             int64_t end, int64_t top, int64_t bottom);
static struct i64_i64_bands_edges_triple_option bands_rect_interval(struct exclusion_rect e);
static bool bands_ends_by(const struct bands *self, struct layout_unit top);
static struct bands_edges bands_query_edges(const struct bands *self, int64_t lo, int64_t hi);

// Floor of half of `x`, as `div_euclid(2)` gives it for every sign.
static int64_t bands_half_floor(int64_t x) {
    return (x - (x & 1)) / 2;
}

// `trailing_zeros` of a `usize`, which is 64 for zero.
static size_t bands_trailing_zeros(size_t n) {
    return n ? (size_t)__builtin_ctzll(n) : 64;
}

// The area and the width a float-free gap must fit, for `Edges::fits` in `FloatIndex::opening`.
struct bands_fit_area {
    struct layout_rect area;
    struct layout_unit required;
};

static bool bands_accept_same(void *context, struct bands_edges next) {
    return bands_edges_equal(next, *(struct bands_edges *)context);
}

static bool bands_accept_narrows(void *context, struct bands_edges gap) {
    return bands_edges_narrows(*(struct bands_edges *)context, gap);
}

static bool bands_accept_fits(void *context, struct bands_edges gap) {
    const struct bands_fit_area *fit = context;
    struct layout_unit right_end = layout_unit_add_add(fit->area.x, fit->area.width);
    struct layout_unit left = MAX_OF(layout_unit_compare, gap.left, fit->area.x);
    struct layout_unit right = MIN_OF(layout_unit_compare, gap.right, right_end);
    return layout_unit_compare(layout_unit_sub_sub(right, left), fit->required) >= 0
           || (layout_unit_equal(left, fit->area.x) && layout_unit_equal(right, right_end));
}

// bands.rs:22-25
const struct bands_edges BANDS_EDGES_FREE = {{INT32_MIN}, {INT32_MAX}};

// bands.rs:27-32
struct bands_edges bands_edges_intersect(struct bands_edges self, struct bands_edges b) {
    return (struct bands_edges){
        MAX_OF(layout_unit_compare, self.left, b.left),
        MIN_OF(layout_unit_compare, self.right, b.right),
    };
}

// bands.rs:33-45
struct layout_unit_layout_unit_pair bands_edges_clipped(struct bands_edges self, struct layout_unit origin,
                                                        struct layout_unit low, struct layout_unit high) {
    struct layout_unit left = low;
    if (!layout_unit_equal(self.left, LAYOUT_UNIT_MIN))
        left = MAX_OF(layout_unit_compare, low, layout_unit_sub_sub(self.left, origin));
    struct layout_unit right = high;
    if (!layout_unit_equal(self.right, LAYOUT_UNIT_MAX))
        right = MIN_OF(layout_unit_compare, high, layout_unit_sub_sub(self.right, origin));
    return (struct layout_unit_layout_unit_pair){left, right};
}

// bands.rs:46-48
bool bands_edges_crossed(struct bands_edges self) {
    return layout_unit_compare(self.left, self.right) > 0;
}

// bands.rs:49-51
bool bands_edges_misses(struct bands_edges self, struct layout_rect rect) {
    return layout_unit_compare(rect.x, self.right) > 0
           || layout_unit_compare(layout_unit_add_add(rect.x, rect.width), self.left) < 0;
}

// bands.rs:52-54
bool bands_edges_narrows(struct bands_edges self, struct bands_edges band) {
    return layout_unit_compare(self.left, band.left) > 0 || layout_unit_compare(self.right, band.right) < 0;
}

// bands.rs:58-60
struct bands_edges bands_edges_default(void) {
    return BANDS_EDGES_FREE;
}

// bands.rs:70-76
struct bands_band bands_band_default(void) {
    return (struct bands_band){
        .cover = BANDS_EDGES_FREE,
        .subtree = BANDS_EDGES_FREE,
        .children = {.at = {BANDS_NONE, BANDS_NONE}},
    };
}

// bands.rs:84-91
void band_tree_insert(struct band_tree *self, int64_t top, int64_t bottom, struct bands_edges edges) {
    if (!self->nodes.count)
        PUSH(&self->nodes, bands_band_default());
    // Reserve a point at each coordinate for zero-height floats. A
    // query skips its starting point and stops before its ending point.
    int64_t low = 2 * bottom, high = 2 * top + 1;
    band_tree_insert_at(self, 0, START, BANDS_END, 2 * top, low > high ? low : high, edges);
}

// bands.rs:92-117
void band_tree_insert_at(struct band_tree *self, size_t idx, int64_t start, int64_t end, int64_t top,
                         int64_t bottom, struct bands_edges edges) {
    self->nodes.at[idx].subtree = bands_edges_intersect(self->nodes.at[idx].subtree, edges);
    if (top <= start && end <= bottom) {
        self->nodes.at[idx].cover = bands_edges_intersect(self->nodes.at[idx].cover, edges);
        return;
    }
    int64_t mid = bands_half_floor(start + end);
    if (top < mid) {
        uint32_t left = self->nodes.at[idx].children.at[0];
        if (left == BANDS_NONE) {
            left = self->nodes.count;
            PUSH(&self->nodes, bands_band_default());
            self->nodes.at[idx].children.at[0] = left;
        }
        band_tree_insert_at(self, left, start, mid, top, bottom, edges);
    }
    if (mid < bottom) {
        uint32_t right = self->nodes.at[idx].children.at[1];
        if (right == BANDS_NONE) {
            right = self->nodes.count;
            PUSH(&self->nodes, bands_band_default());
            self->nodes.at[idx].children.at[1] = right;
        }
        band_tree_insert_at(self, right, mid, end, top, bottom, edges);
    }
}

// bands.rs:118-141
struct layout_unit_option band_tree_last_obstruction(const struct band_tree *self, uint32_t idx,
                                                     int64_t start, int64_t end, int64_t limit,
                                                     struct bands_edges gap) {
    if (idx == BANDS_NONE || start >= limit)
        return (struct layout_unit_option){};
    struct bands_band node = self->nodes.at[idx];
    if (!bands_edges_narrows(node.subtree, gap))
        return (struct layout_unit_option){};
    if (bands_edges_narrows(node.cover, gap))
        // The low bit reserves a point for zero-height floats.
        return (struct layout_unit_option){true, layout_unit_from_raw((int32_t)bands_half_floor(end))};
    int64_t mid = bands_half_floor(start + end);
    struct layout_unit_option right =
        band_tree_last_obstruction(self, node.children.at[1], mid, end, limit, gap);
    if (right.some)
        return right;
    return band_tree_last_obstruction(self, node.children.at[0], start, mid, limit, gap);
}

// bands.rs:142-147
struct bands_edges band_tree_query(const struct band_tree *self, int64_t top, int64_t bottom) {
    if (!self->nodes.count)
        return BANDS_EDGES_FREE;
    return band_tree_query_at(self, 0, START, BANDS_END, 2 * top + 1, 2 * bottom);
}

// bands.rs:148-164
static struct bands_edges band_tree_query_at(const struct band_tree *self, size_t idx, int64_t start,
                                             int64_t end, int64_t top, int64_t bottom) {
    struct bands_band node = self->nodes.at[idx];
    if (top <= start && end <= bottom)
        return node.subtree;
    int64_t mid = bands_half_floor(start + end);
    struct bands_edges edges = node.cover;
    if (top < mid && node.children.at[0] != BANDS_NONE)
        edges = bands_edges_intersect(edges,
                                      band_tree_query_at(self, node.children.at[0], start, mid, top, bottom));
    if (mid < bottom && node.children.at[1] != BANDS_NONE)
        edges = bands_edges_intersect(edges,
                                      band_tree_query_at(self, node.children.at[1], mid, end, top, bottom));
    return edges;
}

// bands.rs:179-198
static struct i64_i64_bands_edges_triple_option bands_rect_interval(struct exclusion_rect e) {
    struct layout_rect r = e.rect;
    int64_t lo = layout_unit_raw(r.y);
    int64_t hi = layout_unit_raw(layout_unit_add_add(r.y, r.height));
    if (lo > hi || layout_unit_compare(r.width, LAYOUT_UNIT_ZERO) <= 0)
        return (struct i64_i64_bands_edges_triple_option){};
    struct bands_edges edge;
    if (e.side == FLOAT_SIDE_LEFT)
        edge = (struct bands_edges){layout_unit_add_add(r.x, r.width), LAYOUT_UNIT_MAX};
    else
        edge = (struct bands_edges){LAYOUT_UNIT_MIN, r.x};
    return (struct i64_i64_bands_edges_triple_option){true, {lo, hi, edge}};
}

// bands.rs:210-235
void float_starts_append(struct float_starts *self, struct exclusion_rect_list rects) {
    const struct exclusion_rect *last = LAST(rects);
    if (!last)
        return;
    struct i64_i64_bands_edges_triple_option interval = bands_rect_interval(*last);
    if (interval.some)
        self->all = bands_edges_intersect(self->all, interval.value.third);
    if (rects.count % BANDS_SMALL_LIMIT)
        return;
    struct bands_edges edges = BANDS_EDGES_FREE;
    for (uint32_t i = rects.count - BANDS_SMALL_LIMIT; i < rects.count; i++) {
        struct i64_i64_bands_edges_triple_option g = bands_rect_interval(rects.at[i]);
        if (g.some)
            edges = bands_edges_intersect(edges, g.value.third);
    }
    for (size_t level = 0;; level++) {
        if (level == self->levels.count)
            PUSH(&self->levels, (struct bands_edges_list){});
        struct bands_edges_list *groups = &self->levels.at[level];
        PUSH(groups, edges);
        if (groups->count % 2)
            break;
        edges = bands_edges_intersect(edges, groups->at[groups->count - 2]);
    }
}

// bands.rs:239-271
// Find the longest prefix satisfying a monotone test on its inner
// edges. Skip aligned groups in descending size at each boundary.
struct size_bands_edges_pair float_starts_prefix(const struct float_starts *self,
                                                 struct exclusion_rect_list rects, size_t i,
                                                 struct bands_edges band,
                                                 bool (*accept)(void *context, struct bands_edges),
                                                 void *context) {
    while (i < rects.count) {
        if (i % BANDS_SMALL_LIMIT == 0) {
            size_t group = i / BANDS_SMALL_LIMIT;
            size_t reach = bands_trailing_zeros(group) + 1;
            size_t levels = self->levels.count < reach ? self->levels.count : reach;
            bool jumped = false;
            for (size_t k = levels; k-- > 0 && !jumped;) {
                size_t at = group >> k;
                if (at < self->levels.at[k].count) {
                    struct bands_edges next = bands_edges_intersect(band, self->levels.at[k].at[at]);
                    if (accept(context, next)) {
                        band = next;
                        i += (size_t)BANDS_SMALL_LIMIT << k;
                        jumped = true;
                    }
                }
            }
            if (jumped)
                continue;
        }
        struct i64_i64_bands_edges_triple_option interval = bands_rect_interval(rects.at[i]);
        if (interval.some) {
            struct bands_edges next = bands_edges_intersect(band, interval.value.third);
            if (!accept(context, next))
                break;
            band = next;
        }
        i++;
    }
    return (struct size_bands_edges_pair){i, band};
}

// bands.rs:273-275
bool float_starts_can_narrow(const struct float_starts *self, struct bands_edges band) {
    return bands_edges_narrows(self->all, band);
}

// bands.rs:303-309
void float_index_append(struct float_index *self, struct exclusion_rect_list rects) {
    const struct exclusion_rect *last = LAST(rects);
    if (last)
        bands_add(&self->bands, *last);
    float_starts_append(&self->starts, rects);
    self->len = rects.count;
}

// bands.rs:312-314
// Whether no later float ends the gap between `top` and `bottom`.
bool float_index_is_open(const struct float_index *self, struct layout_unit top, struct layout_unit bottom) {
    return bands_edges_equal(bands_edges(&self->bands, top, LAYOUT_UNIT_MAX),
                             bands_edges(&self->bands, top, bottom));
}

// bands.rs:372-432
struct bands_edges_option float_index_opening(const struct float_index *self,
                                              struct exclusion_rect_list rects, struct layout_rect area,
                                              struct layout_unit required, struct bands_edges band,
                                              struct layout_unit_option from_top) {
    const struct bands *bands = &self->bands;
    const struct float_starts *starts = &self->starts;
    struct layout_unit top = area.y;
    struct layout_unit bottom = layout_unit_add_add(top, area.height);
    // Float tops never move up. Among equal tops the first narrowing
    // float decides whether the gap above it is usable.
    size_t lo = 0, hi = rects.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (layout_unit_compare(rects.at[mid].rect.y, bottom) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    size_t from = lo;
    size_t first = float_starts_prefix(starts, rects, from, band, bands_accept_same, &band).first;
    if (first >= rects.count)
        return (struct bands_edges_option){true, band};
    const struct exclusion_rect *edge = &rects.at[first];
    if (bands_edges_misses(band, edge->rect))
        return (struct bands_edges_option){};
    struct bands_fit_area fit = {area, required};
    if (first + 1 == rects.count || !bands_accept_fits(&fit, band) || !bands_ends_by(bands, top))
        return (struct bands_edges_option){true, band};
    // A gap bounded below by a float takes precedence in order of its
    // original top. A later float can restore an edge that ended above
    // this box, making a narrower gap start earlier than the current one.
    struct size_bands_edges_pair stop_pair =
        float_starts_prefix(starts, rects, from, band, bands_accept_fits, &fit);
    size_t stop = stop_pair.first;
    struct bands_edges last = stop_pair.second;
    if (bands_edges_equal(last, band))
        return (struct bands_edges_option){true, band};
    struct layout_unit end;
    if (stop < rects.count && !bands_edges_misses(last, rects.at[stop].rect)) {
        end = rects.at[stop].rect.y;
    } else {
        size_t i = float_starts_prefix(starts, rects, from, band, bands_accept_narrows, &last).first;
        if (i >= rects.count)
            UNREACHABLE("the index is past the floats");
        end = rects.at[i].rect.y;
    }
    if (layout_unit_compare(end, edge->rect.y) <= 0)
        return (struct bands_edges_option){true, band};
    // The narrowest fitting gap reaches the earliest possible top.
    // Choose the widest gap with that same top.
    struct bands_edges tight = bands_edges(bands, top, end);
    struct layout_unit obstruction = bands_last_obstruction(bands, bottom, tight);
    struct layout_unit start =
        MAX_OF(layout_unit_compare, obstruction, from_top.some ? from_top.value : LAYOUT_UNIT_MIN);
    struct bands_edges prior = bands_edges(bands, start, bottom);
    if (!bands_edges_narrows(prior, band))
        return (struct bands_edges_option){true, band};
    size_t restored = float_starts_prefix(starts, rects, from, band, bands_accept_narrows, &prior).first;
    // The restored gap includes every float starting at this height.
    if (restored < rects.count)
        end = layout_unit_add_add(rects.at[restored].rect.y, layout_unit_from_raw(1));
    return (struct bands_edges_option){true, bands_edges(bands, top, end)};
}

// bands.rs:436-455
void bands_add(struct bands *self, struct exclusion_rect e) {
    struct i64_i64_bands_edges_triple_option interval = bands_rect_interval(e);
    if (!interval.some)
        return;
    if (!self->using_tree) {
        if (self->small.count < BANDS_SMALL_LIMIT) {
            PUSH(&self->small, e);
            return;
        }
        self->using_tree = true;
        struct exclusion_rect_list old = TAKE(&self->small);
        EACH (prev, old) {
            struct i64_i64_bands_edges_triple_option prior = bands_rect_interval(*prev);
            if (prior.some) {
                layout_unit_set_add(&self->bottoms, layout_unit_add_add(prev->rect.y, prev->rect.height));
                band_tree_insert(&self->tree, prior.value.first, prior.value.second, prior.value.third);
            }
        }
    }
    layout_unit_set_add(&self->bottoms, layout_unit_add_add(e.rect.y, e.rect.height));
    band_tree_insert(&self->tree, interval.value.first, interval.value.second, interval.value.third);
}

// bands.rs:456-469
struct layout_unit_option bands_next_bottom(const struct bands *self, struct layout_unit y) {
    if (!self->using_tree) {
        struct layout_unit_option best = {};
        EACH (e, self->small) {
            struct layout_unit b = layout_unit_add_add(e->rect.y, e->rect.height);
            if (layout_unit_compare(b, y) > 0 && (!best.some || layout_unit_compare(b, best.value) < 0))
                best = (struct layout_unit_option){true, b};
        }
        return best;
    }
    // The first bottom above `y`: the set is sorted, so a binary search finds it.
    size_t lo = 0, hi = self->bottoms.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (layout_unit_compare(self->bottoms.at[mid], y) > 0)
            hi = mid;
        else
            lo = mid + 1;
    }
    if (lo == self->bottoms.count)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, self->bottoms.at[lo]};
}

// bands.rs:473-489
// Last bottom of a float above the probe that intrudes on `gap`.
// The gap already includes every float crossing `bottom`, so an
// obstruction ends at or above that boundary.
struct layout_unit bands_last_obstruction(const struct bands *self, struct layout_unit bottom,
                                          struct bands_edges gap) {
    if (!self->using_tree) {
        struct layout_unit best = LAYOUT_UNIT_MIN;
        EACH (e, self->small) {
            struct i64_i64_bands_edges_triple_option interval = bands_rect_interval(*e);
            if (!interval.some)
                continue;
            if (layout_unit_compare(e->rect.y, bottom) < 0
                && bands_edges_narrows(interval.value.third, gap)) {
                struct layout_unit b = layout_unit_add_add(e->rect.y, e->rect.height);
                if (layout_unit_compare(b, best) > 0)
                    best = b;
            }
        }
        return best;
    }
    int64_t limit = 2 * (int64_t)layout_unit_raw(bottom);
    struct layout_unit_option found =
        band_tree_last_obstruction(&self->tree, 0, START, BANDS_END, limit, gap);
    return found.some ? found.value : LAYOUT_UNIT_MIN;
}

// bands.rs:491-497
static bool bands_ends_by(const struct bands *self, struct layout_unit top) {
    if (self->using_tree)
        return self->bottoms.count && layout_unit_compare(self->bottoms.at[0], top) <= 0;
    EACH (e, self->small) {
        if (layout_unit_compare(layout_unit_add_add(e->rect.y, e->rect.height), top) <= 0)
            return true;
    }
    return false;
}

// bands.rs:501-506
// Innermost float edges over the half-open interval, in the
// coordinates the rectangles were added in.
struct bands_edges bands_edges(const struct bands *self, struct layout_unit top, struct layout_unit bottom) {
    if (layout_unit_compare(top, bottom) >= 0)
        return BANDS_EDGES_FREE;
    return bands_query_edges(self, layout_unit_raw(top), layout_unit_raw(bottom));
}

// bands.rs:508-526
static struct bands_edges bands_query_edges(const struct bands *self, int64_t lo, int64_t hi) {
    if (!self->using_tree) {
        struct bands_edges edges = BANDS_EDGES_FREE;
        EACH (e, self->small) {
            int64_t rlo = layout_unit_raw(e->rect.y);
            int64_t rhi = layout_unit_raw(layout_unit_add_add(e->rect.y, e->rect.height));
            if (rlo < hi && lo < rhi) {
                if (e->side == FLOAT_SIDE_LEFT)
                    edges.left = MAX_OF(layout_unit_compare, edges.left,
                                        layout_unit_add_add(e->rect.x, e->rect.width));
                else
                    edges.right = MIN_OF(layout_unit_compare, edges.right, e->rect.x);
            }
        }
        return edges;
    }
    return band_tree_query(&self->tree, lo, hi);
}
