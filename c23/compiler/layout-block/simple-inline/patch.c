// layout/block/src/simple_inline/patch.rs
#include "../layout-block.h"

// patch.rs:60-63
struct dirty_scan {
    size_t first;
    bool has_first;
    size_t last;
};

static bool dirty_scan_child(void *context, size_t i) {
    struct dirty_scan *scan = context;
    scan->last = i;
    if (!scan->has_first) {
        scan->has_first = true;
        scan->first = i;
    }
    return i - scan->first < 16;
}

// The list is dropped on every refusal once it is cloned: a held list releases its children.
static struct fragment_id_option patch_abandon(struct child_list *list) {
    child_list_drop(list);
    return (struct fragment_id_option){};
}

// patch.rs:14-238
struct fragment_id_option patch_try_patch_prev_block(struct node_key node, const struct constraint_space *sp,
                                                     struct space_id_epoch_pair_option key,
                                                     const struct node_info *info, struct fragment_id pf,
                                                     const struct step_context *ctx,
                                                     struct cold_context *cold, struct job_budget *budget,
                                                     uint8_t depth) {
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    const struct style_box_style *s = info->style;
    struct node_key_list kids = info->children;
    struct geometry_metrics metrics = {};
    enum unit_diagnostic metrics_error = {};
    if (!geometry_metrics_new(s, sp, calc, &metrics, &metrics_error))
        return (struct fragment_id_option){};
    bool separate =
        !tree->parent(tree->self, node).some || sp->new_formatting_context || geometry_separate(s);
    // A patch can skip the entire prefix, but baseline collection reads
    // it. A leading legend belongs to the border, outside that scan.
    // A float in it can stand beside a changed child further down.
    if (info->deps.clearance != 0 || !resume_container(&metrics, s, sp, separate))
        return (struct fragment_id_option){};
    if (kids.count == 0 || !resume_child_style_ok(tree->style(tree->self, kids.at[0]))) {
        return (struct fragment_id_option){};
    }
    struct layout_unit_option inner = geometry_metrics_inner(&metrics, 0);
    if (!inner.some)
        return (struct fragment_id_option){};
    struct layout_unit inner_w = inner.value;
    struct layout_unit target_w = geometry_metrics_used(&metrics, 0, GEOMETRY_Z);
    struct constraint_space norm = constraint_space_normalize_for(sp, info->deps, info->hints);
    const struct fragment *f = fragment_arena_get(ctx->arena, pf);
    bool same = node_key_equal(f->node, node) && info->style_epoch.value <= f->key.second.value
                && child_list_len(&f->children) == kids.count
                && layout_sides_equal(f->padding, metrics.padding) && layout_sides_equal(f->border, s->border)
                && layout_unit_equal(f->size.width, target_w) && f->proof == HEIGHT_PROOF_MEASURED
                && estimate_revision_option_equal(f->provisional, ctx->provisional)
                && out_of_flows_deref(&f->out_of_flow).count == 0
                && layout_rect_equal(f->overflow, cold_child_border_box(f->size));
    if (!same)
        return (struct fragment_id_option){};
    struct space_id prev_space_id = f->key.first;
    struct constraint_space prev_space = fragment_arena_space(ctx->arena, prev_space_id);
    if (!constraint_space_equal(&prev_space, &norm))
        return (struct fragment_id_option){};
    struct dirty_scan scan = {};
    if (!cold_context_each_changed_child(cold, ctx, pf, kids, dirty_scan_child, &scan)) {
        return (struct fragment_id_option){};
    }
    if (!scan.has_first)
        return (struct fragment_id_option){};
    size_t first = scan.first;
    size_t last_dirty = scan.last;
    size_t remaining_kids = kids.count - first;
    uint32_t needed = (uint32_t)(remaining_kids < 32 ? remaining_kids : 32) * 3 + 4;
    if (budget->remaining < needed)
        return (struct fragment_id_option){};
    struct layout_sum cursor = {};
    struct margin_strut pending = {};
    if (first > 0) {
        struct placed_child_option prev =
            child_list_get(&fragment_arena_get(ctx->arena, pf)->children, first - 1);
        if (!prev.some)
            return (struct fragment_id_option){};
        struct layout_sum_margin_strut_pair_option flow = resume_flow_after(
            ctx->arena, prev.value, tree->style(tree->self, kids.at[first - 1]), inner_w, calc);
        if (!flow.some)
            return (struct fragment_id_option){};
        cursor = flow.value.first;
        pending = flow.value.second;
    } else {
        cursor = layout_sum_add_unit(LAYOUT_SUM_ZERO, metrics.start.y);
    }
    bool rec_obs = cold_context_recording_obs(cold);
    struct u64_option prev_serial = {};
    if (rec_obs) {
        prev_serial = cold_context_prev_serial(cold, node);
        if (!prev_serial.some)
            return (struct fragment_id_option){};
    }
    struct child_list list = child_list_clone(&fragment_arena_get(ctx->arena, pf)->children);
    uint32_t touched = 0;
    for (size_t i = first; i <= last_dirty; i++) {
        struct node_key ch = kids.at[i];
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        struct layout_sides_option margins = resume_flow_margins(cs, inner_w, calc);
        if (!margins.some)
            return patch_abandon(&list);
        struct layout_sides m = margins.value;
        struct margin_strut strut = geometry_margin(pending, m.top);
        struct layout_unit base = layout_sum_saturate_to_unit(cursor);
        struct constraint_space child_space = simple_inline_in_flow_space(
            cs, &cinfo, m, inner_w, (struct layout_unit_option){}, strut, sp->env, calc);
        struct fragment_id_bool_pair reused = {};
        struct fragment_id_option reuse_error = {};
        bool reused_ok = cold_context_reuse_child(cold, ctx, (struct fragment_id_size_pair_option){},
                                                  (struct node_key_node_info_ref_pair){ch, &cinfo},
                                                  &child_space, &reused, &reuse_error);
        struct fragment_id child_id = {};
        uint64_t child_run = 0;
        struct child_summary child = {};
        if (reused_ok) {
            child_id = reused.first;
            struct child_summary_option read = fragment_arena_read_child(ctx->arena, child_id, cs);
            if (!read.some)
                return patch_abandon(&list);
            child = read.value;
        } else {
            struct measure_leaf_mut_option source = simple_inline_simple_child(tree, ch, &cinfo, cold);
            if (!source.some)
                return patch_abandon(&list);
            struct placed_child_option old_child = child_list_get(&list, i);
            struct fragment_id_option child_prev = {old_child.some, old_child.value.fragment};
            struct fragment_id_u64_child_summary_triple_option solved = simple_inline_solve_simple_child(
                (struct node_key_node_info_ref_measure_leaf_mut_triple){ch, &cinfo, source.value},
                &child_space, child_prev, ctx, cold, budget, depth);
            if (!solved.some)
                return patch_abandon(&list);
            child_id = solved.value.first;
            child_run = solved.value.second;
            child = solved.value.third;
        }
        struct layout_unit x = layout_unit_add_add(metrics.start.x, m.left);
        if (!resume_child_fits(&child, m, x, inner_w, metrics.start.x)) {
            fragment_arena_release(ctx->arena, child_id);
            return patch_abandon(&list);
        }
        struct layout_unit lead =
            child_space.new_formatting_context
                ? geometry_sum(strut)
                : (child.bfc_block_offset.some ? child.bfc_block_offset.value : geometry_sum(strut));
        struct layout_unit offset_y = layout_unit_add_add(base, lead);
        if (prev_serial.some) {
            cold_context_record_obs(
                cold,
                cold_obs_layout((struct node_key_solver_u64_triple){node, SOLVER_BLOCK, prev_serial.value},
                                (struct node_key_solver_u64_triple){
                                    ch, style_display_child_solver(cs->display), child_run},
                                child_id));
        }
        child_list_replace(
            &list, ctx->arena, i,
            (struct placed_child){.fragment = child_id, .offset = geometry_point(x, offset_y)});
        fragment_arena_release(ctx->arena, child_id);
        cursor = layout_sum_add_unit(layout_sum_add_unit(cursor, layout_unit_sub_sub(offset_y, base)),
                                     child.size.height);
        pending = geometry_margin(child.end_margin_strut, m.bottom);
        touched += 1;
    }
    for (size_t i = last_dirty + 1; i < kids.count; i++) {
        struct node_key ch = kids.at[i];
        const struct style_box_style *cs = tree->style(tree->self, ch);
        struct layout_sides_option margins = resume_flow_margins(cs, inner_w, calc);
        if (!margins.some)
            return patch_abandon(&list);
        struct layout_sides m = margins.value;
        struct placed_child_option old_opt = child_list_get(&list, i);
        if (!old_opt.some)
            return patch_abandon(&list);
        struct placed_child old = old_opt.value;
        const struct fragment *old_f = fragment_arena_get(ctx->arena, old.fragment);
        struct space_id old_space_id = old_f->key.first;
        struct layout_unit old_h = old_f->size.height;
        struct margin_strut old_end = old_f->end_margin_strut;
        bool old_sc = old_f->self_collapsing;
        struct layout_unit_option old_bfc_off = old_f->bfc_block_offset;
        bool old_ok = resume_child_placed_ok(old_f, cs, m, old.offset.x, inner_w, metrics.start.x);
        if (old_sc || !old_ok)
            return patch_abandon(&list);
        bool child_bfc = geometry_separate(cs) || tree->has_measured_leaf(tree->self, ch);
        struct margin_strut strut = geometry_margin(pending, m.top);
        if (!child_bfc) {
            struct constraint_space old_space = fragment_arena_space(ctx->arena, old_space_id);
            if (!margin_strut_equal(old_space.margin_strut, strut))
                return patch_abandon(&list);
        }
        struct layout_unit base = layout_sum_saturate_to_unit(cursor);
        struct layout_unit lead =
            child_bfc ? geometry_sum(strut) : (old_bfc_off.some ? old_bfc_off.value : geometry_sum(strut));
        struct layout_unit offset_y = layout_unit_add_add(base, lead);
        if (i > 0 && layout_unit_equal(offset_y, old.offset.y))
            break;
        if (budget->remaining < 3)
            return patch_abandon(&list);
        child_list_replace(
            &list, ctx->arena, i,
            (struct placed_child){
                .fragment = old.fragment,
                .offset = geometry_point(layout_unit_add_add(metrics.start.x, m.left), offset_y)});
        cursor = layout_sum_add_unit(layout_sum_add_unit(cursor, layout_unit_sub_sub(offset_y, base)), old_h);
        pending = geometry_margin(old_end, m.bottom);
        touched += 1;
    }
    struct placed_child_option last_opt = child_list_get(&list, kids.count - 1);
    if (!last_opt.some)
        return patch_abandon(&list);
    // The end of the flow is read from its offset, which a relative inset moves.
    const struct style_box_style *last_style = tree->style(tree->self, kids.at[kids.count - 1]);
    struct layout_sum_margin_strut_pair_option after =
        resume_flow_after(ctx->arena, last_opt.value, last_style, inner_w, calc);
    if (!after.some)
        return patch_abandon(&list);
    struct layout_sum end_cursor = layout_sum_add_unit(after.value.first, geometry_sum(after.value.second));
    struct layout_unit height = geometry_metrics_used(
        &metrics, 1, layout_sum_saturate_to_unit(layout_sum_sub_unit(end_cursor, metrics.start.y)));
    if (layout_unit_compare(height, fragment_arena_get(ctx->arena, pf)->size.height) < 0
        && !fragment_arena_holds_overflow(ctx->arena, tree, &list, height)) {
        return patch_abandon(&list);
    }
    struct baselines_option baselines = resume_compute_baselines(ctx->arena, tree, kids, &list);
    if (!baselines.some)
        return patch_abandon(&list);
    struct layout_size size = {.width = target_w, .height = height};
    uint64_t charge = (uint64_t)touched * 3 + 3;
    job_budget_charge(budget, charge > UINT32_MAX ? UINT32_MAX : (uint32_t)charge);
    struct fragment frag = fragment_default();
    frag.node = node;
    frag.size = size;
    frag.children = list;
    frag.padding = metrics.padding;
    frag.border = s->border;
    frag.baselines = baselines.value;
    frag.overflow = cold_child_border_box(size);
    frag.bfc_block_offset = (struct layout_unit_option){
        true, sp->bfc_offset.some ? sp->bfc_offset.value.y : geometry_sum(sp->margin_strut)};
    frag.proof = HEIGHT_PROOF_MEASURED;
    frag.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert_box(ctx->arena, key, sp, info, frag);
    if (prev_serial.some) {
        cold_context_set_last_serial(cold, prev_serial.value);
        // Without one before, a child that stands may be one that `resume` cannot place.
        if (cold_context_bookmark_dirty(cold, node, pf).some) {
            cold_context_record_bookmark(cold, node, id, prev_serial.value);
        }
    }
    return (struct fragment_id_option){true, id};
}
