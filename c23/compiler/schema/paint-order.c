// kernel/schema/src/paint_order.rs
#include "schema.h"

// A rank and an `order`, compared as the Rust tuple is: by rank, then by order.
struct paint_order_level {
    int64_t rank;
    int32_t order;
};

LIST(paint_order_level_list, struct paint_order_level);

static int paint_order_level_compare(const void *a, const void *b) {
    const struct paint_order_level *x = a, *y = b;
    if (x->rank != y->rank)
        return x->rank < y->rank ? -1 : 1;
    if (x->order != y->order)
        return x->order < y->order ? -1 : 1;
    return 0;
}

// The number of levels below `pair`: the index where `pair` would go in the sorted levels.
int64_t paint_order_level_at(const struct paint_order_level_list *levels,
                                    struct paint_order_level pair) {
    uint32_t low = 0, high = levels->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (paint_order_level_compare(&levels->at[middle], &pair) < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

static int paint_order_by_order(void *context, const void *a, const void *b) {
    const struct paint_order_own_potentials_pair_list *children = context;
    int32_t x = children->at[*(const size_t *)a].first.order;
    int32_t y = children->at[*(const size_t *)b].first.order;
    return (x > y) - (x < y);
}

// paint_order.rs:38-41
bool paint_order_own_level0(struct paint_order_own self) {
    bool nonzero = self.z.some && self.z.value != 0;
    return (self.positioned || self.stacks) && !nonzero;
}

// paint_order.rs:43-45
bool paint_order_own_traps(struct paint_order_own self, bool isolated) {
    return self.stacks || isolated;
}

// paint_order.rs:73-89
struct potentials paint_order_contribution(struct child child) {
    struct paint_order_own own = child.own;
    struct potentials pot = child.potentials;
    if (own.outside)
        return (struct potentials){};
    bool open = !paint_order_own_traps(own, child.isolated);
    return (struct potentials){
        .z = (own.z.some && own.z.value != 0) || (open && pot.z),
        // An isolated box is a stacking context at level 0 itself.
        .level0 = paint_order_own_level0(own) || child.isolated || (open && !own.positioned && pot.level0),
        .ordered = false,
    };
}

// paint_order.rs:108-128
struct bool_list paint_order_decide(struct paint_order_own_potentials_pair_list children) {
    struct bool_list out = {};
    // Whether an earlier sibling is positioned, stacks, is isolated or leaks; and whether one leaks.
    bool layered = false, leaked = false;
    EACH (pair, children) {
        struct paint_order_own own = pair->first;
        struct potentials pot = pair->second;
        if (own.outside) {
            PUSH(&out, false);
            continue;
        }
        bool plain = !own.stacks;
        bool is_static = !own.positioned;
        bool isolated =
            plain && (pot.z || (is_static && pot.level0 && (layered || leaked)) || (is_static && leaked));
        bool leaks = is_static && plain && !isolated && pot.level0;
        layered = layered || own.positioned || own.stacks || isolated || leaks;
        leaked = leaked || leaks;
        PUSH(&out, isolated);
    }
    return out;
}

// paint_order.rs:133-140
int64_t paint_order_rank(struct paint_order_own own, bool isolated) {
    if (own.z.some && own.z.value != 0)
        return 2 * (int64_t)own.z.value;
    if (own.outside)
        return 0;
    if (own.positioned || own.stacks || isolated)
        return 1;
    return 0;
}

// paint_order.rs:155-165
struct paint_order_placed_list paint_order_place(struct paint_order_own_potentials_pair_list children) {
    struct bool_list isolated = paint_order_decide(children);
    struct paint_order_placed_list out = {};
    for (uint32_t i = 0; i < children.count; i++) {
        struct paint_order_own own = children.at[i].first;
        struct paint_order_placed placed = {
            .isolated = isolated.at[i],
            .rank = paint_order_rank(own, isolated.at[i]),
            .policy = own.policy,
        };
        PUSH(&out, placed);
    }
    return out;
}

// paint_order.rs:172-198
struct paint_order_placed_list paint_order_place_by_order(
    struct paint_order_own_potentials_pair_list children) {
    struct size_list sorted = {};
    for (uint32_t i = 0; i < children.count; i++) {
        size_t index = i;
        PUSH(&sorted, index);
    }
    SORT_WITH(&sorted, paint_order_by_order, &children);
    struct paint_order_own_potentials_pair_list list = {};
    for (uint32_t i = 0; i < sorted.count; i++)
        PUSH(&list, children.at[sorted.at[i]]);
    struct paint_order_placed_list placed = paint_order_place(list);
    struct paint_order_placed_list out = {};
    for (uint32_t i = 0; i < children.count; i++)
        PUSH(&out, ((struct paint_order_placed){}));
    for (uint32_t i = 0; i < sorted.count; i++)
        out.at[sorted.at[i]] = placed.at[i];

    struct paint_order_level_list pairs = {};
    for (uint32_t i = 0; i < children.count; i++) {
        struct paint_order_level pair = {out.at[i].rank, children.at[i].first.order};
        PUSH(&pairs, pair);
    }
    struct paint_order_level_list levels = {};
    for (uint32_t i = 0; i < pairs.count; i++)
        PUSH(&levels, pairs.at[i]);
    struct paint_order_level zero = {0, 0};
    PUSH(&levels, zero);
    SORT(&levels, paint_order_level_compare);
    DEDUP(&levels, paint_order_level_compare);

    int64_t zero_at = paint_order_level_at(&levels, zero);
    for (uint32_t i = 0; i < out.count; i++) {
        struct paint_order_placed *item = &out.at[i];
        bool from_z = (item->rank & 1) == 0 && item->rank != 0;
        int64_t step = paint_order_level_at(&levels, pairs.at[i]) - zero_at;
        item->rank = step == 0 ? 0 : 2 * step + (from_z ? 0 : 1);
    }
    return out;
}

// paint_order.rs:201-203
bool paint_order_button_policy(struct slice style, bool disabled) {
    return slice_ends(style, TEXT("glass")) || (disabled && !slice_in(style, "bordered", "gray"));
}
