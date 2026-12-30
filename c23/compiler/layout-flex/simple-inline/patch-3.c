// layout/flex/src/simple_inline/patch.rs
#include "../layout-flex.h"

// Releases the layouts that `natural` still holds, as Rust drops the array at a return.
static void wrapped_release_natural(struct patched_option *natural) {
    for (size_t i = 0; i < 32; i++) {
        if (natural[i].some) {
            natural[i].some = false;
            patched_drop(&natural[i].value);
        }
    }
}

// Drops a layout that an option holds.
static void wrapped_drop_option(struct patched_option *o) {
    if (o->some) {
        o->some = false;
        patched_drop(&o->value);
    }
}

// A return of None from a row: the siblings are dropped first, then the item, if it is still held.
static struct fragment_id_option wrapped_bail(struct patched_option *natural, struct patched *item) {
    wrapped_release_natural(natural);
    if (item)
        patched_drop(item);
    return (struct fragment_id_option){};
}

static struct layout_unit wrapped_or_zero(struct layout_unit_option o) {
    return o.some ? o.value : LAYOUT_UNIT_ZERO;
}

// Whether an item in a row can share a line with the items around it, by its own alignment.
static bool wrapped_plain_align(enum style_align_self a) {
    return a == STYLE_ALIGN_SELF_AUTO || a == STYLE_ALIGN_SELF_NORMAL || a == STYLE_ALIGN_SELF_STRETCH
           || a == STYLE_ALIGN_SELF_FLEX_START;
}

// What the line search of a row reads.
struct row_view {
    struct layout_tree *tree;
    struct node_key_list kids;
    const struct container_metrics *m;
    const struct calc_table *calc;
    const struct child_list *list;
    const struct fragment_arena *arena;
};

// The top of the line of item `j`, which such an alignment shows.
static struct layout_unit_option wrapped_top(const struct row_view *v, size_t j) {
    const struct style_box_style *jst = v->tree->style(v->tree->self, v->kids.at[j]);
    if (style_box_style_needs_general_sizing(jst) || jst->position != STYLE_POSITION_STATIC)
        return (struct layout_unit_option){};
    for (size_t k = 0; k < 4; k++) {
        if (length_value_is_auto(jst->margin.at[k]))
            return (struct layout_unit_option){};
    }
    if (!wrapped_plain_align(jst->align_self))
        return (struct layout_unit_option){};
    struct layout_unit_option margin;
    enum unit_diagnostic error;
    if (!resolve_length(jst->margin.at[0], v->m->item_basis.at[0], v->calc, &margin, &error))
        return (struct layout_unit_option){};
    struct placed_child_option child = child_list_get(v->list, j);
    if (!child.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true,
                                       layout_unit_sub_sub(child.value.offset.y, wrapped_or_zero(margin))};
}

// Whether item `j` starts where the item before it ends, so that the two stand on one line.
static struct bool_option wrapped_follows(const struct row_view *v, size_t j) {
    struct placed_child_option before = child_list_get(v->list, j - 1);
    if (!before.some)
        return (struct bool_option){};
    struct layout_unit width = fragment_arena_get(v->arena, before.value.fragment)->size.width;
    struct placed_child_option next = child_list_get(v->list, j);
    if (!next.some)
        return (struct bool_option){};
    struct layout_unit end = layout_unit_add_add(before.value.offset.x, width);
    return (struct bool_option){true, layout_unit_compare(end, next.value.offset.x) <= 0};
}

// patch.rs:695-975
struct fragment_id_option flex_patch_wrapped_row(struct flex_patch self, struct child_list list, size_t di,
                                                 struct cold_context *cold, struct job_budget *budget) {
    const struct step_context *ctx = self.ctx;
    const struct container_metrics *m = &self.m;
    struct node_key_list kids = self.info->children;
    const struct style_box_style *s = self.s;
    struct layout_unit old_h = self.old_h;
    struct baselines old_bl = self.old_bl;
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct node_key ch = kids.at[di];
    struct node_info cinfo = tree->node_info(tree->self, ch);
    const struct style_box_style *cs = cinfo.style;
    if (!patch_patchable(cs, &cinfo) || !length_value_is_auto(cs->size.at[1])
        || !length_value_is_auto(cs->min_size.at[1]) || !wrapped_plain_align(cs->align_self))
        return (struct fragment_id_option){};
    struct placed_child_option old_p_opt = child_list_get(&list, di);
    if (!old_p_opt.some)
        return (struct fragment_id_option){};
    struct placed_child old_p = old_p_opt.value;
    const struct fragment *old_f = fragment_arena_get(ctx->arena, old_p.fragment);
    struct space_id old_space_id = old_f->key.first;
    struct layout_size old_sz = old_f->size;
    struct layout_unit old_w = old_sz.width;
    struct layout_unit_x4 pad;
    enum unit_diagnostic error;
    struct layout_unit_option_x4 bases = {
        {m->item_basis.at[0], m->item_basis.at[0], m->item_basis.at[0], m->item_basis.at[0]}};
    if (!resolve_nonneg_edges(&cs->padding, m->item_basis.at[0], calc, &pad, &error))
        return (struct fragment_id_option){};
    struct layout_unit edges_x = patch_padding_box_edges(pad, cs->border).at[0];
    // Its width stays if it did not shrink and its content does not set its minimum.
    if (length_value_is_auto(cs->flex_basis) && !length_value_is_auto(cs->size.at[0])) {
        struct layout_unit_option_option spec =
            geometry_resolve_border_axis(cs->size.at[0], m->item_basis.at[0], cs->box_sizing, edges_x, calc);
        if (!spec.some || !spec.value.some)
            return (struct fragment_id_option){};
        if (layout_unit_compare(old_w, spec.value.value) < 0)
            return (struct fragment_id_option){};
    } else if (!length_value_is_auto(cs->flex_basis)) {
        struct layout_unit_option_option fb =
            geometry_resolve_border_axis(cs->flex_basis, m->item_basis.at[0], cs->box_sizing, edges_x, calc);
        if (!fb.some || !fb.value.some)
            return (struct fragment_id_option){};
        struct layout_unit fb_w = fb.value.value;
        bool least_from_content = style_box_style_automatic_content_minimum(cs, 0);
        // Its earlier content can have made it wider than its basis.
        if (layout_unit_compare(old_w, fb_w) < 0
            || (least_from_content && layout_unit_compare(old_w, fb_w) > 0))
            return (struct fragment_id_option){};
        if (least_from_content) {
            if (support_height_sets_width(&self.m, ctx, cold, ch))
                return (struct fragment_id_option){};
            struct env_revision env = self.space->env;
            struct layout_unit_option over = intrinsic_content_width_over(
                ch, (struct env_revision_layout_unit_option_pair){env, m->item_basis.at[0]}, fb_w, ctx, cold,
                budget, 4);
            if (!over.some || layout_unit_compare(over.value, fb_w) > 0)
                return (struct fragment_id_option){};
        }
    } else {
        return (struct fragment_id_option){};
    }
    // An item wider than its line has only its minimum to keep it from shrinking.
    struct layout_unit_option_x4 margins;
    if (!resolve_lengths_4(cs->margin, bases, calc, &margins, &error))
        return (struct fragment_id_option){};
    struct layout_unit ch_mt = wrapped_or_zero(margins.at[0]);
    struct layout_unit ch_mr = wrapped_or_zero(margins.at[1]);
    struct layout_unit ch_mb = wrapped_or_zero(margins.at[2]);
    struct layout_unit ch_ml = wrapped_or_zero(margins.at[3]);
    if (cs->flex_shrink > 0.f && style_box_style_automatic_content_minimum(cs, 0)) {
        if (!m->c_inner.at[0].some)
            return (struct fragment_id_option){};
        struct layout_unit sum = layout_unit_add_add(layout_unit_add_add(ch_ml, old_w), ch_mr);
        if (layout_unit_compare(sum, m->c_inner.at[0].value) > 0)
            return (struct fragment_id_option){};
    }
    struct row_view view = {tree, kids, m, calc, &list, ctx->arena};
    // The top of the line of an item, which such an alignment shows.
    struct layout_unit_option line_top_opt = wrapped_top(&view, di);
    if (!line_top_opt.some)
        return (struct fragment_id_option){};
    struct layout_unit line_top = line_top_opt.value;
    // Lines without a height share their top, and the next one starts further left.
    size_t line_start = di;
    size_t line_end = di + 1;
    while (line_start > 0) {
        struct layout_unit_option above = wrapped_top(&view, line_start - 1);
        if (!above.some)
            return (struct fragment_id_option){};
        if (!layout_unit_equal(above.value, line_top))
            break;
        line_start--;
        if (di - line_start >= 32)
            return (struct fragment_id_option){};
        struct bool_option follows = wrapped_follows(&view, line_start + 1);
        if (!follows.some || !follows.value)
            return (struct fragment_id_option){};
    }
    while (line_end < kids.count) {
        struct layout_unit_option below = wrapped_top(&view, line_end);
        if (!below.some)
            return (struct fragment_id_option){};
        if (!layout_unit_equal(below.value, line_top))
            break;
        line_end++;
        if (line_end - line_start > 32)
            return (struct fragment_id_option){};
        struct bool_option follows = wrapped_follows(&view, line_end - 1);
        if (!follows.some || !follows.value)
            return (struct fragment_id_option){};
    }
    struct layout_unit old_line_cross = LAYOUT_UNIT_ZERO;
    for (size_t j = line_start; j < line_end; j++) {
        const struct style_box_style *jst = tree->style(tree->self, kids.at[j]);
        struct layout_unit_option_x4 jm;
        if (!resolve_lengths_4(jst->margin, bases, calc, &jm, &error))
            return (struct fragment_id_option){};
        struct placed_child_option pj = child_list_get(&list, j);
        if (!pj.some)
            return (struct fragment_id_option){};
        struct layout_unit height = fragment_arena_get(ctx->arena, pj.value.fragment)->size.height;
        struct layout_unit cross = layout_unit_add_add(layout_unit_add_add(wrapped_or_zero(jm.at[0]), height),
                                                       wrapped_or_zero(jm.at[2]));
        old_line_cross = MAX_OF(layout_unit_compare, old_line_cross, cross);
    }
    const struct constraint_space old_sp = fragment_arena_space(ctx->arena, old_space_id);
    struct constraint_space unstretched = constraint_space_default();
    unstretched.writing = (struct writing){};
    unstretched.env = self.space->env;
    unstretched.new_formatting_context = true;
    unstretched.percent_basis = m->item_basis;
    struct definite old_def =
        old_sp.fixed.at[0].some ? old_sp.fixed.at[0].value.second : (struct definite){true};
    unstretched.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {old_w, old_def}};
    unstretched.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = old_w};
    struct node_key_node_info_ref_pair edited = {ch, &cinfo};
    struct patched_option item_opt =
        flex_patch_lay_out(&self, edited, &unstretched, old_p.fragment, old_w, cold, budget);
    if (!item_opt.some)
        return (struct fragment_id_option){};
    struct patched item = item_opt.value;
    struct layout_unit new_outer_h = layout_unit_add_add(layout_unit_add_add(ch_mt, item.size.at[1]), ch_mb);
    // Measure siblings' natural heights only when the edited item shrank below `old_line_cross`
    // so we handle both grow and shrink toggles in O(line_len).
    struct patched_option natural[32] = {};
    struct layout_unit new_line_cross = MAX_OF(layout_unit_compare, new_outer_h, LAYOUT_UNIT_ZERO);
    if (layout_unit_compare(new_outer_h, old_line_cross) < 0) {
        for (size_t j = line_start; j < line_end; j++) {
            if (j == di)
                continue;
            struct node_key jk = kids.at[j];
            struct node_info jinfo = tree->node_info(tree->self, jk);
            const struct style_box_style *jst = jinfo.style;
            struct placed_child_option jpo = child_list_get(&list, j);
            if (!jpo.some)
                return wrapped_bail(natural, &item);
            struct placed_child jp = jpo.value;
            const struct fragment *jf = fragment_arena_get(ctx->arena, jp.fragment);
            struct space_id jsp_id = jf->key.first;
            struct layout_size jold_sz = jf->size;
            struct layout_unit_option_x4 jm;
            if (!resolve_lengths_4(jst->margin, bases, calc, &jm, &error))
                return wrapped_bail(natural, &item);
            struct layout_unit jmt = wrapped_or_zero(jm.at[0]);
            struct layout_unit jmb = wrapped_or_zero(jm.at[2]);
            struct constraint_space jsp = fragment_arena_space(ctx->arena, jsp_id);
            if (!jsp.fixed.at[1].some) {
                struct layout_unit cross = layout_unit_add_add(layout_unit_add_add(jmt, jold_sz.height), jmb);
                new_line_cross = MAX_OF(layout_unit_compare, new_line_cross, cross);
                continue;
            }
            if (!patch_holds_boxes(jst, &jinfo))
                return wrapped_bail(natural, &item);
            struct constraint_space j_un = jsp;
            j_un.fixed.at[1] = (struct layout_unit_definite_pair_option){};
            j_un.available.at[1] = (struct available){.kind = AVAILABLE_MAX_CONTENT};
            struct patched_option sib_opt =
                flex_patch_lay_out(&self, (struct node_key_node_info_ref_pair){jk, &jinfo}, &j_un,
                                   jp.fragment, jold_sz.width, cold, budget);
            if (!sib_opt.some)
                return wrapped_bail(natural, &item);
            struct patched sibling = sib_opt.value;
            struct layout_unit cross = layout_unit_add_add(layout_unit_add_add(jmt, sibling.size.at[1]), jmb);
            new_line_cross = MAX_OF(layout_unit_compare, new_line_cross, cross);
            natural[j - line_start] = (struct patched_option){true, sibling};
        }
    }
    struct layout_unit dy = layout_unit_sub_sub(new_line_cross, old_line_cross);
    struct layout_unit new_h = layout_unit_add_add(old_h, dy);
    struct layout_unit di_target_h =
        MAX_OF(layout_unit_compare, layout_unit_sub_sub(layout_unit_sub_sub(new_line_cross, ch_mt), ch_mb),
               LAYOUT_UNIT_ZERO);
    enum style_align_items di_align = style_box_style_alignment_in(cs, s);
    bool di_stretch = di_align == STYLE_ALIGN_ITEMS_STRETCH || di_align == STYLE_ALIGN_ITEMS_NORMAL;
    // Stretched, an item gives the percentages in it a height even where it keeps its own.
    if (di_stretch
        && (!layout_unit_equal(di_target_h, item.size.at[1]) || natural_info_may_read_basis(&cinfo, 1))) {
        patched_drop(&item);
        struct constraint_space stretched = unstretched;
        stretched.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {di_target_h, {true}}};
        stretched.available.at[1] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = di_target_h};
        struct patched_option again =
            flex_patch_lay_out(&self, edited, &stretched, old_p.fragment, old_w, cold, budget);
        if (!again.some)
            return wrapped_bail(natural, nullptr);
        item = again.value;
    }
    if (!flex_patch_fits(&self, &item, old_p.offset, new_h))
        return wrapped_bail(natural, &item);
    struct layout_unit di_last = item.baselines.last.some ? item.baselines.last.value : item.size.at[1];
    flex_patch_place(&self, &list, di, item, old_p.offset, cold);
    // Re-stretch siblings on the same line if line cross height changed.
    uint32_t touched = 1;
    if (!layout_unit_equal(dy, LAYOUT_UNIT_ZERO)) {
        for (size_t j = line_start; j < line_end; j++) {
            if (j == di)
                continue;
            struct patched_option sibling_opt = natural[j - line_start];
            natural[j - line_start] = (struct patched_option){};
            struct node_key jk = kids.at[j];
            struct node_info jinfo = tree->node_info(tree->self, jk);
            const struct style_box_style *jst = jinfo.style;
            enum style_align_items j_align = style_box_style_alignment_in(jst, s);
            bool j_stretch = (j_align == STYLE_ALIGN_ITEMS_STRETCH || j_align == STYLE_ALIGN_ITEMS_NORMAL)
                             && length_value_is_auto(jst->size.at[1]);
            if (!j_stretch) {
                wrapped_drop_option(&sibling_opt);
                continue;
            }
            if (!patch_holds_boxes(jst, &jinfo) || !length_value_is_auto(jst->min_size.at[1])
                || !length_value_is_auto(jst->max_size.at[1])) {
                wrapped_drop_option(&sibling_opt);
                return wrapped_bail(natural, nullptr);
            }
            struct placed_child_option jpo = child_list_get(&list, j);
            if (!jpo.some) {
                wrapped_drop_option(&sibling_opt);
                return wrapped_bail(natural, nullptr);
            }
            struct placed_child jp = jpo.value;
            const struct fragment *jf = fragment_arena_get(ctx->arena, jp.fragment);
            struct space_id jsp_id = jf->key.first;
            struct layout_size jold_sz = jf->size;
            struct layout_unit_option_x4 jm;
            if (!resolve_lengths_4(jst->margin, bases, calc, &jm, &error)) {
                wrapped_drop_option(&sibling_opt);
                return wrapped_bail(natural, nullptr);
            }
            struct layout_unit j_target_h =
                MAX_OF(layout_unit_compare,
                       layout_unit_sub_sub(layout_unit_sub_sub(new_line_cross, wrapped_or_zero(jm.at[0])),
                                           wrapped_or_zero(jm.at[2])),
                       LAYOUT_UNIT_ZERO);
            if (layout_unit_equal(j_target_h, jold_sz.height)) {
                wrapped_drop_option(&sibling_opt);
                continue;
            }
            struct patched sibling_item;
            if (sibling_opt.some && layout_unit_equal(sibling_opt.value.size.at[1], j_target_h)
                && !natural_info_may_read_basis(&jinfo, 1)) {
                sibling_item = sibling_opt.value;
            } else {
                wrapped_drop_option(&sibling_opt);
                struct constraint_space jspace = fragment_arena_space(ctx->arena, jsp_id);
                jspace.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {j_target_h, {true}}};
                jspace.available.at[1] =
                    (struct available){.kind = AVAILABLE_DEFINITE, .definite = j_target_h};
                struct patched_option lo =
                    flex_patch_lay_out(&self, (struct node_key_node_info_ref_pair){jk, &jinfo}, &jspace,
                                       jp.fragment, jold_sz.width, cold, budget);
                if (!lo.some)
                    return wrapped_bail(natural, nullptr);
                sibling_item = lo.value;
            }
            if (!flex_patch_fits(&self, &sibling_item, jp.offset, new_h)) {
                patched_drop(&sibling_item);
                return wrapped_bail(natural, nullptr);
            }
            flex_patch_place(&self, &list, j, sibling_item, jp.offset, cold);
            touched += 1;
        }
        child_list_shift_y_from(&list, ctx->arena, line_end, dy);
    }
    if (layout_unit_compare(dy, LAYOUT_UNIT_ZERO) < 0
        && !fragment_arena_holds_overflow(ctx->arena, tree, &list, new_h))
        return wrapped_bail(natural, nullptr);
    struct layout_unit_option first_bl;
    if (line_start == 0) {
        struct placed_child_option p0 = child_list_get(&list, 0);
        if (!p0.some)
            return wrapped_bail(natural, nullptr);
        const struct fragment *f = fragment_arena_get(ctx->arena, p0.value.fragment);
        struct layout_unit bl = f->baselines.first.some ? f->baselines.first.value : f->size.height;
        first_bl = (struct layout_unit_option){true, layout_unit_add_add(p0.value.offset.y, bl)};
    } else {
        first_bl = old_bl.first;
    }
    struct layout_unit_option last_bl;
    if (line_end == kids.count) {
        if (di + 1 == line_end) {
            last_bl = (struct layout_unit_option){true, layout_unit_add_add(old_p.offset.y, di_last)};
        } else {
            struct placed_child_option pl = child_list_get(&list, line_end - 1);
            if (!pl.some)
                return wrapped_bail(natural, nullptr);
            const struct fragment *f = fragment_arena_get(ctx->arena, pl.value.fragment);
            struct layout_unit bl = f->baselines.last.some ? f->baselines.last.value : f->size.height;
            last_bl = (struct layout_unit_option){true, layout_unit_add_add(pl.value.offset.y, bl)};
        }
    } else if (old_bl.last.some) {
        last_bl = (struct layout_unit_option){true, layout_unit_add_add(old_bl.last.value, dy)};
    } else {
        last_bl = (struct layout_unit_option){};
    }
    struct baselines baselines = {first_bl, last_bl};
    struct fragment_id_option result =
        flex_patch_finish(self, list, new_h, baselines, (struct layout_rect_option){}, touched, cold, budget);
    wrapped_release_natural(natural);
    return result;
}

// patch.rs:978-1062
// Whether the width of the box is given: the question the cold path asks of a flex child.
static bool patch_height_given(void *context) {
    const struct constraint_space *space = context;
    return space->fixed.at[1].some;
}

// The cold inline answer of a nested container, or none where the cold path declines.
static struct fragment_id_option patch_cold_solve(struct node_key child, const struct node_info *info,
                                                  enum style_display display,
                                                  const struct constraint_space *child_space,
                                                  const struct step_context *ctx, struct cold_context *cold,
                                                  struct fragment_id_option child_prev,
                                                  struct job_budget *budget, uint8_t depth) {
    if (depth == 0)
        return (struct fragment_id_option){};
    if (display == STYLE_DISPLAY_FLEX) {
        if (cold_context_is_declined(cold, child, patch_height_given, (void *)child_space))
            return (struct fragment_id_option){};
        struct fragment_id_option saved = REPLACE(&cold->prev, child_prev);
        struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(cold);
        struct fragment_id_option res = entry_solve_simple_flex(
            (struct node_key_node_info_ref_pair){child, info}, child_space,
            (struct space_id_epoch_pair_option){}, ctx, cold, budget, (uint8_t)(depth - 1));
        cold->prev = saved;
        if (!res.some)
            cold_context_truncate_obs(cold, obs_mark);
        bool transient = cold_context_take_transient_decline(cold);
        if (!res.some && !transient && depth > 1 && child_space->available.at[0].kind != AVAILABLE_MIN_CONTENT
            && child_space->available.at[1].kind != AVAILABLE_MIN_CONTENT)
            cold_context_mark_declined(cold, child);
        if (transient)
            cold_context_mark_transient_decline(cold);
        return res;
    }
    enum solver solver;
    switch (display) {
    case STYLE_DISPLAY_BLOCK:
        solver = SOLVER_BLOCK;
        break;
    case STYLE_DISPLAY_GRID:
    case STYLE_DISPLAY_GRID_LANES:
        solver = SOLVER_GRID;
        break;
    default:
        return (struct fragment_id_option){};
    }
    struct step_context child_ctx = step_context_cold_child(ctx, child);
    struct question_kind qk = {.kind = QUESTION_KIND_LAYOUT, .layout = *child_space};
    uint8_t used = (uint8_t)(cold_context_depth(cold) - depth);
    struct frame_answer_layout_refusal_result_option answer =
        cold_context_try_answer(cold, solver, &qk, &child_ctx, child_prev, used, budget);
    if (answer.some && answer.value.ok && answer.value.value.kind == FRAME_ANSWER_LAYOUT)
        return (struct fragment_id_option){true, answer.value.value.layout};
    return (struct fragment_id_option){};
}

// patch.rs:984-1062
struct fragment_id_option patch_solve_child_container(
    struct node_key_node_info_ref_pair arg0, enum style_display display,
    const struct constraint_space *child_space, const struct step_context *ctx, struct cold_context *cold,
    struct fragment_id_option child_prev, struct job_budget *budget, uint8_t depth) {
    struct node_key child = arg0.first;
    const struct node_info *info = arg0.second;
    bool held = cold_context_hold_general(cold, !child_space->fixed.at[0].some);
    bool general = cold_context_asks_generally(cold);
    struct fragment_id_option solved =
        patch_cold_solve(child, info, display, child_space, ctx, cold, child_prev, budget, depth);
    cold->general_held = held;
    if (solved.some || !general)
        return solved;
    // A grid repeats rows up to a percentage limit, which counts as none in its base size.
    const struct style_box_style *s = info->style;
    if (!child_space->fixed.at[1].some && s->grid_container.auto_repeat.at[1].some) {
        const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
        if (length_value_reads_basis(s->min_size.at[1], calc)
            || length_value_reads_basis(s->max_size.at[1], calc))
            return (struct fragment_id_option){};
    }
    uint8_t used = (uint8_t)(cold_context_depth(cold) - depth);
    struct fragment_id_u64_pair_option answer =
        cold_context_or_general(cold, (struct node_key_node_info_ref_pair){child, info}, child_space,
                                (struct fragment_id_u64_pair_option){}, used, budget);
    if (!answer.some)
        return (struct fragment_id_option){};
    return (struct fragment_id_option){true, answer.value.first};
}
