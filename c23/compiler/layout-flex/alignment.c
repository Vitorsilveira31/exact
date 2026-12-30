// layout/flex/src/alignment.rs
#include "layout-flex.h"

static int64_t alignment_spaced_offset(int64_t free, int64_t start, size_t buckets, size_t index,
                                       size_t count, bool reverse);

// alignment.rs:12-25
struct layout_unit_bool_pair item_item_cross_baseline(const struct item_item *self, const struct container *c,
                                                      struct baselines lines, struct layout_unit size) {
    size_t axis = 1 - c->main;
    bool last = self->align == STYLE_ALIGN_ITEMS_LAST_BASELINE;
    struct layout_unit_bool_pair in =
        baselines_in_axis(lines, c->writing, c->text_orientation, axis, self->mode, size, last);
    struct layout_unit offset = c->flex_reverse.at[axis] ? layout_unit_sub_sub(size, in.first) : in.first;
    return (struct layout_unit_bool_pair){offset, in.second};
}

// alignment.rs:29-37
void baseline_groups_include(struct baseline_groups *self, const struct container *c,
                             const struct item_item *item, struct baselines lines) {
    struct size_x2 sides = container_sides(c, 1 - c->main);
    struct layout_unit_bool_pair cross = item_item_cross_baseline(item, c, lines, item->natural);
    struct layout_unit baseline = cross.first;
    bool end = cross.second;
    struct layout_unit ascent = layout_unit_add_add(baseline, item->margin.at[sides.at[0]]);
    struct layout_unit descent =
        layout_unit_add_add(layout_unit_sub_sub(item->natural, baseline), item->margin.at[sides.at[1]]);
    struct layout_unit_x2_option *group = &self->value.at[end];
    if (!group->some)
        *group = (struct layout_unit_x2_option){true, {{ascent, descent}}};
    group->value.at[0] = MAX_OF(layout_unit_compare, group->value.at[0], ascent);
    group->value.at[1] = MAX_OF(layout_unit_compare, group->value.at[1], descent);
}

// alignment.rs:39-44
struct layout_unit baseline_groups_extent(const struct baseline_groups *self, struct layout_unit outer) {
    struct layout_unit size = outer;
    for (size_t i = 0; i < 2; i++) {
        const struct layout_unit_x2_option *group = &self->value.at[i];
        if (group->some) {
            struct layout_unit sum = layout_unit_add_add(group->value.at[0], group->value.at[1]);
            size = MAX_OF(layout_unit_compare, size, sum);
        }
    }
    return size;
}

// alignment.rs:46-49
struct layout_unit_option baseline_groups_baseline(const struct baseline_groups *self, bool end,
                                                   struct layout_unit size) {
    struct layout_unit_x2_option group = self->value.at[end];
    if (!group.some)
        return (struct layout_unit_option){};
    struct layout_unit at = end ? layout_unit_sub_sub(size, group.value.at[1]) : group.value.at[0];
    return (struct layout_unit_option){true, at};
}

// alignment.rs:66-77
struct packing packing_justify(enum style_justify_content j, bool reverse) {
    switch (j) {
    case STYLE_JUSTIFY_CONTENT_FLEX_END:
        return (struct packing){PACKING_END};
    case STYLE_JUSTIFY_CONTENT_START:
        if (reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_JUSTIFY_CONTENT_END:
        if (!reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_JUSTIFY_CONTENT_CENTER:
        return (struct packing){.kind = PACKING_CENTER, .center = reverse};
    case STYLE_JUSTIFY_CONTENT_SPACE_BETWEEN:
        return (struct packing){.kind = PACKING_BETWEEN, .between = reverse};
    case STYLE_JUSTIFY_CONTENT_SPACE_AROUND:
        return (struct packing){.kind = PACKING_AROUND, .around = reverse};
    case STYLE_JUSTIFY_CONTENT_SPACE_EVENLY:
        return (struct packing){.kind = PACKING_EVENLY, .evenly = reverse};
    default:
        break;
    }
    return (struct packing){PACKING_START};
}

// alignment.rs:78-90
struct packing packing_lines(enum style_align_content a, bool reverse) {
    switch (a) {
    case STYLE_ALIGN_CONTENT_FLEX_END:
        return (struct packing){PACKING_END};
    case STYLE_ALIGN_CONTENT_START:
        if (reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_ALIGN_CONTENT_END:
        if (!reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_ALIGN_CONTENT_CENTER:
        return (struct packing){.kind = PACKING_CENTER, .center = reverse};
    case STYLE_ALIGN_CONTENT_SPACE_BETWEEN:
        return (struct packing){.kind = PACKING_BETWEEN, .between = reverse};
    case STYLE_ALIGN_CONTENT_SPACE_AROUND:
        return (struct packing){.kind = PACKING_AROUND, .around = reverse};
    case STYLE_ALIGN_CONTENT_SPACE_EVENLY:
        return (struct packing){.kind = PACKING_EVENLY, .evenly = reverse};
    case STYLE_ALIGN_CONTENT_LAST_BASELINE:
        if (!reverse)
            return (struct packing){PACKING_END};
        break;
    default:
        break;
    }
    return (struct packing){PACKING_START};
}

// alignment.rs:91-119
int64_t packing_before(struct packing self, size_t index, size_t count, int64_t free) {
    switch (self.kind) {
    case PACKING_START:
        return 0;
    case PACKING_END:
        return free;
    case PACKING_CENTER:
        return self.center ? free - free / 2 : free / 2;
    case PACKING_BETWEEN:
        if (free > 0 && count > 1)
            return alignment_spaced_offset(free, 0, count - 1, index, count, self.between);
        return 0;
    case PACKING_AROUND:
        if (free > 0)
            return alignment_spaced_offset(free, free / (2 * (int64_t)count), count, index, count,
                                           self.around);
        return self.around ? free : 0;
    case PACKING_EVENLY:
        if (free > 0)
            return alignment_spaced_offset(free, free / ((int64_t)count + 1), count + 1, index, count,
                                           self.evenly);
        return self.evenly ? free : 0;
    }
    UNREACHABLE("packing kind");
}

// alignment.rs:123-132
enum static_alignment packing_static_alignment(struct packing self, bool flex_reverse, bool reverse) {
    bool end = self.kind == PACKING_END;
    switch (self.kind) {
    case PACKING_CENTER:
    case PACKING_AROUND:
    case PACKING_EVENLY:
        return STATIC_ALIGNMENT_SPACE_CENTER;
    default:
        break;
    }
    if (end != flex_reverse)
        return STATIC_ALIGNMENT_SPACE_END;
    if (end != reverse)
        return STATIC_ALIGNMENT_FAR;
    return STATIC_ALIGNMENT_NEAR;
}

// The boundary `i` of `count` equal shares of `free`, rounded to the nearest unit with ties upward.
static int64_t alignment_prefix(int64_t free, size_t i, size_t count) {
    __int128 n = count;
    return (int64_t)((2 * (__int128)free * (__int128)i + n) / (2 * n));
}

// alignment.rs:137-147
int64_t alignment_share_prefix(int64_t free, size_t index, size_t count, bool reverse) {
    if (reverse)
        return free - alignment_prefix(free, count - index, count);
    return alignment_prefix(free, index, count);
}

// alignment.rs:149-164
static int64_t alignment_spaced_offset(int64_t free, int64_t start, size_t buckets, size_t index,
                                       size_t count, bool reverse) {
    size_t logical_index = reverse ? count - 1 - index : index;
    int64_t offset = start + alignment_share_prefix(free, logical_index, buckets, false);
    return reverse ? free - offset : offset;
}

// alignment.rs:165-175
struct packing alignment_cross_packing(enum style_align_items a, bool reverse) {
    switch (a) {
    case STYLE_ALIGN_ITEMS_FLEX_END:
        return (struct packing){PACKING_END};
    case STYLE_ALIGN_ITEMS_START:
        if (reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_ALIGN_ITEMS_END:
        if (!reverse)
            return (struct packing){PACKING_END};
        break;
    case STYLE_ALIGN_ITEMS_CENTER:
        return (struct packing){.kind = PACKING_CENTER, .center = reverse};
    case STYLE_ALIGN_ITEMS_LAST_BASELINE:
        if (!reverse)
            return (struct packing){PACKING_END};
        return (struct packing){PACKING_START};
    default:
        break;
    }
    return (struct packing){PACKING_START};
}

// alignment.rs:176-178
int64_t alignment_cross_offset(enum style_align_items a, bool reverse, int64_t free) {
    return packing_before(alignment_cross_packing(a, reverse), 0, 1, free);
}
