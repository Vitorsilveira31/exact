// layout/flex/src/simple_inline/record.rs
#include "../layout-flex.h"

// The outer size of an item along `a`, from its inner size.
static struct layout_unit record_outer(const struct simple_item *it, size_t a, struct layout_unit inner) {
    return layout_unit_add_add(inner, it->edges.at[a]);
}

// The min-content and max-content widths of an item, with its edges, each clamped to the item's own
// size and maximum.
static struct min_max_sizes record_item_sizes(const struct simple_item *it) {
    return (struct min_max_sizes){
        .min_content = simple_item_clamp(it, 0, layout_unit_add_add(it->nat_min_w, it->edges.at[0])),
        .max_content = simple_item_clamp(it, 0, layout_unit_add_add(it->nat_w, it->edges.at[0])),
    };
}

struct record_hides_context {
    const struct simple_item *it;
    size_t a;
    bool single_line;
};

// Whether the item's automatic minimum is no more than `size`, or the item is shrunk to it.
static bool record_hides_no_minimum(void *context, struct layout_unit size) {
    const struct record_hides_context *c = context;
    return layout_unit_compare(record_outer(c->it, c->a, c->it->base), size) >= 0
           || (c->single_line && layout_unit_compare(record_outer(c->it, c->a, c->it->target), size) > 0);
}

// Its limits hide the flex base size the line weighed.
static bool record_base_hidden(const struct simple_item *it, const struct simple_line *line, int64_t room) {
    struct layout_unit natural = layout_unit_add_add(it->nat_w, it->edges.at[0]);
    bool held = layout_unit_compare(it->min.at[0], it->edges.at[0]) > 0
                && layout_unit_compare(natural, it->min.at[0]) <= 0;
    double grow = distribution_factor(it->grow);
    struct layout_unit_option max = opt_u_get(it->max.at[0]);
    if (!max.some)
        return (simple_item_shrinks(it) && held)
               || (grow > 0. && layout_unit_compare(natural, it->min.at[0]) <= 0);
    // Content as wide as the maximum has a share of the line's `room`, and wider content has
    // none. The line comes out the same if that share is more than a rounding and no other
    // limit counts: the item is then held at its maximum before the others get theirs.
    bool held_at_once = line->grow_clamped == 1 && (double)room * grow >= 2. * fmax(line->grow_total, 1.);
    bool max_within_natural = layout_unit_compare(max.value, natural) <= 0;
    return (simple_item_shrinks(it) && (held || max_within_natural))
           || (grow > 0.
               && (layout_unit_compare(natural, it->min.at[0]) <= 0
                   || layout_unit_compare(max.value, it->min.at[0]) <= 0
                   || (max_within_natural && !held_at_once)));
}

static bool record_is_image(const struct step_context *ctx, const struct simple_item *it) {
    return leaf_sizing_is_replaced(ctx->tree->style(ctx->tree->self, it->node)->leaf_sizing);
}

static bool record_fitted_container(const struct simple_item *it, size_t a, bool single_line, bool widest) {
    return a == 1 && simple_item_is_container(it) && !(simple_item_stretch(it) && single_line)
           && !opt_u_is_some(it->size.at[0]) && !widest;
}

// Laid out at both sizes, an image does not show that its height gave its width.
static bool record_width_from_height(const struct step_context *ctx, const struct simple_item *it, size_t a) {
    return a == 1 && simple_item_is_leaf(it) && simple_item_basis_definite(it) && !simple_item_stretch(it)
           && !opt_u_is_some(it->size.at[0]) && record_is_image(ctx, it);
}

// Out of line: a first layout records nothing.
// record.rs:12-229
void record_flex_child_obs(struct node_key node, uint64_t my_serial, bool keeps_run, size_t a, size_t b,
                           struct simple_line_ref_bool_pair arg5, int64_t room,
                           struct layout_unit_option_x2 c_inner, struct bool_x2 c_definite,
                           const struct simple_item *it, struct fragment_id child_id,
                           const struct step_context *ctx, struct cold_context *cold) {
    const struct simple_line *line = arg5.first;
    bool single_line = arg5.second;
    bool given[2] = {simple_item_given(it, 0), simple_item_given(it, 1)};
    struct record_hides_context hides = {it, a, single_line};
    double grow = distribution_factor(it->grow);
    bool main_ok = !given[a]
                   || (!simple_item_obs_content_main(it) && !simple_item_has_ratio(it)
                       && (!simple_item_needs_auto_min(it)
                           || simple_item_minimum_within(it, a, record_hides_no_minimum, &hides)));
    bool content_height = false;
    // Stretched to its line or to the widest item, an item does not have the width at which its
    // height was measured.
    bool keeps_width = !simple_item_stretch(it) || (single_line && !simple_item_takes_widest(it));
    if (!main_ok && a == 1 && given[1] && keeps_width && !opt_u_is_some(it->size.at[1])
        && !opt_u_is_some(it->max.at[1])) {
        content_height = simple_item_is_container(it);
        if (!content_height && simple_item_is_leaf(it) && !c_definite.at[1]) {
            struct layout_unit natural = layout_unit_add_add(it->nat_h, it->edges.at[1]);
            // The line weighed the height without a limit, which counts where other items
            // grow too, or where it shrinks: at its minimum an item takes part in that, and
            // under it does not (CSS Flexbox 1 §9.7 step 2).
            bool weighed = !simple_item_obs_content_main(it)
                           || (grow > 0. && (grow < 1. || grow < line->grow_total))
                           || (room < 0 && it->shrink > 0.);
            bool held = layout_unit_compare(natural, it->min.at[1]) <= 0
                        && layout_unit_compare(it->min.at[1], it->edges.at[1]) > 0;
            content_height = layout_unit_compare(layout_unit_add_add(it->target, it->edges.at[1]),
                                                 simple_item_clamp(it, 1, natural))
                                 == 0
                             && !(held && weighed);
        }
        main_ok = content_height;
    }
    // A wrapping column takes an item's height from a layout at the width it offers, and then
    // stretches the item to its line. No record holds the first layout.
    main_ok = main_ok && !(a == 1 && !single_line && simple_item_stretch(it));
    // Laid out at its natural width, an item's layout alone does not show its minimum.
    bool reads_minimum =
        simple_item_shrinks(it)
        && style_box_style_automatic_content_minimum(ctx->tree->style(ctx->tree->self, it->node), 0);
    main_ok = main_ok && (given[0] || !reads_minimum);
    bool intrinsic_main = a == 0 && simple_item_is_leaf(it) && !main_ok && (given[0] || reads_minimum)
                          && (simple_item_measured_unconstrained(it)
                              || (!simple_item_basis_definite(it) && record_is_image(ctx, it)))
                          && !simple_item_has_ratio(it) && !opt_u_is_some(it->nat_block_cap)
                          && !opt_u_is_some(it->size.at[0]) && !record_base_hidden(it, line, room);
    // A column can fix the final width to a fit-content measurement. Replaying
    // that fixed width alone cannot detect a change in the intrinsic widths.
    // A column of unknown width takes the widest of them.
    bool gives_cross = a == 1 && single_line && !c_inner.at[0].some;
    // A box with nothing in it has the widths of its edges, which nothing had to measure.
    bool empty = !simple_item_is_leaf(it) && !simple_item_is_container(it) && !opt_u_is_some(it->size.at[0]);
    bool fitted_cross = (a == 1 && simple_item_measured_unconstrained(it)
                         && (opt_u_is_some(it->cross_known) || (gives_cross && simple_item_is_leaf(it))))
                        || (gives_cross && empty);
    struct min_max_sizes_option intrinsic_sizes = {};
    if (intrinsic_main || fitted_cross)
        intrinsic_sizes = (struct min_max_sizes_option){true, record_item_sizes(it)};
    main_ok = main_ok || intrinsic_main;
    // A record can ask a container for its max-content width again, but not for its minimum.
    // A resize that records at once leaves a row's width out: each one would write it again, for
    // no edit.
    bool widest = false;
    if (simple_item_takes_widest(it)) {
        widest = given[0]
                 && (a == 1
                     || (a == 0 && !reads_minimum && !simple_item_has_ratio(it)
                         && !record_base_hidden(it, line, room)
                         && (!cold_context_resizes_at_once(cold)
                             || length_value_is_intrinsic_keyword(
                                 ctx->tree->style(ctx->tree->self, it->node)->size.at[0]))));
        main_ok = main_ok || (widest && a == 0);
    }
    bool fitted = record_fitted_container(it, a, single_line, widest);
    // Laid out at both sizes, an image does not show that its height gave its width.
    bool cross_ok =
        !given[b]
        || (!fitted && (opt_u_is_some(it->cross_known) || fitted_cross || (single_line && c_inner.at[b].some))
            && !record_width_from_height(ctx, it, a));
    // A stretched container of a row takes the height of the line, which weighed its own.
    if (!cross_ok && a == 0 && simple_item_is_container(it) && !c_inner.at[1].some
        && !opt_u_is_some(it->size.at[1])) {
        content_height = true;
        cross_ok = true;
    }
    // Where the content of an item only had to allow the width it has, a record holds that.
    bool allows = false;
    if (simple_item_takes_offer(it) && fitted && main_ok && !intrinsic_sizes.some) {
        struct layout_unit_option width = opt_u_get(it->cross_known);
        allows = width.some;
        intrinsic_sizes = width.some ? (struct min_max_sizes_option){true, {width.value, width.value}}
                                     : (struct min_max_sizes_option){};
    }
    // Wider than its column, it has its minimum, and the record holds both widths.
    if (layout_unit_compare(it->nat_min_w, GEOMETRY_ZERO) > 0 && fitted && main_ok && !intrinsic_sizes.some) {
        cross_ok = true;
        intrinsic_sizes = (struct min_max_sizes_option){true, record_item_sizes(it)};
    }
    if (!main_ok && a == 0 && cross_ok && simple_item_needs_auto_min(it) && !reads_minimum) {
        // The line found the automatic minimum to be no more than the least size it `tried`, or
        // that of a container than the base size. `U::MAX` stands for the item's own maximum,
        // which is then its target.
        struct layout_unit_option fits = opt_u_get(it->tried);
        if (!fits.some && simple_item_is_container(it))
            fits = (struct layout_unit_option){true, it->base};
        if (simple_item_obs_content_main(it) || simple_item_has_ratio(it))
            fits = (struct layout_unit_option){};
        // Where the item's own size or maximum is no more than that, its content can be over it.
        if (fits.some)
            fits.value = MIN_OF(layout_unit_compare, fits.value, it->target);
        if (fits.some
            && layout_unit_compare(simple_item_content_minimum(it, 0, LAYOUT_UNIT_MAX), fits.value) > 0) {
            allows = true;
            intrinsic_sizes =
                (struct min_max_sizes_option){true, {record_outer(it, a, fits.value), LAYOUT_UNIT_MIN}};
        }
    }
    bool ineligible = !(main_ok && cross_ok) && !allows;
    if (widest && !ineligible && !intrinsic_sizes.some) {
        intrinsic_sizes = (struct min_max_sizes_option){
            true, {GEOMETRY_ZERO, simple_item_clamp(it, 0, layout_unit_add_add(it->nat_w, it->edges.at[0]))}};
    }
    struct cold_obs obs = {
        .parent = node,
        .parent_solver = SOLVER_FLEX,
        .parent_run = my_serial,
        .child = it->node,
        .child_solver = style_display_child_solver(it->child_display),
        .child_run = {it->obs_serial != 0, it->obs_serial},
        .fragment = child_id,
        .ineligible = ineligible,
        .measure_unconstrained_block = content_height && !ineligible,
        .content_kept = false,
        .intrinsic_sizes = intrinsic_sizes,
        .max_content_only = !allows && (simple_item_min_deferred(it) || widest),
        .allows = allows,
        .held = false,
    };
    if (obs.measure_unconstrained_block && simple_item_is_container(it))
        cold_context_note_content_height(cold);
    if (!keeps_run || !simple_item_obs_reused_prev(it) || !cold_context_observed(cold, &obs))
        cold_context_record_obs(cold, obs);
}
