// layout/flex/src/layout/cold.rs
#include "../layout-flex.h"

// The first entry of the ordered map, removed, or none.
static struct node_key_option ordered_pop_first(struct i32_size_pair_node_key_map *map) {
    if (!map->count)
        return (struct node_key_option){};
    struct node_key node = map->at[0].value;
    REMOVE(map, 0, 1);
    return (struct node_key_option){true, node};
}

// cold.rs:7-22
struct node_key_option layout_pop_next_ordered_item(struct layout *self) {
    bool negative_order =
        self->extras && self->extras->ordered.count && self->extras->ordered.at[0].key.first < 0;
    if (negative_order)
        return ordered_pop_first(&layout_extras(self)->ordered);
    struct node_key_option node = source_order_pop_front(&self->in_source_order);
    if (node.some || !self->extras)
        return node;
    return ordered_pop_first(&self->extras->ordered);
}

// cold.rs:25-90
struct frame_step layout_ask_place(struct layout *self, const struct step_context *ctx,
                                   const struct style_box_style *parent, struct layout_unit line_cross) {
    size_t b = 1 - self->c.main;
    struct item_item *item = &self->items.at[self->i];
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, item->node);
    if (item->quirks_bound) {
        // The container's limits can clamp the measured height in
        // either direction. The leaf needs the unclamped preference
        // to apply both limits again against the packed line.
        item->cross = item->metrics.size.at[1];
        item->metrics.min.at[1] = item->metrics.edges.at[1];
        item->metrics.max.at[1] = (struct layout_unit_option){};
    }
    struct layout_unit_option fit = {};
    if (item->stretch_bound)
        fit = (struct layout_unit_option){true, item_item_fit_line_limits(item, style, &self->c, line_cross)};
    bool ratio_content_floor =
        item_item_uses_ratio_content_floor(item, style) && !leaf_sizing_is_replaced(style->leaf_sizing);
    // If the line already fits the measured item, its content must
    // keep the percentage basis that produced that measurement.
    bool measured_auto = parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP || !self->c.inner.at[b].some;
    bool unchanged =
        item->axis == 0 && layout_unit_equal(item_item_stretched(item, &self->c, line_cross), item->natural);
    bool unchanged_fit = unchanged && measured_auto && (ratio_content_floor || item->cross.some);
    bool adjusted = b == 1 && content_block_limits_any(self->c.content_limits);
    if (self->c.inner.at[1].some && unchanged && !measured_auto && adjusted)
        line_cross = self->c.inner.at[1].value;
    struct layout_unit_bool_pair_option stretch = {};
    if (item->stretch && !unchanged_fit)
        stretch = (struct layout_unit_bool_pair_option){
            true, {line_cross, measured_auto || container_stretches_definitely(&self->c, b)}};
    self->phase.kind = LAYOUT_PHASE_PLACE_ANSWER;
    struct job_question question =
        item_item_layout_question(item, style, &self->c, self->space.env, self->targets.at[self->i].size,
                                  stretch, false, ratio_content_floor);
    if (question.kind.kind == QUESTION_KIND_LAYOUT) {
        struct constraint_space *space = &question.kind.layout;
        space->stretch_fit.at[1 - item->axis] = fit;
        bool refitted = b == 0 && item->axis == 1 && parent->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
                        && !layout_unit_equal(item_item_stretched(item, &self->c, line_cross), item->natural);
        space->ignore_own_size.at[1] |= refitted && natural_wraps_as_column(style);
        // As in Chromium, the rows of a grid that its maximum height cut keep their sizes
        // only while the grid keeps its width.
        space->ignore_own_bounds.at[1] |= refitted && stretch.some && style->display == STYLE_DISPLAY_GRID
                                          && !length_value_is_auto(style->max_size.at[1]);
        if (item->quirks_bound) {
            // A preferred percentage keeps its original basis.
            space->percent_basis.at[1] = (struct layout_unit_option){true, line_cross};
            space->ignore_own_size.at[1] |= length_value_is_percentage(style->size.at[1]);
        }
    }
    return (struct frame_step){.kind = FRAME_STEP_ASK, .ask = question};
}

// cold.rs:94-123
void layout_position(struct layout *self, struct node_key node, const struct step_context *ctx,
                     const struct style_box_style *parent) {
    const struct container *c = &self->c;
    size_t a = c->main;
    size_t b = 1 - a;
    struct static_alignment_x2 sides = {{STATIC_ALIGNMENT_NEAR, STATIC_ALIGNMENT_NEAR}};
    sides.at[geometry_physical(a, c->writing)] =
        packing_static_alignment(packing_justify(parent->justify_content, c->flex_reverse.at[a]),
                                 c->flex_reverse.at[a], c->reverse.at[a]);
    enum style_align_items alignment =
        style_box_style_alignment_in(ctx->tree->style(ctx->tree->self, node), parent);
    switch (alignment) {
    case STYLE_ALIGN_ITEMS_BASELINE:
        alignment = STYLE_ALIGN_ITEMS_START;
        break;
    case STYLE_ALIGN_ITEMS_LAST_BASELINE:
        alignment = STYLE_ALIGN_ITEMS_END;
        break;
    default:
        break;
    }
    sides.at[geometry_physical(b, c->writing)] = packing_static_alignment(
        alignment_cross_packing(alignment, c->flex_reverse.at[b]), c->flex_reverse.at[b], c->reverse.at[b]);
    struct out_of_flow entry = {
        .node = node,
        .static_position =
            {
                .x = layout_unit_add_add(c->metrics.padding.left, c->metrics.border.left),
                .y = layout_unit_add_add(c->metrics.padding.top, c->metrics.border.top),
            },
        .static_writing = c->writing,
        .static_rect = {true, {.size = types_physical_size(c->writing, layout_inner(self)), .align = sides}},
    };
    PUSH(&layout_extras(self)->pending_oof, entry);
    self->i++;
}

// cold.rs:127-141
bool layout_forward_descendant(struct layout *self, const struct step_context *ctx) {
    struct placed_child_option last_option = child_list_get(&self->placed, child_list_len(&self->placed) - 1);
    if (!last_option.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    struct placed_child last = last_option.value;
    const struct fragment *child = fragment_arena_borrow(ctx->arena, last.fragment);
    struct out_of_flow_list list = out_of_flows_deref(&child->out_of_flow);
    if (self->descendants >= list.count)
        return false;
    struct out_of_flow forwarded =
        out_of_flow_forwarded(list.at[self->descendants], last.offset, child, ctx->tree);
    PUSH(&layout_extras(self)->pending_oof, forwarded);
    self->descendants++;
    return true;
}

// cold.rs:145-215
struct frame_step_option layout_resolve_positioned(struct layout *self, const struct step_context *ctx,
                                                   const struct style_box_style *parent) {
    struct flex_extras *extras = self->extras;
    if (!extras || !positioned_box_waiting(extras->position)) {
        struct out_of_flow *popped = extras ? POP_FRONT(&extras->pending_oof) : nullptr;
        if (!popped) {
            self->phase.kind = LAYOUT_PHASE_FINISH;
            return (struct frame_step_option){};
        }
        struct out_of_flow entry = *popped;
        const struct style_box_style *child = ctx->tree->style(ctx->tree->self, entry.node);
        if (!self->space.layout_root && !entry.containing_block.some
            && !style_box_style_contains_positioned(parent, child->position)) {
            PUSH(&layout_extras(self)->oof, entry);
            return (struct frame_step_option){};
        }
        struct positioning_container_layout_sides_pair containing =
            positioned_box_containing_block(entry, parent, self->c.metrics.border, layout_border_size(self));
        struct positioned_box position;
        enum unit_diagnostic error;
        if (!positioned_box_new_with_clearance(entry, layout_flex_geometry_solver(child), containing.first,
                                               containing.second, self->space.env, ctx->tree, &position,
                                               &error))
            return (struct frame_step_option){true, frame_step_from_unit_diagnostic(error)};
        positioned_box_install(position, &layout_extras(self)->position);
    }
    struct positioned_step step = positioned_box_step(layout_extras(self)->position, ctx);
    if (step.kind == POSITIONED_STEP_ASK)
        return (struct frame_step_option){true, {.kind = FRAME_STEP_ASK, .ask = step.ask}};
    struct fragment_id id = step.place.first;
    struct layout_point offset = step.place.second;
    const struct fragment *f = fragment_arena_borrow(ctx->arena, id);
    struct layout_rect overflow = fragment_overflow_for_parent(f, ctx->tree->style(ctx->tree->self, f->node));
    bool oof_empty = out_of_flows_deref(&f->out_of_flow).count == 0;
    if (style_box_style_is_scroll_container(parent)) {
        struct layout_rect port = style_box_style_scrollport(parent, layout_border_size(self));
        struct bool_x2 axes = layout_scroll_axes(self);
        scroll_content_include_reachable(&self->bounds, overflow, offset, port, axes);
    } else {
        scroll_content_include(&self->bounds, overflow, offset);
    }
    struct placed_child placed = {.offset = offset, .fragment = id};
    child_list_push(&self->placed, ctx->arena, placed);
    if (oof_empty) {
        self->phase.kind = LAYOUT_PHASE_RESOLVE_POSITIONED;
    } else {
        self->descendants = 0;
        self->phase.kind = LAYOUT_PHASE_POSITIONED_DESCENDANTS;
    }
    return (struct frame_step_option){};
}
