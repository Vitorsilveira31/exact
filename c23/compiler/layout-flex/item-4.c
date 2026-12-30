// layout/flex/src/item.rs
#include "layout-flex.h"

enum : uint8_t { WIDTH_DESCENDANTS = 2 };

static struct layout_unit_option item_item_transferred_cross(const struct item_item *self,
                                                             const struct style_box_style *s,
                                                             const struct container *c,
                                                             struct layout_unit main);
static bool item_item_transfers_flexed_height(const struct item_item *self,
                                              const struct style_box_style *style);
static bool item_reusable_leaf(struct layout_tree *tree, struct node_key node,
                               const struct style_box_style *s);
static bool item_compute_natural_width_item(struct layout_tree *tree, const struct fragment_arena *arena,
                                            struct u64_option gen, struct node_key node,
                                            const struct style_box_style *s);
static bool item_natural_width_flex(struct layout_tree *tree, const struct fragment_arena *arena,
                                    struct u64_option gen, struct node_key node,
                                    const struct style_box_style *s, uint8_t depth, uint16_t *budget);

// The `unit(i64::from(main.raw()) - margin_sum)` room of a column item.
static struct layout_unit item_room(const struct item_item *self, const struct container *c,
                                    struct layout_unit main) {
    return geometry_unit((int64_t)layout_unit_raw(main) - item_item_margin_sum(self, c, c->main));
}

// `unwrap_or(ZERO)` of an optional length.
static struct layout_unit item_or_zero(struct layout_unit_option value) {
    return value.some ? value.value : LAYOUT_UNIT_ZERO;
}

// The `limit` closure of the row branch: a stretch bound takes the room, otherwise the resolved bound.
static struct layout_unit item_limit(const struct item_item *self, const struct container *c,
                                     struct layout_unit main, struct length_value v,
                                     struct layout_unit resolved) {
    if (length_value_is_stretch(v))
        return MAX_OF(layout_unit_compare, item_room(self, c, main), self->metrics.edges.at[1]);
    return resolved;
}

// item.rs:1008-1085
// The distributed height can supply a column item's automatic or intrinsic width. A stretch cap
// leaves room for the margins.
static struct layout_unit_option item_item_transferred_cross(const struct item_item *self,
                                                             const struct style_box_style *s,
                                                             const struct container *c,
                                                             struct layout_unit main) {
    const struct box_metrics *m = &self->metrics;
    if (c->main == 1) {
        struct layout_unit_option width = m->size.at[0], height = m->size.at[1];
        bool intrinsic_width = flex_item_keywords_preferred(self->keywords, 0).some;
        if (self->axis != 1 || width.some || (intrinsic_width && height.some)
            || leaf_sizing_is_replaced(s->leaf_sizing))
            return (struct layout_unit_option){};
        bool auto_height = !height.some && !self->unresolved_height;
        bool stretch_max = length_value_is_stretch(s->max_size.at[1]);
        bool intrinsic_min = length_value_is_intrinsic_keyword(s->min_size.at[1]);
        bool fit_height =
            self->unresolved_height && !item_item_transfers_inline_minimum(self, s) && !self->stretch;
        struct layout_unit inline_size;
        if (intrinsic_width || fit_height) {
            struct layout_unit_option size = box_metrics_ratio(m, s, 0, main);
            if (!size.some)
                return (struct layout_unit_option){};
            inline_size =
                item_item_uses_inline_content_minimum(self, s)
                    ? MAX_OF(layout_unit_compare, size.value, item_or_zero(self->cross_size_suggestion))
                    : size.value;
        } else if (auto_height && intrinsic_min && !stretch_max && m->max.at[1].some) {
            struct layout_unit_option size = box_metrics_ratio(m, s, 0, box_metrics_clamp(m, 1, main));
            if (!size.some)
                return (struct layout_unit_option){};
            inline_size = size.value;
        } else if (!length_value_is_intrinsic_keyword(s->max_size.at[0])) {
            return (struct layout_unit_option){};
        } else if (!self->stretch && stretch_max) {
            struct layout_unit min;
            if (intrinsic_min) {
                if (!self->minimum.some)
                    return (struct layout_unit_option){};
                min = layout_unit_add_add(self->minimum.value, m->edges.at[1]);
            } else {
                min = m->min.at[1];
            }
            struct layout_unit_option size =
                box_metrics_ratio(m, s, 0,
                                  MIN_OF(layout_unit_compare, main,
                                         MAX_OF(layout_unit_compare, item_room(self, c, main), min)));
            if (!size.some)
                return (struct layout_unit_option){};
            if (height.some) {
                // Keep the measured floor within the full transfer.
                struct layout_unit_option full = box_metrics_ratio(m, s, 0, main);
                if (!full.some)
                    return (struct layout_unit_option){};
                inline_size =
                    MIN_OF(layout_unit_compare,
                           MAX_OF(layout_unit_compare, size.value, item_or_zero(self->cross_size_suggestion)),
                           full.value);
            } else {
                inline_size = size.value;
            }
        } else if ((self->stretch && height.some && style_box_style_has_intrinsic_bounds(s, 1))
                   || (!self->stretch && length_value_is_intrinsic_keyword(s->max_size.at[1]))) {
            struct layout_unit_option size = box_metrics_ratio(m, s, 0, main);
            if (!size.some)
                return (struct layout_unit_option){};
            inline_size = size.value;
        } else {
            return (struct layout_unit_option){};
        }
        return (struct layout_unit_option){true, box_metrics_clamp(m, 0, inline_size)};
    }
    if (!item_item_orthogonal_main_keyword(self, s, c))
        return (struct layout_unit_option){};
    struct layout_unit preferred = main;
    if (!flex_item_keywords_preferred(self->keywords, 0).some) {
        struct layout_unit min = item_limit(self, c, main, s->min_size.at[1], self->metrics.min.at[1]);
        struct layout_unit max =
            item_limit(self, c, main, s->max_size.at[1],
                       self->metrics.max.at[1].some ? self->metrics.max.at[1].value : LAYOUT_UNIT_MAX);
        preferred = MIN_OF(layout_unit_compare, main, MAX_OF(layout_unit_compare, max, min));
    }
    struct layout_unit_option ratio = box_metrics_ratio(m, s, 0, preferred);
    if (!ratio.some)
        return (struct layout_unit_option){};
    struct layout_unit inline_size = ratio.value;
    if (style_box_style_automatic_content_minimum(s, 0))
        inline_size = MAX_OF(layout_unit_compare, inline_size, item_or_zero(self->cross_size_suggestion));
    if (length_value_is_intrinsic_keyword(s->max_size.at[0])) {
        struct layout_unit_option full = box_metrics_ratio(m, s, 0, main);
        if (!full.some)
            return (struct layout_unit_option){};
        inline_size = MIN_OF(layout_unit_compare, inline_size, full.value);
    }
    return (struct layout_unit_option){true, box_metrics_clamp(m, 0, inline_size)};
}

// item.rs:1088-1179
struct job_question item_item_layout_question(const struct item_item *self, const struct style_box_style *s,
                                              const struct container *c, struct env_revision env,
                                              struct layout_unit main,
                                              struct layout_unit_bool_pair_option stretch, bool measure,
                                              bool ratio_content_floor) {
    struct constraint_space space = item_item_base_space(self, s, c, env);
    size_t a = self->axis;
    size_t b = 1 - a;
    main = layout_unit_add_add(main, self->metrics.edges.at[a]);
    space.fixed.at[a] =
        (struct layout_unit_definite_pair_option){true, {main, {item_item_definite_main(self, c)}}};
    space.available.at[a] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = main};
    bool transferred_min = item_item_transfers_inline_minimum(self, s);
    // The parent has enforced the intrinsic bounds. A refit breaks
    // at the assigned height while child percentages stay indefinite.
    bool refit = item_item_fits_column_at_height(self);
    space.ignore_own_size.at[a] = refit;
    space.ignore_own_bounds.at[a] = style_box_style_has_intrinsic_bounds(s, a) || refit;
    if (a == 1 && c->main == 0 && style_box_style_has_content_block_limits(s)) {
        // Replay the original basis only when the intrinsic limit
        // determined the distributed size. Flexing can change it.
        struct layout_unit_option size1 = self->metrics.size.at[1];
        if (size1.some && !layout_unit_equal(size1.value, main)
            && layout_unit_equal(box_metrics_clamp(&self->metrics, 1, size1.value), main)) {
            space.fixed.at[1] = (struct layout_unit_definite_pair_option){true, {size1.value, {true}}};
            space.ignore_own_bounds.at[1] = false;
        }
    }
    struct layout_unit_option fitted = item_item_transferred_cross(self, s, c, main);
    struct layout_unit_definite_pair_option cross;
    if (stretch.some) {
        cross = (struct layout_unit_definite_pair_option){
            true, {item_item_stretched(self, c, stretch.value.first), {stretch.value.second}}};
    } else if (fitted.some) {
        cross = (struct layout_unit_definite_pair_option){true, {fitted.value, {true}}};
    } else if (self->cross.some && !item_item_transfers_flexed_height(self, s)) {
        cross = (struct layout_unit_definite_pair_option){true, {self->cross.value, {true}}};
    } else {
        cross = (struct layout_unit_definite_pair_option){};
    }
    bool transfer_bounds =
        self->ratio_inline_bounds && (transferred_min || stretch.some || self->metrics.size.at[0].some);
    bool measure_cross = item_leaf_fits_bounds(s, b) && !stretch.some;
    if (measure_cross) {
        space.fixed.at[b] = (struct layout_unit_definite_pair_option){};
    } else if (transfer_bounds) {
        // The used height supplies both intrinsic inline bounds even
        // when the line stretches the item or its width is definite.
        struct layout_unit width = self->metrics.edges.at[b];
        struct definite definite = {true};
        if (cross.some) {
            width = cross.value.first;
            definite = cross.value.second;
        }
        struct layout_unit_option limit = box_metrics_ratio(&self->metrics, s, b, main);
        if (!limit.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        struct layout_unit_x2 limits =
            min_max_sizes_inline_limits(min_max_sizes_fixed(limit.value), s,
                                        (struct layout_unit_x2){{self->metrics.min.at[b], LAYOUT_UNIT_MAX}},
                                        (struct layout_unit_option){}, false);
        space.fixed.at[b] = (struct layout_unit_definite_pair_option){
            true,
            {MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, width, limits.at[1]), limits.at[0]),
             definite}};
    } else if (cross.some || ratio_content_floor) {
        // A ratio-dependent auto size can grow to its content floor.
        space.fixed.at[b] = cross;
    } else {
        struct layout_unit_option ratio = box_metrics_ratio(&self->metrics, s, b, main);
        space.fixed.at[b] =
            ratio.some ? (struct layout_unit_definite_pair_option){true,
                                                                   {box_metrics_clamp(&self->metrics, b,
                                                                                      ratio.value),
                                                                    {true}}}
                       : (struct layout_unit_definite_pair_option){};
    }
    if (space.fixed.at[b].some) {
        struct layout_unit *size = &space.fixed.at[b].value.first;
        space.ignore_own_bounds.at[b] = space.ignore_own_bounds.at[b] || transfer_bounds || fitted.some;
        // The used main size can differ from the flex basis even with
        // two definite preferences. Keep the line's percentage definiteness.
        if (b == 1 && style_box_style_has_intrinsic_bounds(s, b)
            && !leaf_sizing_is_replaced(s->leaf_sizing)) {
            const struct box_metrics *m = &self->metrics;
            struct layout_unit_option block = box_metrics_ratio(m, s, b, main);
            if (block.some) {
                struct block_fit fit = {
                    {true, *size},
                    {{m->min.at[b], m->max.at[b].some ? m->max.at[b].value : LAYOUT_UNIT_MAX}}};
                *size = block_fit_resolve(fit, s, block.value);
                space.ignore_own_bounds.at[b] = true;
            }
        }
        space.available.at[b] = (struct available){.kind = AVAILABLE_DEFINITE, .definite = *size};
    } else if (b == 0
               && !available_equal(space.available.at[b],
                                   (struct available){.kind = AVAILABLE_MIN_CONTENT})) {
        // An auto cross size without a ratio is fit-content.
        space.ignore_own_size.at[b] = !ratio_content_floor && !measure_cross;
    }
    struct question_kind kind = measure ? (struct question_kind){QUESTION_KIND_MEASURE, {.measure = space}}
                                        : (struct question_kind){QUESTION_KIND_LAYOUT, {.layout = space}};
    return item_item_question(self, s, kind);
}

// item.rs:1181-1187
bool item_item_uses_ratio_content_floor(const struct item_item *self, const struct style_box_style *s) {
    size_t cross = 1 - self->axis;
    return s->aspect_ratio.some && !item_item_transfers_flexed_height(self, s)
           && length_value_is_auto_or_intrinsic(s->size.at[cross])
           && style_box_style_automatic_content_minimum(s, cross);
}

// item.rs:1189-1191
bool item_item_transfers_inline_minimum(const struct item_item *self, const struct style_box_style *style) {
    return self->ratio_inline_bounds && length_value_is_intrinsic_keyword(style->min_size.at[0]);
}

// item.rs:1193-1201
static bool item_item_transfers_flexed_height(const struct item_item *self,
                                              const struct style_box_style *style) {
    // A replaced item resolves intrinsic cross preferences at its used height.
    bool automatic = !flex_item_keywords_preferred(self->keywords, 0).some
                     && (!self->unresolved_height || item_item_transfers_inline_minimum(self, style));
    return self->axis == 1 && box_metrics_has_ratio(&self->metrics) && !self->metrics.size.at[0].some
           && !self->metrics.size.at[1].some && (leaf_sizing_is_replaced(style->leaf_sizing) || automatic);
}

// item.rs:1204-1209
struct frame_answer item_child_answer(const struct step_context *ctx) {
    if (ctx->child.some && ctx->child.value.ok)
        return ctx->child.value.value;
    UNREACHABLE("a flex child refusal ends the job before its parent resumes");
}

// item.rs:1212-1214
// Only the leaf has both the natural size and the item's percentage bases.
bool item_leaf_fits_bounds(const struct style_box_style *s, size_t axis) {
    return leaf_sizing_is_replaced(s->leaf_sizing) && style_box_style_has_intrinsic_bounds(s, axis);
}

// item.rs:1216-1222
struct layout_unit item_keyword_size(enum intrinsic_size_keyword keyword, struct layout_unit offer,
                                     struct min_max_sizes sizes) {
    switch (keyword) {
    case INTRINSIC_SIZE_KEYWORD_MIN_CONTENT:
        return sizes.min_content;
    case INTRINSIC_SIZE_KEYWORD_MAX_CONTENT:
        return sizes.max_content;
    case INTRINSIC_SIZE_KEYWORD_FIT_CONTENT:
        return MAX_OF(layout_unit_compare, MIN_OF(layout_unit_compare, offer, sizes.max_content),
                      sizes.min_content);
    }
    UNREACHABLE("unknown intrinsic size keyword");
}

// item.rs:1225-1240
bool item_natural_fragment_matches(const struct fragment_arena *arena, struct fragment_id id, size_t axis,
                                   struct layout_unit target, const struct style_box_style *style) {
    const struct fragment *frag = fragment_arena_get(arena, id);
    bool fits = axis == 0
                    ? layout_unit_equal(target, frag->size.width)
                    : layout_unit_equal(target, frag->size.height) && frag->proof != HEIGHT_PROOF_UNPROVED;
    return fits && out_of_flows_deref(&frag->out_of_flow).count == 0
           && (!frag->scroll || !style_box_style_has_gutter(style));
}

// item.rs:1242-1249
static bool item_reusable_leaf(struct layout_tree *tree, struct node_key node,
                               const struct style_box_style *s) {
    if (leaf_sizing_is_replaced(s->leaf_sizing) || s->leaf_sizing.kind == LEAF_SIZING_BLOCK)
        return false;
    struct measure_leaf_mut_option leaf = tree->leaf_source(tree->self, node);
    return leaf.some && leaf.value->natural_block_is_final(leaf.value->self);
}

// item.rs:1255-1272
// Whether laying out `node` with `available[0] = MaxContent, fixed[0] = None` produces the same
// fragment as laying it out with `fixed[0] = Some(natural_width)` (no inline percentages/calcs, no
// aspect ratio, horizontal flex/leaf/empty tree).
bool item_natural_width_item(struct layout_tree *tree, const struct fragment_arena *arena,
                             struct node_key node, const struct style_box_style *s) {
    struct u64_option gen = tree->natural_gen(tree->self);
    if (gen.some) {
        struct bool_option cached = fragment_arena_natural_flag(arena, node, gen.value, 1);
        if (cached.some)
            return cached.value;
    }
    bool result = item_compute_natural_width_item(tree, arena, gen, node, s);
    if (gen.some)
        fragment_arena_set_natural_flag(arena, node, gen.value, 1, result);
    return result;
}

// item.rs:1274-1318
static bool item_compute_natural_width_item(struct layout_tree *tree, const struct fragment_arena *arena,
                                            struct u64_option gen, struct node_key node,
                                            const struct style_box_style *s) {
    if (s->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB || s->aspect_ratio.some
        || !length_value_is_auto(s->size.at[0])
        || !(length_value_is_auto(s->min_size.at[0]) || length_value_is_zero_px(s->min_size.at[0]))
        || !length_value_is_auto(s->max_size.at[0]) || !resolve_non_scrolling_overflow(s)
        || s->block != nullptr
        || !(s->position == STYLE_POSITION_STATIC || s->position == STYLE_POSITION_RELATIVE)
        || s->float_ != FLOAT_SIDE_NONE)
        return false;
    if (tree->has_measured_leaf(tree->self, node))
        return item_reusable_leaf(tree, node, s);
    if (tree->text(tree->self, node).length || tree->text_style(tree->self, node)->properties.some)
        return false;
    struct subtree_deps deps = tree->deps(tree->self, node);
    if (deps.percentage.at[0] != 0 || deps.calc.at[0] != 0)
        return false;
    struct node_key_list children = tree->children(tree->self, node);
    if (!children.count)
        return s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX;
    const struct calc_table *calc = tree->calc_table(tree->self);
    bool is_block = s->display == STYLE_DISPLAY_BLOCK;
    if (!is_block
        && (s->display != STYLE_DISPLAY_FLEX || s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP
            || length_value_reads_basis(s->gap.at[0], calc)))
        return false;
    uint16_t budget = 64;
    return item_natural_width_flex(tree, arena, gen, node, s, 12, &budget);
}

// item.rs:1323-1397
static bool item_natural_width_flex(struct layout_tree *tree, const struct fragment_arena *arena,
                                    struct u64_option gen, struct node_key node,
                                    const struct style_box_style *s, uint8_t depth, uint16_t *budget) {
    struct node_key_list children = tree->children(tree->self, node);
    if (depth == 0 || children.count > *budget)
        return false;
    *budget = (uint16_t)(*budget - children.count);
    const struct calc_table *calc = tree->calc_table(tree->self);
    bool is_block = s->display == STYLE_DISPLAY_BLOCK;
    bool is_row = !is_block && !style_flex_direction_is_column(s->flex_direction);
    EACH (c, children) {
        const struct style_box_style *cs = tree->style(tree->self, *c);
        if (cs->display == STYLE_DISPLAY_NONE)
            continue;
        if (cs->position == STYLE_POSITION_ABSOLUTE) {
            if (s->position == STYLE_POSITION_STATIC || cs->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB
                || tree->has_measured_leaf(tree->self, *c)
                || !(tree->children(tree->self, *c).count == 0 && tree->text(tree->self, *c).length == 0))
                return false;
            continue;
        }
        if (cs->display == STYLE_DISPLAY_CONTENTS
            || !(cs->position == STYLE_POSITION_STATIC || cs->position == STYLE_POSITION_RELATIVE)
            || cs->float_ != FLOAT_SIDE_NONE || cs->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB
            || style_box_style_uses_ratio(cs) || style_box_style_has_item_keywords(cs)
            || !resolve_non_scrolling_overflow(cs) || cs->block != nullptr
            || (is_row && !length_value_is_auto(cs->flex_basis)))
            return false;
        bool block_ok = !is_block
                        || (cs->display == STYLE_DISPLAY_BLOCK
                            && tree->text_style(tree->self, *c)->properties.some == false);
        bool flexed;
        if (tree->has_measured_leaf(tree->self, *c)) {
            flexed = block_ok && item_reusable_leaf(tree, *c, cs);
        } else if (tree->children(tree->self, *c).count == 0 && tree->text(tree->self, *c).length == 0) {
            flexed = block_ok && (cs->display == STYLE_DISPLAY_BLOCK || cs->display == STYLE_DISPLAY_FLEX);
        } else {
            flexed = cs->display == STYLE_DISPLAY_FLEX && cs->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
                     && !length_value_reads_basis(cs->gap.at[0], calc)
                     && tree->text(tree->self, *c).length == 0
                     && !tree->text_style(tree->self, *c)->properties.some;
            if (flexed) {
                struct bool_option cached = {};
                if (gen.some)
                    cached = fragment_arena_natural_flag(arena, *c, gen.value, WIDTH_DESCENDANTS);
                if (cached.some && cached.value) {
                    flexed = true;
                } else {
                    flexed = item_natural_width_flex(tree, arena, gen, *c, cs, depth - 1, budget);
                    if (flexed && gen.some)
                        fragment_arena_set_natural_flag(arena, *c, gen.value, WIDTH_DESCENDANTS, true);
                }
            }
        }
        if (!flexed)
            return false;
    }
    return true;
}
