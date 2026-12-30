// layout/block/src/simple_inline.rs
#include "layout-block.h"

static bool simple_inline_reusable_child_style_ok(const struct style_box_style *cs,
                                                  const struct node_info *info);
static bool simple_inline_is_simple_block(struct layout_tree *tree, struct node_key node,
                                          const struct node_info *info);
static bool simple_inline_is_image_of_given_width(const struct style_box_style *style,
                                                  struct measure_leaf *source);
static bool simple_inline_is_short(struct cold_context *cold, const struct job_budget *budget, uint8_t depth);

// The children of a box that a closure counts, for `start_run` and the closures of the body.
struct simple_inline_shown {
    struct layout_tree *tree;
    struct node_key_list kids;
};

// simple_inline.rs:17-19
bool simple_inline_zero_gutter_overflow(const struct style_box_style *s) {
    return !style_box_style_has_gutter(s);
}

// simple_inline.rs:22-32
static bool simple_inline_reusable_child_style_ok(const struct style_box_style *cs,
                                                  const struct node_info *info) {
    return (cs->position == STYLE_POSITION_STATIC || cs->position == STYLE_POSITION_RELATIVE)
           && geometry_plain_placement(cs) && !cs->block && !info->has_text && info->deps.nan_lengths == 0
           && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
               || cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES);
}

// Whether the content alignment of a box is active, which keeps the box out of the simple paths.
static bool simple_inline_aligns_content(const struct style_box_style *s) {
    struct content_alignment_alignment alignment = content_alignment_alignment_new(s);
    return content_alignment_alignment_is_active(&alignment);
}

// simple_inline.rs:34-50
static bool simple_inline_is_simple_block(struct layout_tree *tree, struct node_key node,
                                          const struct node_info *info) {
    const struct style_box_style *s = info->style;
    return (s->display == STYLE_DISPLAY_BLOCK
            || (s->display == STYLE_DISPLAY_INLINE
                && (s->position == STYLE_POSITION_ABSOLUTE || s->position == STYLE_POSITION_FIXED)))
           && writing_equal(s->writing, (struct writing){}) && info->deps.viewport == 0
           && !style_box_style_uses_ratio(s) && !s->block && !style_box_style_uses_intrinsic_keyword(s, 0)
           && simple_inline_zero_gutter_overflow(s) && geometry_plain_justify_items(s)
           && !simple_inline_aligns_content(s) && !info->has_text && !info->has_leaf
           && !tree->text_style(tree->self, node)->properties.some;
}

// A length that is a nonnegative finite px, or a percentage.
static bool simple_inline_given(struct length_value v) {
    return length_value_is_nonneg_finite_px(v) || length_value_is_percentage(v);
}

static bool simple_inline_auto_or_given(struct length_value v) {
    return length_value_is_auto(v) || simple_inline_given(v);
}

static bool simple_inline_auto_or_px(struct length_value v) {
    return length_value_is_auto(v) || length_value_is_nonneg_finite_px(v);
}

// simple_inline.rs:56-66
// Whether the leaf is an image whose width its style gives, in lengths or percentages of the
// known width around it, and whose height its style or that width gives. The caller leaves out
// ratios. A percentage of a height is left out too: the height around the image can follow from
// its own.
static bool simple_inline_is_image_of_given_width(const struct style_box_style *style,
                                                  struct measure_leaf *source) {
    return leaf_sizing_is_replaced(style->leaf_sizing) && simple_inline_given(style->size.at[0])
           && simple_inline_auto_or_px(style->size.at[1])
           && simple_inline_auto_or_given(style->min_size.at[0])
           && simple_inline_auto_or_given(style->max_size.at[0])
           && simple_inline_auto_or_px(style->min_size.at[1])
           && simple_inline_auto_or_px(style->max_size.at[1]) && !source->text_can_overflow(source->self);
}

// simple_inline.rs:72-117
struct measure_leaf_mut_option simple_inline_simple_child(struct layout_tree *tree, struct node_key ch,
                                                          const struct node_info *info,
                                                          struct cold_context *cold) {
    const struct style_box_style *cs = info->style;
    if (!simple_inline_reusable_child_style_ok(cs, info) || style_box_style_uses_intrinsic_keyword(cs, 0))
        return (struct measure_leaf_mut_option){};
    if (cs->display == STYLE_DISPLAY_BLOCK) {
        if (style_box_style_uses_ratio(cs) || !simple_inline_zero_gutter_overflow(cs)
            || tree->text_style(tree->self, ch)->properties.some)
            return (struct measure_leaf_mut_option){};
        if (info->children.count > 0) {
            bool simple =
                !info->has_leaf && geometry_plain_justify_items(cs) && !simple_inline_aligns_content(cs);
            return simple ? (struct measure_leaf_mut_option){true, nullptr}
                          : (struct measure_leaf_mut_option){};
        }
        if (!info->has_leaf)
            return (struct measure_leaf_mut_option){true, nullptr};
        if (!cold_context_has_builtin_leaf(cold))
            return (struct measure_leaf_mut_option){};
        struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, ch);
        struct measure_leaf *src = leaf.some ? leaf.value : nullptr;
        if (src && (simple_is_simple_leaf(cs, src) || simple_inline_is_image_of_given_width(cs, src)))
            return (struct measure_leaf_mut_option){true, src};
        return (struct measure_leaf_mut_option){};
    }
    bool supported;
    if (cs->display == STYLE_DISPLAY_FLEX) {
        supported = simple_inline_zero_gutter_overflow(cs) && cold_context_has_builtin(cold, SOLVER_FLEX);
    } else if (cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES) {
        supported = resolve_non_scrolling_overflow(cs) && cold_context_has_builtin(cold, SOLVER_GRID);
    } else {
        supported = false;
    }
    bool simple = supported && !info->has_leaf && info->children.count > 0 && !style_box_style_uses_ratio(cs);
    return simple ? (struct measure_leaf_mut_option){true, nullptr} : (struct measure_leaf_mut_option){};
}

// Counts the shown children of a box: those whose display is not `none`.
static size_t simple_inline_count_shown(void *context) {
    const struct simple_inline_shown *shown = context;
    size_t count = 0;
    EACH (ch, shown->kids)
        count += shown->tree->style(shown->tree->self, *ch)->display != STYLE_DISPLAY_NONE;
    return count;
}

// Whether a question about a block gives it a height, as the cold cache asks.
static bool simple_inline_kind_gives_height(void *context) {
    return cold_gives_height(context);
}

// simple_inline.rs:120-151
struct frame_answer_layout_refusal_result_option simple_inline_try_answer_cold_block(
    const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget) {
    if (ctx->provisional.some || !cold_context_has_builtin(cold, SOLVER_BLOCK))
        return (struct frame_answer_layout_refusal_result_option){};
    if (kind->kind == QUESTION_KIND_INTRINSIC) {
        if (cold_context_recording_obs(cold))
            return (struct frame_answer_layout_refusal_result_option){};
        struct layout_unit enough = cold_context_take_enough(cold, &kind->intrinsic);
        struct min_max_sizes_option sizes = intrinsic_try_answer_cold_block_intrinsic(
            ctx->node, &kind->intrinsic, enough, ctx, cold, budget, 0);
        if (!sizes.some)
            return (struct frame_answer_layout_refusal_result_option){};
        return (struct frame_answer_layout_refusal_result_option){
            true, {.ok = true, .value = {.kind = FRAME_ANSWER_INTRINSIC, .intrinsic = sizes.value}}};
    }
    if (cold_context_is_declined(cold, ctx->node, simple_inline_kind_gives_height, (void *)kind))
        return (struct frame_answer_layout_refusal_result_option){};
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct constraint_space *sp = kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
    if (simple_inline_is_short(cold, budget, 0))
        return (struct frame_answer_layout_refusal_result_option){};
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ctx->node);
    struct node_key_node_info_ref_pair node = {ctx->node, &info};
    struct fragment_id_option id =
        simple_inline_try_answer_cold_block_inner(node, sp, ctx->key, ctx, cold, budget, 0);
    if (!id.some)
        return (struct frame_answer_layout_refusal_result_option){};
    return (struct frame_answer_layout_refusal_result_option){
        true, {.ok = true, .value = {.kind = FRAME_ANSWER_LAYOUT, .layout = id.value}}};
}

// simple_inline.rs:155-161
// Whether the budget left is too small to begin a block at `depth`.
static bool simple_inline_is_short(struct cold_context *cold, const struct job_budget *budget,
                                   uint8_t depth) {
    bool short_ = !cold->prev.some && budget->remaining < ((uint32_t)depth + 1) * 7;
    if (short_)
        cold_context_mark_transient_decline(cold);
    return short_;
}

// simple_inline.rs:165-611
struct fragment_id_option simple_inline_try_answer_cold_block_inner(
    struct node_key_node_info_ref_pair arg0, const struct constraint_space *sp,
    struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth) {
    struct node_key node = arg0.first;
    const struct node_info *info = arg0.second;
    if (simple_inline_is_short(cold, budget, depth))
        return (struct fragment_id_option){};
    if (sp->fragmentainer.some || sp->incoming_break.some || sp->exclusions.some || sp->clearance_floor.some
        || !writing_equal(sp->writing, (struct writing){}))
        return (struct fragment_id_option){};
    struct layout_tree *tree = ctx->tree;
    const struct style_box_style *s = info->style;
    // A parent has asked `simple_child` of its child, and depends on what it depends on.
    // A patched port can resume its own rows even when the parent kept an older placement.
    if ((depth == 0 && !simple_inline_is_simple_block(tree, node, info))
        || (style_box_style_is_scroll_container(s) && cold_context_has_patched(cold, node)))
        return (struct fragment_id_option){};
    if (style_box_style_is_scroll_container(s) && cold_context_keeps_rows(cold, tree, arg0, sp)) {
        cold_context_mark_transient_decline(cold);
        return (struct fragment_id_option){};
    }
    bool shrink_to_fit = s->position == STYLE_POSITION_STATIC && !sp->fixed.at[0].some
                         && sp->available.at[0].kind == AVAILABLE_MAX_CONTENT
                         && length_value_is_auto(s->size.at[0]) && info->deps.percentage.at[0] == 0
                         && info->deps.calc.at[0] == 0;
    if (s->position == STYLE_POSITION_STATIC && !sp->fixed.at[0].some
        && sp->available.at[0].kind != AVAILABLE_DEFINITE && length_value_is_auto(s->size.at[0])
        && !shrink_to_fit)
        return (struct fragment_id_option){};
    struct node_key_list kids = info->children;
    if (!kids.count)
        return (struct fragment_id_option){};
    const struct calc_table *calc = tree->calc_table(tree->self);
    if (cold->prev.some && kids.count >= 16) {
        struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(cold);
        struct fragment_id_option patched =
            patch_try_patch_prev_block(node, sp, key, info, cold->prev.value, ctx, cold, budget, depth);
        if (patched.some)
            return patched;
        cold_context_truncate_obs(cold, obs_mark);
    }
    uint64_t wanted = (uint64_t)kids.count * 3 + 4;
    uint32_t needed = wanted > UINT32_MAX ? UINT32_MAX : (uint32_t)wanted;
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return (struct fragment_id_option){};
    }
    struct fragment_id_option prev = cold->prev;
    struct geometry_metrics metrics = {};
    enum unit_diagnostic metrics_error;
    if (!geometry_metrics_new(s, sp, calc, &metrics, &metrics_error))
        return (struct fragment_id_option){};
    struct min_max_sizes_option shrink_intrinsics[8] = {};
    if (!metrics.size.at[0].some || metrics.grows.at[0]) {
        if (!shrink_to_fit || metrics.grows.at[0] || prev.some)
            return (struct fragment_id_option){};
        if (!cold_context_recording_obs(cold)) {
            struct intrinsic_input inp = {
                .epoch = info->epoch,
                .env = sp->env,
                .percent_basis = sp->percent_basis,
                .max_content_only = true,
            };
            struct min_max_sizes_option sz = intrinsic_try_answer_cold_block_intrinsic(
                node, &inp, LAYOUT_UNIT_MAX, ctx, cold, budget, depth);
            if (!sz.some)
                return (struct fragment_id_option){};
            metrics.size.at[0] = (struct layout_unit_option){true, sz.value.max_content};
            metrics.definite.at[0] = false;
        } else {
            struct constraint_space intrinsic_sp = constraint_space_default();
            intrinsic_sp.available = (struct available_x2){
                .at = {{.kind = AVAILABLE_MAX_CONTENT}, {.kind = AVAILABLE_MAX_CONTENT}}};
            intrinsic_sp.env = sp->env;
            struct layout_unit max_content_acc = LAYOUT_UNIT_ZERO;
            size_t sidx = 0;
            EACH (chp, kids) {
                struct node_key ch = *chp;
                struct node_info cinfo = tree->node_info(tree->self, ch);
                const struct style_box_style *cs = cinfo.style;
                if (cs->display == STYLE_DISPLAY_NONE || cs->position == STYLE_POSITION_ABSOLUTE)
                    continue;
                if (cs->display != STYLE_DISPLAY_BLOCK || cinfo.children.count > 0 || sidx == 8
                    || !simple_inline_simple_child(tree, ch, &cinfo, cold).some)
                    return (struct fragment_id_option){};
                struct layout_sides m = {};
                enum unit_diagnostic unit_error;
                if (!geometry_block_margins(cs, (struct layout_unit_option){}, calc, &m, &unit_error))
                    return (struct fragment_id_option){};
                struct geometry_metrics cm = {};
                if (!geometry_metrics_new(cs, &intrinsic_sp, calc, &cm, &unit_error))
                    return (struct fragment_id_option){};
                struct layout_unit lo;
                struct layout_unit hi;
                if (cm.size.at[0].some && !cm.grows.at[0]) {
                    lo = cm.size.at[0].value;
                    hi = cm.size.at[0].value;
                } else if (cinfo.has_leaf) {
                    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, ch);
                    if (!leaf.some || !leaf.value)
                        return (struct fragment_id_option){};
                    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
                        leaf_measure_leaf_cached(tree, ch, leaf.value, sp->env,
                                                 (struct layout_unit_option_x2){}, cold->leaf_memos);
                    if (!measured.some)
                        return (struct fragment_id_option){};
                    lo = geometry_metrics_used(&cm, 0, measured.value.first);
                    hi = geometry_metrics_used(&cm, 0, measured.value.second);
                } else {
                    lo = geometry_metrics_used(&cm, 0, LAYOUT_UNIT_ZERO);
                    hi = lo;
                }
                shrink_intrinsics[sidx] =
                    (struct min_max_sizes_option){true, {.min_content = lo, .max_content = hi}};
                sidx++;
                struct layout_unit edges = layout_unit_add_add(layout_unit_add_add(hi, m.left), m.right);
                max_content_acc = MAX_OF(layout_unit_compare, max_content_acc,
                                         MAX_OF(layout_unit_compare, edges, LAYOUT_UNIT_ZERO));
            }
            metrics.size.at[0] =
                (struct layout_unit_option){true, geometry_metrics_used(&metrics, 0, max_content_acc)};
            metrics.definite.at[0] = false;
        }
    }
    struct layout_unit_option inner_w_option = geometry_metrics_inner(&metrics, 0);
    if (!inner_w_option.some)
        return (struct fragment_id_option){};
    struct layout_unit inner_w = inner_w_option.value;
    struct layout_unit_option inner_h = geometry_metrics_child_block_basis(&metrics, sp);
    struct layout_unit_option_x2 basis = {.at = {{true, inner_w}, inner_h}};
    bool separate =
        !tree->parent(tree->self, node).some || sp->new_formatting_context || geometry_separate(s);
    bool rec_obs = cold_context_recording_obs(cold);
    struct simple_inline_shown shown = {tree, kids};
    struct u64_bool_pair run = cold_context_start_run(cold, ctx, arg0, sp, simple_inline_count_shown, &shown);
    uint64_t my_serial = run.first;
    bool keeps_run = run.second;
    bool can_bookmark = kids.count > 1 && rec_obs && !shrink_to_fit
                        && (resume_container(&metrics, s, sp, separate)
                            || resume_scroll_container(tree, node, &metrics, s, sp));

    struct margin_strut leading = sp->margin_strut;
    struct layout_unit resolved_leading = geometry_sum(leading);
    struct layout_sum cursor = layout_sum_add_unit(LAYOUT_SUM_ZERO, metrics.start.y);
    bool adjoins = !separate && layout_unit_equal(metrics.start.y, LAYOUT_UNIT_ZERO);
    struct margin_strut pending = adjoins ? leading : (struct margin_strut){};
    bool has_content = false;
    struct baselines baselines = {};
    struct layout_rect_option scroll_port = {};
    if (style_box_style_is_scroll_container(s)) {
        struct layout_size port_size = {
            .width = geometry_metrics_used(&metrics, 0, LAYOUT_UNIT_ZERO),
            .height = geometry_metrics_used(&metrics, 1, LAYOUT_UNIT_ZERO),
        };
        scroll_port = (struct layout_rect_option){true, style_box_style_scrollport(s, port_size)};
    }
    struct scroll_content content = scroll_content_default();
    // Up to four children share no chunk with the previous list, so they are listed anew, as
    // are those of a box with another width, where most are laid out again.
    bool same_width = true;
    bool have_kept = false;
    struct child_list kept_list = {};
    if (prev.some && kids.count > INLINE_LIST_CAP) {
        const struct fragment *f = fragment_arena_borrow(ctx->arena, prev.value);
        same_width = layout_unit_equal(f->size.width, geometry_metrics_used(&metrics, 0, LAYOUT_UNIT_ZERO));
        bool same = same_width && node_key_equal(f->node, node)
                    && child_list_len(&f->children) > INLINE_LIST_CAP
                    && (f->key.second.value == info->epoch.value
                        || child_list_len(&f->children) == simple_inline_count_shown(&shown));
        if (same) {
            have_kept = true;
            kept_list = child_list_clone(&f->children);
        }
    }
    bool patching_list = have_kept;
    struct child_list placed = have_kept ? kept_list : child_list_with_hint(kids.count);
    size_t visible_kids = 0;
    // The childless boxes in a row not found laid out. After two the caches are not asked for
    // the next: a width the box had before finds them all but the edited ones.
    uint32_t missed = 0;
    struct layout_unit_list static_tops = {};

    EACH (chp, kids) {
        struct node_key ch = *chp;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE) {
            // A bookmark names children by their index in the box, these included.
            can_bookmark = false;
            continue;
        }
        if (cs->position == STYLE_POSITION_ABSOLUTE) {
            if (cs->hypothetical_inline || s->position == STYLE_POSITION_STATIC)
                return simple_inline_refuse(&placed, visible_kids, tree, cold);
            struct layout_unit strut = adjoins ? LAYOUT_UNIT_ZERO : geometry_sum(pending);
            PUSH(&static_tops, layout_unit_add_add(layout_sum_saturate_to_unit(cursor), strut));
            can_bookmark = false;
            continue;
        }
        size_t child_idx = visible_kids;
        visible_kids++;
        struct layout_sides m = {};
        enum unit_diagnostic unit_error;
        if (!geometry_block_margins(cs, basis.at[0], calc, &m, &unit_error))
            return simple_inline_refuse(&placed, child_idx, tree, cold);
        struct margin_strut strut = geometry_margin(pending, m.top);
        bool child_adjoins = adjoins;
        struct layout_unit base = layout_sum_saturate_to_unit(cursor);
        struct constraint_space child_space =
            simple_inline_in_flow_space(cs, &cinfo, m, inner_w, inner_h, strut, sp->env, calc);
        child_space.percent_basis.at[1] = geometry_metrics_cell_basis(&metrics, s, cs, inner_h, calc);
        bool child_bfc = child_space.new_formatting_context;
        if (!separate && style_box_style_uses_stretch(cs, 1))
            child_space.stretch_fit.at[1] =
                geometry_metrics_flow_block_fit(&metrics, inner_h, m.top, m.bottom);
        // A text as wide as the box was laid out at another width with it.
        bool follows = !same_width && child_space.fixed.at[0].some;
        struct fragment_id_size_pair_option slot = {};
        if (prev.some && !follows)
            slot = (struct fragment_id_size_pair_option){true, {prev.value, child_idx}};
        bool childless = cinfo.children.count == 0;
        struct fragment_id_bool_pair reused_value = {};
        struct fragment_id_option reused_error = {};
        bool reused_ok;
        if (childless && missed > 1) {
            struct fragment_id_option kept_slot = cold_context_reuse_slot(
                cold, ctx->arena, slot, (struct node_key_node_info_ref_pair){ch, &cinfo}, &child_space);
            reused_ok = kept_slot.some;
            reused_value = (struct fragment_id_bool_pair){kept_slot.value, true};
        } else {
            reused_ok =
                cold_context_reuse_child(cold, ctx, slot, (struct node_key_node_info_ref_pair){ch, &cinfo},
                                         &child_space, &reused_value, &reused_error);
        }
        if (childless)
            missed = reused_ok ? 0 : missed + 1;
        struct fragment_id_u64_child_summary_triple_option solved = {};
        if (reused_ok) {
            struct fragment_id id = reused_value.first;
            if ((!prev.some && !simple_inline_simple_child(tree, ch, &cinfo, cold).some)
                || !simple_inline_reusable_child_style_ok(cs, &cinfo)) {
                fragment_arena_release(ctx->arena, id);
            } else {
                struct child_summary_option child = fragment_arena_read_child(ctx->arena, id, cs);
                if (child.some)
                    solved = (struct fragment_id_u64_child_summary_triple_option){true, {id, 0, child.value}};
            }
        } else {
            struct measure_leaf_mut_option source = simple_inline_simple_child(tree, ch, &cinfo, cold);
            if (source.some) {
                struct node_key_node_info_ref_measure_leaf_mut_triple child = {ch, &cinfo, source.value};
                solved = simple_inline_solve_simple_child(child, &child_space, reused_error, ctx, cold,
                                                          budget, depth);
            } else {
                cold_context_note_misfit(cold, node);
            }
        }
        if (!solved.some)
            return simple_inline_refuse(&placed, child_idx, tree, cold);
        struct fragment_id child_id = solved.value.first;
        uint64_t child_run = solved.value.second;
        struct child_summary child = solved.value.third;

        struct layout_unit lead = geometry_sum(strut);
        if (!child_bfc && child.bfc_block_offset.some)
            lead = child.bfc_block_offset.value;
        struct layout_unit offset_y;
        if (child_bfc)
            offset_y = child_adjoins ? base : layout_unit_add_add(base, geometry_sum(strut));
        else
            offset_y = child_adjoins ? base : layout_unit_add_add(base, lead);
        struct layout_unit start = geometry_margin_start(cs, m, inner_w, child.size.width);
        struct layout_point flow_offset =
            geometry_point(layout_unit_add_add(metrics.start.x, start), offset_y);
        struct layout_point offset = flow_offset;
        if (cs->position == STYLE_POSITION_RELATIVE
            && !(length_value_is_auto(cs->inset.at[0]) && length_value_is_auto(cs->inset.at[1])
                 && length_value_is_auto(cs->inset.at[2]) && length_value_is_auto(cs->inset.at[3]))) {
            struct layout_point shift;
            enum unit_diagnostic shift_error;
            if (!positioned_relative_offset(cs->inset, basis, (struct writing){}, calc, &shift,
                                            &shift_error)) {
                fragment_arena_release(ctx->arena, child_id);
                return simple_inline_refuse(&placed, child_idx, tree, cold);
            }
            offset = geometry_translate(flow_offset, shift);
        }
        if (can_bookmark) {
            bool scrolls = scroll_port.some;
            can_bookmark = resume_reusable_row(cs, scrolls)
                           && (!scrolls || resume_independent_height(tree, ch, cs, false))
                           && resume_child_fits(&child, m, flow_offset.x, inner_w, metrics.start.x);
        }
        if (rec_obs && !(keeps_run && reused_ok && reused_value.second)) {
            struct cold_obs obs = cold_obs_layout(
                (struct node_key_solver_u64_triple){node, SOLVER_BLOCK, my_serial},
                (struct node_key_solver_u64_triple){ch, style_display_child_solver(cs->display), child_run},
                child_id);
            obs.intrinsic_sizes =
                child_idx < 8 ? shrink_intrinsics[child_idx] : (struct min_max_sizes_option){};
            cold_context_record_obs(cold, obs);
        }
        struct placed_child item = {.fragment = child_id, .offset = offset};
        simple_inline_place_child(ctx->arena, &placed, patching_list, child_idx, item);
        if (scroll_port.some) {
            scroll_content_include_reachable(&content, child.overflow, offset, scroll_port.value,
                                             (struct bool_x2){});
            struct layout_sides flow_m = m;
            if (child.self_collapsing) {
                flow_m.top = LAYOUT_UNIT_ZERO;
                flow_m.bottom = LAYOUT_UNIT_ZERO;
            } else {
                flow_m.bottom = geometry_sum(geometry_margin(child.end_margin_strut, m.bottom));
            }
            scroll_content_include_flow(&content, flow_offset, child.size, flow_m, metrics.padding,
                                        (struct bool_x2){});
        } else {
            scroll_content_include(&content, child.overflow, offset);
        }
        if (!baselines.first.some && child.baselines.first.some)
            baselines.first = (struct layout_unit_option){
                true, layout_unit_add_add(flow_offset.y, child.baselines.first.value)};
        struct layout_unit_option alignment = layout_block_alignment_baseline(cs->display, child.baselines);
        if (alignment.some)
            baselines.last =
                (struct layout_unit_option){true, layout_unit_add_add(flow_offset.y, alignment.value)};
        if (child.self_collapsing) {
            pending = geometry_margin(geometry_join(strut, child.end_margin_strut), m.bottom);
            if (scroll_port.some)
                scroll_content_include_block_flow_end(
                    &content, layout_sum_add_unit(layout_sum_add_unit(cursor, geometry_sum(pending)),
                                                  metrics.padding.bottom));
            if (child_adjoins) {
                leading = pending;
                resolved_leading = geometry_sum(leading);
            }
        } else {
            if (child_adjoins)
                resolved_leading = lead;
            has_content = true;
            adjoins = false;
            cursor = layout_sum_add_unit(cursor, layout_unit_sub_sub(offset_y, base));
            cursor = layout_sum_add_unit(cursor, child.size.height);
            pending = geometry_margin(child.end_margin_strut, m.bottom);
        }
    }

    size_t total_kids = visible_kids + static_tops.count;
    struct layout_sum end_cursor = cursor;
    if ((separate || geometry_metrics_measures_end_margin(&metrics)) && !adjoins)
        end_cursor = layout_sum_add_unit(end_cursor, geometry_sum(pending));
    struct layout_unit height = geometry_metrics_used(
        &metrics, 1, layout_sum_saturate_to_unit(layout_sum_sub_unit(end_cursor, metrics.start.y)));
    struct layout_size size = {
        .width = geometry_metrics_used(&metrics, 0, LAYOUT_UNIT_ZERO),
        .height = height,
    };
    if (static_tops.count > 0) {
        struct layout_rect_option abs_port = {};
        if (style_box_style_is_scroll_container(s))
            abs_port = (struct layout_rect_option){true, style_box_style_scrollport(s, size)};
        bool done = layout_block_simple_inline_abs_place_simple_abs_children(
            (struct node_key_constraint_space_ref_style_box_style_ref_triple){node, sp, s}, size, kids,
            visible_kids, (struct layout_unit_layout_unit_list_pair){metrics.start.x, static_tops},
            (struct u64_bool_pair){my_serial, keeps_run}, patching_list, &placed, &content, abs_port, ctx,
            depth, cold, budget);
        if (!done)
            return simple_inline_refuse(&placed, visible_kids, tree, cold);
    }
    bool collapsing = !separate && !has_content && geometry_metrics_empty(&metrics);
    struct margin_strut end_strut;
    if (collapsing)
        end_strut = geometry_join(leading, pending);
    else if (!separate && geometry_metrics_can_collapse_end(&metrics)
             && geometry_metrics_ends_at(&metrics, height, cursor))
        end_strut = pending;
    else
        end_strut = (struct margin_strut){};
    struct scroll_geometry_shared_layout_rect_pair boxed =
        scroll_content_finish_box(content, s, size, (struct bool_x2){});

    job_budget_charge(budget, (uint32_t)total_kids * 3 + 3);

    struct fragment frag = fragment_default();
    frag.node = node;
    frag.size = size;
    frag.children = placed;
    frag.padding = metrics.padding;
    frag.border = s->border;
    frag.baselines = baselines;
    frag.overflow = boxed.second;
    frag.scroll = boxed.first;
    frag.bfc_block_offset =
        (struct layout_unit_option){true, sp->bfc_offset.some ? sp->bfc_offset.value.y : resolved_leading};
    frag.self_collapsing = collapsing;
    frag.end_margin_strut = end_strut;
    // An unproved child counts here too: a block's own height stretches none of its children.
    frag.proof = geometry_metrics_block_proof(&metrics, height);
    frag.provisional = ctx->provisional;
    struct fragment_id id = fragment_arena_insert_box(ctx->arena, key, sp, info, frag);
    if (rec_obs) {
        cold_context_set_last_serial(cold, my_serial);
        if (can_bookmark && scroll_port.some)
            cold_context_record_scroll_bookmark(cold, node, id, my_serial, content, baselines);
        else if (can_bookmark)
            cold_context_record_bookmark(cold, node, id, my_serial);
    }
    return (struct fragment_id_option){true, id};
}
