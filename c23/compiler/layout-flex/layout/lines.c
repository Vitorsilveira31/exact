// layout/flex/src/layout/lines.rs
#include "../layout-flex.h"

static struct layout_unit layout_content_limit(const struct layout *self, struct layout_unit border_box);
static bool layout_fits_its_content(const struct layout *self);
static void layout_join_line(struct layout *self, size_t i, const struct style_box_style *s);
static void layout_start_rebreak(struct layout *self, size_t start);
static void layout_finish_lines(struct layout *self, const struct style_box_style *parent);

// lines.rs:24-31
struct breaks breaks_new(enum style_flex_wrap wrap, struct layout_unit_option limit) {
    if (!limit.some)
        return (struct breaks){.kind = BREAKS_SINGLE};
    if (wrap == STYLE_FLEX_WRAP_NOWRAP)
        return (struct breaks){.kind = BREAKS_SINGLE};
    if (style_flex_wrap_is_balanced(wrap))
        return (struct breaks){.kind = BREAKS_BALANCED, .balanced = limit.value};
    return (struct breaks){.kind = BREAKS_GREEDY, .greedy = limit.value};
}

// lines.rs:35-38
static struct layout_unit layout_content_limit(const struct layout *self, struct layout_unit border_box) {
    size_t a = self->c.main;
    const struct box_metrics *m = &self->c.metrics;
    return MAX_OF(layout_unit_compare,
                  layout_unit_sub_sub(box_metrics_clamp(m, a, border_box), m->edges.at[a]), LAYOUT_UNIT_ZERO);
}

// lines.rs:42-47
// An intrinsic bound alone preserves the measured lines. A new
// width from stretching or fitting calls for breaks at the assigned height.
static bool layout_fits_its_content(const struct layout *self) {
    return self->c.main == 1 && !self->c.metrics.size.at[1].some && !self->space.ignore_own_size.at[1]
           && self->space.fixed.at[1].some && !self->space.fixed.at[1].value.second.value;
}

// lines.rs:49-66
struct layout_unit_option layout_wrap_limit(const struct layout *self) {
    size_t a = self->c.main;
    if (layout_fits_its_content(self)) {
        if (!self->c.break_height.some)
            return (struct layout_unit_option){};
        return (struct layout_unit_option){true, layout_content_limit(self, self->c.break_height.value)};
    }
    if (self->c.inner.at[a].some)
        return self->c.inner.at[a];
    struct available avail = self->space.available.at[a];
    struct layout_unit border;
    if (avail.kind == AVAILABLE_MIN_CONTENT) {
        border = LAYOUT_UNIT_ZERO;
    } else if (a == 0 && avail.kind == AVAILABLE_DEFINITE) {
        border = avail.definite;
    } else if (a == 1) {
        struct layout_unit_option target = constraint_space_block_measurement_target(&self->space);
        if (!target.some && !self->c.break_height.some)
            return (struct layout_unit_option){};
        border = target.some ? target.value : self->c.break_height.value;
    } else {
        if (!self->c.metrics.max.at[0].some)
            return (struct layout_unit_option){};
        border = self->c.metrics.max.at[0].value;
    }
    return (struct layout_unit_option){true, layout_content_limit(self, border)};
}

// lines.rs:68-78
void layout_collect_target(struct layout *self, const struct style_box_style *parent,
                           const struct style_box_style *s) {
    size_t i = self->targets.count;
    PUSH(&self->targets, distribution_target_new(item_item_target(&self->items.at[i], s)));
    if (i == 0) {
        self->breaks = breaks_new(parent->flex_wrap, layout_wrap_limit(self));
    } else if (self->breaks.kind == BREAKS_BALANCED) {
        // Only the first item's line is known before all the sizes are in.
        return;
    }
    layout_join_line(self, i, s);
}

// lines.rs:80-113
static void layout_join_line(struct layout *self, size_t i, const struct style_box_style *s) {
    const struct item_item *item = &self->items.at[i];
    struct distribution_target *target = &self->targets.at[i];
    const struct container *c = &self->c;
    size_t a = c->main;
    const struct layout_line *last = LAST(self->lines);
    bool first = !last;
    if (last) {
        switch (self->breaks.kind) {
        case BREAKS_SINGLE:
            first = false;
            break;
        case BREAKS_GREEDY:
            first = layout_sum_raw(layout_sum_add_unit(last->hypothetical, c->gap.at[a]))
                        + item_item_outer(item, c, target)
                    > (int64_t)layout_unit_raw(self->breaks.greedy);
            break;
        case BREAKS_BALANCED:
            first = self->balance->end(self->balance->self, last->start) == i;
            break;
        }
    }
    if (first) {
        if (last)
            self->natural_main = MAX_OF(layout_unit_compare, self->natural_main,
                                        layout_sum_saturate_to_unit(last->hypothetical));
        PUSH(&self->lines, ((struct layout_line){.start = i}));
    }
    struct layout_line *l = LAST(self->lines);
    int64_t gap = first ? 0 : layout_unit_raw(c->gap.at[a]);
    int64_t extras = item_item_main_extras(item, c) + gap;
    l->end = i + 1;
    l->extras += extras;
    l->hypothetical = layout_sum_add_unit(layout_sum_from_raw(layout_sum_raw(l->hypothetical) + extras),
                                          distribution_target_hypothetical(target));
    bases_add(&l->bases, item->node, target->css.base, s);
    target->through = l->bases.grows;
    struct size_x2 sides = container_sides(c, a);
    for (size_t k = 0; k < 2; k++) {
        if (item->auto_.at[sides.at[k]])
            l->auto_margins++;
    }
    l->has_baseline |= item_item_shares_baseline(item, c);
}

// lines.rs:115-121
void layout_finish_base(struct layout *self, const struct style_box_style *parent) {
    if (self->items.count > 1 && self->breaks.kind == BREAKS_BALANCED)
        layout_start_rebreak(self, 1);
    else
        layout_finish_lines(self, parent);
}

// lines.rs:123-133
static void layout_start_rebreak(struct layout *self, size_t start) {
    if (self->breaks.kind == BREAKS_BALANCED && self->links->balance) {
        struct layout_unit gap = self->c.gap.at[self->c.main];
        if (!self->balance)
            self->balance = self->links->balance();
        self->balance->reset(self->balance->self, self->items.count, self->breaks.balanced, gap);
    }
    self->i = start;
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_REBREAK};
}

// The outer size of item `i`, read by the balancing search during `rebreak`.
static int64_t layout_outer_at(void *context, size_t i) {
    const struct layout *self = context;
    return item_item_outer(&self->items.at[i], &self->c, &self->targets.at[i]);
}

// lines.rs:135-155
bool layout_rebreak(struct layout *self, struct layout_tree *tree, const struct style_box_style *parent,
                    struct layout_refusal *error) {
    if (self->breaks.kind == BREAKS_BALANCED) {
        if (!self->balance) {
            *error = (struct layout_refusal){.kind = LAYOUT_REFUSAL_UNLINKED_SOLVER,
                                             .unlinked_solver = TEXT("balanced flex lines")};
            return false;
        }
        if (!self->balance->step(self->balance->self, layout_outer_at, self))
            return true;
    }
    layout_join_line(self, self->i, tree->style(tree->self, self->items.at[self->i].node));
    self->i++;
    if (self->i == self->items.count) {
        self->i = 0;
        layout_finish_lines(self, parent);
    }
    return true;
}

// lines.rs:157-182
static void layout_finish_lines(struct layout *self, const struct style_box_style *parent) {
    size_t a = self->c.main;
    const struct layout_line *last = LAST(self->lines);
    if (last)
        self->natural_main =
            MAX_OF(layout_unit_compare, self->natural_main, layout_sum_saturate_to_unit(last->hypothetical));
    if (self->items.count > 1 && layout_fits_its_content(self)) {
        struct breaks given = breaks_new(parent->flex_wrap, self->c.inner.at[1]);
        if (!breaks_equal(self->breaks, given)) {
            struct layout_unit_option limit = {
                true, layout_content_limit(
                          self, layout_unit_add_add(self->natural_main, self->c.metrics.edges.at[1]))};
            if (!layout_unit_option_equal(limit, self->c.inner.at[1])) {
                self->breaks = given;
                self->lines.count = 0;
                self->natural_main = LAYOUT_UNIT_ZERO;
                layout_start_rebreak(self, 0);
                return;
            }
        }
    }
    struct layout_unit content = self->natural_main;
    if (a == 0 && self->space.available.at[a].kind == AVAILABLE_DEFINITE) {
        struct layout_unit room =
            MAX_OF(layout_unit_compare,
                   layout_unit_sub_sub(self->space.available.at[a].definite, self->c.metrics.edges.at[a]),
                   LAYOUT_UNIT_ZERO);
        content = MIN_OF(layout_unit_compare, content, room);
    }
    self->main = layout_used_inner(self, a, content);
    self->phase = (struct layout_phase){.kind = LAYOUT_PHASE_LINE};
}
