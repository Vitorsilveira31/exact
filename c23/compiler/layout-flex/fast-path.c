// layout/flex/src/fast_path.rs
#include "layout-flex.h"

static const struct slice FAST_PATH_SIZE_1[] = {TEXT("width"), TEXT("height")};
const struct slice_list FAST_PATH_SIZE = {(void *)FAST_PATH_SIZE_1, 2, 0};
static const struct slice FAST_PATH_MIN_1[] = {TEXT("min-width"), TEXT("min-height")};
const struct slice_list FAST_PATH_MIN = {(void *)FAST_PATH_MIN_1, 2, 0};
static const struct slice FAST_PATH_MAX_1[] = {TEXT("max-width"), TEXT("max-height")};
const struct slice_list FAST_PATH_MAX = {(void *)FAST_PATH_MAX_1, 2, 0};
static const struct slice FAST_PATH_GAP_1[] = {TEXT("column-gap"), TEXT("row-gap")};
const struct slice_list FAST_PATH_GAP = {(void *)FAST_PATH_GAP_1, 2, 0};
static const struct slice MARGIN_1[] = {TEXT("margin-top"), TEXT("margin-right"), TEXT("margin-bottom"),
                                        TEXT("margin-left")};
const struct slice_list MARGIN = {(void *)MARGIN_1, 4, 0};
static const struct slice PADDING_1[] = {TEXT("padding-top"), TEXT("padding-right"), TEXT("padding-bottom"),
                                         TEXT("padding-left")};
const struct slice_list PADDING = {(void *)PADDING_1, 4, 0};

static struct slice_option fast_path_percentages_slow(const struct style_box_style *s,
                                                      struct layout_unit_option_x2 basis,
                                                      struct layout_unit_option inline_,
                                                      const struct calc_table *calc);
static bool fast_path_admission_item_exit_property(const struct fast_path_admission *self,
                                                   const struct style_box_style *s, const struct container *c,
                                                   size_t a, enum style_align_items alignment,
                                                   struct layout_unit_option_x2 basis,
                                                   const struct calc_table *calc, struct slice_option *out,
                                                   enum unit_diagnostic *error);

static struct slice_option named(struct slice name) {
    return (struct slice_option){true, name};
}

// fast_path.rs:30-32
bool fast_path_indefinite(struct length_value v, struct layout_unit_option basis,
                          const struct calc_table *calc) {
    return !basis.some && !length_value_is_non_basis(v) && length_value_reads_basis(v, calc);
}

// fast_path.rs:35-62
struct slice_option fast_path_percentages(const struct style_box_style *s, struct layout_unit_option_x2 basis,
                                          struct layout_unit_option inline_, const struct calc_table *calc) {
    bool maybe_basis =
        (!basis.at[0].some
         && !(length_value_is_non_basis(s->size.at[0]) && length_value_is_non_basis(s->min_size.at[0])
              && length_value_is_non_basis(s->max_size.at[0])))
        || (!basis.at[1].some
            && !(length_value_is_non_basis(s->size.at[1]) && length_value_is_non_basis(s->min_size.at[1])
                 && length_value_is_non_basis(s->max_size.at[1])))
        || (!inline_.some
            && !(length_value_is_non_basis(s->margin.at[0]) && length_value_is_non_basis(s->margin.at[1])
                 && length_value_is_non_basis(s->margin.at[2]) && length_value_is_non_basis(s->margin.at[3])
                 && length_value_is_non_basis(s->padding.at[0]) && length_value_is_non_basis(s->padding.at[1])
                 && length_value_is_non_basis(s->padding.at[2])
                 && length_value_is_non_basis(s->padding.at[3])));
    if (!maybe_basis)
        return (struct slice_option){};
    return fast_path_percentages_slow(s, basis, inline_, calc);
}

// fast_path.rs:66-97
static struct slice_option fast_path_percentages_slow(const struct style_box_style *s,
                                                      struct layout_unit_option_x2 basis,
                                                      struct layout_unit_option inline_,
                                                      const struct calc_table *calc) {
    for (size_t a = 0; a < 2; a++) {
        if (basis.at[a].some)
            continue;
        size_t p = geometry_physical(a, s->writing);
        const struct length_value values[] = {s->size.at[a], s->min_size.at[a], s->max_size.at[a]};
        const struct slice names[] = {FAST_PATH_SIZE.at[p], FAST_PATH_MIN.at[p], FAST_PATH_MAX.at[p]};
        for (size_t i = 0; i < 3; i++)
            if (length_value_reads_basis(values[i], calc))
                return named(names[i]);
    }
    if (!inline_.some) {
        for (size_t i = 0; i < 4; i++) {
            if (length_value_reads_basis(s->margin.at[i], calc))
                return named(MARGIN.at[i]);
            if (length_value_reads_basis(s->padding.at[i], calc))
                return named(PADDING.at[i]);
        }
    }
    return (struct slice_option){};
}

// fast_path.rs:106-130
struct fast_path_admission fast_path_admission_new(struct node_key node, const struct style_box_style *s,
                                                   const struct container *c,
                                                   const struct constraint_space *space,
                                                   const struct calc_table *calc) {
    struct slice_option property = {};
    if (s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP) {
        property = named(TEXT("flex-wrap"));
    } else if (s->align_content == STYLE_ALIGN_CONTENT_BASELINE) {
        property = named(TEXT("align-content"));
    } else {
        property =
            fast_path_percentages(s, space->percent_basis, constraint_space_padding_basis(space), calc);
        if (!property.some) {
            struct layout_unit_option_x2 basis = container_basis(c);
            for (size_t a = 0; a < 2; a++) {
                if (fast_path_indefinite(s->gap.at[a], basis.at[a], calc)) {
                    property = named(FAST_PATH_GAP.at[a]);
                    break;
                }
            }
        }
    }
    struct fast_path_exit_reason_option exit = {};
    if (property.some)
        exit = (struct fast_path_exit_reason_option){true, {node, property.value}};
    return (struct fast_path_admission){.exit = exit, .grows = 0., .parent = node, .grow_node = {}};
}

// fast_path.rs:132-201
bool fast_path_admission_item(struct fast_path_admission *self, struct node_key node,
                              const struct style_box_style *parent, const struct style_box_style *s,
                              const struct container *c, const struct calc_table *calc,
                              enum unit_diagnostic *error) {
    if (s->flex_grow > 0.) {
        self->grows += distribution_factor(s->flex_grow);
        self->grow_node = (struct node_key_option){true, node};
    }
    if (self->exit.some)
        return true;
    size_t swapped = geometry_vertical(s->writing) != geometry_vertical(c->writing);
    size_t a = c->main ^ swapped;
    struct layout_unit_option_x2 basis = container_item_basis(c, swapped != 0);
    enum style_align_items alignment = style_box_style_alignment_in(s, parent);
    bool auto_margin = length_value_is_auto(s->margin.at[0]) || length_value_is_auto(s->margin.at[1])
                       || length_value_is_auto(s->margin.at[2]) || length_value_is_auto(s->margin.at[3]);
    bool max_some = false;
    if (!length_value_is_auto(s->max_size.at[a])) {
        struct layout_unit_option resolved = {};
        TRY(resolve_length(s->max_size.at[a], basis.at[c->main], calc, &resolved, error));
        max_some = resolved.some;
    }
    // A table is as large as its rows need (CSS Tables 3 §3.9).
    bool has_minimum = s->display == STYLE_DISPLAY_TABLE;
    if (!has_minimum && !length_value_is_zero_px(s->min_size.at[a])) {
        struct layout_unit_option resolved = {};
        TRY(resolve_length(s->min_size.at[a], basis.at[c->main], calc, &resolved, error));
        has_minimum = !(resolved.some && layout_unit_compare(resolved.value, GEOMETRY_ZERO) == 0);
    }
    bool stretch_indefinite =
        (alignment == STYLE_ALIGN_ITEMS_STRETCH || alignment == STYLE_ALIGN_ITEMS_NORMAL)
        && length_value_is_auto(s->size.at[1 - a]) && !c->definite.at[1 - c->main];
    struct slice_option property = {};
    if (length_value_is_intrinsic_keyword(s->max_size.at[a])
        || (length_value_is_stretch(s->max_size.at[a]) && basis.at[c->main].some)) {
        property = named(FAST_PATH_MAX.at[geometry_physical(a, s->writing)]);
    } else if (!c->definite.at[1 - c->main] && style_box_style_uses_stretch(s, 1 - a)) {
        const struct slice_list *names = &FAST_PATH_MAX;
        if (length_value_is_stretch(s->size.at[1 - a]))
            names = &FAST_PATH_SIZE;
        else if (length_value_is_stretch(s->min_size.at[1 - a]))
            names = &FAST_PATH_MIN;
        property = named(names->at[geometry_physical(1 - a, s->writing)]);
    } else if (s->order != 0 || alignment == STYLE_ALIGN_ITEMS_BASELINE || auto_margin || s->aspect_ratio.some
               || fast_path_indefinite(s->flex_basis, basis.at[c->main], calc) || max_some || has_minimum
               || stretch_indefinite) {
        if (!fast_path_admission_item_exit_property(self, s, c, a, alignment, basis, calc, &property, error))
            return false;
    } else {
        struct layout_unit_option_x2 item_basis = {{basis.at[swapped], basis.at[1 ^ swapped]}};
        property = fast_path_percentages(s, item_basis, basis.at[0], calc);
    }
    if (property.some) {
        struct node_key owner = slice_is(property.value, "align-items") ? self->parent : node;
        self->exit = (struct fast_path_exit_reason_option){true, {owner, property.value}};
    }
    return true;
}

// fast_path.rs:204-248
static bool fast_path_admission_item_exit_property(const struct fast_path_admission *self,
                                                   const struct style_box_style *s, const struct container *c,
                                                   size_t a, enum style_align_items alignment,
                                                   struct layout_unit_option_x2 basis,
                                                   const struct calc_table *calc, struct slice_option *out,
                                                   enum unit_diagnostic *error) {
    (void)self;
    size_t swapped = geometry_vertical(s->writing) != geometry_vertical(c->writing);
    size_t p = geometry_physical(a, s->writing);
    struct slice align_prop =
        s->align_self == STYLE_ALIGN_SELF_AUTO ? TEXT("align-items") : TEXT("align-self");
    if (s->order != 0) {
        *out = named(TEXT("order"));
        return true;
    }
    if (alignment == STYLE_ALIGN_ITEMS_BASELINE) {
        *out = named(align_prop);
        return true;
    }
    for (size_t i = 0; i < 4; i++) {
        if (length_value_is_auto(s->margin.at[i])) {
            *out = named(MARGIN.at[i]);
            return true;
        }
    }
    if (s->aspect_ratio.some) {
        *out = named(TEXT("aspect-ratio"));
        return true;
    }
    if (fast_path_indefinite(s->flex_basis, basis.at[c->main], calc)) {
        *out = named(TEXT("flex-basis"));
        return true;
    }
    struct layout_unit_option_x2 item_basis = {{basis.at[swapped], basis.at[1 ^ swapped]}};
    struct slice_option percent = fast_path_percentages(s, item_basis, basis.at[0], calc);
    if (percent.some) {
        *out = percent;
        return true;
    }
    struct layout_unit_option max = {};
    TRY(resolve_length(s->max_size.at[a], basis.at[c->main], calc, &max, error));
    if (max.some) {
        *out = named(FAST_PATH_MAX.at[p]);
        return true;
    }
    bool min_nonzero = s->display == STYLE_DISPLAY_TABLE;
    if (!min_nonzero) {
        struct layout_unit_option min = {};
        TRY(resolve_length(s->min_size.at[a], basis.at[c->main], calc, &min, error));
        min_nonzero = !(min.some && layout_unit_compare(min.value, GEOMETRY_ZERO) == 0);
    }
    if (min_nonzero) {
        *out = named(FAST_PATH_MIN.at[p]);
        return true;
    }
    if ((alignment == STYLE_ALIGN_ITEMS_STRETCH || alignment == STYLE_ALIGN_ITEMS_NORMAL)
        && length_value_is_auto(s->size.at[1 - a]) && !c->definite.at[1 - c->main]) {
        *out = named(align_prop);
        return true;
    }
    *out = (struct slice_option){};
    return true;
}

// fast_path.rs:249-256
struct fast_path_exit_reason_option fast_path_admission_finish(struct fast_path_admission self,
                                                               struct node_key node) {
    if (self.exit.some)
        return self.exit;
    if (0. < self.grows && self.grows < 1.) {
        struct node_key owner = self.grow_node.some ? self.grow_node.value : node;
        return (struct fast_path_exit_reason_option){true, {owner, TEXT("flex-grow")}};
    }
    return (struct fast_path_exit_reason_option){};
}

// fast_path.rs:269-276
void bases_add(struct bases *self, struct node_key node, struct layout_unit base,
               const struct style_box_style *s) {
    self->growing_total += layout_unit_raw(base);
    self->grows += distribution_factor(s->flex_grow);
    if (s->flex_shrink > 0. && !self->shrink.some)
        self->shrink = (struct node_key_option){true, node};
}

// fast_path.rs:277-287
struct fast_path_exit_reason_option bases_exit(const struct bases *self, int64_t capacity,
                                               int64_t hypothetical) {
    if (capacity < hypothetical && self->shrink.some)
        return (struct fast_path_exit_reason_option){true, {self->shrink.value, TEXT("flex-shrink")}};
    return (struct fast_path_exit_reason_option){};
}

// fast_path.rs:295-301
struct fast_path_stack fast_path_stack_new(int64_t capacity, const struct bases *bases,
                                           struct distribution_target_list items) {
    int64_t free = capacity - bases->growing_total;
    if (free < 0)
        free = 0;
    return (struct fast_path_stack){.index = items.count, .shares = phase_shares_new(free)};
}

// fast_path.rs:302-309
bool fast_path_stack_step(struct fast_path_stack *self, struct distribution_target_list *items) {
    self->index -= 1;
    struct distribution_target *t = &items->at[self->index];
    int64_t share = phase_shares_next(&self->shares, distribution_factor(t->css.grow), t->through);
    int64_t raw = (int64_t)layout_unit_raw(t->css.base) + share;
    int64_t clamped = raw < 0 ? 0 : raw > INT32_MAX ? INT32_MAX : raw;
    t->size = layout_unit_from_raw((int32_t)clamped);
    return self->index == 0;
}
