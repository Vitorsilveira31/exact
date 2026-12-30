// layout/flex/src/layout.rs
#include "layout-flex.h"

static bool layout_can_skip_row_inline(struct node_key node, const struct step_context *ctx);
static bool layout_leaf_not_final(struct layout_tree *tree, struct node_key node);

// layout.rs:37-39
struct layout_unit_option layout_line_baseline(const struct layout_line *self, bool end) {
    return baseline_groups_baseline(&self->groups, end, self->cross);
}

// layout.rs:209-220
void layout_drop(struct layout *self) {
    if (self->held_count == 0)
        return;
    struct fragment_arena arena = fragment_arena_clone(&self->arena);
    struct item_item_list items = TAKE(&self->items);
    EACH (item, items)
        if (item->final_id.some)
            fragment_arena_release(&arena, item->final_id.value);
}

// layout.rs:228-247
struct flex_scratch layout_take_scratch(struct layout *self) {
    if (self->held_count != 0)
        return (struct flex_scratch){};
    // The buffers are cleared, so the scratch starts from empty lists.
    (void)TAKE(&self->items);
    (void)TAKE(&self->targets);
    (void)TAKE(&self->lines);
    struct balancing *balance = self->balance;
    self->balance = nullptr;
    if (balance && !balance->fits_scratch(balance->self))
        balance = nullptr;
    return (struct flex_scratch){
        .items = {},
        .targets = {},
        .source_order = source_order_take_scratch(&self->in_source_order, MAX_SCRATCH_CAP),
        .lines = {},
        .balance = balance,
    };
}

// layout.rs:250-265
static bool layout_can_skip_row_inline(struct node_key node, const struct step_context *ctx) {
    struct subtree_deps deps = ctx->tree->deps(ctx->tree->self, node);
    if (deps.percentage.at[0] != 0 || deps.calc.at[0] != 0)
        return false;
    if (ctx->tree->text(ctx->tree->self, node).length != 0)
        return false;
    struct node_key_list kids = ctx->tree->children(ctx->tree->self, node);
    EACH (ch, kids) {
        const struct style_box_style *cs = ctx->tree->style(ctx->tree->self, *ch);
        bool ok = cs->display == STYLE_DISPLAY_NONE
                  || (cs->display != STYLE_DISPLAY_CONTENTS && natural_in_flow(cs)
                      && cs->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
                      && length_value_is_auto(cs->flex_basis) && !style_box_style_has_item_keywords(cs)
                      && !cs->aspect_ratio.some);
        if (!ok)
            return false;
    }
    return true;
}

// layout.rs:268-367
bool layout_new_with_scratch(struct node_key node, const struct style_box_style *s,
                             struct constraint_space space, const struct step_context *ctx,
                             const struct layout_flex_links *links,
                             struct layout_flex_resume_resuming *resume, struct box_children children,
                             struct flex_scratch scratch, struct layout *out, enum unit_diagnostic *error) {
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct container c;
    if (!container_new(s, &space, calc, &c, error))
        return false;
    struct fast_path_admission admission = fast_path_admission_new(node, s, &c, &space, calc);
    bool intrinsic_ratio = s->aspect_ratio.some && !c.inner.at[1].some && !space.ignore_own_size.at[0]
                           && !space.ignore_own_size.at[1];
    bool ratio_inline_floor = c.ratio_axis.some && c.ratio_axis.value == 0
                              && style_box_style_automatic_content_minimum(s, 0)
                              && !leaf_sizing_is_replaced(s->leaf_sizing);
    size_t children_len = ctx->tree->children(ctx->tree->self, node).count;
    bool empty = children_len == 0;
    bool intrinsic_inline = constraint_space_needs_intrinsic_inline(&space, s);
    // An orthogonal parent leaves the inline fit to the child. The
    // intrinsic pass itself measures the lines without that fit.
    bool orthogonal_fit = space.orthogonal_flow && !space.ignore_own_size.at[0];
    bool skip_row_inline =
        !empty && c.main == 0 && !c.inner.at[0].some && !intrinsic_inline && !ratio_inline_floor
        && !intrinsic_ratio && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
        && space.available.at[0].kind == AVAILABLE_MAX_CONTENT && !s->aspect_ratio.some
        && !length_value_reads_basis(s->gap.at[0], calc) && layout_can_skip_row_inline(node, ctx);
    bool independent = links->mode == LAYOUT_FLEX_FLEX_MODE_FAST && ctx->prior.some && resume_column(&c, s);
    bool check_text =
        (empty || independent || resume != nullptr) && box_children_has_raw_text(&children, ctx->tree, node);
    bool inline_size = intrinsic_inline
                       || (!skip_row_inline && (!empty || check_text)
                           && (ratio_inline_floor
                               || (!c.inner.at[0].some
                                   && (c.main == 0 || intrinsic_ratio || orthogonal_fit
                                       || container_fits_widest_item(&c, s, &space)))));
    struct layout_phase phase;
    if (check_text)
        phase = (struct layout_phase){.kind = LAYOUT_PHASE_CHECK_TEXT, .check_text = {inline_size}};
    else
        phase = layout_first_phase(inline_size, empty, resume != nullptr);
    *out = (struct layout){
        .c = c,
        .space = space,
        .phase = phase,
        .children = children,
        .in_source_order = source_order_from_scratch(scratch.source_order),
        .admission = admission,
        .fast = links->mode == LAYOUT_FLEX_FLEX_MODE_FAST,
        .links = links,
        .items = scratch.items,
        .targets = scratch.targets,
        .lines = scratch.lines,
        .breaks = {BREAKS_SINGLE},
        .balance = scratch.balance,
        .natural_main = LAYOUT_UNIT_ZERO,
        .main = container_used_inner(&c, c.main, LAYOUT_UNIT_ZERO),
        .cross = container_used_inner(&c, 1 - c.main, LAYOUT_UNIT_ZERO),
        .ratio_block_floor = s->aspect_ratio.some && style_box_style_ratio_can_grow_to_content(s, 1)
                             && constraint_space_ratio_block_grows_to_content(&space, s)
                             && !leaf_sizing_is_replaced(s->leaf_sizing),
        .placed = child_list_with_hint(children_len),
        .arena = fragment_arena_clone(ctx->arena),
        .proved = true,
        .independent = independent,
        .resume = resume,
    };
    return true;
}

// layout.rs:369-371
struct flex_extras *layout_extras(struct layout *self) {
    if (!self->extras)
        self->extras = NEW(struct flex_extras);
    return self->extras;
}

// layout.rs:373-380
void layout_hold_final(struct layout *self, const struct fragment_arena *arena, size_t idx,
                       struct fragment_id id) {
    struct fragment_id_option *slot = &self->items.at[idx].final_id;
    if (slot->some) {
        struct fragment_id old = slot->value;
        slot->value = id;
        fragment_arena_release(arena, old);
    } else {
        *slot = (struct fragment_id_option){true, id};
        self->held_count++;
    }
    fragment_arena_retain(arena, id);
}

// layout.rs:382-386
struct fragment_id_option layout_take_final(struct layout *self, size_t idx) {
    struct fragment_id_option *slot = &self->items.at[idx].final_id;
    if (!slot->some)
        return (struct fragment_id_option){};
    struct fragment_id id = slot->value;
    *slot = (struct fragment_id_option){};
    self->held_count--;
    return (struct fragment_id_option){true, id};
}

// layout.rs:388-390
bool layout_knows_row_height(const struct layout *self, const struct style_box_style *parent) {
    return parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP && self->c.definite.at[1]
           && !content_block_limits_any(self->c.content_limits);
}

// layout.rs:391-401
struct layout_phase layout_first_phase(bool inline_size, bool empty, bool resume) {
    if (resume)
        return (struct layout_phase){.kind = LAYOUT_PHASE_RESUME_CHECK};
    if (inline_size)
        return (struct layout_phase){.kind = LAYOUT_PHASE_INLINE_SIZE};
    if (empty)
        return (struct layout_phase){.kind = LAYOUT_PHASE_FINISH};
    return (struct layout_phase){.kind = LAYOUT_PHASE_COLLECT};
}

// layout.rs:403-504
struct job_question_option layout_measure_base(struct layout *self, const struct step_context *ctx,
                                               const struct style_box_style *parent,
                                               const struct style_box_style *style,
                                               struct layout_unit_option fitted_inline,
                                               uint16_t walk_budget) {
    struct item_item *item = &self->items.at[self->items.count - 1];
    if (!item_item_needs_base_measurement(item, style)) {
        layout_collect_target(self, parent, style);
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_BASE};
        return (struct job_question_option){};
    }
    bool fitted_cross = item->cross.some && !item->stretch;
    bool cross_final = (self->c.definite.at[0] && item->stretch) || fitted_cross
                       || (!self->c.definite.at[0] && parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP);
    bool single_pass_column =
        self->c.main == 1
        && (self->c.definite.at[0] || fitted_cross
            || (!self->c.inner.at[0].some && self->space.available.at[0].kind == AVAILABLE_MAX_CONTENT))
        && (parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP || fitted_cross) && !self->space.fragmentainer.some;
    bool natural_col = single_pass_column && item->axis == 1 && !item->stretch_bound && cross_final
                       && (fitted_cross || !item->cross.some) && !item->basis_definite && !fitted_inline.some
                       && (style->flex_grow == 0.f || !self->c.inner.at[1].some)
                       && (self->c.definite.at[0] || !item->stretch
                           || item_natural_width_item(ctx->tree, ctx->arena, item->node, style))
                       && !(fitted_cross && item_item_refits_to_percentages(item, &self->c, ctx->tree))
                       && natural_height_column_item(ctx->tree, ctx->arena, item->node, style,
                                                     !fitted_cross && !ctx->prior.some, walk_budget);
    // A percentage minimum can hold here, and the base of an item that flexes is its
    // height without it.
    bool raised = (style->flex_grow > 0.f || style->flex_shrink > 0.f)
                  && layout_unit_compare(item->metrics.min.at[1], item->metrics.edges.at[1]) > 0;
    bool single_pass_row =
        self->c.main == 0
        && (parent->flex_wrap == STYLE_FLEX_WRAP_NOWRAP || parent->flex_wrap == STYLE_FLEX_WRAP_WRAP)
        && !self->space.fragmentainer.some && self->space.available.at[0].kind != AVAILABLE_MIN_CONTENT;
    bool natural_row =
        single_pass_row && !item->stretch_bound && item->axis == 0 && !item->basis_definite
        && !fitted_inline.some && (style->flex_grow == 0.f || !self->c.inner.at[0].some)
        && !item_item_has_keywords(item, style, 0) && !style->aspect_ratio.some
        && (length_value_is_auto(style->min_size.at[0]) || length_value_is_zero_px(style->min_size.at[0]))
        && length_value_is_auto(style->max_size.at[0])
        && (!item->stretch || layout_knows_row_height(self, parent)
            || natural_height_item(ctx->tree, ctx->arena, item->node, style))
        && !layout_leaf_not_final(ctx->tree, item->node)
        && item_natural_width_item(ctx->tree, ctx->arena, item->node, style);
    struct job_question q;
    if (natural_row) {
        struct constraint_space sp = item_item_base_space(item, style, &self->c, self->space.env);
        q = item_item_question(item, style,
                               (struct question_kind){.kind = QUESTION_KIND_LAYOUT, .layout = sp});
    } else {
        q = item_item_content_question(item, style, &self->c, ctx, self->space.env, fitted_inline);
        bool max_content_only = self->c.main == 0 && !item->minimum.some && !fitted_inline.some
                                && self->space.available.at[0].kind != AVAILABLE_MIN_CONTENT
                                && item_item_max_content_suffices(item, style, &self->c);
        if (q.kind.kind == QUESTION_KIND_INTRINSIC && max_content_only) {
            q.kind.intrinsic.max_content_only = true;
            self->items.at[self->items.count - 1].max_content_only = true;
        }
        if (natural_col) {
            if (q.kind.kind != QUESTION_KIND_MEASURE)
                UNREACHABLE("a block-axis flex basis needs a block measurement");
            struct constraint_space space = q.kind.measure;
            space.ignore_own_size.at[1] = false;
            space.ignore_own_bounds.at[1] = space.ignore_own_bounds.at[1] && (fitted_cross || raised);
            q.kind = (struct question_kind){.kind = QUESTION_KIND_LAYOUT, .layout = space};
        }
    }
    self->phase =
        (struct layout_phase){.kind = LAYOUT_PHASE_BASE_ANSWER, .base_answer = natural_col || natural_row};
    return (struct job_question_option){true, q};
}

// layout.rs:505-509
void layout_begin_cross(struct layout *self) {
    const struct layout_line *l = &self->lines.at[self->line];
    self->i = l->start;
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_CROSS};
}

// layout.rs:510-516
struct layout_unit_x2 layout_inner(const struct layout *self) {
    if (self->c.main == 0)
        return (struct layout_unit_x2){.at = {self->main, self->cross}};
    return (struct layout_unit_x2){.at = {self->cross, self->main}};
}

// layout.rs:518-522
bool layout_cross_grows(const struct layout *self) {
    return self->c.main == 0
           && (content_block_limits_any(self->c.content_limits)
               || (self->c.ratio_axis.some && self->c.ratio_axis.value == 1 && self->ratio_block_floor));
}

// layout.rs:523-531
struct layout_unit layout_used_inner(const struct layout *self, size_t axis, struct layout_unit content) {
    struct layout_unit used = container_used_inner(&self->c, axis, content);
    if (axis == 1 && self->c.ratio_axis.some && self->c.ratio_axis.value == 1 && self->ratio_block_floor) {
        const struct box_metrics *m = &self->c.metrics;
        struct layout_unit clamped = layout_unit_sub_sub(
            box_metrics_clamp(m, axis, layout_unit_add_add(content, m->edges.at[axis])), m->edges.at[axis]);
        return MAX_OF(layout_unit_compare, used, clamped);
    }
    return used;
}

// layout.rs:533-576
void layout_collect_cross(struct layout *self, const struct step_context *ctx, struct fragment_id id,
                          bool keep_new, struct job_budget *budget) {
    (void)budget;
    const struct fragment *f = fragment_arena_borrow(ctx->arena, id);
    enum height_proof f_proof = f->proof;
    struct layout_size f_size = f->size;
    struct baselines f_baselines = f->baselines;
    const struct container *c = &self->c;
    size_t b = 1 - c->main;
    struct item_item *item = &self->items.at[self->i];
    struct layout_line *l = &self->lines.at[self->line];
    self->proved = self->proved && (b != 1 || f_proof != HEIGHT_PROOF_UNPROVED);
    item->natural = types_logical_size(c->writing, f_size).at[b];
    struct size_x2 sides = container_sides(c, b);
    size_t before = sides.at[0], after = sides.at[1];
    struct layout_unit outer = layout_unit_add_add(
        layout_unit_add_add(item->natural, item->margin.at[before]), item->margin.at[after]);
    l->cross = MAX_OF(layout_unit_compare, l->cross, outer);
    if (item_item_shares_baseline(item, c)) {
        baseline_groups_include(&l->groups, c, item, f_baselines);
        if (b == 0 && !c->inner.at[0].some
            && ctx->tree->style(ctx->tree->self, ctx->node)->flex_wrap != STYLE_FLEX_WRAP_NOWRAP) {
            // Intrinsic column sizing synthesizes from the border box.
            // Placement still needs the actual lines of text.
            struct flex_extras *extras = layout_extras(self);
            if (!extras->column_baselines.some)
                extras->column_baselines = (struct baseline_groups_option){true, {}};
            baseline_groups_include(&extras->column_baselines.value, c, item, (struct baselines){});
        }
    }
    l->main_used += layout_unit_raw(self->targets.at[self->i].size);
    if (keep_new)
        layout_hold_final(self, ctx->arena, self->i, id);
    self->i++;
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_CROSS};
}

// layout.rs:577-585
void layout_next_line(struct layout *self) {
    self->i = 0;
    if (self->line < self->lines.count) {
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_PACK};
    } else if (self->extras && self->extras->positioned.count) {
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_POSITIONED};
    } else if (self->extras && self->extras->pending_oof.count) {
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_RESOLVE_POSITIONED};
    } else {
        self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_FINISH};
    }
}

// layout.rs:587-612
void layout_pack(struct layout *self, const struct style_box_style *s) {
    const struct container *c = &self->c;
    size_t b = 1 - c->main;
    int64_t free = layout_unit_raw(self->cross) - self->cross_sum;
    size_t n = self->lines.count;
    struct layout_line *l = &self->lines.at[self->line];
    bool stretch =
        (s->align_content == STYLE_ALIGN_CONTENT_STRETCH || s->align_content == STYLE_ALIGN_CONTENT_NORMAL)
        && free > 0;
    self->line_offset = self->cross_cursor;
    if (s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP) {
        l->cross = self->cross;
    } else if (stretch) {
        int64_t share_next = alignment_share_prefix(free, self->line + 1, n, c->flex_reverse.at[b]);
        int64_t share_here = alignment_share_prefix(free, self->line, n, c->flex_reverse.at[b]);
        l->cross = layout_unit_add_add(l->cross, geometry_unit(share_next - share_here));
    } else {
        self->line_offset +=
            packing_before(packing_lines(s->align_content, c->flex_reverse.at[b]), self->line, n, free);
    }
    self->cross_cursor += (int64_t)layout_unit_raw(l->cross) + layout_unit_raw(c->gap.at[b]);
    self->main_cursor = 0;
    self->auto_index = 0;
    self->i = l->start;
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_PLACE};
}

// Whether the leaf of `node` is present and its natural block size is not final yet.
static bool layout_leaf_not_final(struct layout_tree *tree, struct node_key node) {
    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, node);
    return leaf.some && !leaf.value->natural_block_is_final(leaf.value->self);
}
