// layout/flex/src/simple_inline/abs.rs
#include "../layout-flex.h"

static enum height_proof abs_height_proof(bool definite);
static bool abs_shrinks_to_max_content(const struct style_box_style *cs);
static bool abs_aligned_without_stretch(const struct style_box_style *cs);
static struct out_of_flow abs_static_entry(const struct style_box_style *parent, struct node_key node,
                                           const struct style_box_style *cs, struct layout_rect content);

// abs.rs:14-56
bool abs_child_is_simple(struct layout_tree *tree, struct node_key ch, const struct node_info *cinfo,
                         uint8_t allowed) {
    const struct style_box_style *cs = cinfo->style;
    bool has_kids = cinfo->children.count != 0;
    bool is_grid = cs->display == STYLE_DISPLAY_GRID;
    if ((cs->display != STYLE_DISPLAY_BLOCK && cs->display != STYLE_DISPLAY_FLEX && !(is_grid && has_kids))
        || !(style_box_style_has_simple_absolute_sizing(cs) || abs_aligned_without_stretch(cs))
        || cinfo->has_text || cinfo->deps.nan_lengths != 0)
        return false;
    if (has_kids) {
        bool solver_ok;
        switch (cs->display) {
        case STYLE_DISPLAY_BLOCK:
            solver_ok = (allowed & ALLOW_BLOCK) != 0;
            break;
        case STYLE_DISPLAY_GRID:
            solver_ok = (allowed & ALLOW_GRID) != 0;
            break;
        default:
            solver_ok = true;
            break;
        }
        if (!solver_ok || cinfo->has_leaf || !style_box_style_has_no_gutter(cs)
            || (is_grid && !resolve_non_scrolling_overflow(cs))
            || (length_value_is_auto(cs->size.at[0])
                && (length_value_is_auto(cs->inset.at[3]) || length_value_is_auto(cs->inset.at[1]))
                && !abs_shrinks_to_max_content(cs)))
            return false;
        return true;
    }
    if (support_simple_childless_box(tree, ch, cinfo, allowed))
        return true;
    if (!cinfo->has_leaf || (allowed & ALLOW_LEAF) == 0 || !style_box_style_has_no_gutter(cs)
        || tree->text_style(tree->self, ch)->properties.some)
        return false;
    struct measure_leaf_mut_option source = tree->leaf_source(tree->self, ch);
    return source.some && simple_is_absolute_image_of_given_size(cs, source.value);
}

// abs.rs:61-157
bool layout_flex_simple_inline_abs_place_simple_abs_children(
    struct node_key parent_node, uint64_t parent_run, const struct style_box_style *parent,
    struct env_revision env, struct layout_size parent_size, struct layout_sides parent_padding,
    struct node_key_list kids, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth, struct placed_children *placed, struct scroll_content *bounds) {
    struct layout_tree *tree = ctx->tree;
    bool scrolls = style_box_style_is_scroll_container(parent);
    struct layout_rect port =
        scrolls ? style_box_style_scrollport(parent, parent_size) : (struct layout_rect){};
    struct absolute_parent containing = absolute_parent_new(
        (struct node_key_style_box_style_ref_pair){parent_node, parent},
        (struct solver_u64_bool_pair_pair){SOLVER_FLEX, {parent_run, false}}, env, parent_size);
    struct layout_rect cb = containing.containing_block;
    struct layout_rect content = {
        .x = layout_unit_add_add(cb.x, parent_padding.left),
        .y = layout_unit_add_add(cb.y, parent_padding.top),
        .width =
            layout_unit_sub_sub(layout_unit_sub_sub(cb.width, parent_padding.left), parent_padding.right),
        .height =
            layout_unit_sub_sub(layout_unit_sub_sub(cb.height, parent_padding.top), parent_padding.bottom),
    };
    struct fragment_id_option prev = cold->prev;

    EACH (kid, kids) {
        struct node_key ch = *kid;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE || cs->position != STYLE_POSITION_ABSOLUTE)
            continue;
        bool inset_auto = (length_value_is_auto(cs->inset.at[0]) && length_value_is_auto(cs->inset.at[2]))
                          || (length_value_is_auto(cs->inset.at[1]) && length_value_is_auto(cs->inset.at[3]));
        struct out_of_flow entry =
            inset_auto ? abs_static_entry(parent, ch, cs, content) : (struct out_of_flow){};
        // An edit leaves the parent to the general solver, whose records of its children let
        // later edits stop at more of them.
        bool margin_auto = false;
        for (size_t m = 0; m < 4; m++)
            margin_auto |= length_value_is_auto(cs->margin.at[m]);
        if (margin_auto && cold_context_edits(cold))
            return false;
        struct absolute_box_option resolved =
            absolute_parent_resolve(&containing, cs, entry, tree->calc_table(tree->self));
        if (!resolved.some)
            return false;
        struct absolute_box *abs = &resolved.value;
        enum solver solver = style_display_child_solver(cs->display);
        struct fragment_id id;
        uint64_t child_run;
        struct child_summary child;
        if (cinfo.children.count == 0) {
            struct fragment_id_u64_child_summary_triple_option found = cold_context_solve_childless_absolute(
                cold, ctx, (struct node_key_node_info_ref_pair){ch, &cinfo}, abs);
            if (!found.some)
                return false;
            id = found.value.first;
            child_run = found.value.second;
            child = found.value.third;
        } else {
            if (abs->shrinks) {
                // The shrink-to-fit width is the max-content width when that fits
                // (CSS Positioned Layout 3 §5.1); otherwise it reads min-content too.
                if (!abs_shrinks_to_max_content(cs) || natural_holds_wrapping_column(tree, ctx->arena, ch))
                    return false;
                struct layout_unit room = abs->room.at[0];
                struct env_revision_layout_unit_option_pair given = {env, abs->space.percent_basis.at[0]};
                struct layout_unit_option w_opt =
                    intrinsic_content_width_over(ch, given, LAYOUT_UNIT_MAX, ctx, cold, budget, depth);
                if (!w_opt.some)
                    return false;
                struct layout_unit w = w_opt.value;
                if (layout_unit_compare(w, room) > 0) {
                    w_opt = intrinsic_content_width_over(ch, given, room, ctx, cold, budget, depth);
                    if (!w_opt.some)
                        return false;
                    w = MAX_OF(layout_unit_compare, w_opt.value, room);
                }
                abs->space.available.at[0] = (struct available){AVAILABLE_DEFINITE, .definite = w};
            }
            struct fragment_id_size_pair_option slot = {};
            if (prev.some)
                slot = (struct fragment_id_size_pair_option){true, {prev.value, placed_children_len(placed)}};
            struct fragment_id_bool_pair reused_pair = {};
            struct fragment_id_option earlier = {};
            bool reused =
                cold_context_reuse_child(cold, ctx, slot, (struct node_key_node_info_ref_pair){ch, &cinfo},
                                         &abs->space, &reused_pair, &earlier);
            if (reused) {
                id = reused_pair.first;
                child_run = 0;
            } else {
                struct fragment_id_option solved =
                    patch_solve_child_container((struct node_key_node_info_ref_pair){ch, &cinfo}, cs->display,
                                                &abs->space, ctx, cold, earlier, budget, depth);
                if (!solved.some)
                    return false;
                id = solved.value;
                child_run = cold_context_last_serial(cold);
            }
            struct child_summary_option read = fragment_arena_read_child(ctx->arena, id, cs);
            if (!read.some)
                return false;
            child = read.value;
        }
        struct fragment_id_u64_bool_triple answer = {id, child_run, false};
        struct placed_child item = cold_context_place_absolute(
            cold, &containing, (struct node_key_solver_pair){ch, solver}, abs, answer, child.size);
        placed_children_push_retained(placed, item);
        if (scrolls)
            scroll_content_include_reachable(bounds, child.overflow, item.offset, port,
                                             support_scroll_axes(parent));
        else
            scroll_content_include(bounds, child.overflow, item.offset);
    }
    return true;
}

// abs.rs:163-239
struct fragment_id_option abs_solve_abs_only_flex(struct node_key_node_info_ref_pair arg0,
                                                  const struct constraint_space *space,
                                                  struct space_id_epoch_pair_option key, size_t abs_count,
                                                  const struct step_context *ctx, struct cold_context *cold,
                                                  struct job_budget *budget, uint8_t depth) {
    struct node_key node = arg0.first;
    const struct node_info *info = arg0.second;
    const struct style_box_style *s = info->style;
    struct node_key_list kids = info->children;
    const struct calc_table *calc = ctx->tree->calc_table(ctx->tree->self);
    struct layout_size size;
    struct layout_sides padding;
    enum height_proof proof;
    // Nothing but the edges is read of its style, which has no gutter.
    if (space->fixed.at[0].some && space->fixed.at[1].some && info->deps.nan_lengths == 0) {
        struct layout_unit width = space->fixed.at[0].value.first;
        struct layout_unit height = space->fixed.at[1].value.first;
        struct definite definite = space->fixed.at[1].value.second;
        struct layout_unit_option basis = constraint_space_padding_basis(space);
        struct layout_unit_x4_layout_unit_x2_pair pad_edges;
        enum unit_diagnostic error;
        if (!resolve_pad_and_edges(&s->padding, s->border, basis, calc, &pad_edges, &error))
            return (struct fragment_id_option){};
        size = (struct layout_size){
            .width = MAX_OF(layout_unit_compare, width, pad_edges.second.at[0]),
            .height = MAX_OF(layout_unit_compare, height, pad_edges.second.at[1]),
        };
        padding = types_physical_sides(pad_edges.first);
        proof = abs_height_proof(definite.value);
    } else {
        struct container c;
        enum unit_diagnostic error;
        if (!container_new(s, space, calc, &c, &error))
            return (struct fragment_id_option){};
        struct layout_unit h_inner = container_used_inner(&c, 1, LAYOUT_UNIT_ZERO);
        size = (struct layout_size){
            .width =
                layout_unit_add_add(container_used_inner(&c, 0, LAYOUT_UNIT_ZERO), c.metrics.edges.at[0]),
            .height = layout_unit_add_add(h_inner, c.metrics.edges.at[1]),
        };
        bool ratio_is_height = c.ratio_axis.some && c.ratio_axis.value == 1;
        bool definite = c.definite.at[1] && (!ratio_is_height || c.definite.at[0]);
        bool same_height = c.inner.at[1].some && layout_unit_compare(c.inner.at[1].value, h_inner) == 0;
        proof = abs_height_proof(definite && same_height);
        padding = c.metrics.padding;
    }
    bool rec_obs = cold_context_recording_obs(cold);
    uint64_t my_serial = rec_obs ? cold_context_alloc_serial(cold) : 0;
    struct placed_children placed = placed_children_with_hint(ctx->arena, abs_count);
    struct scroll_content bounds = scroll_content_default();
    if (!layout_flex_simple_inline_abs_place_simple_abs_children(
            node, my_serial, s, space->env, size, padding, kids, ctx, cold, budget, depth, &placed, &bounds))
        return (struct fragment_id_option){};
    job_budget_charge(budget, (uint32_t)abs_count * 3 + 3);
    struct scroll_geometry_shared_layout_rect_pair finished =
        scroll_content_finish_box(bounds, s, size, support_scroll_axes(s));
    struct fragment frag = fragment_default();
    frag.node = node;
    frag.size = size;
    frag.overflow = finished.second;
    frag.scroll = finished.first;
    frag.proof = proof;
    frag.padding = padding;
    frag.border = s->border;
    frag.children = placed_children_finish(placed);
    struct fragment_id id = fragment_arena_insert_box(ctx->arena, key, space, info, frag);
    if (rec_obs)
        cold_context_set_last_serial(cold, my_serial);
    return (struct fragment_id_option){true, id};
}

// abs.rs:241-247
static enum height_proof abs_height_proof(bool definite) {
    return definite ? HEIGHT_PROOF_DEFINITE : HEIGHT_PROOF_MEASURED;
}

// abs.rs:252-258
// Whether a positioned box's automatic width is its max-content width whenever that fits: a block
// or flex container with no maximum width, a zero or automatic minimum (a bound changes the fit),
// no stretch keyword and no aspect ratio.
static bool abs_shrinks_to_max_content(const struct style_box_style *cs) {
    return (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX)
           && (length_value_is_auto(cs->min_size.at[0]) || length_value_is_zero_px(cs->min_size.at[0]))
           && length_value_is_auto(cs->max_size.at[0]) && !style_box_style_uses_stretch(cs, 0)
           && !cs->aspect_ratio.some;
}

// abs.rs:262-266
// Whether only its self-alignment keeps a box from simple absolute sizing, and nothing reads that
// alignment's size: it changes one only between opposing insets.
static bool abs_aligned_without_stretch(const struct style_box_style *cs) {
    struct grid_item_style default_item = grid_item_style_default();
    return (length_value_is_auto(cs->inset.at[0]) || length_value_is_auto(cs->inset.at[2]))
           && grid_item_style_equal(&cs->grid_item, &default_item)
           && style_box_style_is_simple_absolute_but_for_alignment(cs);
}

// abs.rs:270-297
// The static position of a box with both insets of an axis automatic: the sole item of its flex
// container, aligned in the content box (CSS Flexbox 1 §4.1).
static struct out_of_flow abs_static_entry(const struct style_box_style *parent, struct node_key node,
                                           const struct style_box_style *cs, struct layout_rect content) {
    size_t a = style_flex_direction_is_column(parent->flex_direction);
    bool reversed = style_flex_direction_is_reverse(parent->flex_direction);
    struct static_alignment_x2 align = {{STATIC_ALIGNMENT_NEAR, STATIC_ALIGNMENT_NEAR}};
    align.at[a] =
        packing_static_alignment(packing_justify(parent->justify_content, reversed), reversed, reversed);
    enum style_align_items cross = style_box_style_alignment_in(cs, parent);
    switch (cross) {
    case STYLE_ALIGN_ITEMS_BASELINE:
        cross = STYLE_ALIGN_ITEMS_START;
        break;
    case STYLE_ALIGN_ITEMS_LAST_BASELINE:
        cross = STYLE_ALIGN_ITEMS_END;
        break;
    default:
        break;
    }
    align.at[1 - a] = packing_static_alignment(alignment_cross_packing(cross, false), false, false);
    return (struct out_of_flow){
        .node = node,
        .static_position = {content.x, content.y},
        .static_rect = {true, {.size = {content.width, content.height}, .align = align}},
    };
}
