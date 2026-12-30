// layout/flex/src/simple_inline/entry.rs
#include "../layout-flex.h"

static struct node_key_list_option entry_children_in_order(struct layout_tree *tree,
                                                           struct node_key_list kids);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_list_fragment_id_option_list(
    struct simple_item_list (*items)(void *context), void *items_context,
    struct fragment_id_option_list (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x16_fragment_id_option_x16(
    struct simple_item_x16 (*items)(void *context), void *items_context,
    struct fragment_id_option_x16 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x2_fragment_id_option_x2(
    struct simple_item_x2 (*items)(void *context), void *items_context,
    struct fragment_id_option_x2 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x32_fragment_id_option_x32(
    struct simple_item_x32 (*items)(void *context), void *items_context,
    struct fragment_id_option_x32 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x4_fragment_id_option_x4(
    struct simple_item_x4 (*items)(void *context), void *items_context,
    struct fragment_id_option_x4 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x8_fragment_id_option_x8(
    struct simple_item_x8 (*items)(void *context), void *items_context,
    struct fragment_id_option_x8 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m);
static bool entry_height_sets_lines(struct layout_tree *tree, const struct node_info *info,
                                    struct layout_unit_option own, struct definite_option given);

// The closure `|| gives_height(kind)` of `is_declined`.
static bool entry_gives_height(void *context) {
    return cold_gives_height(context);
}

// entry.rs:6-45
struct frame_answer_layout_refusal_result_option entry_try_answer_simple_flex(
    const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget) {
    if (ctx->provisional.some || !cold_context_has_builtin(cold, SOLVER_FLEX))
        return (struct frame_answer_layout_refusal_result_option){};
    if (kind->kind == QUESTION_KIND_INTRINSIC) {
        if (cold_context_recording_obs(cold))
            return (struct frame_answer_layout_refusal_result_option){};
        struct min_max_sizes_option sizes =
            intrinsic_try_answer_simple_intrinsic(ctx->node, &kind->intrinsic, ctx, cold, budget);
        if (!sizes.some)
            return (struct frame_answer_layout_refusal_result_option){};
        struct frame_answer_layout_refusal_result answer = {
            .ok = true, .value = {FRAME_ANSWER_INTRINSIC, .intrinsic = sizes.value}};
        return (struct frame_answer_layout_refusal_result_option){true, answer};
    }
    if (cold_context_is_declined(cold, ctx->node, entry_gives_height, (void *)kind))
        return (struct frame_answer_layout_refusal_result_option){};
    if (kind->kind != QUESTION_KIND_LAYOUT && kind->kind != QUESTION_KIND_MEASURE)
        return (struct frame_answer_layout_refusal_result_option){};
    const struct constraint_space *space =
        kind->kind == QUESTION_KIND_LAYOUT ? &kind->layout : &kind->measure;
    if (cold_context_depth(cold) == 0)
        return (struct frame_answer_layout_refusal_result_option){};
    struct node_info info = ctx->tree->node_info(ctx->tree->self, ctx->node);
    struct fragment_id_option id =
        entry_solve_simple_flex((struct node_key_node_info_ref_pair){ctx->node, &info}, space, ctx->key, ctx,
                                cold, budget, cold_context_depth(cold));
    if (!id.some)
        return (struct frame_answer_layout_refusal_result_option){};
    struct frame_answer_layout_refusal_result answer = {.ok = true,
                                                        .value = {FRAME_ANSWER_LAYOUT, .layout = id.value}};
    return (struct frame_answer_layout_refusal_result_option){true, answer};
}

// The items of a container, each built by its own function for the solver to write in place.
static struct simple_item_x2 entry_items_x2(void *context) {
    (void)context;
    struct simple_item_x2 items;
    for (size_t i = 0; i < 2; i++)
        items.at[i] = SIMPLE_ITEM_EMPTY;
    return items;
}

static struct simple_item_x4 entry_items_x4(void *context) {
    (void)context;
    struct simple_item_x4 items;
    for (size_t i = 0; i < 4; i++)
        items.at[i] = SIMPLE_ITEM_EMPTY;
    return items;
}

static struct simple_item_x8 entry_items_x8(void *context) {
    (void)context;
    struct simple_item_x8 items;
    for (size_t i = 0; i < 8; i++)
        items.at[i] = SIMPLE_ITEM_EMPTY;
    return items;
}

static struct simple_item_x16 entry_items_x16(void *context) {
    (void)context;
    struct simple_item_x16 items;
    for (size_t i = 0; i < 16; i++)
        items.at[i] = SIMPLE_ITEM_EMPTY;
    return items;
}

static struct simple_item_x32 entry_items_x32(void *context) {
    (void)context;
    struct simple_item_x32 items;
    for (size_t i = 0; i < 32; i++)
        items.at[i] = SIMPLE_ITEM_EMPTY;
    return items;
}

// The context of the list builders is the count they make.
static struct simple_item_list entry_items_list(void *context) {
    const size_t *count = context;
    struct simple_item_list items = {};
    for (size_t i = 0; i < *count; i++)
        PUSH(&items, SIMPLE_ITEM_EMPTY);
    return items;
}

static struct fragment_id_option_x2 entry_ids_x2(void *context) {
    (void)context;
    return (struct fragment_id_option_x2){};
}

static struct fragment_id_option_x4 entry_ids_x4(void *context) {
    (void)context;
    return (struct fragment_id_option_x4){};
}

static struct fragment_id_option_x8 entry_ids_x8(void *context) {
    (void)context;
    return (struct fragment_id_option_x8){};
}

static struct fragment_id_option_x16 entry_ids_x16(void *context) {
    (void)context;
    return (struct fragment_id_option_x16){};
}

static struct fragment_id_option_x32 entry_ids_x32(void *context) {
    (void)context;
    return (struct fragment_id_option_x32){};
}

static struct fragment_id_option_list entry_ids_list(void *context) {
    const size_t *count = context;
    struct fragment_id_option_list ids = {};
    for (size_t i = 0; i < *count; i++)
        PUSH(&ids, (struct fragment_id_option){});
    return ids;
}

// entry.rs:49-268
struct fragment_id_option entry_solve_simple_flex(struct node_key_node_info_ref_pair arg0,
                                                  const struct constraint_space *space,
                                                  struct space_id_epoch_pair_option key,
                                                  const struct step_context *ctx, struct cold_context *cold,
                                                  struct job_budget *budget, uint8_t depth) {
    struct node_key node = arg0.first;
    const struct node_info *info = arg0.second;
    struct layout_tree *tree = ctx->tree;
    const struct style_box_style *s = info->style;
    if (!support_root_container_is_simple(info, space)) {
        cold_context_note_misfit(cold, node);
        return (struct fragment_id_option){};
    }
    if (constraint_space_block_measurement_target(space).some || space->fragmentainer.some
        || space->exclusions.some || space->orthogonal_flow)
        return (struct fragment_id_option){};
    struct node_key_list kids = info->children;
    if (kids.count > MAX_VEC_INLINE_ITEMS)
        return (struct fragment_id_option){};
    if (cold->prev.some) {
        struct fragment_id pf = cold->prev.value;
        if (kids.count >= 16 && !style_box_style_uses_ratio(s)) {
            struct size_size_size_size_tuple mark = cold_context_obs_mark(cold);
            struct fragment_id_option patched =
                patch_try_patch_prev_flex(node, s, space, key, info, pf, ctx, cold, budget, depth);
            if (patched.some)
                return patched;
            cold_context_truncate_obs(cold, mark);
        }
    }
    uint32_t needed = kids.count * 3 + 4;
    if (budget->remaining < needed) {
        cold_context_mark_transient_decline(cold);
        return (struct fragment_id_option){};
    }
    size_t a = style_flex_direction_is_column(s->flex_direction) ? 1 : 0;
    size_t b = 1 - a;

    uint8_t allowed = (cold_context_has_builtin(cold, SOLVER_BLOCK) ? ALLOW_BLOCK : 0)
                      | (cold_context_has_builtin(cold, SOLVER_GRID) ? ALLOW_GRID : 0)
                      | (cold_context_has_builtin_leaf(cold) ? ALLOW_LEAF : 0);
    struct node_key_list in_order = {};
    struct node_info reordered = {};
    bool again = cold_context_recording_obs(cold);
    struct node_key_option_size_size_bool_bool_bool_tuple_option valid;
    for (;;) {
        struct node_key_list kids_now = info->children;
        valid = support_validate_flex_children(tree, ctx->arena, node, s, a, kids_now, allowed, again);
        // In an edit, a box refused further on would have those around it lay out more in vain.
        if (valid.some || (allowed & ALLOW_ORDER) != 0 || cold_context_edits(cold))
            break;
        struct node_key_list_option ordered = entry_children_in_order(tree, kids_now);
        if (!ordered.some)
            break;
        in_order = ordered.value;
        reordered = *info;
        reordered.children = in_order;
        info = &reordered;
        allowed |= ALLOW_ORDER;
        again = false;
    }
    if (!valid.some) {
        cold_context_note_misfit(cold, node);
        return (struct fragment_id_option){};
    }
    struct node_key_option sole_flex = valid.value.first;
    size_t visible_kids = valid.value.second;
    size_t abs_count = valid.value.third;
    bool has_container = valid.value.fourth;
    bool has_image = valid.value.fifth;
    bool any_explicit_flex_basis = valid.value.sixth;

    // A container with no in-flow item is sized by its own style alone. Validation has
    // refused an absolute child whose containing block is not this box.
    if (visible_kids == 0) {
        struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(cold);
        struct fragment_id_option res =
            abs_solve_abs_only_flex((struct node_key_node_info_ref_pair){node, info}, space, key, abs_count,
                                    ctx, cold, budget, depth);
        if (!res.some)
            cold_context_truncate_obs(cold, obs_mark);
        return res;
    }
    if (style_box_style_uses_ratio(s))
        return (struct fragment_id_option){};

    const struct calc_table *calc = tree->calc_table(tree->self);
    struct simple_box bounds = {};
    if (!simple_box_resolve_container(&bounds, s, space, calc))
        return (struct fragment_id_option){};
    struct layout_unit_x2 c_edges = bounds.edges;
    struct bool_x2 c_definite = {};
    struct layout_unit_option_x2 c_inner = {};
    for (size_t axis = 0; axis < 2; axis++) {
        struct layout_unit_option specified = bounds.size.at[axis];
        if (space->ignore_own_size.at[axis])
            specified = (struct layout_unit_option){};
        struct layout_unit_option used = {};
        if (space->fixed.at[axis].some)
            used = (struct layout_unit_option){true, space->fixed.at[axis].value.first};
        else if (specified.some)
            used = (struct layout_unit_option){true, simple_box_clamp(&bounds, axis, specified.value)};
        if (!used.some)
            continue;
        c_definite.at[axis] = !space->fixed.at[axis].some || space->fixed.at[axis].value.second.value;
        struct layout_unit inner = layout_unit_sub_sub(used.value, c_edges.at[axis]);
        c_inner.at[axis] =
            (struct layout_unit_option){true, MAX_OF(layout_unit_compare, inner, LAYOUT_UNIT_ZERO)};
    }
    struct layout_unit_option fit_offer = {};
    if (!c_inner.at[0].some && space->available.at[0].kind == AVAILABLE_DEFINITE) {
        struct layout_unit offer = space->available.at[0].definite;
        if (space->ignore_own_size.at[0]) {
            fit_offer = (struct layout_unit_option){true, offer};
        } else {
            struct layout_unit inner =
                layout_unit_sub_sub(simple_box_clamp(&bounds, 0, offer), c_edges.at[0]);
            c_inner.at[0] = (struct layout_unit_option){true, inner};
            c_definite.at[0] = true;
        }
    }
    struct definite_option height = {};
    if (c_inner.at[1].some)
        height = (struct definite_option){true, {c_definite.at[1]}};
    if (s->flex_wrap == STYLE_FLEX_WRAP_WRAP && a == 1
        && !(c_definite.at[0] && entry_height_sets_lines(tree, info, bounds.size.at[1], height))) {
        cold_context_note_misfit(cold, node);
        return (struct fragment_id_option){};
    }
    bool col_max_content = a == 1 && !c_inner.at[0].some
                           && (space->available.at[0].kind == AVAILABLE_MAX_CONTENT || fit_offer.some);
    if (a == 0 && !c_inner.at[0].some) {
        struct subtree_deps deps = info->deps;
        if ((space->available.at[0].kind != AVAILABLE_MAX_CONTENT && !fit_offer.some)
            || deps.percentage.at[0] != 0 || deps.calc.at[0] != 0
            || length_value_reads_basis(s->gap.at[0], calc) || any_explicit_flex_basis)
            return (struct fragment_id_option){};
    }
    if (a == 1 && !c_definite.at[0]) {
        if (!col_max_content)
            return (struct fragment_id_option){};
        struct subtree_deps deps = info->deps;
        if (deps.percentage.at[0] != 0 || deps.calc.at[0] != 0
            || length_value_reads_basis(s->gap.at[0], calc))
            return (struct fragment_id_option){};
    }
    struct layout_unit_option_x2 item_basis = {};
    item_basis.at[0] = c_inner.at[0];
    if (c_definite.at[1])
        item_basis.at[1] = c_inner.at[1];
    struct layout_unit_x2 c_gap = {};
    enum unit_diagnostic gap_error;
    if (!geometry_gaps(s, item_basis, calc, &c_gap, &gap_error))
        return (struct fragment_id_option){};
    if (!(c_inner.at[a].some && c_definite.at[a] && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP))
        sole_flex = (struct node_key_option){};

    struct container_metrics metrics = {
        .node = node,
        .a = a,
        .b = b,
        .c_pad = bounds.padding,
        .c_border = s->border,
        .c_edges = c_edges,
        .c_min = bounds.min,
        .c_max = bounds.max,
        .c_inner = c_inner,
        .c_definite = c_definite,
        .fit_offer = fit_offer,
        .col_max_content = col_max_content,
        .c_gap = c_gap,
        .item_basis = item_basis,
        .sole_flex = sole_flex,
        .abs_count = abs_count,
        .reads_height = info->hints.intrinsic_depends_on_block != 0,
        .has_image = has_image,
    };
    struct size_size_size_size_tuple obs_mark = cold_context_obs_mark(cold);
    struct fragment_id_option res;
    if (visible_kids >= 1 && visible_kids <= 2)
        res = entry_solve_simple_flex_buf_simple_item_x2_fragment_id_option_x2(
            entry_items_x2, NULL, entry_ids_x2, NULL, node, info, space, key, ctx, cold, budget, depth,
            &metrics);
    else if (visible_kids >= 3 && visible_kids <= 4)
        res = entry_solve_simple_flex_buf_simple_item_x4_fragment_id_option_x4(
            entry_items_x4, NULL, entry_ids_x4, NULL, node, info, space, key, ctx, cold, budget, depth,
            &metrics);
    else if (visible_kids >= 5 && visible_kids <= 8)
        res = entry_solve_simple_flex_buf_simple_item_x8_fragment_id_option_x8(
            entry_items_x8, NULL, entry_ids_x8, NULL, node, info, space, key, ctx, cold, budget, depth,
            &metrics);
    else if (visible_kids >= 9 && visible_kids <= MAX_INLINE_ITEMS && depth >= 16)
        res = entry_solve_simple_flex_buf_simple_item_x16_fragment_id_option_x16(
            entry_items_x16, NULL, entry_ids_x16, NULL, node, info, space, key, ctx, cold, budget, depth,
            &metrics);
    else if (visible_kids >= 17 && visible_kids <= 32 && depth >= 40)
        res = entry_solve_simple_flex_buf_simple_item_x32_fragment_id_option_x32(
            entry_items_x32, NULL, entry_ids_x32, NULL, node, info, space, key, ctx, cold, budget, depth,
            &metrics);
    else {
        size_t ids_count = has_container ? visible_kids : 0;
        res = entry_solve_simple_flex_buf_simple_item_list_fragment_id_option_list(
            entry_items_list, &visible_kids, entry_ids_list, &ids_count, node, info, space, key, ctx, cold,
            budget, depth, &metrics);
    }
    if (!res.some)
        cold_context_truncate_obs(cold, obs_mark);
    return res;
}

// The order of an item, and whether it is absolute, which sorts after the items.
static int32_t entry_order_of(struct layout_tree *tree, struct node_key node, bool *absent) {
    const struct style_box_style *s = tree->style(tree->self, node);
    *absent = !natural_in_flow(s);
    return *absent ? 0 : s->order;
}

static int entry_order_compare(void *context, const void *a, const void *b) {
    struct layout_tree *tree = context;
    bool absent_a, absent_b;
    int32_t order_a = entry_order_of(tree, *(const struct node_key *)a, &absent_a);
    int32_t order_b = entry_order_of(tree, *(const struct node_key *)b, &absent_b);
    if (absent_a != absent_b)
        return absent_a ? 1 : -1;
    return (order_a > order_b) - (order_a < order_b);
}

// entry.rs:273-282
// The children as they are laid out and listed: items in their `order` (CSS Flexbox 1 §5.4), and
// absolute boxes after them in document order. `None` if no item has an `order`.
static struct node_key_list_option entry_children_in_order(struct layout_tree *tree,
                                                           struct node_key_list kids) {
    bool has_order = false;
    EACH (ch, kids) {
        bool absent;
        if (entry_order_of(tree, *ch, &absent) != 0) {
            has_order = true;
            break;
        }
    }
    if (!has_order)
        return (struct node_key_list_option){};
    struct node_key_list sorted = node_key_list_clone(kids);
    SORT_WITH(&sorted, entry_order_compare, tree);
    return (struct node_key_list_option){true, sorted};
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_with_buffers(
    struct node_key node, const struct node_info *info, const struct constraint_space *space,
    struct space_id_epoch_pair_option key, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget, uint8_t depth, const struct container_metrics *m,
    struct simple_item_list *items, struct fragment_id_option_list *ids) {
    struct layout_flex_support_prebuilt_guard guard = layout_flex_support_prebuilt_guard_new(ctx->arena, ids);
    struct fragment_id_option id = simple_inline_solve_simple_flex_items(node, info, space, key, ctx, cold,
                                                                         budget, depth, m, items, &guard);
    if (!id.some) {
        // Its solved children stay for the solver that answers it.
        struct fragment_id_list solved = {};
        EACH (slot, *guard.ids)
            if (slot->some)
                PUSH(&solved, slot->value);
        cold_context_keep_children(cold, ctx->tree, solved);
    }
    layout_flex_support_prebuilt_guard_drop(&guard);
    return id;
}

static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_list_fragment_id_option_list(
    struct simple_item_list (*items)(void *context), void *items_context,
    struct fragment_id_option_list (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_list item_list = items(items_context);
    struct fragment_id_option_list id_list = ids(ids_context);
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x16_fragment_id_option_x16(
    struct simple_item_x16 (*items)(void *context), void *items_context,
    struct fragment_id_option_x16 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_x16 item_buf = items(items_context);
    struct fragment_id_option_x16 id_buf = ids(ids_context);
    struct simple_item_list item_list = {item_buf.at, 16, 16};
    struct fragment_id_option_list id_list = {id_buf.at, 16, 16};
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x2_fragment_id_option_x2(
    struct simple_item_x2 (*items)(void *context), void *items_context,
    struct fragment_id_option_x2 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_x2 item_buf = items(items_context);
    struct fragment_id_option_x2 id_buf = ids(ids_context);
    struct simple_item_list item_list = {item_buf.at, 2, 2};
    struct fragment_id_option_list id_list = {id_buf.at, 2, 2};
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x32_fragment_id_option_x32(
    struct simple_item_x32 (*items)(void *context), void *items_context,
    struct fragment_id_option_x32 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_x32 item_buf = items(items_context);
    struct fragment_id_option_x32 id_buf = ids(ids_context);
    struct simple_item_list item_list = {item_buf.at, 32, 32};
    struct fragment_id_option_list id_list = {id_buf.at, 32, 32};
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x4_fragment_id_option_x4(
    struct simple_item_x4 (*items)(void *context), void *items_context,
    struct fragment_id_option_x4 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_x4 item_buf = items(items_context);
    struct fragment_id_option_x4 id_buf = ids(ids_context);
    struct simple_item_list item_list = {item_buf.at, 4, 4};
    struct fragment_id_option_list id_list = {id_buf.at, 4, 4};
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:287-322
// Solves a container with the buffers for its items in a frame of their own.
static struct fragment_id_option entry_solve_simple_flex_buf_simple_item_x8_fragment_id_option_x8(
    struct simple_item_x8 (*items)(void *context), void *items_context,
    struct fragment_id_option_x8 (*ids)(void *context), void *ids_context, struct node_key node,
    const struct node_info *info, const struct constraint_space *space, struct space_id_epoch_pair_option key,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth,
    const struct container_metrics *m) {
    struct simple_item_x8 item_buf = items(items_context);
    struct fragment_id_option_x8 id_buf = ids(ids_context);
    struct simple_item_list item_list = {item_buf.at, 8, 8};
    struct fragment_id_option_list id_list = {id_buf.at, 8, 8};
    return entry_solve_with_buffers(node, info, space, key, ctx, cold, budget, depth, m, &item_list,
                                    &id_list);
}

// entry.rs:326-344
// Whether the lines of a wrapping column follow from the height it is given, if any, and from the
// one it asks for, `own`.
static bool entry_height_sets_lines(struct layout_tree *tree, const struct node_info *info,
                                    struct layout_unit_option own, struct definite_option given) {
    if (given.some) {
        if (given.value.value)
            return true;
        // At its content's height it keeps the lines it had, though a negative margin can
        // make them overflow it on the way.
        return !natural_has_negative_margin(tree, info->children);
    }
    // Without a maximum there is a single line, but the height it finds can break it.
    return !own.some && length_value_is_auto(info->style->max_size.at[1])
           && !natural_percentages_shorten_items(tree, info->children);
}
