// layout/block/src/simple_inline/abs.rs
#include "../layout-block.h"

// abs.rs:14-120
bool layout_block_simple_inline_abs_place_simple_abs_children(
    struct node_key_constraint_space_ref_style_box_style_ref_triple arg0, struct layout_size size,
    struct node_key_list kids, size_t abs_start, struct layout_unit_layout_unit_list_pair arg4,
    struct u64_bool_pair run, bool patching_list, struct child_list *placed, struct scroll_content *content,
    struct layout_rect_option scroll_port, const struct step_context *ctx, uint8_t depth,
    struct cold_context *cold, struct job_budget *budget) {
    struct node_key node = arg0.first;
    const struct constraint_space *sp = arg0.second;
    const struct style_box_style *s = arg0.third;
    struct layout_unit static_left = arg4.first;
    struct layout_unit_list static_tops = arg4.second;
    struct layout_tree *tree = ctx->tree;
    struct absolute_parent containing =
        absolute_parent_new((struct node_key_style_box_style_ref_pair){node, s},
                            (struct solver_u64_bool_pair_pair){SOLVER_BLOCK, run}, sp->env, size);
    struct fragment_id_option prev = cold->prev;
    bool allow_leaf = cold_context_has_builtin_leaf(cold);
    size_t abs_idx = 0;

    EACH (kid, kids) {
        struct node_key ch = *kid;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE || cs->position != STYLE_POSITION_ABSOLUTE)
            continue;
        if (!style_box_style_has_simple_absolute_sizing(cs) || cinfo.has_text || cinfo.deps.nan_lengths != 0
            || !simple_inline_zero_gutter_overflow(cs) || flow_requests_alignment(cs, s)
            || (cinfo.children.count == 0 && cold_child_childless_needs_tracks(cs))
            || !(cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
                 || cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES
                 || cs->display == STYLE_DISPLAY_INLINE))
            return false;
        struct out_of_flow static_entry = {
            .node = ch,
            .static_position = {.x = static_left, .y = static_tops.at[abs_idx]},
        };
        struct absolute_box_option resolved =
            absolute_parent_resolve(&containing, cs, static_entry, tree->calc_table(tree->self));
        if (!resolved.some)
            return false;
        struct absolute_box *abs = &resolved.value;
        size_t slot = abs_start + abs_idx;
        abs_idx++;
        struct node_key_node_info_ref_pair asked = {ch, &cinfo};
        struct fragment_id cid;
        uint64_t child_run;
        bool in_slot;
        struct child_summary child;
        if (cinfo.children.count) {
            bool is_grid = cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES;
            if (cinfo.has_leaf || (is_grid && !resolve_non_scrolling_overflow(cs)))
                return false;
            // An automatic width with an automatic inset shrinks to fit the content.
            if (abs->shrinks) {
                // A minimum within the room does not show (CSS 2 §10.3.7).
                struct intrinsic_input input = constraint_space_intrinsic_input(&abs->space, cinfo.epoch);
                struct layout_unit room = abs->room.at[0];
                struct step_context child_ctx = step_context_cold_child(ctx, ch);
                struct min_max_sizes_option sizes =
                    cold_context_try_widths(cold, cs->display, input, room, &child_ctx, depth, budget);
                if (!sizes.some)
                    return false;
                abs->space.available.at[0] = (struct available){
                    .kind = AVAILABLE_DEFINITE,
                    .definite = min_max_sizes_fit(sizes.value, abs->space.available.at[0]),
                };
            }
            struct fragment_id_size_pair_option prev_slot = {};
            if (prev.some)
                prev_slot = (struct fragment_id_size_pair_option){true, {prev.value, slot}};
            struct fragment_id_bool_pair reused;
            struct fragment_id_option earlier = {};
            if (cold_context_reuse_child(cold, ctx, prev_slot, asked, &abs->space, &reused, &earlier)) {
                cid = reused.first;
                child_run = 0;
                in_slot = reused.second;
            } else {
                struct fragment_id_u64_pair_option solved =
                    cold_context_ask_child(cold, ctx, asked, abs->space, earlier, depth, budget);
                struct fragment_id_u64_pair_option general =
                    cold_context_or_general(cold, asked, &abs->space, solved, depth, budget);
                if (!general.some)
                    return false;
                cid = general.value.first;
                child_run = general.value.second;
                in_slot = false;
            }
            struct child_summary_option read = fragment_arena_read_child(ctx->arena, cid, cs);
            if (!read.some)
                return false;
            child = read.value;
        } else {
            if ((abs->shrinks && cold_child_sized_by_tracks(cs).at[0])
                || tree->text_style(tree->self, ch)->properties.some
                || (cinfo.has_leaf && (!allow_leaf || cs->leaf_sizing.kind == LEAF_SIZING_BLOCK)))
                return false;
            struct fragment_id_u64_child_summary_triple_option solved =
                cold_context_solve_childless_absolute(cold, ctx, asked, abs);
            if (!solved.some)
                return false;
            cid = solved.value.first;
            child_run = solved.value.second;
            in_slot = false;
            child = solved.value.third;
        }

        enum solver solver = style_display_child_solver(cs->display);
        struct placed_child item = cold_context_place_absolute(
            cold, &containing, (struct node_key_solver_pair){ch, solver}, abs,
            (struct fragment_id_u64_bool_triple){cid, child_run, in_slot}, child.size);
        if (scroll_port.some)
            scroll_content_include_reachable(content, child.overflow, item.offset, scroll_port.value,
                                             (struct bool_x2){});
        else
            scroll_content_include(content, child.overflow, item.offset);
        simple_inline_place_child(ctx->arena, placed, patching_list, slot, item);
    }
    return true;
}
