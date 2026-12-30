// layout/flex/src/resume.rs
#include "layout-flex.h"

static const struct length_value_x4 ZERO_MARGIN = {{
    {LENGTH_VALUE_PX, .px = 0},
    {LENGTH_VALUE_PX, .px = 0},
    {LENGTH_VALUE_PX, .px = 0},
    {LENGTH_VALUE_PX, .px = 0},
}};

// An `i64` that an `i32::try_from` accepts.
static bool resume_fits_i32(int64_t value) {
    return value >= INT32_MIN && value <= INT32_MAX;
}

// resume.rs:9-25
bool resume_column(const struct container *c, const struct style_box_style *s) {
    return s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
           && s->flex_direction == STYLE_FLEX_DIRECTION_COLUMN && s->flex_wrap == STYLE_FLEX_WRAP_NOWRAP
           && c->definite.at[0] && !c->inner.at[1].some && !c->metrics.max.at[1].some
           && layout_unit_raw(c->metrics.min.at[1]) == layout_unit_raw(c->metrics.edges.at[1])
           && !c->ratio_axis.some && !c->reverse.at[0] && !c->reverse.at[1]
           && !style_box_style_is_scroll_container(s)
           && (s->justify_content == STYLE_JUSTIFY_CONTENT_NORMAL
               || s->justify_content == STYLE_JUSTIFY_CONTENT_START
               || s->justify_content == STYLE_JUSTIFY_CONTENT_FLEX_START);
}

// resume.rs:27-39
bool resume_item(const struct style_box_style *s, const struct style_box_style *parent) {
    enum style_align_items align = style_box_style_alignment_in(s, parent);
    return (s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX
            || s->display == STYLE_DISPLAY_GRID)
           && s->position == STYLE_POSITION_STATIC && s->order == 0 && s->flex_grow == 0.0f
           && writing_equal(s->writing, parent->writing) && !s->flex_outset
           && length_value_x4_equal(&s->margin, &ZERO_MARGIN)
           && !(align == STYLE_ALIGN_ITEMS_BASELINE || align == STYLE_ALIGN_ITEMS_LAST_BASELINE);
}

// resume.rs:43-54
bool resume_contained(const struct fragment *f, const struct style_box_style *s, struct layout_unit x,
                      const struct container *c) {
    struct layout_rect r = fragment_overflow_for_parent(f, s);
    if (out_of_flows_deref(&f->out_of_flow).count != 0 || f->provisional.some
        || f->proof == HEIGHT_PROOF_UNPROVED)
        return false;
    if (layout_unit_raw(r.y) < 0)
        return false;
    if ((int64_t)layout_unit_raw(r.y) + layout_unit_raw(r.height) > layout_unit_raw(f->size.height))
        return false;
    int64_t left = layout_unit_raw(layout_unit_add_add(c->metrics.padding.left, c->metrics.border.left));
    if ((int64_t)layout_unit_raw(x) + layout_unit_raw(r.x) < left)
        return false;
    if (!c->inner.at[0].some)
        UNREACHABLE("a column's inner inline size is known when its children are contained");
    return (int64_t)layout_unit_raw(x) + layout_unit_raw(r.x) + layout_unit_raw(r.width)
           <= left + layout_unit_raw(c->inner.at[0].value);
}

// resume.rs:88-119
struct layout_flex_resume_resume_option layout_flex_resume_resume_new(struct child_resume ctx,
                                                                      const struct constraint_space *space) {
    // A refusal drops the saved list, which releases the fragments it holds.
    struct child_list list = ctx.children;
    const struct style_box_style *parent = ctx.tree->style(ctx.tree->self, ctx.node);
    struct container c = {};
    enum unit_diagnostic error;
    if (!container_new(parent, space, ctx.tree->calc_table(ctx.tree->self), &c, &error)) {
        child_list_drop(&list);
        return (struct layout_flex_resume_resume_option){};
    }
    if (!resume_column(&c, parent)) {
        child_list_drop(&list);
        return (struct layout_flex_resume_resume_option){};
    }
    struct node_key_list children = ctx.tree->children(ctx.tree->self, ctx.node);
    size_t list_len = child_list_len(&list);
    if (ctx.first > list_len) {
        child_list_drop(&list);
        return (struct layout_flex_resume_resume_option){};
    }
    size_t end = (size_t)children.count == list_len ? ctx.end : children.count;
    struct layout_unit top = layout_unit_add_add(c.metrics.padding.top, c.metrics.border.top);
    int64_t cursor = layout_unit_raw(top);
    if (ctx.first) {
        struct placed_child_option p = child_list_get(&list, ctx.first - 1);
        if (!p.some)
            UNREACHABLE("a resumed child list has the child before its first changed row");
        const struct fragment *f = fragment_arena_get(ctx.arena, p.value.fragment);
        cursor = (int64_t)layout_unit_raw(p.value.offset.y) + layout_unit_raw(f->size.height)
                 + layout_unit_raw(c.gap.at[1]);
    }
    return (struct layout_flex_resume_resume_option){true,
                                                     {
                                                         .list = list,
                                                         .first = ctx.first,
                                                         .end = end,
                                                         .rows = {},
                                                         .next = ctx.first,
                                                         .solved_index = 0,
                                                         .cursor = cursor,
                                                     }};
}

// resume.rs:125-161
struct bool_option layout_flex_resume_resume_check(struct layout_flex_resume_resume *self,
                                                   const struct step_context *ctx, const struct container *c,
                                                   struct source_order *solve) {
    size_t i = self->first + self->rows.count;
    if (i == self->end)
        return (struct bool_option){true, true};
    struct node_key_list children = ctx->tree->children(ctx->tree->self, ctx->node);
    if (i >= children.count)
        UNREACHABLE("a flex column's edited row is one of its children");
    struct node_key key = children.at[i];
    const struct style_box_style *s = ctx->tree->style(ctx->tree->self, key);
    const struct style_box_style *parent = ctx->tree->style(ctx->tree->self, ctx->node);
    if (!resume_item(s, parent))
        return (struct bool_option){};
    struct placed_child_option kept = {};
    struct fragment_id_option previous = step_context_previous_child(ctx, key);
    if (previous.some) {
        const struct fragment *f = fragment_arena_get(ctx->arena, previous.value);
        if (!c->inner.at[0].some)
            return (struct bool_option){};
        int64_t free = (int64_t)layout_unit_raw(c->inner.at[0].value) - layout_unit_raw(f->size.width);
        struct layout_unit x = geometry_unit(
            (int64_t)layout_unit_raw(c->metrics.padding.left) + layout_unit_raw(c->metrics.border.left)
            + alignment_cross_offset(style_box_style_alignment_in(s, parent), false, free));
        if (!resume_contained(f, s, x, c))
            return (struct bool_option){};
        kept =
            (struct placed_child_option){true, {.offset = {x, LAYOUT_UNIT_ZERO}, .fragment = previous.value}};
    } else {
        source_order_push_back(solve, key, self->end > i ? self->end - i : 0);
    }
    PUSH(&self->rows, kept);
    return (struct bool_option){true, false};
}

// resume.rs:164-196
struct bool_option layout_flex_resume_resume_place(struct layout_flex_resume_resume *self,
                                                   const struct step_context *ctx, const struct container *c,
                                                   const struct child_list *solved) {
    size_t i = self->next;
    if (i == ctx->tree->children(ctx->tree->self, ctx->node).count)
        return (struct bool_option){true, true};
    struct placed_child kept = {};
    if (i >= self->end) {
        struct placed_child_option p = child_list_get(&self->list, i);
        if (!p.some)
            return (struct bool_option){};
        if (self->cursor == layout_unit_raw(p.value.offset.y))
            return (struct bool_option){true, true};
        kept = p.value;
    } else {
        if (i - self->first >= self->rows.count)
            UNREACHABLE("a flex column's edited row was checked before it is placed");
        if (self->rows.at[i - self->first].some) {
            kept = self->rows.at[i - self->first].value;
        } else {
            struct placed_child_option p = child_list_get(solved, self->solved_index);
            if (!p.some)
                return (struct bool_option){};
            self->solved_index += 1;
            kept = p.value;
        }
    }
    int64_t height = layout_unit_raw(fragment_arena_get(ctx->arena, kept.fragment)->size.height);
    if (!resume_fits_i32(self->cursor))
        return (struct bool_option){};
    struct placed_child placed = kept;
    placed.offset.y = layout_unit_from_raw((int32_t)self->cursor);
    if (i < child_list_len(&self->list)) {
        child_list_replace(&self->list, ctx->arena, i, placed);
    } else {
        struct fragment_arena_ref_placed_child_pair pair = {ctx->arena, placed};
        child_list_extend(&self->list, LIST_OF(struct fragment_arena_ref_placed_child_pair_list, pair));
    }
    self->next = i + 1;
    self->cursor += height + layout_unit_raw(c->gap.at[1]);
    return (struct bool_option){true, false};
}

// resume.rs:198-223
struct child_list_layout_unit_baselines_triple_option layout_flex_resume_resume_finish(
    struct layout_flex_resume_resume *self, const struct step_context *ctx, const struct container *c) {
    struct layout_unit top = layout_unit_add_add(c->metrics.padding.top, c->metrics.border.top);
    size_t len = ctx->tree->children(ctx->tree->self, ctx->node).count;
    struct child_list children = self->list;
    struct baselines baselines = {};
    struct layout_unit height = LAYOUT_UNIT_ZERO;
    struct placed_child_option first = child_list_get(&children, 0);
    if (first.some) {
        const struct fragment *f = fragment_arena_get(ctx->arena, first.value.fragment);
        baselines.first = (struct layout_unit_option){
            true, layout_unit_add_add(first.value.offset.y,
                                      f->baselines.first.some ? f->baselines.first.value : f->size.height)};
        struct placed_child_option last_option = child_list_get(&children, len - 1);
        if (!last_option.some) {
            child_list_drop(&children);
            return (struct child_list_layout_unit_baselines_triple_option){};
        }
        struct placed_child last = last_option.value;
        const struct fragment *lf = fragment_arena_get(ctx->arena, last.fragment);
        struct layout_unit last_baseline =
            lf->baselines.last.some ? lf->baselines.last.value : lf->size.height;
        baselines.last = (struct layout_unit_option){true, layout_unit_add_add(last.offset.y, last_baseline)};
        int64_t bottom = (int64_t)layout_unit_raw(last.offset.y) + layout_unit_raw(lf->size.height);
        if (!resume_fits_i32(bottom + layout_unit_raw(c->metrics.edges.at[1]))) {
            child_list_drop(&children);
            return (struct child_list_layout_unit_baselines_triple_option){};
        }
        if (!resume_fits_i32(bottom - layout_unit_raw(top))) {
            child_list_drop(&children);
            return (struct child_list_layout_unit_baselines_triple_option){};
        }
        height = layout_unit_from_raw((int32_t)(bottom - layout_unit_raw(top)));
    }
    return (struct child_list_layout_unit_baselines_triple_option){true, {children, height, baselines}};
}
