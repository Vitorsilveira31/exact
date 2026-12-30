// layout/block/src/simple_inline.rs
#include "layout-block.h"

static struct fragment_id_u64_child_summary_triple_option simple_inline_solve_container(
    struct node_key_node_info_ref_pair child, const struct constraint_space *child_space,
    struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth);
static struct fragment_id_u64_child_summary_triple_option simple_inline_solve_childless(
    struct node_key_node_info_ref_measure_leaf_mut_triple arg0, const struct constraint_space *space,
    const struct step_context *ctx, struct cold_context *cold);

// simple_inline.rs:617-653
struct constraint_space simple_inline_in_flow_space(const struct style_box_style *cs,
                                                    const struct node_info *cinfo, struct layout_sides m,
                                                    struct layout_unit inner_w,
                                                    struct layout_unit_option inner_h,
                                                    struct margin_strut strut, struct env_revision env,
                                                    const struct calc_table *calc) {
    struct layout_unit avail_w = MAX_OF(
        layout_unit_compare, layout_unit_sub_sub(layout_unit_sub_sub(inner_w, m.left), m.right), GEOMETRY_Z);
    bool child_bfc = geometry_separate(cs) || cinfo->has_leaf;
    struct constraint_space space = constraint_space_default();
    struct available second = {.kind = AVAILABLE_MAX_CONTENT};
    if (inner_h.some)
        second = (struct available){.kind = AVAILABLE_DEFINITE, .definite = inner_h.value};
    space.available.at[0] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = avail_w};
    space.available.at[1] = second;
    space.percent_basis = (struct layout_unit_option_x2){.at = {{true, inner_w}, inner_h}};
    space.new_formatting_context = child_bfc;
    space.writing = (struct writing){};
    space.env = env;
    if (!child_bfc)
        space.margin_strut = strut;
    if (cinfo->children.count == 0 && cinfo->has_leaf && cs->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT
        && !style_box_style_uses_ratio(cs) && !length_value_is_intrinsic_keyword(cs->size.at[0])) {
        struct layout_unit_option resolved = {};
        enum unit_diagnostic error;
        if (resolve_length(cs->size.at[0], (struct layout_unit_option){true, inner_w}, calc, &resolved,
                           &error)
            && !resolved.some)
            space.fixed.at[0] = (struct layout_unit_definite_pair_option){true, {avail_w, {true}}};
    }
    return space;
}

// simple_inline.rs:657-665
struct fragment_id_option simple_inline_refuse(const struct child_list *placed, size_t done,
                                               struct layout_tree *tree, struct cold_context *cold) {
    struct fragment_id_list solved = {};
    for (size_t i = 0; i < done && i < child_list_len(placed); i++) {
        struct fragment_id id = child_list_get(placed, i).value.fragment;
        PUSH(&solved, id);
    }
    cold_context_keep_children(cold, tree, solved);
    return (struct fragment_id_option){};
}

// simple_inline.rs:669-684
void simple_inline_place_child(const struct fragment_arena *arena, struct child_list *list, bool patching,
                               size_t slot, struct placed_child item) {
    if (!patching) {
        child_list_push_retained(list, arena, item);
        return;
    }
    if (!placed_child_option_equal(child_list_get(list, slot), (struct placed_child_option){true, item}))
        child_list_replace(list, arena, slot, item);
    fragment_arena_release(arena, item.fragment);
}

// simple_inline.rs:688-712
struct fragment_id_u64_child_summary_triple_option simple_inline_solve_simple_child(
    struct node_key_node_info_ref_measure_leaf_mut_triple arg0, const struct constraint_space *child_space,
    struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth) {
    if (arg0.second->children.count == 0) {
        struct fragment_id_u64_child_summary_triple_option solved =
            simple_inline_solve_childless(arg0, child_space, ctx, cold);
        if (solved.some)
            return solved;
    }
    struct node_key_node_info_ref_pair child = {arg0.first, arg0.second};
    return simple_inline_solve_container(child, child_space, child_prev, ctx, cold, budget, depth);
}

// simple_inline.rs:730-731, the closure `|| child_space.fixed[1].is_some()` of solve_container
static bool simple_inline_height_given(void *context) {
    const struct constraint_space *space = context;
    return space->fixed.at[1].some;
}

// simple_inline.rs:732-752, the `Display::Block` arm of solve_container
static struct fragment_id_u64_pair_option simple_inline_solve_block_child(
    struct node_key_node_info_ref_pair child, const struct constraint_space *child_space,
    struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth) {
    struct fragment_id_option saved = REPLACE(&cold->prev, child_prev);
    struct size_size_size_size_tuple mark = cold_context_obs_mark(cold);
    struct fragment_id_option res = simple_inline_try_answer_cold_block_inner(
        child, child_space, (struct space_id_epoch_pair_option){}, ctx, cold, budget, (uint8_t)(depth + 1));
    cold->prev = saved;
    if (!res.some)
        cold_context_truncate_obs(cold, mark);
    bool transient = cold_context_take_transient_decline(cold);
    if (!res.some && !transient && child_space->available.at[0].kind != AVAILABLE_MIN_CONTENT
        && child_space->available.at[1].kind != AVAILABLE_MIN_CONTENT)
        cold_context_mark_declined(cold, child.first);
    if (transient)
        cold_context_mark_transient_decline(cold);
    if (!res.some)
        return (struct fragment_id_u64_pair_option){};
    return (struct fragment_id_u64_pair_option){true, {res.value, cold_context_last_serial(cold)}};
}

// simple_inline.rs:716-761
// Lays out a child through its solver, or a childless one that `solve_childless` declines.
static struct fragment_id_u64_child_summary_triple_option simple_inline_solve_container(
    struct node_key_node_info_ref_pair child, const struct constraint_space *child_space,
    struct fragment_id_option child_prev, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth) {
    struct node_key ch = child.first;
    const struct node_info *cinfo = child.second;
    struct fragment_id_u64_pair_option solved = {};
    if (cinfo->children.count && cinfo->style->display == STYLE_DISPLAY_BLOCK
        && depth + 1 < cold_context_depth(cold)
        && !cold_context_is_declined(cold, ch, simple_inline_height_given, (void *)child_space)) {
        solved = simple_inline_solve_block_child(child, child_space, child_prev, ctx, cold, budget, depth);
    } else if (cinfo->children.count
               && (cinfo->style->display == STYLE_DISPLAY_FLEX || cinfo->style->display == STYLE_DISPLAY_GRID
                   || cinfo->style->display == STYLE_DISPLAY_GRID_LANES)) {
        solved = cold_context_ask_child(cold, ctx, child, constraint_space_clone(child_space), child_prev,
                                        depth, budget);
    }
    struct fragment_id_u64_pair_option ran =
        cold_context_or_general(cold, child, child_space, solved, depth, budget);
    if (!ran.some)
        return (struct fragment_id_u64_child_summary_triple_option){};
    struct child_summary_option summary =
        fragment_arena_read_child(ctx->arena, ran.value.first, cinfo->style);
    if (!summary.some)
        return (struct fragment_id_u64_child_summary_triple_option){};
    return (struct fragment_id_u64_child_summary_triple_option){
        true, {ran.value.first, ran.value.second, summary.value}};
}

// simple_inline.rs:765-833
// Sizes and publishes a leaf or an empty box, and returns its run.
static struct fragment_id_u64_child_summary_triple_option simple_inline_solve_childless(
    struct node_key_node_info_ref_measure_leaf_mut_triple arg0, const struct constraint_space *space,
    const struct step_context *ctx, struct cold_context *cold) {
    struct node_key ch = arg0.first;
    const struct node_info *cinfo = arg0.second;
    struct measure_leaf *source = arg0.third;
    struct layout_tree *tree = ctx->tree;
    const struct calc_table *calc = tree->calc_table(tree->self);
    const struct style_box_style *cs = cinfo->style;
    struct child_summary child = child_summary_default();
    struct layout_sides padding = {};
    enum unit_diagnostic error;
    if (source) {
        if (!geometry_paddings(cs, constraint_space_padding_basis(space), calc, &padding, &error))
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct layout_sides inset = style_box_style_padding_edge_inset(cs);
        struct layout_unit across =
            layout_unit_add_add(layout_unit_add_add(padding.left, padding.right), inset.left);
        struct layout_unit down =
            layout_unit_add_add(layout_unit_add_add(padding.top, padding.bottom), inset.top);
        struct layout_unit_x2 edges = {
            .at = {layout_unit_add_add(across, inset.right), layout_unit_add_add(down, inset.bottom)}};
        struct layout_unit_x2_layout_unit_option_height_proof_triple_option measured =
            simple_measure_simple_leaf(tree, ch, source, space, edges, cold->leaf_memos);
        if (!measured.some)
            return (struct fragment_id_u64_child_summary_triple_option){};
        struct layout_unit width = measured.value.first.at[0];
        struct layout_unit height = measured.value.first.at[1];
        struct layout_unit_option baseline = measured.value.second;
        struct layout_unit top = layout_unit_add_add(padding.top, inset.top);
        if (baseline.some)
            baseline.value = cold_child_leaf_baseline(tree, ch, height, top, baseline.value);
        child.size = (struct layout_size){width, height};
        child.baselines = (struct baselines){baseline, baseline};
        child.proof = measured.value.third;
    } else {
        struct geometry_metrics metrics = {};
        if (!geometry_metrics_new(cs, space, calc, &metrics, &error))
            return (struct fragment_id_u64_child_summary_triple_option){};
        padding = metrics.padding;
        child.size = (struct layout_size){geometry_metrics_used(&metrics, 0, GEOMETRY_Z),
                                          geometry_metrics_used(&metrics, 1, GEOMETRY_Z)};
        child.proof = geometry_metrics_block_proof(&metrics, child.size.height);
        if (cs->display == STYLE_DISPLAY_BLOCK)
            child.bfc_block_offset = (struct layout_unit_option){
                true, space->bfc_offset.some ? space->bfc_offset.value.y : geometry_sum(space->margin_strut)};
        child.self_collapsing = !space->new_formatting_context && geometry_metrics_empty(&metrics);
    }
    child.overflow = cold_child_border_box(child.size);
    struct fragment_id id;
    if (child.self_collapsing) {
        child.end_margin_strut = space->margin_strut;
        struct fragment fragment = fragment_default();
        fragment.node = ch;
        fragment.size = child.size;
        fragment.padding = padding;
        fragment.border = cs->border;
        fragment.overflow = child.overflow;
        fragment.bfc_block_offset = child.bfc_block_offset;
        fragment.self_collapsing = true;
        fragment.end_margin_strut = child.end_margin_strut;
        fragment.proof = child.proof;
        id = fragment_arena_insert_box(ctx->arena, (struct space_id_epoch_pair_option){}, space, cinfo,
                                       fragment);
    } else {
        id = fragment_arena_insert_childless(ctx->arena, (struct node_key_node_info_ref_pair){ch, cinfo},
                                             space, child.size, padding, child.baselines,
                                             child.bfc_block_offset, child.proof);
    }
    uint64_t serial = cold_context_alloc_serial(cold);
    return (struct fragment_id_u64_child_summary_triple_option){true, {id, serial, child}};
}
