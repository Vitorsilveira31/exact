// layout/flex/src/simple_inline/support.rs
#include "../layout-flex.h"

const struct opt_u OPT_U_NONE = {.value = INT32_MIN};

// `unwrap_or` of a layout unit option.
static struct layout_unit unit_or(struct layout_unit_option x, struct layout_unit fallback) {
    return x.some ? x.value : fallback;
}

static bool unit_gt(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) > 0;
}

static bool unit_lt(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) < 0;
}

static bool unit_le(struct layout_unit a, struct layout_unit b) {
    return layout_unit_compare(a, b) <= 0;
}

static int64_t min_i64(int64_t a, int64_t b) {
    return a < b ? a : b;
}

static int64_t max_i64(int64_t a, int64_t b) {
    return a > b ? a : b;
}

static int64_t sign_i64(int64_t v) {
    return (v > 0) - (v < 0);
}

// `abs` of an i64 wraps at the minimum, as Rust's `abs` does in a release build; negating in
// unsigned arithmetic keeps that without undefined behaviour.
static int64_t abs_i64(int64_t v) {
    return v < 0 ? (int64_t)(0u - (uint64_t)v) : v;
}

// `as i64` of a float: truncates toward zero, saturates, and NaN is zero.
static int64_t trunc_i64(double v) {
    if (isnan(v))
        return 0;
    if (v >= 9223372036854775808.0)
        return INT64_MAX;
    if (v <= -9223372036854775808.0)
        return INT64_MIN;
    return (int64_t)v;
}

// One bit of a flags byte, read and written as the item_flag! macro does.
static bool item_flag_get(uint8_t field, unsigned bit) {
    return (field & (1u << bit)) != 0;
}

static uint8_t item_flag_put(uint8_t field, unsigned bit, bool on) {
    uint8_t mask = (uint8_t)(1u << bit);
    return on ? (uint8_t)(field | mask) : (uint8_t)(field & ~mask);
}

// The weight of an item in a share: its factor, times its base size when shrinking.
static double resolve_weight(double f, struct layout_unit base, bool growing) {
    int32_t raw = layout_unit_raw(base);
    return growing ? f : f * (double)(raw > 0 ? raw : 0);
}

// `held` of support_reveal_held_bases: a shrinking item whose base size is held at its minimum.
static bool held_at_minimum(const struct simple_item *it, const struct container_metrics *m) {
    return it->shrink > 0.0f && simple_item_base_held_at_minimum(it, m->a);
}

// support.rs:35-43
struct opt_u opt_u_from_opt(struct layout_unit_option v) {
    if (!v.some)
        return OPT_U_NONE;
    return (struct opt_u){layout_unit_raw(v.value)};
}

// support.rs:46-49
struct opt_u opt_u_some(struct layout_unit u) {
    return (struct opt_u){layout_unit_raw(u)};
}

// support.rs:52-54
struct layout_unit_option opt_u_get(struct opt_u self) {
    if (self.value == INT32_MIN)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_from_raw(self.value)};
}

// support.rs:57-59
bool opt_u_is_some(struct opt_u self) {
    return self.value != INT32_MIN;
}

// support.rs:62-68
struct layout_unit opt_u_unwrap_or(struct opt_u self, struct layout_unit default_) {
    if (self.value == INT32_MIN)
        return default_;
    return layout_unit_from_raw(self.value);
}

// support.rs:142-188
const struct simple_item SIMPLE_ITEM_EMPTY = {
    .obs_serial = 0,
    .through = 0.0,
    .node = {},
    .padding = {},
    .border = {},
    .edges = {},
    .margin = {},
    .min = {},
    .max = {.at = {{.value = INT32_MIN}, {.value = INT32_MIN}}},
    .size = {.at = {{.value = INT32_MIN}, {.value = INT32_MIN}}},
    .grow = 0.0f,
    .shrink = 1.0f,
    .base = {},
    .min_content_main = {},
    .tried = {.value = INT32_MIN},
    .hypothetical = {},
    .target = {},
    .cross_known = {.value = INT32_MIN},
    .cross_used = {},
    .prebuilt_size = {},
    .prebuilt_overflow = {},
    .baselines = {},
    .nat_min_w = {},
    .nat_w = {},
    .nat_h = {},
    .nat_block_cap = {.value = INT32_MIN},
    .align = STYLE_ALIGN_ITEMS_STRETCH,
    .child_display = STYLE_DISPLAY_FLEX,
    .prebuilt_proof = HEIGHT_PROOF_MEASURED,
    .flags = 0,
    .sides = 0,
    .viol_sign = 0,
    .frozen = false,
    .obs_flags = 0,
};

// support.rs:190-190
void simple_item_set_stretch(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 0, on);
}

// support.rs:190-190
bool simple_item_stretch(const struct simple_item *self) {
    return item_flag_get(self->flags, 0);
}

// support.rs:191-191
bool simple_item_basis_definite(const struct simple_item *self) {
    return item_flag_get(self->flags, 1);
}

// support.rs:191-191
void simple_item_set_basis_definite(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 1, on);
}

// support.rs:192-192
bool simple_item_is_leaf(const struct simple_item *self) {
    return item_flag_get(self->flags, 2);
}

// support.rs:192-192
void simple_item_set_is_leaf(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 2, on);
}

// support.rs:193-193
bool simple_item_is_container(const struct simple_item *self) {
    return item_flag_get(self->flags, 3);
}

// support.rs:193-193
void simple_item_set_is_container(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 3, on);
}

// support.rs:194-194
bool simple_item_measured_unconstrained(const struct simple_item *self) {
    return item_flag_get(self->flags, 4);
}

// support.rs:194-194
void simple_item_set_measured_unconstrained(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 4, on);
}

// support.rs:195-195
bool simple_item_measured_constrained(const struct simple_item *self) {
    return item_flag_get(self->flags, 5);
}

// support.rs:195-195
void simple_item_set_measured_constrained(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 5, on);
}

// support.rs:196-196
bool simple_item_has_ratio(const struct simple_item *self) {
    return item_flag_get(self->flags, 6);
}

// support.rs:196-196
void simple_item_set_has_ratio(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 6, on);
}

// support.rs:197-197
bool simple_item_needs_auto_min(const struct simple_item *self) {
    return item_flag_get(self->flags, 7);
}

// support.rs:197-197
void simple_item_set_needs_auto_min(struct simple_item *self, bool on) {
    self->flags = item_flag_put(self->flags, 7, on);
}

// support.rs:198-198
bool simple_item_obs_content_main(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 0);
}

// support.rs:198-198
void simple_item_set_obs_content_main(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 0, on);
}

// support.rs:199-199
bool simple_item_obs_reused_prev(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 1);
}

// support.rs:199-199
void simple_item_set_obs_reused_prev(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 1, on);
}

// support.rs:200-200
bool simple_item_has_rel_inset(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 2);
}

// support.rs:200-200
void simple_item_set_has_rel_inset(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 2, on);
}

// support.rs:203-203
bool simple_item_min_deferred(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 3);
}

// support.rs:203-203
void simple_item_set_min_deferred(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 3, on);
}

// support.rs:206-206
bool simple_item_base_clamped(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 4);
}

// support.rs:206-206
void simple_item_set_base_clamped(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 4, on);
}

// support.rs:209-209
bool simple_item_reads_definite_main(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 5);
}

// support.rs:209-209
void simple_item_set_reads_definite_main(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 5, on);
}

// support.rs:211-211
bool simple_item_holds_taken_answer(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 6);
}

// support.rs:211-211
void simple_item_set_holds_taken_answer(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 6, on);
}

// support.rs:213-213
void simple_item_set_shrinks(struct simple_item *self, bool on) {
    self->obs_flags = item_flag_put(self->obs_flags, 7, on);
}

// support.rs:213-213
bool simple_item_shrinks(const struct simple_item *self) {
    return item_flag_get(self->obs_flags, 7);
}

// support.rs:215-215
void simple_item_set_takes_widest(struct simple_item *self, bool on) {
    self->sides = item_flag_put(self->sides, 6, on);
}

// support.rs:215-215
bool simple_item_takes_widest(const struct simple_item *self) {
    return item_flag_get(self->sides, 6);
}

// support.rs:217-217
void simple_item_set_takes_offer(struct simple_item *self, bool on) {
    self->sides = item_flag_put(self->sides, 7, on);
}

// support.rs:217-217
bool simple_item_takes_offer(const struct simple_item *self) {
    return item_flag_get(self->sides, 7);
}

// support.rs:220-224
struct layout_unit simple_item_reads_widest(struct simple_item *self, struct layout_unit width) {
    simple_item_set_takes_widest(self, true);
    self->nat_w = layout_unit_sub_sub(width, self->edges.at[0]);
    return width;
}

// support.rs:227-231
struct layout_unit simple_item_clamp(const struct simple_item *self, size_t axis, struct layout_unit border) {
    return MAX_OF(layout_unit_compare,
                  MIN_OF(layout_unit_compare, border, opt_u_unwrap_or(self->max.at[axis], LAYOUT_UNIT_MAX)),
                  self->min.at[axis]);
}

// support.rs:234-237
struct layout_unit simple_item_content_minimum(const struct simple_item *self, size_t axis,
                                               struct layout_unit border) {
    return support_content_minimum(border, opt_u_get(self->size.at[axis]), opt_u_get(self->max.at[axis]),
                                   self->edges.at[axis]);
}

// support.rs:242-244
bool simple_item_minimum_within(const struct simple_item *self, size_t axis,
                                bool (*fits)(void *context, struct layout_unit), void *context) {
    struct layout_unit_option size = opt_u_get(self->size.at[axis]);
    if (size.some && fits(context, size.value))
        return true;
    struct layout_unit_option max = opt_u_get(self->max.at[axis]);
    return max.some && fits(context, max.value);
}

// support.rs:249-254
bool simple_item_base_held_at_minimum(const struct simple_item *self, size_t a) {
    return simple_item_is_container(self) && !simple_item_basis_definite(self)
           && unit_gt(self->min.at[a], self->edges.at[a])
           && unit_le(layout_unit_add_add(self->base, self->edges.at[a]), self->min.at[a]);
}

// support.rs:257-263
int64_t simple_item_margin_sum(const struct simple_item *self, size_t axis) {
    if (axis == 0)
        return (int64_t)layout_unit_raw(self->margin.at[3]) + layout_unit_raw(self->margin.at[1]);
    return (int64_t)layout_unit_raw(self->margin.at[0]) + layout_unit_raw(self->margin.at[2]);
}

// support.rs:266-269
void simple_item_set_given(struct simple_item *self, const struct constraint_space *space) {
    uint8_t width = space->fixed.at[0].some;
    uint8_t height = space->fixed.at[1].some;
    self->sides = (uint8_t)((self->sides & ~(3 << 4)) | (width << 4) | (height << 5));
}

// support.rs:272-274
bool simple_item_given(const struct simple_item *self, size_t axis) {
    return (self->sides & (16 << axis)) != 0;
}

// support.rs:277-279
bool simple_item_auto_side(const struct simple_item *self, size_t side) {
    return (self->sides & (1 << side)) != 0;
}

// support.rs:307-326
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option support_leaf_widths(
    struct simple_item *it, struct layout_tree *tree, struct measure_leaf *src, struct env_revision env,
    struct layout_unit_option known_b, bool defer, struct layout_pages_pages_leaf_memo *memos) {
    if (defer && !known_b.some && src->natural_block_is_final(src->self)) {
        // An invalid reply declines to the general path, which refuses it.
        struct layout_unit_option_layout_unit_layout_unit_layout_unit_option_tuple_option natural;
        enum leaf_failure error;
        if (!leaf_measure_leaf_natural(tree, it->node, src, env, memos, &natural, &error))
            return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
        if (natural.some) {
            simple_item_set_min_deferred(it, !natural.value.first.some);
            return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){
                true,
                {unit_or(natural.value.first, LAYOUT_UNIT_ZERO), natural.value.second, natural.value.third,
                 natural.value.fourth}};
        }
    }
    return support_measure_item_leaf(tree, it->node, src, env,
                                     (struct layout_unit_option_x2){.at = {{}, known_b}}, memos);
}

// support.rs:330-340
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option support_measure_item_leaf(
    struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env,
    struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *memos) {
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
        leaf_measure_leaf_cached(tree, node, src, env, known, memos);
    if (measured.some)
        return measured;
    return leaf_measure_open_image(tree->style(tree->self, node), src, known);
}

// support.rs:345-348
struct layout_unit support_content_minimum(struct layout_unit border, struct layout_unit_option size,
                                           struct layout_unit_option max, struct layout_unit edges) {
    border = MIN_OF(layout_unit_compare, border, unit_or(size, LAYOUT_UNIT_MAX));
    return MAX_OF(
        layout_unit_compare,
        layout_unit_sub_sub(MIN_OF(layout_unit_compare, border, unit_or(max, LAYOUT_UNIT_MAX)), edges),
        LAYOUT_UNIT_ZERO);
}

// support.rs:351-362
struct layout_unit_option support_fill_minimum(struct simple_item *it, struct layout_tree *tree,
                                               struct env_revision env,
                                               struct layout_pages_pages_leaf_memo *memos) {
    struct measure_leaf_mut_option src = tree->leaf_source(tree->self, it->node);
    if (!src.some || !src.value)
        return (struct layout_unit_option){};
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option measured =
        support_measure_item_leaf(tree, it->node, src.value, env, (struct layout_unit_option_x2){}, memos);
    if (!measured.some)
        return (struct layout_unit_option){};
    simple_item_set_min_deferred(it, false);
    it->nat_min_w = measured.value.first;
    return (struct layout_unit_option){true, measured.value.first};
}

// support.rs:366-379
bool support_fill_deferred_minimums(struct simple_item_list *line, struct layout_tree *tree,
                                    struct env_revision env, struct layout_pages_pages_leaf_memo *memos) {
    EACH (it, *line) {
        if (!simple_item_min_deferred(it))
            continue;
        struct layout_unit_option min_w = support_fill_minimum(it, tree, env, memos);
        if (!min_w.some)
            return false;
        if (style_box_style_automatic_content_minimum(tree->style(tree->self, it->node), 0))
            it->min_content_main =
                simple_item_content_minimum(it, 0, layout_unit_add_add(min_w.value, it->edges.at[0]));
    }
    return true;
}

// support.rs:387-421
bool support_reveal_held_bases(struct simple_item_list *line, const struct container_metrics *m,
                               struct env_revision env, const struct step_context *ctx,
                               struct cold_context *cold, struct job_budget *budget) {
    bool minimums = false;
    EACH (it, *line) {
        if (0.0f < it->shrink && it->shrink < 1.0f && !held_at_minimum(it, m)) {
            minimums = true;
            break;
        }
    }
    EACH (it, *line) {
        bool over = it->shrink > 0.0f && simple_item_base_clamped(it);
        if (!over && !(minimums && held_at_minimum(it, m)))
            continue;
        struct node_info info = ctx->tree->node_info(ctx->tree->self, it->node);
        // The offer of the row limits the base size of a `fit-content` item too.
        if (m->a == 1 || (over && support_is_fit_content(info.style->size.at[0])))
            return false;
        struct intrinsic_input input = {
            .epoch = info.epoch,
            .env = env,
            .percent_basis = m->item_basis,
            .ignore_inline_bounds = true,
            .max_content_only = true,
        };
        struct step_context child = step_context_cold_child(ctx, it->node);
        struct min_max_sizes_option sizes =
            cold_context_try_widths(cold, info.style->display, input, LAYOUT_UNIT_MAX, &child, 0, budget);
        if (!sizes.some)
            return false;
        it->base = MAX_OF(layout_unit_compare, layout_unit_sub_sub(sizes.value.max_content, it->edges.at[0]),
                          LAYOUT_UNIT_ZERO);
        simple_item_set_base_clamped(it, false);
    }
    return true;
}

// support.rs:425-524
bool support_resolve_line_flex(struct simple_item_list *line, int64_t capacity, bool growing, size_t a) {
    if (!growing) {
        EACH (it, *line)
            if (simple_item_needs_auto_min(it) && distribution_factor(it->shrink) > 0.0)
                return false;
    }
    int64_t initial = capacity;
    EACH (it, *line) {
        double f = distribution_factor(growing ? it->grow : it->shrink);
        bool frozen = f == 0.0
                      || (growing ? unit_gt(it->base, it->hypothetical) || simple_item_base_clamped(it)
                                  : unit_lt(it->base, it->hypothetical));
        it->frozen = frozen;
        it->target = frozen ? it->hypothetical : it->base;
        // One frozen here is at its maximum, which its minimum is not over.
        if (opt_u_is_some(it->tried))
            it->tried = opt_u_some(LAYOUT_UNIT_MAX);
        initial -= layout_unit_raw(it->target);
    }
    for (;;) {
        int64_t free_space = capacity;
        double factors = 0.0;
        double weights = 0.0;
        size_t active = 0;
        EACH (it, *line) {
            if (it->frozen) {
                free_space -= layout_unit_raw(it->target);
            } else {
                free_space -= layout_unit_raw(it->base);
                active++;
                double f = distribution_factor(growing ? it->grow : it->shrink);
                factors += f;
                weights += resolve_weight(f, it->base, growing);
                it->through = weights;
            }
        }
        if (active == 0)
            return true;
        if (factors < 1.0) {
            int64_t part = trunc_i64((double)initial * factors);
            if (abs_i64(part) < abs_i64(free_space))
                free_space = part;
        }
        struct phase_shares shares = phase_shares_new(free_space);
        int64_t violations = 0;
        EACH_BACK (it, *line) {
            if (it->frozen)
                continue;
            double f = distribution_factor(growing ? it->grow : it->shrink);
            double w = resolve_weight(f, it->base, growing);
            int64_t raw = layout_unit_raw(it->base) + phase_shares_next(&shares, w, it->through);
            int64_t max_c = layout_unit_raw(
                layout_unit_sub_sub(opt_u_unwrap_or(it->max.at[a], LAYOUT_UNIT_MAX), it->edges.at[a]));
            int64_t min_c = layout_unit_raw(it->min_content_main);
            int64_t clamped = max_i64(max_i64(min_i64(raw, max_c), min_c), 0);
            it->target = layout_unit_from_raw((int32_t)clamped);
            struct layout_unit_option tried = opt_u_get(it->tried);
            if (tried.some)
                it->tried = opt_u_some(MIN_OF(layout_unit_compare, tried.value, it->target));
            int64_t viol = clamped - raw;
            it->viol_sign = (int8_t)sign_i64(viol);
            violations += viol;
        }
        if (violations == 0) {
            // A share that rounds to nothing leaves an item at the minimum that stands for its
            // base size, whose weight then moved the rounding of the others.
            if (growing)
                return true;
            EACH (it, *line)
                if (!it->frozen && simple_item_base_held_at_minimum(it, a))
                    return false;
            return true;
        }
        int8_t target_sign = (int8_t)sign_i64(violations);
        EACH (it, *line)
            if (!it->frozen && it->viol_sign == target_sign)
                it->frozen = true;
    }
}

// support.rs:527-539
struct layout_unit support_ratio_transfer(struct ratio_aspect_ratio r, const struct style_box_style *cs,
                                          struct layout_unit_x2 edges, size_t to, struct layout_unit from) {
    struct layout_unit_x2 re = {};
    if (style_box_style_ratio_box_sizing(cs) == STYLE_BOX_SIZING_CONTENT_BOX)
        re = edges;
    return layout_unit_add_add(
        ratio_aspect_ratio_transfer(r, layout_unit_sub_sub(from, re.at[1 - to]), to == 0), re.at[to]);
}

// support.rs:545-567
struct layout_unit support_ratio_minimum(struct ratio_aspect_ratio r, const struct style_box_style *cs,
                                         struct layout_unit_x2 edges, size_t a,
                                         struct layout_unit_option cross_known, struct layout_unit min_cross,
                                         struct layout_unit_option_x2 max, struct layout_unit_option size) {
    struct layout_unit least =
        MAX_OF(layout_unit_compare, edges.at[a], support_ratio_transfer(r, cs, edges, a, min_cross));
    struct layout_unit_option max_cross = max.at[1 - a];
    if (max_cross.some && (a != 0 || !cross_known.some)) {
        struct layout_unit capped = MAX_OF(layout_unit_compare, max_cross.value, min_cross);
        least = MIN_OF(layout_unit_compare, least, support_ratio_transfer(r, cs, edges, a, capped));
    }
    if (cross_known.some)
        least =
            MAX_OF(layout_unit_compare, least, support_ratio_transfer(r, cs, edges, a, cross_known.value));
    least = MIN_OF(layout_unit_compare, least, unit_or(size, LAYOUT_UNIT_MAX));
    least = MIN_OF(layout_unit_compare, least, unit_or(max.at[a], LAYOUT_UNIT_MAX));
    return MAX_OF(layout_unit_compare, layout_unit_sub_sub(least, edges.at[a]), LAYOUT_UNIT_ZERO);
}
