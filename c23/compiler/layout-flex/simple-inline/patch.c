// layout/flex/src/simple_inline/patch.rs
#include "../layout-flex.h"

static bool patch_earlier_layout(struct simple_item *it, const struct node_info *info, size_t idx,
                                 const struct constraint_space *child_space, struct fragment_id_option prev,
                                 const struct step_context *ctx, struct cold_context *cold,
                                 struct fragment_id *out, struct fragment_id_option *error);

// patch.rs:15-39
// The item's layout in `child_space` from its container's previous layout or the cache. Without
// one, its layout in that previous layout.
static bool patch_earlier_layout(struct simple_item *it, const struct node_info *info, size_t idx,
                                 const struct constraint_space *child_space, struct fragment_id_option prev,
                                 const struct step_context *ctx, struct cold_context *cold,
                                 struct fragment_id *out, struct fragment_id_option *error) {
    struct node_key ch = it->node;
    if (!prev.some && !cold_context_has_cache(cold, ch)) {
        *error = (struct fragment_id_option){};
        return false;
    }
    struct fragment_id_size_pair_option slot = {};
    if (prev.some)
        slot = (struct fragment_id_size_pair_option){true, {prev.value, idx}};
    struct fragment_id_bool_pair reused;
    if (!cold_context_reuse_child(cold, ctx, slot, (struct node_key_node_info_ref_pair){ch, info},
                                  child_space, &reused, error))
        return false;
    if (reused.second)
        simple_item_set_obs_reused_prev(it, true);
    bool taken = !reused.second || cold->prev_holds_taken;
    cold->answers_taken += taken;
    simple_item_set_holds_taken_answer(it, taken);
    simple_item_set_given(it, child_space);
    it->obs_serial = 0;
    *out = reused.first;
    return true;
}

// patch.rs:46-112
struct fragment_id_option patch_resolve_flex_child_container(
    struct simple_item *it, size_t idx, const struct constraint_space *child_space,
    struct fragment_id_option prev, struct fragment_id_option again, const struct step_context *ctx,
    const struct calc_table *calc, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    struct node_key ch = it->node;
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ch);
    if (!child_space->fixed.at[1].some && natural_breaks_by_percentage(ctx->tree, &info, calc))
        return (struct fragment_id_option){};
    simple_item_set_obs_reused_prev(it, false);
    if (again.some && cold_context_recording_obs(cold)) {
        // Kept even when an earlier turn has the answer below: a later resize that leaves
        // this width as it is asks the item's content height again.
        cold_context_keep_layout(cold, ch, style_display_child_solver(it->child_display), again.value);
        cold_context_note_measured(cold, again.value, it->obs_serial);
    }
    struct fragment_id_option child_prev = again;
    if (prev.some || cold_context_has_caches(cold)) {
        struct fragment_id found;
        struct fragment_id_option earlier;
        if (patch_earlier_layout(it, &info, idx, child_space, prev, ctx, cold, &found, &earlier))
            return (struct fragment_id_option){true, found};
        child_prev = again.some ? again : earlier;
    }
    if (cold_context_only_places(cold, ctx->tree, ch))
        return (struct fragment_id_option){};
    // Laid out again, the item reuses what its layout earlier in the run can.
    if (again.some && cold_context_answers_generally(cold)) {
        // Boxes above that are laid out again ask this again: without the answer, each
        // level would double the work.
        cold_context_keep_layout(cold, ch, style_display_child_solver(it->child_display), again.value);
    }
    bool outer_holds = cold->prev_holds_taken;
    bool outer_this_run = cold->prev_of_this_run;
    cold->prev_holds_taken = again.some ? simple_item_holds_taken_answer(it) : outer_holds;
    cold->prev_of_this_run |= again.some;
    uint32_t taken = cold->answers_taken;
    struct fragment_id_option id =
        patch_solve_child_container((struct node_key_node_info_ref_pair){ch, &info}, it->child_display,
                                    child_space, ctx, cold, child_prev, budget, depth);
    cold->prev_holds_taken = outer_holds;
    cold->prev_of_this_run = outer_this_run;
    if (!id.some)
        return (struct fragment_id_option){};
    simple_item_set_holds_taken_answer(it, cold->answers_taken != taken);
    if (cold_context_recording_obs(cold)) {
        simple_item_set_given(it, child_space);
        it->obs_serial = cold_context_last_serial(cold);
    } else {
        it->obs_serial = 0;
    }
    return id;
}

// patch.rs:115-131
bool patch_can_bookmark_flex_column(const struct style_box_style *s, const struct container_metrics *m,
                                    struct layout_unit inner_main) {
    return m->a == 1 && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
           && s->flex_direction == STYLE_FLEX_DIRECTION_COLUMN && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
           && m->c_definite.at[0] && !m->c_inner.at[1].some && !m->c_max.at[1].some
           && layout_unit_equal(m->c_min.at[1], m->c_edges.at[1]) && !style_box_style_is_scroll_container(s)
           && m->abs_count == 0
           && layout_unit_compare(inner_main, layout_unit_sub_sub(LAYOUT_UNIT_MAX, m->c_edges.at[1])) < 0
           && (s->justify_content == STYLE_JUSTIFY_CONTENT_NORMAL
               || s->justify_content == STYLE_JUSTIFY_CONTENT_START
               || s->justify_content == STYLE_JUSTIFY_CONTENT_FLEX_START);
}

// patch.rs:134-154
bool patch_flex_item_bookmark_ok(const struct style_box_style *s, const struct style_box_style *cs,
                                 struct layout_rect child_overflow, struct layout_point offset,
                                 struct layout_unit h, struct layout_unit left, struct layout_unit inner_w,
                                 enum height_proof child_proof) {
    return resume_item(cs, s) && child_proof != HEIGHT_PROOF_UNPROVED
           && layout_unit_compare(child_overflow.y, LAYOUT_UNIT_ZERO) >= 0
           && (int64_t)layout_unit_raw(child_overflow.y) + layout_unit_raw(child_overflow.height)
                  <= layout_unit_raw(h)
           && (int64_t)layout_unit_raw(offset.x) + layout_unit_raw(child_overflow.x) >= layout_unit_raw(left)
           && (int64_t)layout_unit_raw(offset.x) + layout_unit_raw(child_overflow.x)
                      + layout_unit_raw(child_overflow.width)
                  <= (int64_t)layout_unit_raw(left) + layout_unit_raw(inner_w);
}

// The children of a patch that the cold solver found changed, in order.
struct changed_children {
    struct layout_tree *tree;
    struct node_key_list kids;
    bool is_row_wrap;
    struct epoch laid_out;
    size_t dirty[4];
    size_t dirty_len;
};

static bool patch_note_changed(void *context, size_t i) {
    struct changed_children *c = context;
    // Its width stays only with its style.
    if ((c->is_row_wrap && c->dirty_len == 1)
        || epoch_compare(c->tree->style_epoch(c->tree->self, c->kids.at[i]), c->laid_out) > 0)
        return false;
    if (c->dirty_len >= 4)
        return false;
    c->dirty[c->dirty_len] = i;
    c->dirty_len++;
    return true;
}

// patch.rs:161-293
struct fragment_id_option patch_try_patch_prev_flex(struct node_key node, const struct style_box_style *s,
                                                    const struct constraint_space *space,
                                                    struct space_id_epoch_pair_option key,
                                                    const struct node_info *info, struct fragment_id pf,
                                                    const struct step_context *ctx, struct cold_context *cold,
                                                    struct job_budget *budget, uint8_t depth) {
    struct node_key_list kids = info->children;
    bool wraps = s->flex_wrap == STYLE_FLEX_WRAP_WRAP;
    bool is_col = s->flex_direction == STYLE_FLEX_DIRECTION_COLUMN;
    bool is_row_wrap =
        s->flex_direction == STYLE_FLEX_DIRECTION_ROW && wraps
        && (s->align_items == STYLE_ALIGN_ITEMS_STRETCH || s->align_items == STYLE_ALIGN_ITEMS_FLEX_START
            || s->align_items == STYLE_ALIGN_ITEMS_NORMAL);
    if ((!is_col && !is_row_wrap) || style_box_style_is_scroll_container(s) || s->aspect_ratio.some)
        return (struct fragment_id_option){};
    struct layout_tree *tree = ctx->tree;
    // An absolute child, which stands after the items, does not move with them.
    const struct node_key *last = LAST(kids);
    if (!(last && natural_in_flow(tree->style(tree->self, *last))))
        return (struct fragment_id_option){};
    struct container c;
    enum unit_diagnostic error;
    if (!container_new(s, space, tree->calc_table(tree->self), &c, &error))
        return (struct fragment_id_option){};
    struct layout_unit_option height = c.inner.at[1];
    if ((height.some && !is_col)
        || (!height.some
            && ((is_col && wraps) || !length_value_is_auto(s->size.at[1]) || space->fixed.at[1].some
                || (!space->ignore_own_bounds.at[1]
                    && ((!length_value_is_auto(s->min_size.at[1])
                         && !length_value_is_zero_px(s->min_size.at[1]))
                        || !length_value_is_auto(s->max_size.at[1])))))) {
        return (struct fragment_id_option){};
    }
    struct layout_sides padding = c.metrics.padding;
    struct layout_unit_x2 edges = c.metrics.edges;
    if (!c.inner.at[0].some)
        return (struct fragment_id_option){};
    struct layout_unit inner = c.inner.at[0].value;
    struct layout_unit target_w = layout_unit_add_add(inner, edges.at[0]);
    struct container_metrics m = {
        .node = node,
        .a = is_col,
        .b = !is_col,
        .c_pad = {{padding.top, padding.right, padding.bottom, padding.left}},
        .c_border = s->border,
        .c_edges = edges,
        .c_min = c.metrics.min,
        .c_max = c.metrics.max,
        .c_inner = {.at = {{true, inner}, height}},
        .c_definite = {{true, c.definite.at[1]}},
        .fit_offer = {},
        .col_max_content = false,
        .c_gap = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}},
        .item_basis = {.at = {{true, inner}, c.definite.at[1] ? height : (struct layout_unit_option){}}},
        .sole_flex = {},
        .abs_count = 0,
        .reads_height = info->hints.intrinsic_depends_on_block != 0,
        // A patch lays out no leaf again.
        .has_image = false,
    };
    // The item's layout that `pf` holds stands only while the container keeps its width and
    // the style and the space of the layout.
    const struct fragment *f = fragment_arena_get(ctx->arena, pf);
    struct constraint_space kept = fragment_arena_space(ctx->arena, f->key.first);
    bool stands = node_key_equal(f->node, node) && epoch_compare(info->style_epoch, f->key.second) <= 0
                  && child_list_len(&f->children) == kids.count && layout_sides_equal(f->padding, padding)
                  && layout_sides_equal(f->border, m.c_border) && layout_unit_equal(f->size.width, target_w)
                  && f->proof != HEIGHT_PROOF_UNPROVED && !f->provisional.some
                  && out_of_flows_deref(&f->out_of_flow).count == 0
                  && (height.some || layout_rect_equal(f->overflow, cold_child_border_box(f->size)))
                  && constraint_space_answers(&kept, space, info);
    struct layout_unit old_h = f->size.height;
    struct baselines old_bl = f->baselines;
    struct epoch laid_out = f->key.second;
    if (!stands)
        return (struct fragment_id_option){};

    struct changed_children changed = {
        .tree = tree, .kids = kids, .is_row_wrap = is_row_wrap, .laid_out = laid_out};
    if (!cold_context_each_changed_child(cold, ctx, pf, kids, patch_note_changed, &changed))
        return (struct fragment_id_option){};
    if (changed.dirty_len == 0)
        return (struct fragment_id_option){};
    if (is_col && changed.dirty[changed.dirty_len - 1] - changed.dirty[0] >= 8)
        return (struct fragment_id_option){};
    struct u64_option prev_serial = {};
    if (cold_context_recording_obs(cold)) {
        prev_serial = cold_context_prev_serial(cold, node);
        if (!prev_serial.some)
            return (struct fragment_id_option){};
    }

    uint32_t needed = is_col ? 24 : 48;
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return (struct fragment_id_option){};
    }
    struct child_list list = child_list_clone(&fragment_arena_get(ctx->arena, pf)->children);
    struct flex_patch patch = {
        .ctx = ctx,
        .s = s,
        .space = space,
        .key = key,
        .info = info,
        .depth = depth,
        .m = m,
        .width = target_w,
        .old_h = old_h,
        .old_bl = old_bl,
        .serial = prev_serial,
    };
    if (is_col) {
        struct size_list dirty = {.at = changed.dirty, .count = (uint32_t)changed.dirty_len};
        return flex_patch_column(patch, list, dirty, cold, budget);
    }
    return flex_patch_wrapped_row(patch, list, changed.dirty[0], cold, budget);
}

// patch.rs:296-301
struct layout_unit_x2 patch_padding_box_edges(struct layout_unit_x4 pad, struct layout_sides border) {
    return (struct layout_unit_x2){{
        layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(pad.at[3], pad.at[1]), border.left),
                            border.right),
        layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(pad.at[0], pad.at[2]), border.top),
                            border.bottom),
    }};
}

// patch.rs:304-314
bool patch_patchable(const struct style_box_style *cs, const struct node_info *info) {
    bool margin_auto = false;
    for (size_t i = 0; i < 4; i++)
        margin_auto |= cs->margin.at[i].kind == LENGTH_VALUE_AUTO;
    return cs->position == STYLE_POSITION_STATIC && cs->order == 0 && cs->float_ == FLOAT_SIDE_NONE
           && writing_equal(cs->writing, (struct writing){}) && !cs->block && !cs->aspect_ratio.some
           && length_value_is_auto(cs->max_size.at[1]) && !margin_auto && patch_holds_boxes(cs, info);
}

// patch.rs:316-321
bool patch_holds_boxes(const struct style_box_style *cs, const struct node_info *info) {
    return info->children.count != 0 && !info->has_leaf && !info->has_text
           && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
               || cs->display == STYLE_DISPLAY_GRID);
}

// patch.rs:335-337
void patched_drop(struct patched *self) {
    fragment_arena_release(self->arena, self->id);
}

// patch.rs:381-418
struct patched_option flex_patch_lay_out(const struct flex_patch *self,
                                         struct node_key_node_info_ref_pair arg1,
                                         const struct constraint_space *space, struct fragment_id old,
                                         struct layout_unit width, struct cold_context *cold,
                                         struct job_budget *budget) {
    const struct fragment_arena *arena = self->ctx->arena;
    const struct style_box_style *cs = arg1.second->style;
    struct fragment_id_option found = cold_context_lookup_cached(cold, self->ctx, arg1, space);
    struct fragment_id id;
    uint64_t run = 0;
    if (found.some) {
        id = found.value;
    } else {
        struct fragment_id_option solved =
            patch_solve_child_container(arg1, cs->display, space, self->ctx, cold,
                                        (struct fragment_id_option){true, old}, budget, self->depth);
        if (!solved.some)
            return (struct patched_option){};
        id = solved.value;
        run = self->serial.some ? cold_context_last_serial(cold) : 0;
    }
    struct layout_unit_x2_layout_rect_baselines_height_proof_bool_tuple pre =
        support_prebuilt_info(arena, id, cs);
    struct patched item = {arena, id, run, pre.first, pre.second, pre.third};
    if (pre.fifth && pre.fourth != HEIGHT_PROOF_UNPROVED && layout_unit_equal(pre.first.at[0], width))
        return (struct patched_option){true, item};
    // The item is dropped here, which releases its layout.
    patched_drop(&item);
    return (struct patched_option){};
}
