// layout/api/src/leaf.rs
#include "layout.h"

static bool leaf_same_source(struct measure_leaf_mut_option current, struct measure_leaf *new);
static bool simple_tree_install_leaf(struct simple_tree *self, struct node_key node,
                                     struct measure_leaf *source, bool was, struct bool_option old_final);
static bool leaf_fills_block(struct layout_tree *tree, struct node_key node,
                             const struct style_box_style *style);
static bool leaf_fits(const struct leaf_metrics *m, struct measure_leaf *src, struct layout_tree *tree,
                      struct node_key node);
static struct leaf_metrics_option leaf_measure_fresh(struct layout_tree *tree, struct node_key node,
                                                     struct measure_leaf *src,
                                                     struct layout_unit_option_x2 known,
                                                     struct leaf_memo *memo);
static struct layout_unit_option leaf_image_transfer(double ratio, struct layout_unit_x2_option parts,
                                                     size_t axis, struct layout_unit from);

// leaf.rs:17-17
const struct layout_unit LEAF_ZERO = {};

// leaf.rs:46-48
struct measure_leaf_mut_option measured_leaves_get(struct measured_leaves *self, struct node_key node) {
    return layout_pages_pages_measure_leaf_mut_get(&self->entries, node_key_slot(node));
}

// leaf.rs:49-54
void measured_leaves_set(struct measured_leaves *self, struct node_key node,
                         struct measure_leaf_mut_option entry) {
    unsigned __int128 key = node_key_slot(node);
    if (entry.some)
        layout_pages_pages_measure_leaf_mut_insert(&self->entries, key, entry.value);
    else
        layout_pages_pages_measure_leaf_mut_remove(&self->entries, key);
}

// leaf.rs:55-57
struct measure_leaf *measured_leaves_saved(struct measured_leaves *self, size_t i) {
    if (i >= self->saved.count)
        UNREACHABLE("index out of bounds");
    struct measure_leaf *source = self->saved.at[i];
    if (!source)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return source;
}

// leaf.rs:58-64
bool measured_leaves_save(struct measured_leaves *self, struct node_key node) {
    struct measure_leaf_mut_option entry = measured_leaves_get(self, node);
    if (!entry.some)
        return false;
    PUSH(&self->saved, entry.value ? SHARE(entry.value) : nullptr);
    return true;
}

// leaf.rs:65-68
void measured_leaves_restore(struct measured_leaves *self, struct node_key node, bool was_present) {
    if (!was_present) {
        measured_leaves_set(self, node, (struct measure_leaf_mut_option){});
        return;
    }
    struct measure_leaf **saved = POP(&self->saved);
    if (!saved)
        UNREACHABLE("saved measured leaf");
    measured_leaves_set(self, node, (struct measure_leaf_mut_option){true, *saved});
}

// leaf.rs:69-71
bool measured_leaves_retire_saved(struct measured_leaves *self) {
    return POP(&self->saved) != nullptr;
}

// leaf.rs:72-78
void measured_leaves_clear_saved(struct measured_leaves *self, size_t keep) {
    // Whether the list keeps its capacity only changes memory; in both branches it is empty.
    (void)keep;
    self->saved.count = 0;
}

// leaf.rs:82-88
// Whether `new` is the source a box has: posting it again changes nothing.
static bool leaf_same_source(struct measure_leaf_mut_option current, struct measure_leaf *new) {
    if (!current.some)
        return !new;
    return current.value && new && current.value == new;
}

// leaf.rs:126-137
bool simple_tree_replace_measured_leaf_local(struct simple_tree *self, struct node_key node,
                                             struct measure_leaf *source) {
    if (!simple_tree_own_contains(self, node))
        panic(TEXT("measured leaf requires a live node"));
    struct measure_leaf_mut_option current = {};
    if (self->leaves)
        current = self->leaves->get(self->leaves->self, node);
    bool was = current.some;
    if (leaf_same_source(current, source))
        return true;
    struct bool_option old_final = {};
    if (current.some && current.value)
        old_final = (struct bool_option){true, current.value->natural_block_is_final(current.value->self)};
    bool local = simple_tree_install_leaf(self, node, source, was, old_final);
    simple_tree_own_touch_local(self, node);
    return local;
}

// leaf.rs:139-180
static bool simple_tree_install_leaf(struct simple_tree *self, struct node_key node,
                                     struct measure_leaf *source, bool was, struct bool_option old_final) {
    bool present = source != nullptr;
    struct bool_option new_final = {};
    if (source)
        new_final = (struct bool_option){true, source->natural_block_is_final(source->self)};
    bool was_unfinal = was && !(old_final.some && old_final.value);
    bool now_unfinal = present && !(new_final.some && new_final.value);
    if (!self->leaves)
        self->leaves = BOX(measured_leaves_as_leaf_table(NEW(struct measured_leaves)));
    self->leaves->set(self->leaves->self, node, (struct measure_leaf_mut_option){present, source});
    if (was != present) {
        simple_tree_set_node_has_leaf(self, node, present);
        if (!present)
            simple_tree_refresh_node_flags(self, node, (struct subtree_deps_option){});
    }
    if (was != present || !bool_option_equal(old_final, new_final))
        simple_tree_bump_natural_gen(self);
    if (was != present || was_unfinal != now_unfinal)
        simple_tree_adjust(self, (struct node_key_option){true, node},
                           (struct subtree_deps){.available_block = was},
                           (struct subtree_deps){.available_block = present},
                           (struct subtree_hints){.unproven_natural_height = was_unfinal},
                           (struct subtree_hints){.unproven_natural_height = now_unfinal});
    return was == present;
}

// leaf.rs:183-185
struct measure_leaf *simple_tree_measured_leaf(struct simple_tree *self, struct node_key node) {
    if (!self->leaves)
        return nullptr;
    struct measure_leaf_mut_option entry = self->leaves->get(self->leaves->self, node);
    return entry.some ? entry.value : nullptr;
}

// leaf.rs:195-228
bool leaf_apply_block_offer(struct layout_tree *tree, struct node_key node, struct constraint_space *space,
                            struct layout_refusal *error) {
    struct available offer = space->available.at[0];
    if (offer.kind != AVAILABLE_DEFINITE)
        return true;
    struct layout_unit width = offer.definite;
    // An orthogonal box fits its content instead of filling the offer.
    if (space->fixed.at[0].some || space->orthogonal_flow || !tree->has_measured_leaf(tree->self, node))
        return true;
    const struct style_box_style *style = tree->style(tree->self, node);
    if (length_value_is_intrinsic_keyword(style->size.at[0]) || style->aspect_ratio.some
        || style->position == STYLE_POSITION_ABSOLUTE || style->position == STYLE_POSITION_FIXED)
        return true;
    const struct calc_table *calc = tree->calc_table(tree->self);
    struct layout_unit_option resolved = {};
    enum unit_diagnostic diagnostic;
    if (!resolve_length(style->size.at[0], space->percent_basis.at[0], calc, &resolved, &diagnostic)) {
        *error = layout_refusal_from_unit_diagnostic(diagnostic);
        return false;
    }
    bool automatic = !resolved.some;
    bool ignored = space->ignore_own_size.at[0];
    bool fills;
    if (style->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT) {
        // An aligned box with a keyword limit fits its content instead.
        bool fits =
            space->auto_inline == AUTO_INLINE_FIT_CONTENT && style_box_style_has_intrinsic_bounds(style, 0);
        fills = automatic && !ignored && !fits;
    } else {
        fills = automatic || ignored;
    }
    if (fills && leaf_fills_block(tree, node, style))
        space->fixed.at[0] = (struct layout_unit_definite_pair_option){
            .some = true,
            .value = {.first = width, .second = {true}},
        };
    return true;
}

// leaf.rs:231-244
// Whether a leaf's automatic inline size fills its offer, as a block's does in block flow.
static bool leaf_fills_block(struct layout_tree *tree, struct node_key node,
                             const struct style_box_style *style) {
    bool can_fill;
    switch (style->leaf_sizing.kind) {
    case LEAF_SIZING_BLOCK_TEXT:
        can_fill = style->float_ == FLOAT_SIDE_NONE;
        break;
    case LEAF_SIZING_BLOCK:
        can_fill = true;
        break;
    default:
        can_fill = false;
        break;
    }
    if (!can_fill)
        return false;
    struct node_key_option parent = tree->parent(tree->self, node);
    if (!parent.some)
        return true;
    enum style_display display = tree->style(tree->self, parent.value)->display;
    return display == STYLE_DISPLAY_BLOCK || display == STYLE_DISPLAY_FLOW_ROOT
           || display == STYLE_DISPLAY_INLINE_BLOCK;
}

// The `SolverFrame` methods that `LeafFrame` leaves to the trait's defaults (job.rs:237-294).
static void leaf_frame_finished_children_default(void *self, struct completed_children children) {
    (void)self;
    (void)children;
}
static bool leaf_frame_resume_default(void *self, const struct saved_children *saved) {
    (void)self;
    (void)saved;
    return false;
}
static bool leaf_frame_prepare_for_pool_default(void *self) {
    (void)self;
    return false;
}
static bool leaf_frame_recycle_default(void *self, struct node_key node, const struct question_kind *kind) {
    (void)self;
    (void)node;
    (void)kind;
    return false;
}
static struct frame_answer_layout_refusal_result_option leaf_frame_try_answer_inline_default(
    void *self, const struct question_kind *kind, const struct step_context *ctx, struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}
static bool leaf_frame_allows_cold_inline_dispatch_default(void *self) {
    (void)self;
    return false;
}
static struct frame_answer_layout_refusal_result_option leaf_frame_try_answer_cold_inline_default(
    void *self, const struct question_kind *kind, const struct step_context *ctx, struct cold_context *cold,
    struct job_budget *budget) {
    (void)self;
    (void)kind;
    (void)ctx;
    (void)cold;
    (void)budget;
    return (struct frame_answer_layout_refusal_result_option){};
}
static struct frame_step leaf_frame_step_through(void *self, struct step_context *ctx,
                                                 struct job_budget *budget) {
    return leaf_frame_step(self, ctx, budget);
}

// leaf.rs:246-261
struct solver_frame *leaf_frame(const struct question_kind *kind, struct measure_leaf *source) {
    struct constraint_space space;
    struct leaf_query query;
    if (kind->kind == QUESTION_KIND_INTRINSIC) {
        space = intrinsic_input_constraint_space(&kind->intrinsic);
        query = (struct leaf_query){LEAF_QUERY_INTRINSIC, .intrinsic = {kind->intrinsic.max_content_only}};
    } else {
        space = kind->kind == QUESTION_KIND_MEASURE ? kind->measure : kind->layout;
        query = (struct leaf_query){LEAF_QUERY_BOX};
    }
    struct leaf_frame *frame = BOX(((struct leaf_frame){.source = source, .space = space, .query = query}));
    return BOX(((struct solver_frame){
        .self = frame,
        .finished_children = leaf_frame_finished_children_default,
        .resume = leaf_frame_resume_default,
        .prepare_for_pool = leaf_frame_prepare_for_pool_default,
        .recycle = leaf_frame_recycle_default,
        .try_answer_inline = leaf_frame_try_answer_inline_default,
        .allows_cold_inline_dispatch = leaf_frame_allows_cold_inline_dispatch_default,
        .try_answer_cold_inline = leaf_frame_try_answer_cold_inline_default,
        .step = leaf_frame_step_through,
    }));
}

// leaf.rs:263-283
bool leaf_answer_inline(const struct question_kind *kind, struct measure_leaf *source,
                        const struct step_context *ctx, struct epoch epoch,
                        struct layout_pages_pages_leaf_memo *memos, struct job_budget *budget,
                        struct frame_answer *out, struct layout_refusal *error) {
    if (kind->kind == QUESTION_KIND_INTRINSIC) {
        struct constraint_space space = intrinsic_input_constraint_space(&kind->intrinsic);
        struct leaf_query query = {LEAF_QUERY_INTRINSIC, .intrinsic = {kind->intrinsic.max_content_only}};
        return leaf_answer(source, &space, query, ctx, epoch, memos, budget, out, error);
    }
    const struct constraint_space *space =
        kind->kind == QUESTION_KIND_MEASURE ? &kind->measure : &kind->layout;
    return leaf_answer(source, space, (struct leaf_query){LEAF_QUERY_BOX}, ctx, epoch, memos, budget, out,
                       error);
}

// leaf.rs:286-303
bool leaf_read_memoized_miss(struct measure_leaf *source, const struct step_context *ctx,
                             struct env_revision env, struct epoch epoch, struct layout_unit_option_x2 known,
                             struct layout_pages_pages_leaf_memo *memos, struct leaf_metrics *out,
                             struct layout_refusal *error) {
    struct leaf_metrics m;
    if (!leaf_read(source, ctx, known, &m, error))
        return false;
    if (source && leaf_metrics_cacheable(&m, known.at[0])) {
        if (!(leaf_metrics_overflows(&m) && leaf_shows_overflow(source, ctx->tree, ctx->node))) {
            struct layout_unit_option inv = {};
            if (known.at[0].some)
                inv = leaf_invariant_from(source, ctx->tree, ctx->node, m.widest_line);
            memo_record_memo(layout_pages_pages_leaf_memo_current(memos, ctx->node, epoch, env), known, &m,
                             inv);
        }
    }
    *out = m;
    return true;
}

// leaf.rs:307-309
bool leaf_shows_overflow(struct measure_leaf *source, struct layout_tree *tree, struct node_key node) {
    if (!source->text_can_overflow(source->self))
        return false;
    struct overflow_x2 overflow = tree->style(tree->self, node)->overflow;
    return overflow.at[0] == OVERFLOW_VISIBLE || overflow.at[1] == OVERFLOW_VISIBLE;
}

// leaf.rs:313-325
struct layout_unit_option leaf_invariant_from(struct measure_leaf *source, struct layout_tree *tree,
                                              struct node_key node, struct layout_unit line) {
    struct layout_unit_option minimum = source->width_invariant_from(source->self);
    if (!minimum.some)
        return minimum;
    if (minimum.value.value < line.value && leaf_shows_overflow(source, tree, node))
        return (struct layout_unit_option){true, line};
    return minimum;
}

// leaf.rs:331-368
struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option leaf_measure_leaf_cached(
    struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env,
    struct layout_unit_option_x2 known, struct layout_pages_pages_leaf_memo *leaf_memos) {
    if (known.at[0].some && known.at[1].some
        && leaf_sizing_is_replaced(tree->style(tree->self, node)->leaf_sizing)) {
        // A memo keeps no answer with a ratio. At a given size only the baseline is unknown.
        struct leaf_metrics answer;
        enum leaf_failure failure;
        if (!src->measure(src->self, known, &answer, &failure) || !leaf_metrics_valid(&answer, known))
            return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
        return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){
            true, {known.at[0].value, known.at[0].value, known.at[1].value, answer.baseline}};
    }
    struct epoch epoch = tree->epoch(tree->self, node);
    struct leaf_memo *memo = layout_pages_pages_leaf_memo_current(leaf_memos, node, epoch, env);
    bool empty = memo->last_w == NO_LEAF_UNIT && memo->max_w == NO_LEAF_UNIT;
    struct leaf_metrics_option m = {};
    if (!empty)
        m = memo_lookup_memo(memo, src, known, false);
    if (!m.some)
        m = leaf_measure_fresh(tree, node, src, known, memo);
    if (!m.some || !leaf_fits(&m.value, src, tree, node))
        return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){};
    struct min_max_sizes_x2 contributions = m.value.contributions;
    return (struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option){
        true,
        {
            known.at[0].some ? known.at[0].value : contributions.at[0].min_content,
            known.at[0].some ? known.at[0].value : contributions.at[0].max_content,
            contributions.at[1].max_content,
            m.value.baseline,
        },
    };
}

// leaf.rs:373-391
struct layout_unit_x2_option leaf_measure_image(struct measure_leaf *src,
                                                struct layout_unit_option_x2 known) {
    struct leaf_metrics natural;
    enum leaf_failure failure;
    if (!src->measure(src->self, (struct layout_unit_option_x2){}, &natural, &failure))
        return (struct layout_unit_x2_option){};
    if (!natural.ratio.some)
        return (struct layout_unit_x2_option){};
    struct layout_unit_x2 size = natural.size;
    struct layout_unit_x2_option parts = metrics_ratio_components(natural.ratio.value, size);
    if (!parts.some)
        return (struct layout_unit_x2_option){};
    struct min_max_sizes_x2 fixed = {
        .at = {min_max_sizes_fixed(size.at[0]), min_max_sizes_fixed(size.at[1])}};
    bool is_plain = leaf_metrics_valid(&natural, (struct layout_unit_option_x2){}) && natural.has_natural_size
                    && !natural.baseline.some && min_max_sizes_x2_equal(&natural.contributions, &fixed);
    if (!is_plain)
        return (struct layout_unit_x2_option){};
    double ratio = natural.ratio.value;
    struct layout_unit_option w = known.at[0];
    struct layout_unit_option h = known.at[1];
    if (!w.some && !h.some)
        return (struct layout_unit_x2_option){true, size};
    if (w.some && !h.some) {
        struct layout_unit_option t = leaf_image_transfer(ratio, parts, 0, w.value);
        if (!t.some)
            return (struct layout_unit_x2_option){};
        return (struct layout_unit_x2_option){true, {.at = {w.value, t.value}}};
    }
    if (!w.some) {
        struct layout_unit_option t = leaf_image_transfer(ratio, parts, 1, h.value);
        if (!t.some)
            return (struct layout_unit_x2_option){};
        return (struct layout_unit_x2_option){true, {.at = {t.value, h.value}}};
    }
    return (struct layout_unit_x2_option){true, {.at = {w.value, h.value}}};
}

// The box's measurement that the cache did not answer, recorded in the cache when it fits.
static struct leaf_metrics_option leaf_measure_fresh(struct layout_tree *tree, struct node_key node,
                                                     struct measure_leaf *src,
                                                     struct layout_unit_option_x2 known,
                                                     struct leaf_memo *memo) {
    struct leaf_metrics m;
    enum leaf_failure failure;
    if (!src->measure(src->self, known, &m, &failure))
        return (struct leaf_metrics_option){};
    if (m.compresses)
        leaf_metrics_compress(&m, tree, node);
    if (!leaf_metrics_cacheable(&m, known.at[0]) || !leaf_fits(&m, src, tree, node))
        return (struct leaf_metrics_option){};
    struct layout_unit_option inv = {};
    if (known.at[0].some)
        inv = leaf_invariant_from(src, tree, node, m.widest_line);
    memo_record_memo(memo, known, &m, inv);
    return (struct leaf_metrics_option){true, m};
}

// Whether lines that overflow the box show, which leaves a measurement out of the cache.
static bool leaf_fits(const struct leaf_metrics *m, struct measure_leaf *src, struct layout_tree *tree,
                      struct node_key node) {
    return !(leaf_metrics_overflows(m) && leaf_shows_overflow(src, tree, node));
}

// One step of an image's ratio: the other size of its axis from the given one.
static struct layout_unit_option leaf_image_transfer(double ratio, struct layout_unit_x2_option parts,
                                                     size_t axis, struct layout_unit from) {
    struct layout_unit out;
    enum unit_diagnostic error;
    if (!metrics_transfer_natural(ratio, parts, axis, from, &out, &error))
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, out};
}
