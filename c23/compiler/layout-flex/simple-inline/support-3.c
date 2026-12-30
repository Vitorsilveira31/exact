// layout/flex/src/simple_inline/support.rs
#include "../layout-flex.h"

enum : uint8_t { SIMPLE_CHILDREN_SLOT = 3 };
enum : uint8_t { READER_LEVELS = 16 };
static const uint8_t READS_HEIGHT_1[] = {4, 5};
static const struct u8_list READS_HEIGHT = {(void *)READS_HEIGHT_1, 2, 0};

static struct layout_unit_option support_item_max_content_width(
    struct node_key node, const struct container_metrics *m, struct env_revision env,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth);
static bool support_calc_minimum_holds(struct length_value min, const struct container_metrics *m,
                                       struct layout_tree *tree);
static bool support_reads_percent_inside(struct layout_tree *tree, const struct node_info *arg1, size_t axis,
                                         bool same_height, uint8_t depth);

// support.rs:1048-1071
bool support_simple_childless_box(struct layout_tree *tree, struct node_key node,
                                  const struct node_info *info, uint8_t allowed) {
    const struct style_box_style *style = info->style;
    // A scroll container with no child, or a text leaf that clips its overflow, has its
    // padding box as its scrollport unless a scrollbar gutter takes room.
    if (!style_box_style_has_no_gutter(style))
        return false;
    if (info->has_leaf) {
        if ((allowed & ALLOW_LEAF) == 0 || style_box_style_uses_ratio(style)
            || tree->text_style(tree->self, node)->properties.some)
            return false;
        struct measure_leaf_mut_option source = tree->leaf_source(tree->self, node);
        return source.some && source.value && simple_is_simple_leaf(style, source.value);
    }
    if (style->display == STYLE_DISPLAY_GRID)
        return (allowed & ALLOW_GRID) != 0;
    return (style->display != STYLE_DISPLAY_BLOCK && style->display != STYLE_DISPLAY_INLINE)
           || (allowed & ALLOW_BLOCK) != 0;
}

// support.rs:1074-1086
struct layout_unit_option support_held_max_content_width(
    struct simple_item *it, const struct container_metrics *m, struct env_revision env,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    struct layout_unit_option width =
        support_item_max_content_width(it->node, m, env, ctx, cold, budget, depth);
    if (!width.some)
        return width;
    simple_item_reads_widest(it, width.value);
    return (struct layout_unit_option){true, simple_item_clamp(it, 0, width.value)};
}

// support.rs:1090-1118
// An item's max-content border-box width, read without a layout. `m` is its container's. Resizes
// keep that there is none, as they keep the widths.
static struct layout_unit_option support_item_max_content_width(
    struct node_key node, const struct container_metrics *m, struct env_revision env,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    if (support_height_sets_width(m, ctx, cold, node))
        return (struct layout_unit_option){};
    if (cold_context_width_refused(cold, ctx->tree, node) || cold_context_only_places(cold, ctx->tree, node))
        return (struct layout_unit_option){};
    struct length_value min = ctx->tree->style(ctx->tree->self, node)->min_size.at[0];
    if (min.kind == LENGTH_VALUE_CALC && !support_calc_minimum_holds(min, m, ctx->tree))
        return (struct layout_unit_option){};
    struct env_revision_layout_unit_option_pair given = {env, m->item_basis.at[0]};
    struct layout_unit_option recorded =
        cold_context_recorded_width(cold, ctx->tree, node, env, m->item_basis.at[0]);
    if (recorded.some)
        return recorded;
    struct layout_unit_option width =
        intrinsic_content_width_over(node, given, LAYOUT_UNIT_MAX, ctx, cold, budget, depth);
    if (!width.some)
        cold_context_refuse_width(cold, ctx->tree, node, false, *budget);
    return width;
}

// The calculated length at `basis`, or none when it does not resolve.
static struct layout_unit_option support_calc_at(struct length_value min, struct layout_unit_option basis,
                                                 const struct calc_table *calc) {
    struct layout_unit_option out = {};
    enum unit_diagnostic error = {};
    return resolve_length(min, basis, calc, &out, &error) ? out : (struct layout_unit_option){};
}

// support.rs:1124-1127
// Whether the calculated minimum of an item is at least what its content's width counts for it,
// with percentages as zero.
static bool support_calc_minimum_holds(struct length_value min, const struct container_metrics *m,
                                       struct layout_tree *tree) {
    if (!m->item_basis.at[0].some)
        return false;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit_option at_zero =
        support_calc_at(min, (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}, calc);
    struct layout_unit_option at_basis = support_calc_at(min, m->item_basis.at[0], calc);
    return layout_unit_option_compare(at_zero, at_basis) <= 0;
}

// support.rs:1134-1143
bool support_breaks_at_new_width(const struct simple_item *it, const struct step_context *ctx,
                                 struct cold_context *cold) {
    const struct style_box_style *style = ctx->tree->style(ctx->tree->self, it->node);
    return (style->display == STYLE_DISPLAY_GRID && !length_value_is_auto(style->max_size.at[1]))
           || (simple_item_holds_taken_answer(it) && cold_context_answers_generally(cold))
           || natural_breaks_at_content_height(ctx->tree, ctx->arena, it->node);
}

// support.rs:1147-1149
bool support_is_fit_content(struct length_value width) {
    return width.kind == LENGTH_VALUE_KEYWORD && width.keyword == SIZE_KEYWORD_FIT_CONTENT;
}

// support.rs:1153-1180
struct layout_unit_option support_row_item_content_width(
    struct simple_item *it, const struct container_metrics *m, struct env_revision env,
    const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget, uint8_t depth) {
    struct layout_unit_option width =
        support_item_max_content_width(it->node, m, env, ctx, cold, budget, depth);
    if (!width.some)
        return width;
    struct layout_unit_option row = m->c_inner.at[0];
    if (!row.some)
        return (struct layout_unit_option){true, simple_item_reads_widest(it, width.value)};
    struct layout_unit offer =
        geometry_unit((int64_t)layout_unit_raw(row.value) - simple_item_margin_sum(it, 0));
    if (layout_unit_compare(width.value, offer) <= 0
        || !support_is_fit_content(ctx->tree->style(ctx->tree->self, it->node)->size.at[0]))
        return (struct layout_unit_option){true, simple_item_reads_widest(it, width.value)};
    struct layout_unit_option narrowest = intrinsic_content_width_over(
        it->node, (struct env_revision_layout_unit_option_pair){env, m->item_basis.at[0]}, offer, ctx, cold,
        budget, depth);
    if (!narrowest.some)
        return narrowest;
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, narrowest.value, offer)};
}

static void support_keep_children_mark(const struct fragment_arena *arena, struct node_key node,
                                       struct u64_option gen, struct bool_option known, bool simple) {
    if (gen.some && !known.some)
        fragment_arena_set_natural_flag(arena, node, gen.value, SIMPLE_CHILDREN_SLOT, simple);
}

// support.rs:1189-1258
struct node_key_option_size_size_bool_bool_bool_tuple_option support_validate_flex_children(
    struct layout_tree *tree, const struct fragment_arena *arena, struct node_key node,
    const struct style_box_style *s, size_t a, struct node_key_list kids, uint8_t allowed, bool again) {
    struct u64_option gen = tree->natural_gen(tree->self);
    if (!again)
        gen = (struct u64_option){};
    struct bool_option known = gen.some
                                   ? fragment_arena_natural_flag(arena, node, gen.value, SIMPLE_CHILDREN_SLOT)
                                   : (struct bool_option){};
    if (known.some && !known.value)
        return (struct node_key_option_size_size_bool_bool_bool_tuple_option){};
    struct node_key_option sole_flex = {};
    uint8_t flex_count = 0;
    size_t visible_kids = 0, abs_count = 0;
    bool has_container = false, has_image = false, any_explicit_flex_basis = false;
    EACH (kid, kids) {
        struct node_key ch = *kid;
        struct node_info cinfo = tree->node_info(tree->self, ch);
        const struct style_box_style *cs = cinfo.style;
        if (cs->display == STYLE_DISPLAY_NONE)
            continue;
        bool absolute = cs->position == STYLE_POSITION_ABSOLUTE;
        if (!known.some && !support_item_is_simple(tree, s, a, ch, &cinfo, allowed)) {
            if (absolute || !images_image_child_is_simple(tree, s, a, ch, &cinfo, allowed)) {
                support_keep_children_mark(arena, node, gen, known, false);
                return (struct node_key_option_size_size_bool_bool_bool_tuple_option){};
            }
            has_image = true;
        }
        if (absolute) {
            abs_count++;
            continue;
        }
        visible_kids++;
        has_container |= cinfo.children.count != 0;
        any_explicit_flex_basis |= !length_value_is_auto(cs->flex_basis);
        if (cs->flex_grow > 0.f || cs->flex_shrink > 0.f) {
            if (flex_count < UINT8_MAX)
                flex_count++;
            sole_flex = flex_count == 1 ? (struct node_key_option){true, ch} : (struct node_key_option){};
        }
    }
    // Without a mark, each check finds the image again.
    if (!has_image)
        support_keep_children_mark(arena, node, gen, known, true);
    return (struct node_key_option_size_size_bool_bool_bool_tuple_option){
        true, {sole_flex, visible_kids, abs_count, has_container, has_image, any_explicit_flex_basis}};
}

// support.rs:1261-1298
struct constraint_space support_leaf_layout_space(const struct step_context *ctx,
                                                  const struct constraint_space *space,
                                                  const struct container_metrics *m, bool single_line,
                                                  const struct simple_item *it,
                                                  const struct style_box_style *style,
                                                  struct layout_unit cross) {
    size_t a = m->a, b = m->b;
    // Match the question the general solver keeps. A fixed size in place
    // of the natural measurement would hide a later change in content.
    bool stretch =
        simple_item_stretch(it)
        && !(a == 0 && (!single_line || !m->c_inner.at[b].some) && layout_unit_equal(cross, it->cross_used)
             && (simple_item_has_ratio(it) || natural_height_item(ctx->tree, ctx->arena, it->node, style)));
    bool fitted = a == 1 && !simple_item_stretch(it) && !simple_item_has_ratio(it) && m->c_inner.at[0].some;
    struct layout_unit_option known_cross = opt_u_get(it->cross_known);
    bool natural = !simple_item_basis_definite(it) && layout_unit_equal(it->target, it->base)
                   && (it->grow == 0.f || !m->c_inner.at[a].some)
                   && (!stretch || (known_cross.some && layout_unit_equal(known_cross.value, cross)))
                   && (a == 0 ? (space->available.at[0].kind != AVAILABLE_MIN_CONTENT
                                 && item_natural_width_item(ctx->tree, ctx->arena, it->node, style))
                              : (((single_line && simple_item_stretch(it) && m->c_definite.at[0]
                                   && !opt_u_is_some(it->size.at[0]))
                                  || (!simple_item_stretch(it) && (opt_u_is_some(it->size.at[0]) || fitted)))
                                 && natural_height_item(ctx->tree, ctx->arena, it->node, style)));
    return support_child_layout_space(space->env, m, it, !natural,
                                      (struct layout_unit_option){stretch || fitted, cross});
}

// support.rs:1301-1330
struct constraint_space support_child_layout_space(struct env_revision env, const struct container_metrics *m,
                                                   const struct simple_item *it, bool fix_main,
                                                   struct layout_unit_option stretched_cross) {
    size_t a = m->a, b = m->b;
    struct constraint_space child_space = constraint_space_default();
    child_space.env = env;
    child_space.new_formatting_context = true;
    child_space.percent_basis = m->item_basis;
    if (fix_main) {
        struct layout_unit main = layout_unit_add_add(it->target, it->edges.at[a]);
        child_space.fixed.at[a] = (struct layout_unit_definite_pair_option){
            true, {main, {m->c_definite.at[a] || simple_item_basis_definite(it)}}};
        child_space.available.at[a] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = main};
    }
    struct layout_unit_option cross = stretched_cross.some ? stretched_cross : opt_u_get(it->cross_known);
    if (cross.some) {
        child_space.fixed.at[b] = (struct layout_unit_definite_pair_option){true, {cross.value, {true}}};
        child_space.available.at[b] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = cross.value};
    } else if (m->c_inner.at[b].some && (b == 0 || m->c_definite.at[1])) {
        struct layout_unit v = m->c_inner.at[b].value;
        child_space.ignore_own_size.at[b] = b == 0;
        child_space.available.at[b] = (struct available){
            .kind = AVAILABLE_DEFINITE,
            .definite = geometry_unit((int64_t)layout_unit_raw(v) - simple_item_margin_sum(it, b))};
    } else if (b == 0) {
        child_space.ignore_own_size.at[0] = true;
    }
    return child_space;
}

struct incoming_percent_search {
    struct layout_tree *tree;
    const struct node_info *info;
    size_t axis;
    bool same_height;
};

static bool support_incoming_percent_search(struct layout_tree *tree, const struct node_info *info,
                                            size_t axis, bool same_height) {
    return length_value_reads_basis(info->style->gap.at[axis], tree->calc_table(tree->self))
           || support_reads_percent_inside(tree, info, axis, same_height, READER_LEVELS);
}

static bool support_incoming_percent_context(void *context) {
    struct incoming_percent_search *search = context;
    return support_incoming_percent_search(search->tree, search->info, search->axis, search->same_height);
}

// support.rs:1340-1361
// Whether making `node`'s cross axis `axis` definite can be observed by its own gap or by any
// unshielded descendant percentage/calc length on `axis`. With `same_height`, `node` was laid
// out at its automatic height, no maximum held it below its content, and it keeps that height.
// Resizes ask the same of a height one after another, so they keep the answer. Elsewhere
// keeping it costs more than most searches.
bool support_reads_incoming_percent(const struct step_context *ctx, struct cold_context *cold,
                                    struct node_key node, size_t axis, bool same_height) {
    struct layout_tree *tree = ctx->tree;
    struct node_info info = tree->node_info(tree->self, node);
    if (!natural_info_may_read_basis(&info, axis))
        return false;
    if (axis == 0 || !cold_context_resizes(cold))
        return support_incoming_percent_search(tree, &info, axis, same_height);
    uint8_t slot = READS_HEIGHT.at[same_height];
    struct incoming_percent_search search = {tree, &info, axis, same_height};
    return fragment_arena_known(ctx->arena, tree, node, slot, support_incoming_percent_context, &search);
}

static bool support_has_one_grower(struct layout_tree *tree, struct node_key_list children) {
    uint32_t count = 0;
    EACH (child, children)
        count += support_grows(tree, *child);
    return count == 1;
}

static uint32_t support_in_flow_children(struct layout_tree *tree, struct node_key_list children) {
    uint32_t count = 0;
    EACH (child, children) {
        const struct style_box_style *s = tree->style(tree->self, *child);
        count += s->display != STYLE_DISPLAY_NONE && natural_in_flow(s);
    }
    return count;
}

// support.rs:1363-1456
static bool support_reads_percent_inside(struct layout_tree *tree, const struct node_info *arg1, size_t axis,
                                         bool same_height, uint8_t depth) {
    const struct style_box_style *node_s = arg1->style;
    struct node_key_list children = arg1->children;
    const struct calc_table *calc = tree->calc_table(tree->self);
    if (length_value_reads_basis(node_s->gap.at[axis], calc))
        return true;
    bool col_flex = axis == 1
                    && (node_s->display == STYLE_DISPLAY_FLEX || node_s->display == STYLE_DISPLAY_INLINE_FLEX)
                    && style_flex_direction_is_column(node_s->flex_direction);
    // The only growing item of a line that does not overflow takes the space its siblings
    // leave, whether its `0%` basis is its content height or zero (CSS Flexbox 1 §9.7).
    bool keeps_height = same_height && col_flex && node_s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP;
    EACH (chp, children) {
        // Without a reader in the summary, only the basis of a column's item can read a height.
        // It is then counted as a width.
        struct node_info info = tree->node_info(tree->self, *chp);
        bool counted = subtree_deps_reads_basis(info.deps, axis, false);
        if (!counted
            && (axis == 0 || !subtree_deps_reads_basis(info.deps, 0, false)
                || (!col_flex && !natural_may_hold_column_basis(&info))))
            continue;
        const struct style_box_style *cs = info.style;
        // An absolute box resolves percentages against its containing block's final size.
        if (cs->display == STYLE_DISPLAY_NONE || cs->position == STYLE_POSITION_ABSOLUTE
            || cs->position == STYLE_POSITION_FIXED)
            continue;
        bool basis = col_flex && length_value_reads_basis(cs->flex_basis, calc);
        bool fills =
            basis && keeps_height && natural_fills_column(cs, calc) && support_has_one_grower(tree, children);
        if (basis && !fills)
            return true;
        if (!counted && (info.children.count == 0 || !natural_may_hold_column_basis(&info)))
            continue;
        if (cs->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB)
            return true;
        bool full = keeps_height && counted && natural_keeps_item_full(node_s) && natural_is_full_height(cs)
                    && support_in_flow_children(tree, children) == 1;
        bool reads_itself;
        if (!counted || full)
            reads_itself = false;
        else if (axis == 1)
            reads_itself = natural_own_reads_block_basis(cs, col_flex && !fills, calc);
        else {
            struct subtree_deps own = style_box_style_dependencies(cs, calc);
            reads_itself = own.percentage.at[0] != 0 || own.calc.at[0] != 0;
        }
        if (reads_itself)
            return true;
        // A flex basis replaces the height of a column's item.
        if (length_value_is_nonneg_finite_px(cs->size.at[axis])
            && (!col_flex || length_value_is_auto(cs->flex_basis))
            && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX
                || cs->display == STYLE_DISPLAY_GRID || cs->display == STYLE_DISPLAY_GRID_LANES)
            && !style_box_style_uses_ratio(cs) && cs->min_size.at[axis].kind != LENGTH_VALUE_KEYWORD
            && cs->max_size.at[axis].kind != LENGTH_VALUE_KEYWORD && cs->flex_item_keywords.value == 0)
            continue;
        // No sibling that shares the column's height reads it, so this one keeps its own.
        bool same_h = keeps_height && (fills || length_value_is_auto(cs->flex_basis))
                      && (full || length_value_is_auto(cs->size.at[1]))
                      && length_value_is_auto(cs->max_size.at[1]);
        if (depth == 0 || support_reads_percent_inside(tree, &info, axis, same_h, (uint8_t)(depth - 1)))
            return true;
    }
    return false;
}

// support.rs:1460-1468
bool support_reads_main(const struct simple_item *it, size_t a, const struct step_context *ctx,
                        struct cold_context *cold) {
    return simple_item_reads_definite_main(it)
           && (a == 0
               || support_reads_incoming_percent(ctx, cold, it->node, 1, !opt_u_is_some(it->max.at[1])));
}

// support.rs:1470-1473
bool support_grows(struct layout_tree *tree, struct node_key item) {
    const struct style_box_style *s = tree->style(tree->self, item);
    return s->flex_grow > 0.f && s->display != STYLE_DISPLAY_NONE && natural_in_flow(s);
}
