// text/engine/src/lines/paint/alignment.rs
#include "../../text.h"

// alignment.rs:13-15
double alignment_extent_height(struct alignment_extent self) {
    return self.above + self.below;
}

// alignment.rs:17-20
void alignment_extent_include(struct alignment_extent *self, struct alignment_extent other, double down) {
    self->above = fmax(self->above, other.above - down);
    self->below = fmax(self->below, other.below + down);
}

// alignment.rs:22-30
void alignment_extent_grow(struct alignment_extent *self, struct alignment_extent required,
                           struct style_vertical_align align) {
    if (alignment_extent_height(required) > alignment_extent_height(*self)) {
        switch (align.kind) {
        case STYLE_VERTICAL_ALIGN_TOP:
            self->below = alignment_extent_height(required) - self->above;
            break;
        case STYLE_VERTICAL_ALIGN_BOTTOM:
            self->above = alignment_extent_height(required) - self->below;
            break;
        default:
            UNREACHABLE("internal error: entered unreachable code");
        }
    }
}

// alignment.rs:47-52
struct attachment attachment_default(void) {
    return (struct attachment){.group = 0, .relative = {.kind = ALIGNMENT_RELATIVE_BASELINE, .baseline = 0.}};
}

// alignment.rs:69-76
void alignment_group_require(struct alignment_group *self, struct alignment_extent extent,
                             struct style_vertical_align align) {
    if (!self->required.some
        || alignment_extent_height(extent) > alignment_extent_height(self->required.value.first))
        self->required = (struct alignment_extent_style_vertical_align_pair_option){true, {extent, align}};
}

// alignment.rs:78-82
void alignment_group_finish(struct alignment_group *self) {
    if (self->required.some)
        alignment_extent_grow(&self->extent, self->required.value.first, self->required.value.second);
}

// alignment.rs:110-114
struct alignment_alignment alignment_alignment_new(struct prepared_ref p, struct size_range cells) {
    struct alignment_alignment a = {};
    alignment_alignment_reset(&a, p, cells);
    return a;
}

// alignment.rs:116-136
void alignment_alignment_reset(struct alignment_alignment *self, struct prepared_ref p,
                               struct size_range cells) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    self->groups.count = 0;
    PUSH(&self->groups, ((struct alignment_group){
                            .inline_ = {},
                            .style = 0,
                            .font = core->strut,
                            .extent = paint_extents(core->strut, &core->styles->at[0]),
                            .parent = 0,
                            .anchor = 0,
                            .required = {},
                            .attachment = attachment_default(),
                            .down = 0.,
                        }));
    self->active.count = 0;
    PUSH(&self->active, 0);
    self->opening.count = 0;
    self->cell = cells.start;
    self->end = cells.end;
    self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_CELLS};
    self->shifted = false;
}

// The cell order gives a stack walk over the clipped inline tree.
// Each step visits one cell or one box.
// alignment.rs:140-208
bool alignment_alignment_step(struct alignment_alignment *self, struct prepared_ref p, size_t start,
                              struct paint_slot_list *slots) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    size_t *last = LAST(self->active);
    size_t group = last ? *last : 0;
    struct size_option current = self->groups.at[group].inline_;
    switch (self->phase.kind) {
    case ALIGNMENT_PHASE_CELLS:
        if (current.some
            && (self->cell == self->end
                || self->cell >= core->itemization.boxes.at[current.value].cells.end)) {
            alignment_alignment_close(self, p, group);
            POP(&self->active);
        } else if (self->cell == self->end) {
            alignment_group_finish(&self->groups.at[0]);
            self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_RESOLVE, .resolve = 1};
        } else {
            struct size_option target = itemization_context(&core->itemization, self->cell);
            if (size_option_equal(target, current)) {
                struct paint_slot *slot = &slots->at[self->cell - start];
                if (slot->measured)
                    slot->attachment = alignment_alignment_attach(self, p, group, slot->extent, slot->align,
                                                                  slot->line_height);
                self->cell += 1;
            } else {
                self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_PARENTS, .parents = target};
            }
        }
        break;
    case ALIGNMENT_PHASE_PARENTS:
        if (self->phase.parents.some && !size_option_equal(self->phase.parents, current)) {
            size_t i = self->phase.parents.value;
            PUSH(&self->opening, i);
            self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_PARENTS,
                                                   .parents = core->itemization.boxes.at[i].parent};
        } else {
            self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_OPEN};
        }
        break;
    case ALIGNMENT_PHASE_OPEN: {
        size_t *opened = POP(&self->opening);
        if (opened) {
            size_t i = *opened;
            const struct itemize_inline_box *bx = &core->itemization.boxes.at[i];
            struct font_metrics font = prepared_core_style_font(core, bx->style);
            size_t next = self->groups.count;
            bool top_or_bottom =
                bx->align.kind == STYLE_VERTICAL_ALIGN_TOP || bx->align.kind == STYLE_VERTICAL_ALIGN_BOTTOM;
            struct alignment_group g = {
                .inline_ = {true, i},
                .style = bx->style,
                .font = font,
                .extent = paint_extents(font, &core->styles->at[bx->style]),
                .parent = group,
                .anchor = top_or_bottom ? next : self->groups.at[group].anchor,
                .required = {},
                .attachment = attachment_default(),
                .down = 0.,
            };
            PUSH(&self->groups, g);
            PUSH(&self->active, next);
        } else {
            self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_CELLS};
        }
        break;
    }
    case ALIGNMENT_PHASE_RESOLVE: {
        size_t i = self->phase.resolve;
        if (i == self->groups.count)
            return true;
        self->groups.at[i].down = alignment_alignment_offset(self, self->groups.at[i].attachment);
        self->phase = (struct alignment_phase){.kind = ALIGNMENT_PHASE_RESOLVE, .resolve = i + 1};
        break;
    }
    }
    return false;
}

// alignment.rs:210-220
void alignment_alignment_close(struct alignment_alignment *self, struct prepared_ref p, size_t i) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    struct alignment_group *group = &self->groups.at[i];
    alignment_group_finish(group);
    struct style_vertical_align align = core->itemization.boxes.at[group->inline_.value].align;
    size_t parent = group->parent;
    struct alignment_extent extent = group->extent;
    double line_height = lines_height(group->font, &core->styles->at[group->style]);
    self->groups.at[i].attachment = alignment_alignment_attach(self, p, parent, extent, align, line_height);
}

// alignment.rs:222-284
struct attachment alignment_alignment_attach(struct alignment_alignment *self, struct prepared_ref p,
                                             size_t parent, struct alignment_extent extent,
                                             struct style_vertical_align align, double line_height) {
    const struct prepared_core *core = prepared_ref_deref(&p);
    self->shifted |= align.kind != STYLE_VERTICAL_ALIGN_BASELINE;
    struct alignment_group *g = &self->groups.at[parent];
    struct layout_unit font_size = lines_unit((double)core->styles->at[g->style].font.size, ROUNDING_TRUNC);
    double relative = 0.;
    switch (align.kind) {
    case STYLE_VERTICAL_ALIGN_TOP:
    case STYLE_VERTICAL_ALIGN_BOTTOM: {
        size_t anchor = g->anchor;
        alignment_group_require(&self->groups.at[anchor], extent, align);
        return (struct attachment){
            .group = anchor,
            .relative =
                align.kind == STYLE_VERTICAL_ALIGN_TOP
                    ? (struct alignment_relative){.kind = ALIGNMENT_RELATIVE_TOP, .top = extent.above}
                    : (struct alignment_relative){.kind = ALIGNMENT_RELATIVE_BOTTOM, .bottom = extent.below},
        };
    }
    case STYLE_VERTICAL_ALIGN_SUB:
        relative = layout_unit_to_f64(layout_unit_from_raw(layout_unit_raw(font_size) / 5 + 64));
        break;
    case STYLE_VERTICAL_ALIGN_SUPER:
        relative = -layout_unit_to_f64(layout_unit_from_raw(layout_unit_raw(font_size) / 3 + 64));
        break;
    case STYLE_VERTICAL_ALIGN_MIDDLE:
        relative = layout_unit_to_f64(lines_unit((extent.above - extent.below) * 0.5, ROUNDING_TRUNC))
                   - layout_unit_to_f64(lines_unit((double)g->font.x_height * 0.5, ROUNDING_NEAREST_AWAY));
        break;
    case STYLE_VERTICAL_ALIGN_TEXT_TOP:
        relative = extent.above - (double)g->font.ascent;
        break;
    case STYLE_VERTICAL_ALIGN_TEXT_BOTTOM:
        relative = (double)g->font.descent - extent.below;
        break;
    case STYLE_VERTICAL_ALIGN_LENGTH:
        if (align.length.kind == LENGTH_VALUE_PX) {
            relative = -layout_unit_to_f64(lines_unit((double)align.length.px, ROUNDING_TRUNC));
        } else if (align.length.kind == LENGTH_VALUE_PERCENT) {
            relative =
                -layout_unit_to_f64(lines_unit((double)align.length.percent * line_height, ROUNDING_TRUNC));
        } else {
            // An authored percentage or a `calc()` of the element's own used
            // line height (CSS 2 §10.8.1), by the shared length resolver.
            struct calc_table table = {};
            struct length_value value = align.length;
            if (value.kind == LENGTH_VALUE_CALC)
                value = (struct length_value){
                    .kind = LENGTH_VALUE_CALC,
                    .calc = calc_table_insert(&table, p.settings.vertical_calc.at[value.calc.value]),
                };
            struct layout_unit basis = lines_unit(line_height, ROUNDING_TRUNC);
            struct layout_unit_option resolved = {};
            enum unit_diagnostic error;
            bool ok =
                resolve_length(value, (struct layout_unit_option){true, basis}, &table, &resolved, &error);
            struct layout_unit length = ok && resolved.some ? resolved.value : (struct layout_unit){};
            relative = -layout_unit_to_f64(length);
        }
        break;
    case STYLE_VERTICAL_ALIGN_BASELINE:
        relative = 0.;
        break;
    }
    alignment_extent_include(&g->extent, extent, relative);
    return (struct attachment){.group = parent,
                               .relative = {.kind = ALIGNMENT_RELATIVE_BASELINE, .baseline = relative}};
}

// alignment.rs:286-288
struct alignment_extent alignment_alignment_extent(const struct alignment_alignment *self) {
    return self->groups.at[0].extent;
}

// alignment.rs:290-298
double alignment_alignment_offset(const struct alignment_alignment *self, struct attachment at) {
    const struct alignment_group *group = &self->groups.at[at.group];
    double relative = 0.;
    switch (at.relative.kind) {
    case ALIGNMENT_RELATIVE_BASELINE:
        relative = at.relative.baseline;
        break;
    case ALIGNMENT_RELATIVE_TOP:
        relative = at.relative.top - group->extent.above;
        break;
    case ALIGNMENT_RELATIVE_BOTTOM:
        relative = group->extent.below - at.relative.bottom;
        break;
    }
    return group->down + relative;
}

// Orders the inline box of a group against `Some(inline_)`, as `Option` orders them: `None` first.
static int alignment_inline_order(struct size_option key, size_t inline_) {
    if (!key.some)
        return -1;
    return key.value < inline_ ? -1 : key.value > inline_;
}

// alignment.rs:300-305
double alignment_alignment_box_offset(const struct alignment_alignment *self, size_t inline_) {
    // `groups[1..].binary_search_by_key(&Some(inline), …)` with the search of the standard library.
    const struct alignment_group *groups = self->groups.at + 1;
    size_t size = self->groups.count - 1;
    if (!size)
        UNREACHABLE("missing inline group");
    size_t base = 0;
    while (size > 1) {
        size_t half = size / 2;
        size_t mid = base + half;
        base = alignment_inline_order(groups[mid].inline_, inline_) > 0 ? base : mid;
        size -= half;
    }
    if (alignment_inline_order(groups[base].inline_, inline_) != 0)
        UNREACHABLE("missing inline group");
    return self->groups.at[base + 1].down;
}
