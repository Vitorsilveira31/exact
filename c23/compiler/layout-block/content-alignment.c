// layout/block/src/content_alignment.rs
#include "layout-block.h"

// content_alignment.rs:23-33
struct content_alignment_alignment content_alignment_alignment_new(const struct style_box_style *style) {
    struct i32_option divisor = {};
    switch (style->align_content) {
    case STYLE_ALIGN_CONTENT_END:
    case STYLE_ALIGN_CONTENT_FLEX_END:
        divisor = (struct i32_option){.some = true, .value = 1};
        break;
    case STYLE_ALIGN_CONTENT_CENTER:
    case STYLE_ALIGN_CONTENT_SPACE_AROUND:
    case STYLE_ALIGN_CONTENT_SPACE_EVENLY:
        divisor = (struct i32_option){.some = true, .value = 2};
        break;
    default:
        break;
    }
    return (struct content_alignment_alignment){.divisor = divisor};
}

// content_alignment.rs:35-37
bool content_alignment_alignment_is_active(const struct content_alignment_alignment *self) {
    return self->divisor.some;
}

// content_alignment.rs:39-44
bool content_alignment_alignment_begin(struct content_alignment_alignment *self, struct layout_unit free) {
    struct layout_unit positive = MAX_OF(layout_unit_compare, free, LAYOUT_UNIT_ZERO);
    self->shift = LAYOUT_UNIT_ZERO;
    if (self->divisor.some)
        self->shift = layout_unit_from_raw(layout_unit_raw(positive) / self->divisor.value);
    return !layout_unit_equal(self->shift, LAYOUT_UNIT_ZERO);
}

// content_alignment.rs:46-99
bool content_alignment_alignment_step(struct content_alignment_alignment *self,
                                      struct measured_block_frame *f, const struct step_context *ctx) {
    struct layout_unit dy = self->shift;
    if (self->child < child_list_len(&f->children)) {
        struct placed_child placed = child_list_get(&f->children, self->child).value;
        // A box out of reach until now extends the scroll area, which moves by `dy` with the last of them.
        const struct style_box_style *owner = ctx->tree->style(ctx->tree->self, ctx->node);
        struct layout_size size = measured_block_frame_border_box_size(f, owner->writing);
        struct scroll_content *scroll = measured_block_frame_scroll_content_mut(f);
        if (scroll) {
            struct layout_rect port = style_box_style_scrollport(owner, size);
            port.y = layout_unit_sub_sub(port.y, dy);
            const struct fragment *fragment = fragment_arena_get(ctx->arena, placed.fragment);
            struct layout_rect overflow =
                fragment_overflow_for_parent(fragment, ctx->tree->style(ctx->tree->self, fragment->node));
            struct bool_x2 axes = writing_reversed_physical_axes(owner->writing);
            scroll_content_include_reachable(scroll, overflow, placed.offset, port, axes);
        }
        placed.offset.y = layout_unit_add_add(placed.offset.y, dy);
        *child_list_index_mut(&f->children, self->child) = placed.offset;
        self->child++;
    } else if (f->extras && self->positioned < f->extras->pending_oof.count) {
        struct out_of_flow *entry = &f->extras->pending_oof.at[self->positioned];
        self->positioned++;
        entry->static_position.y = layout_unit_add_add(entry->static_position.y, dy);
        if (entry->containing_block.some)
            entry->containing_block.value.padding_box.y =
                layout_unit_add_add(entry->containing_block.value.padding_box.y, dy);
    } else if (f->lines && f->lines->shift_one(f->lines->self, &self->line, &self->coordinate, dy)) {
        // One line, glyph or atomic coordinate.
    } else {
        if (f->baselines.first.some)
            f->baselines.first.value = layout_unit_add_add(f->baselines.first.value, dy);
        if (f->baselines.last.some)
            f->baselines.last.value = layout_unit_add_add(f->baselines.last.value, dy);
        struct layout_unit bottom =
            layout_unit_add_add(layout_unit_add_add(f->overflow.y, f->overflow.height), dy);
        f->overflow.y = MIN_OF(layout_unit_compare, layout_unit_add_add(f->overflow.y, dy), LAYOUT_UNIT_ZERO);
        f->overflow.height = layout_unit_sub_sub(bottom, f->overflow.y);
        struct scroll_content *scroll = measured_block_frame_scroll_content_mut(f);
        if (scroll)
            scroll_content_shift_block(scroll, dy);
        return true;
    }
    return false;
}
