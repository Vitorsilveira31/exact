// layout/api/src/leaf/metrics.rs
#include "../layout.h"

// metrics.rs:28-30
bool leaf_sizing_is_replaced(struct leaf_sizing self) {
    return self.kind == LEAF_SIZING_REPLACED;
}

// metrics.rs:32-39
bool leaf_sizing_ratio_from_host(struct leaf_sizing self) {
    return self.kind == LEAF_SIZING_REPLACED && self.replaced.ratio_from_host;
}

// metrics.rs:107-117
struct leaf_metrics leaf_metrics_fixed(struct layout_unit_x2 size) {
    return (struct leaf_metrics){
        .size = size,
        .has_natural_size = true,
        .contributions = {.at = {min_max_sizes_fixed(size.at[0]), min_max_sizes_fixed(size.at[1])}},
        .widest_line = LAYOUT_UNIT_ZERO,
    };
}

// metrics.rs:120-131
void leaf_metrics_compress(struct leaf_metrics *self, struct layout_tree *tree, struct node_key node) {
    const struct style_box_style *style = tree->style(tree->self, node);
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit_option width = {};
    enum unit_diagnostic width_error;
    bool width_ok = resolve_length(style->size.at[0], (struct layout_unit_option){true, LAYOUT_UNIT_ZERO},
                                   calc, &width, &width_error);
    struct layout_unit_x2 edges_pair = {};
    enum unit_diagnostic edges_error;
    bool edges_ok = resolve_box_edges(style, (struct layout_unit_option){true, LAYOUT_UNIT_ZERO}, calc,
                                      &edges_pair, &edges_error);
    if (!length_value_reads_basis(style->size.at[0], calc) || !width_ok || !width.some || !edges_ok)
        return;
    struct layout_unit edges = edges_pair.at[0];
    struct min_max_sizes *widths = &self->contributions.at[0];
    widths->min_content =
        layout_unit_sub_sub(style_box_sizing_border_size(style->box_sizing, width.value, edges), edges);
    widths->max_content = MAX_OF(layout_unit_compare, widths->max_content, widths->min_content);
}

// How far the lines reach across. One within a unit of its offer fits.
// metrics.rs:135-142
struct layout_unit leaf_metrics_reach(const struct leaf_metrics *self) {
    bool past =
        layout_unit_compare(self->widest_line, layout_unit_add_add(self->size.at[0], layout_unit_from_raw(1)))
        > 0;
    return past ? self->widest_line : self->size.at[0];
}

// Whether lines reach past the box.
// metrics.rs:146-148
bool leaf_metrics_overflows(const struct leaf_metrics *self) {
    return layout_unit_compare(leaf_metrics_reach(self), self->size.at[0]) > 0
           || layout_unit_compare(self->contributions.at[1].max_content, self->size.at[1]) > 0;
}

// metrics.rs:150-155
bool leaf_metrics_cacheable(const struct leaf_metrics *self, struct layout_unit_option width) {
    return !self->ratio.some && self->has_natural_size
           && layout_unit_compare(self->contributions.at[1].min_content,
                                  self->contributions.at[1].max_content)
                  == 0
           && (width.some
               || layout_unit_compare(self->size.at[0], self->contributions.at[0].max_content) == 0);
}

// metrics.rs:157-166
bool leaf_metrics_valid(const struct leaf_metrics *self, struct layout_unit_option_x2 known) {
    if (self->ratio.some && !(isfinite(self->ratio.value) && self->ratio.value > 0.))
        return false;
    for (size_t a = 0; a < 2; a++) {
        struct min_max_sizes pair = self->contributions.at[a];
        if (layout_unit_compare(self->size.at[a], LAYOUT_UNIT_ZERO) < 0)
            return false;
        if (known.at[a].some && layout_unit_compare(known.at[a].value, self->size.at[a]) != 0)
            return false;
        if (layout_unit_compare(pair.min_content, LAYOUT_UNIT_ZERO) < 0
            || layout_unit_compare(pair.min_content, pair.max_content) > 0)
            return false;
    }
    return true;
}

// metrics.rs:169-172
struct layout_unit_x2_option metrics_ratio_components(double ratio, struct layout_unit_x2 size) {
    struct layout_unit inline_size = size.at[0], block = size.at[1];
    bool ok = layout_unit_compare(inline_size, LAYOUT_UNIT_ZERO) > 0
              && layout_unit_compare(block, LAYOUT_UNIT_ZERO) > 0
              && ratio == layout_unit_to_f64(inline_size) / layout_unit_to_f64(block);
    return ok ? (struct layout_unit_x2_option){true, size} : (struct layout_unit_x2_option){};
}

// metrics.rs:174-191
bool metrics_transfer_natural(double ratio, struct layout_unit_x2_option components, size_t axis,
                              struct layout_unit from, struct layout_unit *out, enum unit_diagnostic *error) {
    if (components.some) {
        int64_t num = layout_unit_raw(components.value.at[1 - axis]);
        int64_t den = layout_unit_raw(components.value.at[axis]);
        *out = layout_unit_mul_div(from, num, den, ROUNDING_TRUNC).first;
        return true;
    }
    double from_f = layout_unit_to_f64(from);
    double scaled = axis == 0 ? from_f / ratio : from_f * ratio;
    return layout_unit_saturating_from_f64(scaled, ROUNDING_TRUNC, out, error);
}

// metrics.rs:195-212
bool leaf_metrics_measure(const struct leaf_metrics *self, struct layout_unit_option_x2 known,
                          struct leaf_metrics *out, enum leaf_failure *error) {
    struct leaf_metrics answer = *self;
    if (!leaf_metrics_valid(self, (struct layout_unit_option_x2){})) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    for (size_t axis = 0; axis < 2; axis++) {
        if (!known.at[axis].some)
            continue;
        struct layout_unit v = known.at[axis].value;
        answer.size.at[axis] = v;
        if (!self->ratio.some || known.at[1 - axis].some)
            continue;
        double ratio = self->ratio.value;
        struct layout_unit natural;
        enum unit_diagnostic diagnostic;
        if (!metrics_transfer_natural(ratio, metrics_ratio_components(ratio, self->size), axis, v, &natural,
                                      &diagnostic)) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
        answer.size.at[1 - axis] = natural;
        answer.contributions.at[1 - axis] = min_max_sizes_fixed(natural);
    }
    *out = answer;
    return true;
}
