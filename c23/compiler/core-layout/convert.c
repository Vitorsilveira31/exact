// engine/core-layout/src/convert.rs
#include "core-layout.h"
#include <stdckdint.h>

static const enum overflow CONVERT_OVERFLOW_1[] = {OVERFLOW_VISIBLE, OVERFLOW_HIDDEN, OVERFLOW_SCROLL,
                                                   OVERFLOW_AUTO, OVERFLOW_CLIP};
const struct overflow_list CONVERT_OVERFLOW = {(void *)CONVERT_OVERFLOW_1, 5, 0};
static const enum style_position CONVERT_POSITION_1[] = {
    STYLE_POSITION_STATIC, STYLE_POSITION_RELATIVE, STYLE_POSITION_ABSOLUTE,
    STYLE_POSITION_STICKY, STYLE_POSITION_FIXED,
};
const struct style_position_list CONVERT_POSITION = {(void *)CONVERT_POSITION_1, 5, 0};
static const struct size_keyword_intrinsic_size_keyword_pair INTRINSIC_1[] = {
    {SIZE_KEYWORD_MIN_CONTENT, INTRINSIC_SIZE_KEYWORD_MIN_CONTENT},
    {SIZE_KEYWORD_MAX_CONTENT, INTRINSIC_SIZE_KEYWORD_MAX_CONTENT},
    {SIZE_KEYWORD_FIT_CONTENT, INTRINSIC_SIZE_KEYWORD_FIT_CONTENT},
};
static const struct size_keyword_intrinsic_size_keyword_pair_list INTRINSIC = {(void *)INTRINSIC_1, 3, 0};

// `self.nodes.find(&slot_key(slot))`
static struct node_meta *convert_find_node(struct core_layout_driver *self, struct slot_id slot) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
}

// `self.job.tree()`, reached through the driver's session.
static struct simple_tree *convert_tree(struct core_layout_driver *self) {
    return layout_job_tree(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)));
}

// `self.job.intern_calc(expr)`
static struct calc_id convert_intern_calc(struct core_layout_driver *self, struct calc_expression expr) {
    return layout_job_intern_calc(live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job)),
                                  expr);
}

// `self.math_slot.ok_or(CoreFault::MalformedStyle)?`
static bool convert_math_slot(struct core_layout_driver *self, struct slot_id *slot,
                              struct core_fault *error) {
    if (!self->math_slot.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    *slot = self->math_slot.value.first;
    return true;
}

// `self.observations.as_ref().unwrap().queries[&slot]`, for a slot that `observe_query` has just recorded.
static const struct pane_query *convert_math_query(struct core_layout_driver *self, struct slot_id slot) {
    if (!self->observations)
        UNREACHABLE("observations are not open");
    const struct pane_query *query = slot_id_pane_query_map_get(self->observations->queries, slot);
    if (!query)
        UNREACHABLE("no query for the math slot");
    return query;
}

// `auto_lengths::<N>`: `out` starts all `Auto`, and a keyword maps through `INTRINSIC` unless signed.
static bool convert_auto_lengths(struct core_layout_driver *self, const struct value_style_value *values,
                                 uint32_t count, bool signed_, struct length_value *out,
                                 struct core_fault *error) {
    for (uint32_t i = 0; i < count; i++)
        out[i] = (struct length_value){.kind = LENGTH_VALUE_AUTO};
    bool all_auto = true;
    for (uint32_t i = 0; i < count; i++)
        all_auto &= values[i].kind == VALUE_STYLE_VALUE_AUTO;
    if (all_auto)
        return true;
    for (uint32_t i = 0; i < count; i++) {
        const struct value_style_value *value = &values[i];
        if (value->kind == VALUE_STYLE_VALUE_KEYWORD && !signed_) {
            struct size_keyword_intrinsic_size_keyword_pair pair;
            TRY(convert_pick_size_keyword_intrinsic_size_keyword_pair(INTRINSIC, value->keyword, &pair,
                                                                      error));
            out[i] = (struct length_value){.kind = LENGTH_VALUE_KEYWORD, .keyword = pair.first};
        } else {
            struct length_value length;
            TRY(core_layout_driver_box_length(
                self, *value, signed_, (struct length_value){.kind = LENGTH_VALUE_AUTO}, &length, error));
            out[i] = length;
        }
    }
    return true;
}

// convert.rs:15-32
bool core_layout_driver_auto_lengths_2(struct core_layout_driver *self, struct value_style_value_x2 values,
                                       bool signed_, struct length_value_x2 *out, struct core_fault *error) {
    return convert_auto_lengths(self, values.at, 2, signed_, out->at, error);
}

// convert.rs:15-32
bool core_layout_driver_auto_lengths_4(struct core_layout_driver *self, struct value_style_value_x4 values,
                                       bool signed_, struct length_value_x4 *out, struct core_fault *error) {
    return convert_auto_lengths(self, values.at, 4, signed_, out->at, error);
}

// convert.rs:35-59
bool core_layout_driver_box_length(struct core_layout_driver *self, struct value_style_value value,
                                   bool signed_, struct length_value initial, struct length_value *out,
                                   struct core_fault *error) {
    switch (value.kind) {
    case VALUE_STYLE_VALUE_AUTO:
        *out = (struct length_value){.kind = LENGTH_VALUE_AUTO};
        return true;
    case VALUE_STYLE_VALUE_LENGTH:
        *out = (struct length_value){.kind = LENGTH_VALUE_PX, .px = (float)value.length / 64.0f};
        return true;
    case VALUE_STYLE_VALUE_POINTS:
        *out = (struct length_value){.kind = LENGTH_VALUE_PX, .px = bits_float(value.points)};
        return true;
    case VALUE_STYLE_VALUE_PERCENT:
        *out =
            (struct length_value){.kind = LENGTH_VALUE_AUTHORED_PERCENT,
                                  .authored_percent = authored_percentage_from_basis_points(value.percent)};
        return true;
    case VALUE_STYLE_VALUE_CALC: {
        struct calc_expression expr = {.px = (double)value.calc.length / 64.0,
                                       .fraction = 0.0,
                                       .percent =
                                           authored_percentage_from_basis_points(value.calc.basis_points)};
        *out = (struct length_value){.kind = LENGTH_VALUE_CALC, .calc = convert_intern_calc(self, expr)};
        return true;
    }
    default:
        break;
    }
    struct u32_f64_pair_option input = value_style_value_math_input(value);
    if (input.some) {
        struct length_value_i32_option_pair pair;
        TRY(core_layout_driver_resolve_before_extension(
            self, input.value, signed_, initial, (struct size_option){}, (struct i32_x4){}, &pair, error));
        *out = pair.first;
        return true;
    }
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
    return false;
}

// An absolute container can keep its own solver inputs instead of replacing a shared cache entry at each
// position. Tables and observations can adjust solver inputs after conversion.
// convert.rs:64-108
bool core_layout_driver_repositioned(struct core_layout_driver *self, struct slot_id id,
                                     const struct computed_style *style,
                                     struct computed_style_shared_style_box_style_shared_pair_option *out,
                                     struct core_fault *error) {
    *out = (struct computed_style_shared_style_box_style_shared_pair_option){};
    if ((self->tables && table_tables_affects(self->tables, id))
        || (self->observations && observations_affects(self->observations, id)))
        return true;
    struct node_meta *meta = convert_find_node(self, id);
    if (!meta || !meta->key.some)
        return true;
    struct node_key key = meta->key.value;
    if (meta->kind != LAYOUT_KIND_CONTAINER
        || value_style_value_x4_equal(&meta->style->insets, &style->insets)
        || !value_style_value_equal(meta->style->width, style->width)
        || !value_style_value_equal(meta->style->height, style->height)
        || meta->style->position != style->position || meta->style->display != style->display)
        return true;
    struct value_style_value_x4 old = meta->style->insets;
    for (uint32_t i = 0; i < 4; i++) {
        struct value_style_value from = old.at[i], to = style->insets.at[i];
        if (!value_style_value_equal(from, to)
            && !(value_style_value_is_pixels(from) && value_style_value_is_pixels(to)))
            return true;
    }
    struct computed_style next = computed_style_clone(meta->style);
    next.insets = style->insets;
    if (!computed_style_equal(&next, style))
        return true;
    struct style_box_style solved = style_box_style_clone(simple_tree_style(convert_tree(self), key));
    for (uint32_t i = 0; i < 4; i++) {
        struct value_style_value to = style->insets.at[i];
        if (!value_style_value_equal(old.at[i], to)) {
            struct length_value length;
            TRY(core_layout_driver_box_length(
                self, to, true, (struct length_value){.kind = LENGTH_VALUE_AUTO}, &length, error));
            solved.inset.at[i] = length;
        }
    }
    *out = (struct computed_style_shared_style_box_style_shared_pair_option){true, {BOX(next), BOX(solved)}};
    return true;
}

// `|m| m[usize::from(edge == 1)]` of `padding_lengths`; the context is the edge.
static int32_t convert_padding_mounted(void *context, struct i32_x3 m) {
    size_t edge = *(size_t *)context;
    return m.at[edge == 1];
}

// convert.rs:110-135
bool core_layout_driver_grouped_length(struct core_layout_driver *self, struct value_style_value value,
                                       int32_t (*mounted)(void *context, struct i32_x3), void *context,
                                       struct length_value *out, struct core_fault *error) {
    int32_t fallback, inset;
    switch (value.kind) {
    case VALUE_STYLE_VALUE_CONTROLLER_MARGIN:
        fallback = value.controller_margin;
        inset = 0;
        break;
    case VALUE_STYLE_VALUE_CONTROLLER_PADDING:
        fallback = value.controller_padding.first;
        inset = value.controller_padding.second;
        break;
    case VALUE_STYLE_VALUE_READABLE_INSET: {
        struct slot_id slot;
        TRY(convert_math_slot(self, &slot, error));
        core_layout_driver_observe_query(self, slot);
        const struct pane_query *query = convert_math_query(self, slot);
        int32_t left = query->readable.at[0], right = query->readable.at[1];
        int32_t least = value.readable_inset;
        int32_t wanted = mounted(context, (struct i32_x3){.at = {left, right, 0}});
        int32_t units = least > wanted ? least : wanted;
        *out = (struct length_value){.kind = LENGTH_VALUE_PX, .px = (float)units / 64.0f};
        return true;
    }
    default:
        return core_layout_driver_box_length(
            self, value, true, (struct length_value){.kind = LENGTH_VALUE_PX, .px = 0.0f}, out, error);
    }
    struct slot_id slot;
    TRY(convert_math_slot(self, &slot, error));
    core_layout_driver_observe_query(self, slot);
    struct i32_x3_option minimum = convert_math_query(self, slot)->minimum_margins;
    int32_t units = minimum.some ? mounted(context, minimum.value) : fallback;
    int32_t sum;
    if (ckd_add(&sum, units, inset)) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = (struct length_value){.kind = LENGTH_VALUE_PX, .px = (float)sum / 64.0f};
    return true;
}

// convert.rs:137-161
bool core_layout_driver_padding_lengths(struct core_layout_driver *self, struct value_style_value_x4 values,
                                        struct i32_option_x4 *limits, struct length_value_x4 *out,
                                        struct core_fault *error) {
    struct length_value initial = {.kind = LENGTH_VALUE_PX, .px = 0.0f};
    bool all_zero = true;
    for (uint32_t i = 0; i < 4; i++)
        all_zero &= values.at[i].kind == VALUE_STYLE_VALUE_LENGTH && values.at[i].length == 0;
    for (uint32_t i = 0; i < 4; i++)
        out->at[i] = initial;
    if (all_zero)
        return true;
    for (size_t edge = 0; edge < 4; edge++) {
        struct value_style_value value = values.at[edge];
        struct u32_f64_pair_option input = value_style_value_math_input(value);
        if (input.some) {
            struct length_value_i32_option_pair pair;
            TRY(core_layout_driver_resolve_before_extension(self, input.value, false, initial,
                                                            (struct size_option){true, edge},
                                                            (struct i32_x4){}, &pair, error));
            out->at[edge] = pair.first;
            limits->at[edge] = pair.second;
        } else if (value.kind == VALUE_STYLE_VALUE_CONTROLLER_PADDING
                   || value.kind == VALUE_STYLE_VALUE_READABLE_INSET) {
            TRY(core_layout_driver_grouped_length(self, value, convert_padding_mounted, &edge, &out->at[edge],
                                                  error));
        } else {
            TRY(core_layout_driver_box_length(self, value, false, initial, &out->at[edge], error));
        }
    }
    return true;
}
