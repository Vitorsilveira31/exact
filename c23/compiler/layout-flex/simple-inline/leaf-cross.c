// layout/flex/src/simple_inline/leaf_cross.rs
#include "../layout-flex.h"

// `(border - edge).max(ZERO)`: the content size of a border size.
static struct layout_unit leaf_cross_content_of(struct layout_unit border, struct layout_unit edge) {
    return MAX_OF(layout_unit_compare, layout_unit_sub_sub(border, edge), GEOMETRY_ZERO);
}

// `Option::max` and `Option::min`, where `None` is below every `Some`.
static struct layout_unit_option leaf_cross_option_max(struct layout_unit_option a,
                                                       struct layout_unit_option b) {
    if (!a.some)
        return b;
    if (!b.some)
        return a;
    return (struct layout_unit_option){true, MAX_OF(layout_unit_compare, a.value, b.value)};
}

static struct layout_unit_option leaf_cross_option_min(struct layout_unit_option a,
                                                       struct layout_unit_option b) {
    if (!a.some || !b.some)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, MIN_OF(layout_unit_compare, a.value, b.value)};
}

// Whether a baseline `b` lies under the cap and at most the requested height.
static bool leaf_cross_holds(struct layout_unit b, struct layout_unit_option cap,
                             struct layout_unit_option req) {
    bool under_cap = !cap.some || layout_unit_compare(b, cap.value) < 0;
    bool within_req = !req.some || layout_unit_compare(b, req.value) <= 0;
    return under_cap && within_req;
}

static bool leaf_cross_baseline_holds(struct layout_unit_option baseline, struct opt_u cap,
                                      struct layout_unit_option req);
static struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_cross_measure_at(
    struct layout_tree *tree, struct node_key node, struct env_revision env,
    struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *leaf_memos);

// leaf_cross.rs:8-12
// Whether a leaf's baseline found at the height `cap` holds at `req`. In a box too short for it,
// the source decides (`MeasureLeaf::baseline_stays_in_box`).
static bool leaf_cross_baseline_holds(struct layout_unit_option baseline, struct opt_u cap,
                                      struct layout_unit_option req) {
    struct layout_unit_option cap_ = opt_u_get(cap);
    if (cap_.some && req.some && layout_unit_compare(cap_.value, req.value) == 0)
        return true;
    return !baseline.some || leaf_cross_holds(baseline.value, cap_, req);
}

// leaf_cross.rs:18-27
// Measures a leaf at the content size `known`. Out of line: most leaves keep the measurement that
// gave them their base size, or only wrap.
static struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_cross_measure_at(
    struct layout_tree *tree, struct node_key node, struct env_revision env,
    struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *leaf_memos) {
    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, node);
    if (!leaf.some || !leaf.value)
        return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
    return support_measure_item_leaf(tree, node, leaf.value, env, known, leaf_memos);
}

// leaf_cross.rs:32-122
bool leaf_cross_measure_leaf_cross(size_t a, bool col_max_content, struct simple_item *it,
                                   struct layout_tree *tree, struct env_revision env,
                                   struct layout_pages_pages_leaf_memo *leaf_memos) {
    struct layout_unit_option natural = it->baselines.first;
    struct layout_unit_option baseline;
    if (a == 0) {
        struct layout_unit w_content = it->target;
        struct layout_unit_option h_fixed = opt_u_get(it->cross_known);
        if (h_fixed.some)
            h_fixed.value = leaf_cross_content_of(h_fixed.value, it->edges.at[1]);
        struct layout_unit min_h_c = leaf_cross_content_of(it->min.at[1], it->edges.at[1]);
        struct layout_unit_option max_opt = opt_u_get(it->max.at[1]);
        struct layout_unit max_h_c =
            max_opt.some ? leaf_cross_content_of(max_opt.value, it->edges.at[1]) : LAYOUT_UNIT_MAX;
        bool hit = simple_item_measured_unconstrained(it) && layout_unit_compare(w_content, it->nat_w) >= 0
                   && leaf_cross_baseline_holds(natural, it->nat_block_cap, h_fixed);
        struct layout_unit nat_h;
        struct layout_unit_option bl;
        if (hit) {
            nat_h = it->nat_h;
            bl = natural;
        } else {
            struct layout_unit_option_x2 known = {.at = {{true, w_content}, h_fixed}};
            struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option m =
                leaf_cross_measure_at(tree, it->node, env, known, leaf_memos);
            if (!m.some)
                return false;
            nat_h = m.value.third;
            bl = m.value.fourth;
        }
        it->nat_h = nat_h;
        struct layout_unit h_c = h_fixed.some ? h_fixed.value : nat_h;
        h_c = MIN_OF(layout_unit_compare, h_c, max_h_c);
        h_c = MAX_OF(layout_unit_compare, h_c, min_h_c);
        it->cross_used = layout_unit_add_add(h_c, it->edges.at[1]);
        if (!h_fixed.some && bl.some && layout_unit_compare(bl.value, h_c) > 0) {
            struct layout_unit_option_x2 known = {.at = {{true, w_content}, {true, h_c}}};
            struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option m =
                leaf_cross_measure_at(tree, it->node, env, known, leaf_memos);
            if (!m.some)
                return false;
            baseline = m.value.fourth;
        } else {
            baseline = bl;
        }
    } else {
        struct layout_unit h_content = it->target;
        struct layout_unit_option cross_known = opt_u_get(it->cross_known);
        if (cross_known.some) {
            struct layout_unit w_border = cross_known.value;
            struct layout_unit w_content = leaf_cross_content_of(w_border, it->edges.at[0]);
            struct layout_unit_option h_opt = {true, h_content};
            struct layout_unit_option bl;
            if (simple_item_measured_constrained(it)
                && leaf_cross_baseline_holds(natural, it->nat_block_cap, h_opt)) {
                bl = natural;
            } else {
                struct layout_unit_option_x2 known = {.at = {{true, w_content}, h_opt}};
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option m =
                    leaf_cross_measure_at(tree, it->node, env, known, leaf_memos);
                if (!m.some)
                    return false;
                bl = m.value.fourth;
            }
            it->cross_used = w_border;
            baseline = bl;
        } else if (col_max_content) {
            struct layout_unit w_c;
            struct layout_unit_option bl;
            struct layout_unit_option h_opt = {true, h_content};
            if (simple_item_measured_unconstrained(it)
                && leaf_cross_baseline_holds(natural, it->nat_block_cap, h_opt)) {
                w_c = it->nat_w;
                bl = natural;
            } else {
                struct layout_unit_option_x2 known = {.at = {{}, h_opt}};
                struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option m =
                    leaf_cross_measure_at(tree, it->node, env, known, leaf_memos);
                if (!m.some)
                    return false;
                simple_item_set_measured_unconstrained(it, true);
                simple_item_set_min_deferred(it, false);
                it->nat_min_w = m.value.first;
                it->nat_w = m.value.second;
                it->nat_h = m.value.third;
                it->nat_block_cap = opt_u_some(h_content);
                w_c = it->nat_w;
                bl = m.value.fourth;
            }
            it->cross_used = simple_item_clamp(it, 0, layout_unit_add_add(w_c, it->edges.at[0]));
            // A maximum narrower than the text wraps it.
            if (layout_unit_compare(it->cross_used, layout_unit_add_add(w_c, it->edges.at[0])) < 0)
                return false;
            baseline = bl;
        } else {
            return false;
        }
    }
    struct layout_unit height = a == 0 ? it->cross_used : layout_unit_add_add(it->target, it->edges.at[1]);
    struct layout_unit top = layout_unit_add_add(it->padding.top, it->border.top);
    if (baseline.some)
        it->baselines.first = (struct layout_unit_option){
            true, cold_child_leaf_baseline(tree, it->node, height, top, baseline.value)};
    else
        it->baselines.first = (struct layout_unit_option){};
    return true;
}

// leaf_cross.rs:128-146
struct layout_unit_option_option leaf_cross_cut_leaf_baseline(struct layout_tree *tree,
                                                              const struct simple_item *it,
                                                              struct layout_unit height) {
    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, it->node);
    if (!leaf.some || !leaf.value)
        return (struct layout_unit_option_option){};
    struct measure_leaf *src = leaf.value;
    if (leaf_shows_overflow(src, tree, it->node))
        return (struct layout_unit_option_option){};
    struct layout_unit_option baseline = it->baselines.first;
    if (src->baseline_stays_in_box(src->self)) {
        struct layout_unit content = leaf_cross_content_of(height, it->edges.at[1]);
        struct layout_unit at =
            layout_unit_add_add(layout_unit_add_add(content, it->padding.top), it->border.top);
        baseline = leaf_cross_option_min(baseline, (struct layout_unit_option){true, at});
    }
    if (style_box_style_is_scroll_container(tree->style(tree->self, it->node)))
        baseline = leaf_cross_option_min(baseline, (struct layout_unit_option){true, height});
    return (struct layout_unit_option_option){true, baseline};
}

// leaf_cross.rs:152-177
int64_t leaf_cross_share_baselines(struct simple_item_list *items, struct simple_line_list *lines) {
    int64_t widened = 0;
    EACH (line, *lines) {
        line->baseline = (struct layout_unit_option){};
        struct layout_unit below_all = GEOMETRY_ZERO;
        for (size_t i = line->start; i < line->end; i++) {
            struct simple_item *it = &items->at[i];
            if (it->align != STYLE_ALIGN_ITEMS_BASELINE)
                continue;
            if (simple_item_auto_side(it, 0) || simple_item_auto_side(it, 2)) {
                it->align = STYLE_ALIGN_ITEMS_FLEX_START;
                continue;
            }
            it->sides |= 1;
            struct layout_unit_x2 around = simple_item_around_baseline(it);
            struct layout_unit above = around.at[0];
            struct layout_unit below = around.at[1];
            below_all = line->baseline.some ? MAX_OF(layout_unit_compare, below_all, below) : below;
            line->baseline = leaf_cross_option_max(line->baseline, (struct layout_unit_option){true, above});
        }
        if (line->baseline.some) {
            struct layout_unit cross = MAX_OF(layout_unit_compare, line->cross,
                                              layout_unit_add_add(line->baseline.value, below_all));
            widened += layout_unit_raw(layout_unit_sub_sub(cross, line->cross));
            line->cross = cross;
        }
    }
    return widened;
}
