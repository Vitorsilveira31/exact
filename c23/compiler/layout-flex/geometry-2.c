// layout/flex/src/geometry.rs
#include "layout-flex.h"

// geometry.rs:368-370
bool container_stretches_definitely(const struct container *self, size_t axis) {
    return axis == 1 || self->definite.at[0];
}

// geometry.rs:374-380
bool container_fits_widest_item(const struct container *self, const struct style_box_style *s,
                                const struct constraint_space *space) {
    return self->main == 1 && !self->inner.at[0].some && space->available.at[0].kind == AVAILABLE_MAX_CONTENT
           && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB;
}

// geometry.rs:381-391
struct layout_unit container_used_inner(const struct container *self, size_t axis,
                                        struct layout_unit content) {
    struct layout_unit edge = self->metrics.edges.at[axis];
    struct layout_unit target;
    if (self->inner.at[axis].some)
        target = self->inner.at[axis].value;
    else
        target = layout_unit_sub_sub(
            box_metrics_clamp(&self->metrics, axis, layout_unit_add_add(content, edge)), edge);
    if (axis == 1)
        return content_block_limits_apply(
            self->content_limits, target, content,
            layout_unit_sub_sub(self->metrics.min.at[1], self->metrics.edges.at[1]));
    return target;
}

// geometry.rs:392-403
struct inline_transfer_option container_inline_transfer(const struct container *self,
                                                        const struct style_box_style *style) {
    struct box_metrics metrics = self->metrics;
    struct layout_unit_option block = {};
    if (self->inner.at[1].some)
        block = (struct layout_unit_option){
            true, layout_unit_add_add(self->inner.at[1].value, metrics.edges.at[1])};
    struct layout_unit_x2 limits = {
        .at = {metrics.min.at[1], metrics.max.at[1].some ? metrics.max.at[1].value : LAYOUT_UNIT_MAX}};
    if (!metrics.ratio.some)
        return (struct inline_transfer_option){};
    return (struct inline_transfer_option){
        true, inline_transfer_new(style, metrics.ratio.value, metrics.edges, block, limits)};
}

// geometry.rs:439-441
struct layout_unit_option_x2 container_basis(const struct container *self) {
    struct layout_unit_option inner0 =
        self->definite.at[0] ? self->inner.at[0] : (struct layout_unit_option){};
    return (struct layout_unit_option_x2){.at = {inner0, self->block_basis}};
}

// geometry.rs:443-446
struct layout_unit_option_x2 container_item_basis(const struct container *self, bool orthogonal) {
    struct layout_unit_option block = self->block_basis;
    if (!block.some && orthogonal)
        block = container_orthogonal_room(self);
    return (struct layout_unit_option_x2){.at = {self->inner.at[0], block}};
}

// geometry.rs:447-453
struct size_x2 container_sides(const struct container *self, size_t axis) {
    struct size_x2 sides = writing_axis_sides(self->writing, axis);
    if (self->reverse.at[axis])
        SWAP(&sides.at[0], &sides.at[1]);
    return sides;
}

// geometry.rs:471-473
struct bool_x2 container_physical_reverse(const struct container *self) {
    return (struct bool_x2){.at = {self->reverse.at[geometry_physical(0, self->writing)],
                                   self->reverse.at[geometry_physical(1, self->writing)]}};
}

// geometry.rs:476-481
enum solver layout_flex_geometry_solver(const struct style_box_style *s) {
    if (s->display == STYLE_DISPLAY_TABLE_ROW || s->display == STYLE_DISPLAY_TABLE_CELL)
        return SOLVER_TABLE;
    return style_display_child_solver(s->display);
}

// geometry.rs:496-502
struct source_order source_order_default(void) {
    return (struct source_order){.kind = SOURCE_ORDER_INLINE};
}

// geometry.rs:526-531
size_t source_order_len(const struct source_order *self) {
    if (self->kind == SOURCE_ORDER_INLINE)
        return (size_t)(uint8_t)(self->inline_.len - self->inline_.head);
    return self->heap.items.count - self->heap.head;
}

// geometry.rs:533-535
bool source_order_is_empty(const struct source_order *self) {
    return source_order_len(self) == 0;
}

// geometry.rs:404-438
bool container_set_intrinsic_inline(struct container *self, const struct style_box_style *style,
                                    struct layout_unit border, const struct constraint_space *space,
                                    const struct calc_table *calc, enum unit_diagnostic *error) {
    struct box_metrics metrics = self->metrics;
    bool automatic = !space->ignore_own_size.at[1] && !self->inner.at[1].some;
    // An intrinsic fit already transferred the block limits before resolving the preference. It can be
    // smaller than that minimum.
    struct layout_unit inline_size = border;
    if (automatic && !style_box_style_uses_intrinsic_keyword(style, 0))
        inline_size =
            box_metrics_clamp(&metrics, 0, box_metrics_constrain_ratio_inline(&metrics, style, border));
    self->inner.at[0] = (struct layout_unit_option){
        true, layout_unit_sub_sub(box_metrics_clamp(&metrics, 0, inline_size), metrics.edges.at[0])};
    struct layout_unit_option fitted = box_metrics_fit_inner_block(&metrics, style, space, self->inner);
    struct layout_unit_option block = fitted;
    if (!fitted.some && automatic) {
        struct layout_unit_option ratio = box_metrics_ratio(&metrics, style, 1, inline_size);
        block = (struct layout_unit_option){};
        if (ratio.some)
            block = (struct layout_unit_option){
                true, layout_unit_sub_sub(box_metrics_clamp(&metrics, 1, ratio.value), metrics.edges.at[1])};
    }
    if (block.some) {
        if (automatic)
            self->ratio_axis = (struct size_option){true, 1};
        self->inner.at[1] = (struct layout_unit_option){true, block.value};
        self->block_basis = (struct layout_unit_option){true, block.value};
        self->definite.at[1] = true;
    }
    struct layout_unit_x2 gap;
    if (!geometry_gaps(style, container_item_basis(self, false), calc, &gap, error))
        return false;
    self->gap = gap;
    return true;
}

// geometry.rs:537-555
void source_order_push_back(struct source_order *self, struct node_key node, size_t hint) {
    if (self->kind == SOURCE_ORDER_INLINE) {
        if (self->inline_.len < 4) {
            self->inline_.items.at[self->inline_.len++] = node;
        } else {
            uint32_t cap = hint > 8 ? (uint32_t)hint : 8;
            struct node_key_list vec = {allocate(cap * sizeof(struct node_key)), 0, cap};
            for (uint8_t i = self->inline_.head; i < self->inline_.len; i++)
                PUSH(&vec, self->inline_.items.at[i]);
            PUSH(&vec, node);
            *self = (struct source_order){.kind = SOURCE_ORDER_HEAP, .heap = {vec, 0}};
        }
    } else {
        PUSH(&self->heap.items, node);
    }
}

// geometry.rs:507-514
struct source_order source_order_from_scratch(struct node_key_list items) {
    items.count = 0;
    if (items.room > 0)
        return (struct source_order){.kind = SOURCE_ORDER_HEAP, .heap = {items, 0}};
    return source_order_default();
}

// geometry.rs:516-524
struct node_key_list source_order_take_scratch(struct source_order *self, size_t max_cap) {
    struct source_order taken = TAKE(self);
    if (taken.kind == SOURCE_ORDER_HEAP && taken.heap.items.room <= max_cap) {
        taken.heap.items.count = 0;
        return taken.heap.items;
    }
    return (struct node_key_list){};
}

// geometry.rs:557-578
struct node_key_option source_order_pop_front(struct source_order *self) {
    if (self->kind == SOURCE_ORDER_INLINE) {
        if (self->inline_.head < self->inline_.len)
            return (struct node_key_option){true, self->inline_.items.at[self->inline_.head++]};
        return (struct node_key_option){};
    }
    if (self->heap.head < self->heap.items.count)
        return (struct node_key_option){true, self->heap.items.at[self->heap.head++]};
    return (struct node_key_option){};
}

// geometry.rs:454-470
struct layout_point container_point(const struct container *self, struct i64_x2 pos,
                                    struct layout_unit_x2 child, struct layout_unit_x2 inner) {
    struct layout_unit_x4 p = geometry_side_array(self->metrics.padding);
    struct layout_unit_x4 b = geometry_side_array(self->metrics.border);
    struct layout_unit coords[2];
    for (size_t a = 0; a < 2; a++) {
        size_t start = writing_axis_sides(self->writing, a).at[0];
        int64_t v = self->reverse.at[a] ? (int64_t)layout_unit_raw(inner.at[a]) - pos.at[a]
                                              - (int64_t)layout_unit_raw(child.at[a])
                                        : pos.at[a];
        coords[a] =
            geometry_unit(v + (int64_t)layout_unit_raw(p.at[start]) + (int64_t)layout_unit_raw(b.at[start]));
    }
    return (struct layout_point){.x = coords[geometry_physical(0, self->writing)],
                                 .y = coords[geometry_physical(1, self->writing)]};
}
