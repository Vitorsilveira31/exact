// layout/grid/src/simple_inline/patch_env.rs
#include "../layout-grid.h"

// `Option<LayoutUnit>` of a margin side: None when auto, or when it reads the column without one.
static struct layout_unit_option patch_env_margin(const struct style_box_style *style, size_t side,
                                                  struct layout_unit_option column,
                                                  const struct calc_table *calc) {
    struct length_value length = style->margin.at[side];
    if (length_value_is_auto(length) || (!column.some && length_value_reads_basis(length, calc)))
        return (struct layout_unit_option){};
    struct layout_unit_option resolved = {};
    enum unit_diagnostic error;
    if (!resolve_length(length, column, calc, &resolved, &error))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, resolved.some ? resolved.value : LAYOUT_UNIT_ZERO};
}

static bool patch_env_padding_reads_basis(const struct style_box_style *style,
                                          const struct calc_table *calc) {
    for (size_t i = 0; i < 4; i++)
        if (length_value_reads_basis(style->padding.at[i], calc))
            return true;
    return false;
}

static struct layout_unit patch_env_unwrap_or_zero(struct layout_unit_option value) {
    return value.some ? value.value : LAYOUT_UNIT_ZERO;
}

// patch_env.rs:31-75
struct layout_unit_option patch_env_recover_extent(struct layout_tree *tree,
                                                   const struct style_box_style *parent,
                                                   const struct calc_table *calc, struct node_key node,
                                                   const struct constraint_space *space, size_t axis,
                                                   struct layout_unit_option column) {
    if (space->percent_basis.at[axis].some)
        return space->percent_basis.at[axis];
    const struct style_box_style *style = tree->style(tree->self, node);
    size_t start = axis ? 0 : 3, end = axis ? 2 : 1;
    struct layout_unit_option before = patch_env_margin(style, start, column, calc);
    if (!before.some)
        return (struct layout_unit_option){};
    struct layout_unit_option after = patch_env_margin(style, end, column, calc);
    if (!after.some)
        return (struct layout_unit_option){};
    if (space->available.at[axis].kind == AVAILABLE_DEFINITE) {
        struct layout_unit offer = space->available.at[axis].definite;
        if (layout_unit_compare(offer, LAYOUT_UNIT_ZERO) > 0
            || (layout_unit_equal(before.value, LAYOUT_UNIT_ZERO)
                && layout_unit_equal(after.value, LAYOUT_UNIT_ZERO)))
            return (struct layout_unit_option){
                true, layout_unit_add_add(layout_unit_add_add(offer, before.value), after.value)};
    }
    if (!space->fixed.at[axis].some)
        return (struct layout_unit_option){};
    struct layout_unit fixed = space->fixed.at[axis].value.first;
    enum style_align_self align = geometry_item_alignment(parent, style, axis).first;
    bool stretched =
        (align == STYLE_ALIGN_SELF_STRETCH || (align == STYLE_ALIGN_SELF_NORMAL && !style->aspect_ratio.some))
        && !leaf_sizing_is_replaced(style->leaf_sizing) && length_value_is_auto(style->size.at[axis])
        && (length_value_is_auto(style->min_size.at[axis])
            || length_value_is_zero_px(style->min_size.at[axis]))
        && length_value_is_auto(style->max_size.at[axis])
        && (column.some || !patch_env_padding_reads_basis(style, calc));
    if (!stretched)
        return (struct layout_unit_option){};
    struct layout_unit_x2 edges = {};
    enum unit_diagnostic error;
    if (!resolve_box_edges(style, column, calc, &edges, &error))
        return (struct layout_unit_option){};
    if (layout_unit_compare(fixed, edges.at[axis]) <= 0)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){
        true, layout_unit_add_add(layout_unit_add_add(fixed, before.value), after.value)};
}

// patch_env.rs:115-122
struct i64_layout_unit_pair patch_env_col_area_x(const struct patch_env *self, struct item_cell cell) {
    return support_col_span_area_x(self->cols, self->geom->start.at[0], cell.col_start, cell.col_end);
}

// patch_env.rs:124-131
struct bool_bool_pair_option patch_env_item_eligible(const struct patch_env *self, struct node_key ch,
                                                     const struct node_info *cinfo) {
    struct layout_tree *tree = self->ctx->tree;
    struct bool_bool_pair_style_align_self_bool_pair_x2_pair_option eligible = item_solvers_eligible(
        &self->solvers, (struct layout_tree_mut_fragment_arena_ref_pair){tree, self->ctx->arena}, self->s,
        self->calc, ch, cinfo);
    if (!eligible.some)
        return (struct bool_bool_pair_option){};
    return (struct bool_bool_pair_option){true, eligible.value.first};
}

// patch_env.rs:133-143
struct layout_point_option patch_env_expected_offset(const struct patch_env *self,
                                                     const struct style_box_style *cs, bool is_leaf,
                                                     struct i64_layout_unit_pair_x2 area,
                                                     struct layout_size sz) {
    struct item_geometry fgeo = {};
    enum unit_diagnostic error;
    if (!item_geometry_new((struct box_geometry_ref_style_box_style_ref_pair){self->geom, self->s},
                           (struct style_box_style_ref_bool_pair){cs, is_leaf}, area, false, self->calc,
                           &fgeo, &error))
        return (struct layout_point_option){};
    struct layout_point_i64_x2_pair_option placed = support_positioned_item_offset(&fgeo, cs, sz, self->calc);
    if (!placed.some)
        return (struct layout_point_option){};
    return (struct layout_point_option){true, placed.value.first};
}

// patch_env.rs:145-152
struct layout_unit_option patch_env_recover_row_h(const struct patch_env *self, struct node_key ch,
                                                  const struct constraint_space *sp,
                                                  struct layout_unit col_w) {
    return patch_env_recover_extent(self->ctx->tree, self->s, self->calc, ch, sp, 1,
                                    (struct layout_unit_option){true, col_w});
}

// patch_env.rs:155-198
struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option
patch_env_measure_natural_height(const struct patch_env *self, size_t idx, const struct node_info *cinfo,
                                 struct bool_bool_pair arg3, struct fragment_id old_frag,
                                 struct cold_context *cold, struct job_budget *budget) {
    bool has_kids = arg3.first, is_leaf = arg3.second;
    struct layout_unit_fragment_id_layout_unit_definite_pair_option_u64_triple_option_pair_option out = {};
    struct node_key ch = self->kids.at[idx];
    const struct style_box_style *cs = cinfo->style;
    if (!box_geometry_natural_height_suffices(self->geom, cs, self->calc))
        return out;
    struct i64_layout_unit_pair area = patch_env_col_area_x(self, self->cells.at[idx]);
    struct item_geometry mgeo = {};
    enum unit_diagnostic error;
    if (!item_geometry_new((struct box_geometry_ref_style_box_style_ref_pair){self->geom, self->s},
                           (struct style_box_style_ref_bool_pair){cs, is_leaf},
                           (struct i64_layout_unit_pair_x2){{area, {0, LAYOUT_UNIT_ZERO}}}, true, self->calc,
                           &mgeo, &error))
        return out;
    struct layout_unit mb = layout_unit_add_add(patch_env_unwrap_or_zero(mgeo.margin.at[1].at[0]),
                                                patch_env_unwrap_or_zero(mgeo.margin.at[1].at[1]));
    if (has_kids) {
        if (mgeo.fit_inline)
            return out;
        struct fragment_id_u64_bool_triple_option laid = cold_context_layout_child(
            cold, self->ctx, (struct node_key_node_info_ref_pair){ch, cinfo}, mgeo.space,
            (struct fragment_id_size_pair_option){}, (struct fragment_id_option){true, old_frag}, budget);
        if (!laid.some)
            return out;
        struct child_summary_option read = fragment_arena_read_child(self->ctx->arena, laid.value.first, cs);
        if (!read.some)
            return out;
        struct layout_unit h = read.value.size.height;
        out.some = true;
        out.value.first = layout_unit_add_add(h, mb);
        out.value.second = (struct fragment_id_layout_unit_definite_pair_option_u64_triple_option){
            true, {laid.value.first, mgeo.space.fixed.at[0], laid.value.second}};
        return out;
    }
    struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option solved =
        support_solve_childless_item(self->ctx->tree, ch, cs, &mgeo, is_leaf, cold->leaf_memos);
    if (!solved.some)
        return out;
    out.some = true;
    out.value.first = layout_unit_add_add(solved.value.second, mb);
    return out;
}

// patch_env.rs:201-270
struct patched_item_option patch_env_finalize_item(
    const struct patch_env *self, size_t idx, const struct node_info *cinfo, struct bool_bool_pair arg3,
    struct i64_layout_unit_pair row_area, struct fragment_id old_frag,
    struct fragment_id_layout_unit_definite_pair_option_u64_triple_option *prebuilt,
    struct baselines *baselines, struct cold_context *cold, struct job_budget *budget) {
    bool has_kids = arg3.first, is_leaf = arg3.second;
    struct node_key ch = self->kids.at[idx];
    const struct style_box_style *cs = cinfo->style;
    struct i64_layout_unit_pair_x2 area = {{patch_env_col_area_x(self, self->cells.at[idx]), row_area}};
    struct item_geometry fgeo = {};
    enum unit_diagnostic error;
    if (!item_geometry_new((struct box_geometry_ref_style_box_style_ref_pair){self->geom, self->s},
                           (struct style_box_style_ref_bool_pair){cs, is_leaf}, area, false, self->calc,
                           &fgeo, &error))
        return (struct patched_item_option){};
    const struct fragment_arena *arena = self->ctx->arena;
    struct fragment_id_size_pair_option slot = {true, {self->pf, idx}};
    bool fitted = fgeo.fit_inline;
    struct fragment_id id = {};
    uint64_t run = 0;
    bool in_slot = false;
    struct child_summary child = {};
    if (has_kids) {
        if (fgeo.fit_inline)
            return (struct patched_item_option){};
        // The prebuilt item is taken only when this column can reuse it.
        struct fragment_id_layout_unit_definite_pair_option_u64_triple_option probe = {};
        if (prebuilt->some) {
            struct layout_unit height = fragment_arena_get(arena, prebuilt->value.first)->size.height;
            if (support_can_reuse_prebuilt(
                    (struct layout_tree_mut_fragment_arena_ref_pair){self->ctx->tree, arena}, ch, cinfo,
                    prebuilt->value.second, &fgeo.space, height)) {
                probe = *prebuilt;
                prebuilt->some = false;
            }
        }
        if (probe.some) {
            id = probe.value.first;
            run = probe.value.third;
        } else {
            if (prebuilt->some && cold_context_recording_obs(cold)) {
                cold_context_keep_layout(cold, ch, style_display_child_solver(cs->display),
                                         prebuilt->value.first);
                cold_context_note_measured(cold, prebuilt->value.first, prebuilt->value.third);
            }
            struct fragment_id_option prev = {true, old_frag};
            struct fragment_id_u64_bool_triple_option laid =
                cold_context_layout_child(cold, self->ctx, (struct node_key_node_info_ref_pair){ch, cinfo},
                                          fgeo.space, slot, prev, budget);
            if (!laid.some)
                return (struct patched_item_option){};
            id = laid.value.first;
            run = laid.value.second;
            in_slot = laid.value.third;
        }
        struct child_summary_option read = fragment_arena_read_child(arena, id, cs);
        if (!read.some)
            return (struct patched_item_option){};
        child = read.value;
    } else {
        struct layout_unit_layout_unit_layout_sides_layout_unit_option_height_proof_tuple_option solved =
            support_solve_childless_item(self->ctx->tree, ch, cs, &fgeo, is_leaf, cold->leaf_memos);
        if (!solved.some)
            return (struct patched_item_option){};
        struct fragment_id_u64_bool_child_summary_tuple inserted = support_insert_or_reuse_childless(
            arena, cold, slot, (struct node_key_node_info_ref_pair){ch, cinfo}, &fgeo.space, solved.value);
        id = inserted.first;
        run = inserted.second;
        in_slot = inserted.third;
        child = inserted.fourth;
    }
    struct layout_point_i64_x2_pair_option placed =
        support_positioned_item_offset(&fgeo, cs, child.size, self->calc);
    if (placed.some && child.proof == HEIGHT_PROOF_UNPROVED)
        placed.some = false;
    if (!placed.some) {
        fragment_arena_release(arena, id);
        return (struct patched_item_option){};
    }
    struct layout_point offset = placed.value.first;
    struct i64_x2 flow = placed.value.second;
    // Removing a projection can change the exported line without resizing the item.
    struct layout_unit height = child.size.height;
    struct baselines lines = child.baselines;
    struct size_x2 ends = {{0, self->last_item}};
    simple_inline_record_baselines(baselines, idx, ends, flow.at[1], height, lines);
    return (struct patched_item_option){true, {id, child, offset, run, in_slot, fitted}};
}

// patch_env.rs:274-279
bool patch_env_rows_are_packed(const struct patch_env *self) {
    const enum content_align aligned = self->geom->align.at[1];
    const struct layout_unit_x2 limits = self->geom->limits.at[1];
    return aligned == CONTENT_ALIGN_START || aligned == CONTENT_ALIGN_STRETCH
           || (!self->geom->basis.at[1].some && layout_unit_equal(limits.at[0], LAYOUT_UNIT_ZERO)
               && layout_unit_equal(limits.at[1], LAYOUT_UNIT_MAX));
}

// patch_env.rs:281-297
struct layout_unit_i64_option_pair_option patch_env_recover_cell_row(const struct patch_env *self,
                                                                     struct placed_child jp,
                                                                     struct node_key ch,
                                                                     struct item_cell cell) {
    struct layout_unit_i64_option_pair_option out = {};
    struct space_id sp_id = {};
    struct layout_size sz = {};
    const struct fragment *frag = fragment_arena_get(self->ctx->arena, jp.fragment);
    sp_id = frag->key.first;
    sz = frag->size;
    struct constraint_space sp = fragment_arena_space(self->ctx->arena, sp_id);
    struct layout_unit cw = patch_env_col_area_x(self, cell).second;
    struct layout_unit_option rh = patch_env_recover_row_h(self, ch, &sp, cw);
    if (!rh.some)
        return out;
    struct node_info info = self->ctx->tree->node_info(self->ctx->tree->self, ch);
    bool is_leaf = info.children.count == 0 && info.has_leaf;
    struct layout_point_option zero = patch_env_expected_offset(
        self, info.style, is_leaf, (struct i64_layout_unit_pair_x2){{{0, cw}, {0, rh.value}}}, sz);
    struct i64_option ry = {};
    if (zero.some)
        ry = (struct i64_option){true, (int64_t)layout_unit_raw(jp.offset.y)
                                           - (int64_t)layout_unit_raw(zero.value.y)};
    out = (struct layout_unit_i64_option_pair_option){true, {rh.value, ry}};
    return out;
}

// patch_env.rs:299-335
void patch_env_commit_child(const struct patch_env *self, struct child_list *list, size_t idx, bool row_auto,
                            struct patched_item item, struct cold_context *cold) {
    const struct fragment_arena *arena = self->ctx->arena;
    if (self->prev_serial.some && !item.in_slot) {
        struct item_cell cell = self->cells.at[idx];
        support_record_grid_child_obs(
            self->ctx, cold, (struct node_key_u64_pair){self->ctx->node, self->prev_serial.value},
            self->kids.at[idx], self->cols,
            (struct size_size_bool_triple){cell.col_start, cell.col_end, row_auto},
            (struct fragment_id_u64_pair){item.id, item.run}, (struct bool_bool_pair){item.fitted, false},
            (struct min_max_sizes_option_bool_pair_option){});
    }
    child_list_replace(list, arena, idx, (struct placed_child){item.offset, item.id});
    fragment_arena_release(arena, item.id);
}

// patch_env.rs:338-378
struct fragment_id patch_env_finish_fragment(const struct patch_env *self, struct layout_size size,
                                             struct child_list children, struct baselines baselines,
                                             bool height_changed, uint32_t touched, struct cold_context *cold,
                                             struct job_budget *budget) {
    enum height_proof proof;
    if (self->relaxed_block_fixed && self->required_fixed_h.some)
        proof = HEIGHT_PROOF_DEFINITE;
    else if (self->relaxed_block_fixed || height_changed)
        proof = HEIGHT_PROOF_MEASURED;
    else
        proof = self->old_proof;
    uint64_t units = (uint64_t)touched * 3 + 3;
    job_budget_charge(budget, units > UINT32_MAX ? UINT32_MAX : (uint32_t)units);
    struct fragment frag = fragment_default();
    frag.node = self->ctx->node;
    frag.size = size;
    frag.children = children;
    frag.baselines = baselines;
    frag.padding = self->geom->padding;
    frag.border = self->s->border;
    frag.overflow = cold_child_border_box(size);
    frag.proof = proof;
    frag.provisional = self->ctx->provisional;
    struct fragment_id id =
        fragment_arena_insert_box(self->ctx->arena, self->ctx->key, self->sp, self->info, frag);
    if (self->prev_serial.some)
        cold_context_set_last_serial(cold, self->prev_serial.value);
    return id;
}
