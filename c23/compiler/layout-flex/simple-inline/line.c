// layout/flex/src/simple_inline/line.rs
#include "../layout-flex.h"

static struct layout_unit_option line_minimum_over(struct layout_unit enough, const struct simple_item *it,
                                                   struct env_revision_layout_unit_option_pair given,
                                                   const struct step_context *ctx, struct cold_context *cold,
                                                   struct job_budget *budget, uint8_t depth);
static bool line_flex_line(struct simple_line *line, struct simple_item_list *items, int64_t capacity,
                           const struct container_metrics *m, struct env_revision env,
                           const struct step_context *ctx, struct cold_context *cold,
                           struct job_budget *budget, uint8_t depth);
static bool line_grow_line(const struct simple_line *line, struct simple_item_list *items, int64_t capacity,
                           size_t a);
static struct bool_option line_measure_minimums(struct simple_line *line, struct simple_item_list *items,
                                                bool tried, struct env_revision_layout_unit_option_pair given,
                                                const struct step_context *ctx, struct cold_context *cold,
                                                struct job_budget *budget, uint8_t depth);

// Whether an item of the line has a size it tried for its automatic minimum.
static bool line_any_tried(const struct simple_item_list *items) {
    EACH (it, *items) {
        if (opt_u_is_some(it->tried))
            return true;
    }
    return false;
}

// Whether an item takes part in the shares of its line.
static bool line_shares(const struct simple_item *it, const struct simple_line *line) {
    double g = distribution_factor(it->grow);
    return g > 0. && (g < 1. || g < line->grow_total);
}

// Whether the share of an item with a clamped base size is hidden by a share under a unit.
static bool line_hides_share(const struct simple_item *it, const struct simple_line *line, int64_t free_) {
    return simple_item_base_clamped(it)
           && (double)free_ * distribution_factor(it->grow) < fmax(line->grow_total, 1.);
}

// line.rs:18-41
struct layout_unit_option line_auto_min_for_opt_base(struct layout_unit base, struct simple_item *it,
                                                     bool grows, const struct container_metrics *m,
                                                     struct env_revision env, const struct step_context *ctx,
                                                     struct cold_context *cold, struct job_budget *budget,
                                                     uint8_t depth) {
    if (m->a == 1 || (simple_item_is_container(it) && support_height_sets_width(m, ctx, cold, it->node)))
        return (struct layout_unit_option){};
    if (grows) {
        it->tried = opt_u_some(LAYOUT_UNIT_MAX);
        return (struct layout_unit_option){true, GEOMETRY_ZERO};
    }
    struct env_revision_layout_unit_option_pair given = {env, m->item_basis.at[0]};
    struct layout_unit_option min = line_minimum_over(base, it, given, ctx, cold, budget, depth);
    if (!min.some)
        return (struct layout_unit_option){};
    if (layout_unit_compare(min.value, base) <= 0)
        return (struct layout_unit_option){true, GEOMETRY_ZERO};
    if (!simple_item_is_leaf(it))
        return (struct layout_unit_option){};
    return min;
}

// line.rs:45-68
// The automatic minimum of an item where that is over `enough`, else a size from it to `enough`.
static struct layout_unit_option line_minimum_over(struct layout_unit enough, const struct simple_item *it,
                                                   struct env_revision_layout_unit_option_pair given,
                                                   const struct step_context *ctx, struct cold_context *cold,
                                                   struct job_budget *budget, uint8_t depth) {
    struct layout_unit edges = it->edges.at[0];
    if (simple_item_is_container(it)) {
        enough = layout_unit_add_add(enough, edges);
        struct layout_unit_option width =
            intrinsic_content_width_over(it->node, given, enough, ctx, cold, budget, depth);
        if (!width.some)
            return (struct layout_unit_option){};
        return (struct layout_unit_option){true, simple_item_content_minimum(it, 0, width.value)};
    }
    struct layout_tree *tree = ctx->tree;
    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, it->node);
    if (!leaf.some || !leaf.value)
        return (struct layout_unit_option){};
    // The minimum may be bounded to `enough` whatever the text is.
    bool bounded = layout_unit_compare(simple_item_content_minimum(it, 0, LAYOUT_UNIT_MAX), enough) <= 0;
    if (bounded)
        enough = LAYOUT_UNIT_MAX;
    struct layout_unit_layout_unit_pair_option measured =
        memo_measure_leaf_over(tree, it->node, leaf.value, given.first, enough, cold->leaf_memos);
    if (!measured.some)
        return (struct layout_unit_option){};
    struct layout_unit min = layout_unit_add_add(measured.value.first, edges);
    return (struct layout_unit_option){true, simple_item_content_minimum(it, 0, min)};
}

// line.rs:73-89
bool line_resolve_line(struct simple_line *line, struct simple_item_list *items, int64_t capacity,
                       const struct container_metrics *m, struct env_revision env,
                       const struct step_context *ctx, struct cold_context *cold, struct job_budget *budget,
                       uint8_t depth) {
    if (!line_flex_line(line, items, capacity, m, env, ctx, cold, budget, depth))
        return false;
    if (m->has_image) {
        struct bool_option settled = images_settle_images(m, items, ctx->tree, env, cold->leaf_memos);
        if (!settled.some)
            return false;
        line->reads_height = !settled.value;
    }
    return true;
}

// line.rs:94-156
// Resolves the flexible lengths of the line.
static bool line_flex_line(struct simple_line *line, struct simple_item_list *items, int64_t capacity,
                           const struct container_metrics *m, struct env_revision env,
                           const struct step_context *ctx, struct cold_context *cold,
                           struct job_budget *budget, uint8_t depth) {
    struct env_revision_layout_unit_option_pair given = {env, m->item_basis.at[0]};
    while (line->unmeasured && line_any_tried(items)) {
        // Targets that all reach their minimums fit the line, so it grows with those counted
        // too (CSS Flexbox 1 §9.7 step 1).
        bool grows = capacity > line->hyp_sum - line->extras;
        if (grows && !line_grow_line(line, items, capacity, 0))
            return false;
        struct bool_option over = line_measure_minimums(line, items, grows, given, ctx, cold, budget, depth);
        if (!over.some)
            return false;
        if (!over.value && grows)
            return true;
    }
    int64_t free_ = capacity - (line->hyp_sum - line->extras);
    if (free_ > 0 && line->grow_total > 0.)
        return line_grow_line(line, items, capacity, m->a);
    if (free_ >= 0 || !line->any_shrink) {
        // The minimums took the room of a line that grew without them.
        if (line->unmeasured) {
            EACH (it, *items)
                it->target = it->hypothetical;
        }
        return true;
    }
    if (!support_reveal_held_bases(items, m, env, ctx, cold, budget))
        return false;
    if (m->a == 1)
        return support_resolve_line_flex(items, capacity, false, 1);
    struct layout_tree *tree = ctx->tree;
    if (!support_fill_deferred_minimums(items, tree, env, cold->leaf_memos))
        return false;
    EACH (it, *items) {
        if (cold_context_recording_obs(cold))
            simple_item_set_shrinks(it, it->shrink > 0.);
        if (!simple_item_needs_auto_min(it) || distribution_factor(it->shrink) == 0.)
            continue;
        if (leaf_sizing_is_replaced(tree->style(tree->self, it->node)->leaf_sizing)
            || (simple_item_is_container(it) && support_height_sets_width(m, ctx, cold, it->node)))
            return false;
        it->tried = opt_u_some(LAYOUT_UNIT_MAX);
        simple_item_set_needs_auto_min(it, false);
        simple_item_set_obs_content_main(it, true);
    }
    for (;;) {
        if (!support_resolve_line_flex(items, capacity, false, 0))
            return false;
        struct bool_option over = line_measure_minimums(line, items, true, given, ctx, cold, budget, depth);
        if (!over.some)
            return false;
        if (!over.value)
            return true;
    }
}

// line.rs:160-188
// Resolves the targets of the items of a line that has room to grow them.
static bool line_grow_line(const struct simple_line *line, struct simple_item_list *items, int64_t capacity,
                           size_t a) {
    int64_t free_ = capacity - (line->hyp_sum - line->extras);
    EACH (it, *items) {
        if ((simple_item_base_held_at_minimum(it, a) || line_hides_share(it, line, free_))
            && line_shares(it, line))
            return false;
    }
    if (line->grow_clamped > 0 || line->grow_total < 1.)
        return support_resolve_line_flex(items, capacity, true, a);
    struct phase_shares shares = phase_shares_new(free_);
    EACH_BACK (it, *items) {
        int64_t share = phase_shares_next(&shares, distribution_factor(it->grow), it->through);
        int64_t raw = (int64_t)layout_unit_raw(it->hypothetical) + share;
        it->target = layout_unit_from_raw((int32_t)(raw < 0 ? 0 : raw > INT32_MAX ? INT32_MAX : raw));
        if (opt_u_is_some(it->tried))
            it->tried = opt_u_some(it->target);
    }
    return true;
}

// line.rs:194-229
// Measures the unmeasured minimums that are over the sizes the line `tried`, or else over the
// base sizes. Returns whether there was one: the line is then to be resolved again, as if that
// minimum had been known.
static struct bool_option line_measure_minimums(struct simple_line *line, struct simple_item_list *items,
                                                bool tried, struct env_revision_layout_unit_option_pair given,
                                                const struct step_context *ctx, struct cold_context *cold,
                                                struct job_budget *budget, uint8_t depth) {
    bool over = false;
    EACH (it, *items) {
        struct layout_unit_option size = opt_u_get(it->tried);
        if (!size.some)
            continue;
        struct layout_unit enough = tried ? size.value : it->base;
        struct layout_unit_option min = line_minimum_over(enough, it, given, ctx, cold, budget, depth);
        if (!min.some)
            return (struct bool_option){};
        if (layout_unit_compare(min.value, enough) > 0) {
            over = true;
            it->min_content_main = min.value;
            if (simple_item_is_container(it)) {
                simple_item_set_needs_auto_min(it, false);
                simple_item_set_obs_content_main(it, true);
            }
            struct layout_unit hypothetical = MAX_OF(layout_unit_compare, it->hypothetical, min.value);
            line->hyp_sum += layout_unit_raw(layout_unit_sub_sub(hypothetical, it->hypothetical));
            line->grow_clamped += layout_unit_compare(hypothetical, it->base) != 0;
            it->hypothetical = hypothetical;
            it->target = hypothetical;
        } else if (tried) {
            continue;
        }
        it->tried = OPT_U_NONE;
    }
    return (struct bool_option){true, over};
}
