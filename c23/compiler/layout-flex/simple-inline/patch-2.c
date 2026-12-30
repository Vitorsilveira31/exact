// layout/flex/src/simple_inline/patch.rs
#include "../layout-flex.h"

static bool flex_patch_read_boxes(const struct flex_patch *self, const struct child_list *list,
                                  struct item_box_list *boxes);
static bool flex_patch_follow_lines(const struct flex_patch *self,
                                    struct child_list_ref_item_box_list_pair arg1, struct size_range at,
                                    struct i64_x2 arg3, struct patch_lines *lines);

// Whether `dirty` holds the index `i`.
static bool dirty_has(struct size_list dirty, size_t i) {
    for (uint32_t k = 0; k < dirty.count; k++)
        if (dirty.at[k] == i)
            return true;
    return false;
}

// patch.rs:421-447
void flex_patch_place(const struct flex_patch *self, struct child_list *list, size_t i, struct patched item,
                      struct layout_point offset, struct cold_context *cold) {
    const struct fragment_arena *arena = self->ctx->arena;
    if (self->serial.some) {
        struct node_key ch = self->info->children.at[i];
        const struct style_box_style *cs = self->ctx->tree->style(self->ctx->tree->self, ch);
        struct node_key_solver_u64_triple parent = {self->m.node, SOLVER_FLEX, self->serial.value};
        struct node_key_solver_u64_triple child = {ch, style_display_child_solver(cs->display), item.run};
        struct cold_obs obs = cold_obs_layout(parent, child, item.id);
        // A line can have given the item its width and its height.
        bool ineligible =
            self->m.a == 0
            && (!length_value_is_auto(cs->flex_basis) || length_value_is_auto_or_intrinsic(cs->size.at[0])
                || fragment_arena_space(arena, fragment_arena_borrow(arena, item.id)->key.first)
                       .fixed.at[1]
                       .some);
        obs.ineligible = ineligible;
        cold_context_record_obs(cold, obs);
    }
    struct placed_child placed = {.offset = offset, .fragment = item.id};
    child_list_replace(list, arena, i, placed);
}

// patch.rs:449-455
bool flex_patch_fits(const struct flex_patch *self, const struct patched *item, struct layout_point offset,
                     struct layout_unit height) {
    struct layout_size size = {self->width, height};
    return cold_child_rect_fits_in_box(item->overflow, offset, size);
}

// patch.rs:457-489
struct fragment_id_option flex_patch_finish(struct flex_patch self, struct child_list list,
                                            struct layout_unit height, struct baselines baselines,
                                            struct layout_rect_option overflow, uint32_t touched,
                                            struct cold_context *cold, struct job_budget *budget) {
    uint64_t units = (uint64_t)touched * 4 + 4;
    job_budget_charge(budget, units > UINT32_MAX ? UINT32_MAX : (uint32_t)units);
    struct layout_size size = {self.width, height};
    struct fragment frag = fragment_default();
    frag.node = self.m.node;
    frag.size = size;
    frag.overflow = overflow.some ? overflow.value : cold_child_border_box(size);
    frag.proof = HEIGHT_PROOF_MEASURED;
    frag.padding = types_physical_sides(self.m.c_pad);
    frag.border = self.m.c_border;
    frag.baselines = baselines;
    frag.children = list;
    const struct fragment_arena *arena = self.ctx->arena;
    struct fragment_id id = fragment_arena_insert_box(arena, self.key, self.space, self.info, frag);
    if (self.serial.some)
        cold_context_set_last_serial(cold, self.serial.value);
    return (struct fragment_id_option){true, id};
}

// patch.rs:492-519
// Reads the `boxes` of the items of `list`. `None` unless they have their own heights.
static bool flex_patch_read_boxes(const struct flex_patch *self, const struct child_list *list,
                                  struct item_box_list *boxes) {
    const struct fragment_arena *arena = self->ctx->arena;
    struct layout_tree *tree = self->ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct placed_child_list placed = child_list_iter(list);
    struct node_key_list kids = self->info->children;
    for (uint32_t i = 0; i < placed.count && i < kids.count && i < boxes->count; i++) {
        struct node_key ch = kids.at[i];
        const struct style_box_style *cs = tree->style(tree->self, ch);
        bool auto_margin = false;
        for (size_t side = 0; side < 4; side++)
            auto_margin |= length_value_is_auto(cs->margin.at[side]);
        if (cs->flex_grow > 0.f || auto_margin)
            return false;
        const struct fragment *f = fragment_arena_borrow(arena, placed.at[i].fragment);
        struct layout_unit height = f->size.height;
        struct layout_rect overflow = fragment_overflow_for_parent(f, cs);
        int64_t outer = layout_unit_raw(height);
        if (!resolve_all_zero_edges(&cs->margin)) {
            struct layout_unit_option basis = self->m.item_basis.at[0];
            struct layout_unit_option_x4 bases = {.at = {basis, basis, basis, basis}};
            struct layout_unit_option_x4 resolved;
            enum unit_diagnostic error;
            if (!resolve_lengths_4(cs->margin, bases, calc, &resolved, &error))
                return false;
            struct layout_unit_option top = resolved.at[0], bottom = resolved.at[2];
            outer += (int64_t)layout_unit_raw(top.some ? top.value : LAYOUT_UNIT_ZERO)
                     + (int64_t)layout_unit_raw(bottom.some ? bottom.value : LAYOUT_UNIT_ZERO);
        }
        boxes->at[i] =
            (struct item_box){.outer = outer, .overflow = overflow, .shrinks = cs->flex_shrink > 0.f};
    }
    return true;
}

// patch.rs:523-548
// Takes the items of `list` at `at`, with these `boxes`, into `lines`, for a column of the height
// `inner`. `None` unless they stand on the lines that their own heights break into.
static bool flex_patch_follow_lines(const struct flex_patch *self,
                                    struct child_list_ref_item_box_list_pair arg1, struct size_range at,
                                    struct i64_x2 arg3, struct patch_lines *lines) {
    bool wraps = self->s->flex_wrap == STYLE_FLEX_WRAP_WRAP;
    struct placed_child_list placed = child_list_iter(arg1.first);
    int64_t inner = arg3.at[0], gap = arg3.at[1];
    for (size_t i = at.start; i < at.end && i < placed.count && i < arg1.second.count; i++) {
        const struct placed_child *p = &placed.at[i];
        const struct item_box *item = &arg1.second.at[i];
        scroll_content_include(&lines->bounds, item->overflow, p->offset);
        bool fits = lines->used + item->outer <= inner;
        if (wraps && lines->above.some
            && ((layout_unit_compare(p->offset.y, lines->above.value) > 0) != fits))
            return false;
        if (wraps && !fits) {
            lines->used = 0;
            lines->shrinks = false;
        }
        lines->used += item->outer + gap;
        lines->shrinks |= item->shrinks;
        if (lines->shrinks && lines->used - gap >= inner)
            return false;
        lines->above = (struct layout_unit_option){true, p->offset.y};
    }
    return true;
}

// patch.rs:550-693
struct fragment_id_option flex_patch_column(struct flex_patch self, struct child_list list,
                                            struct size_list dirty, struct cold_context *cold,
                                            struct job_budget *budget) {
    const struct step_context *ctx = self.ctx;
    const struct container_metrics *m = &self.m;
    struct node_key_list kids = self.info->children;
    struct layout_unit old_h = self.old_h;
    struct layout_unit_option height = m->c_inner.at[1];
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    bool wraps = self.s->flex_wrap == STYLE_FLEX_WRAP_WRAP;
    struct item_box few[16] = {};
    struct item_box_list boxes = {};
    if (kids.count <= 16) {
        boxes = (struct item_box_list){few, kids.count, 0};
    } else {
        for (uint32_t i = 0; i < kids.count; i++)
            PUSH(&boxes, (struct item_box){});
    }
    struct patch_lines lines = patch_lines_default();
    struct i64_x2 room = {};
    if (height.some) {
        struct layout_unit inner = height.value;
        if (self.s->justify_content != STYLE_JUSTIFY_CONTENT_NORMAL
            && self.s->justify_content != STYLE_JUSTIFY_CONTENT_FLEX_START)
            return (struct fragment_id_option){};
        struct layout_unit gap;
        enum unit_diagnostic error;
        if (!layout_flex_geometry_used_gap(self.s->gap.at[1], m->item_basis.at[1], calc, &gap, &error))
            return (struct fragment_id_option){};
        room = (struct i64_x2){{layout_unit_raw(inner), layout_unit_raw(gap)}};
        if (!flex_patch_read_boxes(&self, &list, &boxes))
            return (struct fragment_id_option){};
        struct child_list_ref_item_box_list_pair before = {&list, boxes};
        if (!flex_patch_follow_lines(&self, before, (struct size_range){0, dirty.at[0]}, room, &lines))
            return (struct fragment_id_option){};
        struct size_range after = {dirty.at[0], kids.count};
        struct patch_lines discarded = lines;
        if (!flex_patch_follow_lines(&self, before, after, room, &discarded))
            return (struct fragment_id_option){};
    }
    size_t last = dirty.at[dirty.count - 1];
    // What the items above on the same line grew by.
    struct layout_unit cum_dy = LAYOUT_UNIT_ZERO;
    struct baselines baselines = self.old_bl;
    struct layout_unit_option above = {};
    size_t i = dirty.at[0];
    while (i <= last || (wraps && !layout_unit_equal(cum_dy, LAYOUT_UNIT_ZERO) && i < kids.count)) {
        struct placed_child_option old_opt = child_list_get(&list, i);
        if (!old_opt.some)
            return (struct fragment_id_option){};
        struct placed_child old = old_opt.value;
        if (wraps && above.some && layout_unit_compare(old.offset.y, above.value) <= 0)
            cum_dy = LAYOUT_UNIT_ZERO;
        above = (struct layout_unit_option){true, old.offset.y};
        struct layout_point offset = old.offset;
        offset.y = layout_unit_add_add(offset.y, cum_dy);
        if (!dirty_has(dirty, i)) {
            if (!layout_unit_equal(cum_dy, LAYOUT_UNIT_ZERO))
                child_list_replace(&list, ctx->arena, i,
                                   (struct placed_child){.offset = offset, .fragment = old.fragment});
            i++;
            continue;
        }
        struct node_key ch = kids.at[i];
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (!patch_patchable(cs, &cinfo) || style_box_style_has_stretch_size(cs)
            || style_box_style_uses_intrinsic_keyword(cs, 0)
            || (length_value_is_auto(cs->size.at[0])
                && (wraps
                    || !(style_box_style_alignment_in(cs, self.s) == STYLE_ALIGN_ITEMS_STRETCH
                         || style_box_style_alignment_in(cs, self.s) == STYLE_ALIGN_ITEMS_NORMAL)))
            || !length_value_is_auto(cs->flex_basis)
            || !(length_value_is_auto(cs->min_size.at[1]) || length_value_is_zero_px(cs->min_size.at[1])))
            return (struct fragment_id_option){};
        const struct fragment *of = fragment_arena_borrow(ctx->arena, old.fragment);
        struct space_id old_space_id = of->key.first;
        struct layout_size old_size = of->size;
        struct constraint_space old_space = fragment_arena_space(ctx->arena, old_space_id);
        struct constraint_space child_space = constraint_space_default();
        child_space.writing = (struct writing){};
        child_space.env = self.space->env;
        child_space.new_formatting_context = true;
        child_space.percent_basis = m->item_basis;
        child_space.fixed.at[0] = old_space.fixed.at[0];
        child_space.available.at[0] = old_space.available.at[0];
        child_space.ignore_own_size.at[0] = old_space.ignore_own_size.at[0];
        if (!length_value_is_auto(cs->size.at[1])) {
            struct layout_unit_x4 pad;
            enum unit_diagnostic error;
            if (!resolve_nonneg_edges(&cs->padding, m->item_basis.at[0], calc, &pad, &error))
                return (struct fragment_id_option){};
            struct layout_unit_x2 edges = patch_padding_box_edges(pad, cs->border);
            struct layout_unit edge1 = edges.at[1];
            struct layout_unit_option_option fixed = geometry_resolve_border_axis(
                cs->size.at[1], (struct layout_unit_option){}, cs->box_sizing, edge1, calc);
            if (!fixed.some || !fixed.value.some)
                return (struct fragment_id_option){};
            struct layout_unit fixed_h = fixed.value.value;
            child_space.fixed.at[1] = (struct layout_unit_definite_pair_option){
                .some = true, .value = {.first = fixed_h, .second = {true}}};
            child_space.available.at[1] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = fixed_h};
        } else if (m->c_definite.at[1] && support_reads_incoming_percent(ctx, cold, ch, 1, true)) {
            return (struct fragment_id_option){};
        }
        struct patched_option lay =
            flex_patch_lay_out(&self, (struct node_key_node_info_ref_pair){ch, &cinfo}, &child_space,
                               old.fragment, old_size.width, cold, budget);
        if (!lay.some)
            return (struct fragment_id_option){};
        struct patched item = lay.value;
        cum_dy = layout_unit_sub_sub(layout_unit_add_add(cum_dy, item.size.at[1]), old_size.height);
        boxes.at[i].outer += (int64_t)layout_unit_raw(layout_unit_sub_sub(item.size.at[1], old_size.height));
        boxes.at[i].overflow = item.overflow;
        struct layout_unit new_h = layout_unit_add_add(old_h, cum_dy);
        if (!height.some
            && (layout_unit_compare(new_h, m->c_edges.at[1]) < 0
                || !flex_patch_fits(&self, &item, offset, new_h)))
            return (struct fragment_id_option){};
        if (i == 0)
            baselines.first = (struct layout_unit_option){
                true, layout_unit_add_add(offset.y, item.baselines.first.some ? item.baselines.first.value
                                                                              : item.size.at[1])};
        if (i + 1 == kids.count)
            baselines.last = (struct layout_unit_option){
                true, layout_unit_add_add(offset.y, item.baselines.last.some ? item.baselines.last.value
                                                                             : item.size.at[1])};
        flex_patch_place(&self, &list, i, item, offset, cold);
        i++;
    }
    child_list_shift_y_from(&list, ctx->arena, i, cum_dy);
    if (last + 1 < kids.count && baselines.last.some)
        baselines.last.value = layout_unit_add_add(baselines.last.value, cum_dy);
    struct layout_unit new_h;
    struct layout_rect_option overflow = {};
    if (height.some) {
        struct size_range rest = {dirty.at[0], kids.count};
        if (!flex_patch_follow_lines(&self, (struct child_list_ref_item_box_list_pair){&list, boxes}, rest,
                                     room, &lines))
            return (struct fragment_id_option){};
        struct layout_size size = {self.width, old_h};
        new_h = old_h;
        overflow = (struct layout_rect_option){true, scroll_content_border_overflow(lines.bounds, size)};
    } else if (layout_unit_compare(cum_dy, LAYOUT_UNIT_ZERO) < 0
               && !fragment_arena_holds_overflow(ctx->arena, tree, &list,
                                                 layout_unit_add_add(old_h, cum_dy))) {
        return (struct fragment_id_option){};
    } else {
        new_h = layout_unit_add_add(old_h, cum_dy);
    }
    return flex_patch_finish(self, list, new_h, baselines, overflow, (uint32_t)dirty.count, cold, budget);
}
