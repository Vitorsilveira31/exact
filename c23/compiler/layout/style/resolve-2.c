// layout/api/src/style/resolve.rs
#include "../layout.h"

static bool constraint_space_border_size_given(const struct constraint_space *self,
                                               const struct style_box_style *style, size_t axis,
                                               struct length_value value, struct layout_unit edges,
                                               const struct calc_table *calc, struct layout_unit_option *out,
                                               enum unit_diagnostic *error);
static bool resolve_length_slow(struct length_value value, struct layout_unit_option basis,
                                const struct calc_table *calc, struct layout_unit_option *out,
                                enum unit_diagnostic *error);
static bool resolve_edge_px(bool signed_, float px, struct layout_unit *out, enum unit_diagnostic *error);
static bool resolve_edges(bool signed_, const struct length_value_x4 *values, struct layout_unit_option basis,
                          const struct calc_table *calc, struct layout_unit_x4 *out,
                          enum unit_diagnostic *error);
static bool resolve_edges_slow(bool signed_, const struct length_value_x4 *values,
                               struct layout_unit_option basis, const struct calc_table *calc,
                               struct layout_unit_x4 *out, enum unit_diagnostic *error);
static bool resolve_nonneg_edges_slow(const struct length_value_x4 *values, struct layout_unit_option basis,
                                      const struct calc_table *calc, struct layout_unit_x4 *out,
                                      enum unit_diagnostic *error);

// resolve.rs:474-489
struct layout_unit_option constraint_space_fit_ratio_block(
    const struct constraint_space *self, const struct style_box_style *style,
    struct layout_unit_option target, struct layout_unit_x2 limits,
    struct layout_unit_option (*transferred)(void *context), void *context) {
    if (self->fixed.at[1].some || self->ignore_own_size.at[1] || self->ignore_own_bounds.at[1]
        || !style_box_style_has_intrinsic_bounds(style, 1))
        return (struct layout_unit_option){};
    struct layout_unit_option content = transferred(context);
    if (!content.some)
        return (struct layout_unit_option){};
    struct block_fit fit = {target, limits};
    return (struct layout_unit_option){true, block_fit_resolve(fit, style, content.value)};
}

// resolve.rs:491-494
bool constraint_space_needs_intrinsic_inline(const struct constraint_space *self,
                                             const struct style_box_style *style) {
    return (!self->ignore_own_size.at[0] && length_value_is_intrinsic_keyword(style->size.at[0]))
           || (!self->ignore_own_bounds.at[0] && style_box_style_has_intrinsic_bounds(style, 0));
}

// resolve.rs:496-501
struct layout_unit_option constraint_space_inline_offer(const struct constraint_space *self) {
    if (self->available.at[0].kind == AVAILABLE_DEFINITE)
        return (struct layout_unit_option){true, self->available.at[0].definite};
    return (struct layout_unit_option){};
}

// resolve.rs:505-531
struct min_max_sizes_layout_unit_pair constraint_space_fit_intrinsic_inline(
    const struct constraint_space *self, const struct style_box_style *style, struct min_max_sizes sizes,
    struct inline_transfer_option transfer) {
    bool fit_content =
        self->auto_inline == AUTO_INLINE_FIT_CONTENT || self->orthogonal_flow
        || style->display == STYLE_DISPLAY_INLINE_GRID || style->display == STYLE_DISPLAY_INLINE_FLEX
        || style->display == STYLE_DISPLAY_INLINE_BLOCK || style->display == STYLE_DISPLAY_TABLE;
    struct layout_unit automatic;
    if (self->available.at[0].kind == AVAILABLE_DEFINITE && !fit_content)
        automatic = self->available.at[0].definite;
    else
        automatic = min_max_sizes_fit(sizes, self->available.at[0]);
    if (!transfer.some || self->ignore_own_size.at[0])
        return (struct min_max_sizes_layout_unit_pair){sizes, automatic};
    const struct inline_transfer *fit = &transfer.value;
    struct layout_unit preferred;
    if (self->auto_inline == AUTO_INLINE_STRETCH) {
        preferred = automatic;
    } else if (fit->size.some) {
        preferred = fit->size.value;
    } else {
        struct layout_unit capped = MIN_OF(layout_unit_compare, automatic, fit->limits.at[1]);
        preferred = MAX_OF(layout_unit_compare, capped, fit->limits.at[0]);
    }
    return (struct min_max_sizes_layout_unit_pair){inline_transfer_apply(fit, sizes), preferred};
}

// resolve.rs:533-538
struct content_block_limits constraint_space_content_block_limits(const struct constraint_space *self,
                                                                  const struct style_box_style *style) {
    if (self->ignore_own_bounds.at[1] || !style_box_style_has_content_block_limits(style))
        return (struct content_block_limits){};
    return content_block_limits_from_style(style);
}

// resolve.rs:541-554
bool constraint_space_border_limits(const struct constraint_space *self, const struct style_box_style *style,
                                    size_t axis, struct layout_unit edges, const struct calc_table *calc,
                                    struct layout_unit_x2 *out, enum unit_diagnostic *error) {
    struct layout_unit_option minimum, maximum;
    if (!constraint_space_border_minimum(self, style, axis, edges, calc, &minimum, error))
        return false;
    if (!constraint_space_border_size(self, style, axis, style->max_size.at[axis], edges, calc, &maximum,
                                      error))
        return false;
    *out = (struct layout_unit_x2){
        {minimum.some ? minimum.value : edges, maximum.some ? maximum.value : LAYOUT_UNIT_MAX}};
    return true;
}

// resolve.rs:558-571
bool constraint_space_border_minimum(const struct constraint_space *self, const struct style_box_style *style,
                                     size_t axis, struct layout_unit edges, const struct calc_table *calc,
                                     struct layout_unit_option *out, enum unit_diagnostic *error) {
    struct length_value value = style->min_size.at[axis];
    if (value.kind == LENGTH_VALUE_CALC && !self->percent_basis.at[axis].some) {
        struct layout_unit_option size;
        if (!resolve_minimum(value, (struct layout_unit_option){}, calc, &size, error))
            return false;
        *out = size.some ? (struct layout_unit_option){true, style_box_style_specified_border_size(
                                                                 style, size.value, axis, edges)}
                         : (struct layout_unit_option){};
        return true;
    }
    return constraint_space_border_size(self, style, axis, value, edges, calc, out, error);
}

// resolve.rs:575-587
bool constraint_space_border_size(const struct constraint_space *self, const struct style_box_style *style,
                                  size_t axis, struct length_value value, struct layout_unit edges,
                                  const struct calc_table *calc, struct layout_unit_option *out,
                                  enum unit_diagnostic *error) {
    if (length_value_is_auto(value)) {
        *out = (struct layout_unit_option){};
        return true;
    }
    return constraint_space_border_size_given(self, style, axis, value, edges, calc, out, error);
}

// resolve.rs:590-607
static bool constraint_space_border_size_given(const struct constraint_space *self,
                                               const struct style_box_style *style, size_t axis,
                                               struct length_value value, struct layout_unit edges,
                                               const struct calc_table *calc, struct layout_unit_option *out,
                                               enum unit_diagnostic *error) {
    struct layout_unit_option basis = self->percent_basis.at[axis];
    if (length_value_is_stretch(value)) {
        if (self->stretch_fit.at[axis].some) {
            *out = (struct layout_unit_option){
                true, MAX_OF(layout_unit_compare, self->stretch_fit.at[axis].value, edges)};
            return true;
        }
        return resolve_stretch(style, axis, basis, constraint_space_padding_basis(self), edges, calc, out,
                               error);
    }
    struct layout_unit_option size;
    if (!resolve_length(value, basis, calc, &size, error))
        return false;
    *out = size.some ? (struct layout_unit_option){true, style_box_style_specified_border_size(
                                                             style, size.value, axis, edges)}
                     : (struct layout_unit_option){};
    return true;
}

// resolve.rs:613-627
bool resolve_stretch(const struct style_box_style *style, size_t axis, struct layout_unit_option basis,
                     struct layout_unit_option inline_basis, struct layout_unit edges,
                     const struct calc_table *calc, struct layout_unit_option *out,
                     enum unit_diagnostic *error) {
    if (!basis.some) {
        *out = (struct layout_unit_option){};
        return true;
    }
    struct layout_unit_x4 m;
    if (!resolve_margins(style, inline_basis, calc, &m, error))
        return false;
    struct size_x2 sides = writing_axis_sides(style->writing, axis);
    struct layout_unit room =
        layout_unit_sub_sub(layout_unit_sub_sub(basis.value, m.at[sides.at[0]]), m.at[sides.at[1]]);
    *out = (struct layout_unit_option){true, MAX_OF(layout_unit_compare, room, edges)};
    return true;
}

// resolve.rs:631-645
bool resolve_length(struct length_value value, struct layout_unit_option basis, const struct calc_table *calc,
                    struct layout_unit_option *out, enum unit_diagnostic *error) {
    if (value.kind == LENGTH_VALUE_AUTO) {
        *out = (struct layout_unit_option){};
        return true;
    }
    if (value.kind == LENGTH_VALUE_KEYWORD
        && (size_keyword_is_intrinsic(value.keyword) || value.keyword == SIZE_KEYWORD_STRETCH)) {
        *out = (struct layout_unit_option){};
        return true;
    }
    if (value.kind == LENGTH_VALUE_PX && (float_bits(value.px) & 0x7fffffffu) == 0) {
        *out = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
        return true;
    }
    if (value.kind == LENGTH_VALUE_PX) {
        struct layout_unit v;
        if (!layout_unit_saturating_from_f64(value.px, ROUNDING_TRUNC, &v, error))
            return false;
        *out = (struct layout_unit_option){true, v};
        return true;
    }
    return resolve_length_slow(value, basis, calc, out, error);
}

// resolve.rs:648-692
static bool resolve_length_slow(struct length_value value, struct layout_unit_option basis,
                                const struct calc_table *calc, struct layout_unit_option *out,
                                enum unit_diagnostic *error) {
    double px = 0;
    switch (value.kind) {
    case LENGTH_VALUE_AUTO:
        *out = (struct layout_unit_option){};
        return true;
    case LENGTH_VALUE_KEYWORD:
        if (size_keyword_is_intrinsic(value.keyword) || value.keyword == SIZE_KEYWORD_STRETCH) {
            *out = (struct layout_unit_option){};
            return true;
        }
        *error = UNIT_DIAGNOSTIC_NEEDS_INTRINSIC_SIZE;
        return false;
    case LENGTH_VALUE_PX:
        px = value.px;
        break;
    // A programmatic fraction that is not finite is refused whether or not the basis is definite,
    // in either representation.
    case LENGTH_VALUE_PERCENT:
        if (!isfinite(value.percent)) {
            *error = UNIT_DIAGNOSTIC_NAN_INPUT;
            return false;
        }
        if (!basis.some) {
            *out = (struct layout_unit_option){};
            return true;
        }
        px = layout_unit_percent_px(basis.value, value.percent);
        break;
    case LENGTH_VALUE_AUTHORED_PERCENT:
        if (!basis.some) {
            *out = (struct layout_unit_option){};
            return true;
        }
        *out = (struct layout_unit_option){true,
                                           authored_percentage_against(value.authored_percent, basis.value)};
        return true;
    case LENGTH_VALUE_CALC: {
        struct calc_expression expr = calc_table_get(calc, value.calc);
        if (calc_expression_has_nan(expr) || isinf(expr.fraction)) {
            // A comparison's entry is marked by an infinite fraction;
            // every comparison the table holds reads its basis.
            if (!calc->compare) {
                *error = UNIT_DIAGNOSTIC_NAN_INPUT;
                return false;
            }
            if (!basis.some) {
                *out = (struct layout_unit_option){};
                return true;
            }
            px = calc->compare(calc, value.calc, basis.value);
            break;
        }
        struct layout_unit at = LAYOUT_UNIT_ZERO;
        if (calc_expression_reads_basis(expr)) {
            if (!basis.some) {
                *out = (struct layout_unit_option){};
                return true;
            }
            at = basis.value;
        }
        px = calc_expression_at(expr, at);
        break;
    }
    }
    struct layout_unit v;
    if (!layout_unit_saturating_from_f64(px, ROUNDING_TRUNC, &v, error))
        return false;
    *out = (struct layout_unit_option){true, v};
    return true;
}

// resolve.rs:697-712
bool resolve_minimum(struct length_value value, struct layout_unit_option basis,
                     const struct calc_table *calc, struct layout_unit_option *out,
                     enum unit_diagnostic *error) {
    bool cyclic = !basis.some && value.kind == LENGTH_VALUE_CALC;
    if (cyclic)
        basis = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    return resolve_length(value, basis, calc, out, error);
}

// resolve.rs:716-728
bool resolve_lengths_2(struct length_value_x2 values, struct layout_unit_option_x2 bases,
                       const struct calc_table *calc, struct layout_unit_option_x2 *out,
                       enum unit_diagnostic *error) {
    struct layout_unit_option_x2 resolved = {};
    for (size_t i = 0; i < 2; i++) {
        if (!length_value_is_auto(values.at[i])
            && !resolve_length(values.at[i], bases.at[i], calc, &resolved.at[i], error))
            return false;
    }
    *out = resolved;
    return true;
}

// resolve.rs:716-728
bool resolve_lengths_4(struct length_value_x4 values, struct layout_unit_option_x4 bases,
                       const struct calc_table *calc, struct layout_unit_option_x4 *out,
                       enum unit_diagnostic *error) {
    struct layout_unit_option_x4 resolved = {};
    for (size_t i = 0; i < 4; i++) {
        if (!length_value_is_auto(values.at[i])
            && !resolve_length(values.at[i], bases.at[i], calc, &resolved.at[i], error))
            return false;
    }
    *out = resolved;
    return true;
}

// resolve.rs:732-738
struct layout_unit resolve_held(bool signed_, struct layout_unit value) {
    if (signed_)
        return value;
    return MAX_OF(layout_unit_compare, value, LAYOUT_UNIT_ZERO);
}

// resolve.rs:741-743
static bool resolve_edge_px(bool signed_, float px, struct layout_unit *out, enum unit_diagnostic *error) {
    struct layout_unit v;
    if (!layout_unit_saturating_from_f64(px, ROUNDING_TRUNC, &v, error))
        return false;
    *out = resolve_held(signed_, v);
    return true;
}

// resolve.rs:746-761
bool resolve_edge(bool signed_, struct length_value value, struct layout_unit_option basis,
                  const struct calc_table *calc, struct layout_unit *out, enum unit_diagnostic *error) {
    if (value.kind == LENGTH_VALUE_AUTO) {
        *out = LAYOUT_UNIT_ZERO;
        return true;
    }
    if (value.kind == LENGTH_VALUE_PX)
        return resolve_edge_px(signed_, value.px, out, error);
    // CSS Box Sizing 3 §5.2.1: a cyclic percentage in an edge resolves against 0
    // during intrinsic sizing, so `calc()` keeps its fixed length terms.
    if (value.kind == LENGTH_VALUE_CALC && !basis.some)
        basis = (struct layout_unit_option){true, LAYOUT_UNIT_ZERO};
    struct layout_unit_option resolved;
    if (!resolve_length_slow(value, basis, calc, &resolved, error))
        return false;
    *out = resolve_held(signed_, resolved.some ? resolved.value : LAYOUT_UNIT_ZERO);
    return true;
}

// resolve.rs:764-794
static bool resolve_edges(bool signed_, const struct length_value_x4 *values, struct layout_unit_option basis,
                          const struct calc_table *calc, struct layout_unit_x4 *out,
                          enum unit_diagnostic *error) {
    const struct length_value *v = values->at;
    if (v[0].kind == LENGTH_VALUE_PX && v[1].kind == LENGTH_VALUE_PX && v[2].kind == LENGTH_VALUE_PX
        && v[3].kind == LENGTH_VALUE_PX) {
        float t = v[0].px, r = v[1].px, b = v[2].px, l = v[3].px;
        uint32_t tb = float_bits(t), rb = float_bits(r), bb = float_bits(b), lb = float_bits(l);
        if (((tb | rb | bb | lb) & 0x7fffffffu) == 0) {
            *out = (struct layout_unit_x4){
                {LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
            return true;
        }
        struct layout_unit top;
        if (!resolve_edge_px(signed_, t, &top, error))
            return false;
        if (tb == bb) {
            if (tb == rb && tb == lb) {
                *out = (struct layout_unit_x4){{top, top, top, top}};
                return true;
            }
            if (rb == lb) {
                struct layout_unit side;
                if (!resolve_edge_px(signed_, r, &side, error))
                    return false;
                *out = (struct layout_unit_x4){{top, side, top, side}};
                return true;
            }
        }
        struct layout_unit right, bottom, left;
        if (!resolve_edge_px(signed_, r, &right, error) || !resolve_edge_px(signed_, b, &bottom, error)
            || !resolve_edge_px(signed_, l, &left, error))
            return false;
        *out = (struct layout_unit_x4){{top, right, bottom, left}};
        return true;
    }
    return resolve_edges_slow(signed_, values, basis, calc, out, error);
}

// resolve.rs:798-809
static bool resolve_edges_slow(bool signed_, const struct length_value_x4 *values,
                               struct layout_unit_option basis, const struct calc_table *calc,
                               struct layout_unit_x4 *out, enum unit_diagnostic *error) {
    struct layout_unit_x4 resolved;
    for (size_t i = 0; i < 4; i++) {
        if (!resolve_edge(signed_, values->at[i], basis, calc, &resolved.at[i], error))
            return false;
    }
    *out = resolved;
    return true;
}

// resolve.rs:812-814
bool resolve_all_zero_edges(const struct length_value_x4 *edges) {
    return length_value_is_zero_px(edges->at[0]) && length_value_is_zero_px(edges->at[1])
           && length_value_is_zero_px(edges->at[2]) && length_value_is_zero_px(edges->at[3]);
}

// resolve.rs:818-827
bool resolve_nonneg_edges(const struct length_value_x4 *values, struct layout_unit_option basis,
                          const struct calc_table *calc, struct layout_unit_x4 *out,
                          enum unit_diagnostic *error) {
    if (resolve_all_zero_edges(values)) {
        *out =
            (struct layout_unit_x4){{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
        return true;
    }
    return resolve_nonneg_edges_slow(values, basis, calc, out, error);
}

// resolve.rs:830-836
static bool resolve_nonneg_edges_slow(const struct length_value_x4 *values, struct layout_unit_option basis,
                                      const struct calc_table *calc, struct layout_unit_x4 *out,
                                      enum unit_diagnostic *error) {
    return resolve_edges(false, values, basis, calc, out, error);
}

// resolve.rs:840-860
bool resolve_pad_and_edges(const struct length_value_x4 *padding, struct layout_sides b,
                           struct layout_unit_option basis, const struct calc_table *calc,
                           struct layout_unit_x4_layout_unit_x2_pair *out, enum unit_diagnostic *error) {
    if (resolve_all_zero_edges(padding)) {
        struct layout_unit_x2 edges = {{LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
        if (!layout_sides_equal(b, (struct layout_sides){}))
            edges = (struct layout_unit_x2){
                {layout_unit_add_add(b.left, b.right), layout_unit_add_add(b.top, b.bottom)}};
        struct layout_unit_x4 zero = {
            {LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO, LAYOUT_UNIT_ZERO}};
        *out = (struct layout_unit_x4_layout_unit_x2_pair){zero, edges};
        return true;
    }
    struct layout_unit_x4 pad;
    if (!resolve_nonneg_edges(padding, basis, calc, &pad, error))
        return false;
    struct layout_unit_x2 edges = {{
        layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(pad.at[3], pad.at[1]), b.left), b.right),
        layout_unit_add_add(layout_unit_add_add(layout_unit_add_add(pad.at[0], pad.at[2]), b.top), b.bottom),
    }};
    *out = (struct layout_unit_x4_layout_unit_x2_pair){pad, edges};
    return true;
}

// resolve.rs:864-870
bool resolve_signed_edges(const struct length_value_x4 *values, struct layout_unit_option basis,
                          const struct calc_table *calc, struct layout_unit_x4 *out,
                          enum unit_diagnostic *error) {
    return resolve_edges(true, values, basis, calc, out, error);
}

// resolve.rs:875-889
bool resolve_margins(const struct style_box_style *style, struct layout_unit_option basis,
                     const struct calc_table *calc, struct layout_unit_x4 *out, enum unit_diagnostic *error) {
    struct layout_unit_x4 margins;
    if (!resolve_signed_edges(&style->margin, basis, calc, &margins, error))
        return false;
    for (size_t i = 0; i < 4; i++) {
        if (style->trimmed_margins.at[i])
            margins.at[i] = LAYOUT_UNIT_ZERO;
    }
    *out = margins;
    return true;
}
