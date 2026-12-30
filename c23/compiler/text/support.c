// Copies, equality and order of the types of text.h.
#include "text.h"

struct checkpoint checkpoint_clone(const struct checkpoint *x) {
    return *x;
}
bool checkpoint_equal(const struct checkpoint *a, const struct checkpoint *b) {
    return a->byte == b->byte && a->base == b->base && a->strong == b->strong && a->level == b->level && a->resolved == b->resolved;
}
int checkpoint_compare(const struct checkpoint *a, const struct checkpoint *b) {
    int order = (a->byte > b->byte) - (a->byte < b->byte);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = (a->strong > b->strong) - (a->strong < b->strong);
    if (!order) order = (a->level > b->level) - (a->level < b->level);
    return order ? order : (a->resolved > b->resolved) - (a->resolved < b->resolved);
}
struct checkpoint_list checkpoint_list_clone(struct checkpoint_list x) {
    struct checkpoint_list copy = COPY(x);
    return copy;
}
bool checkpoint_list_equal(struct checkpoint_list a, struct checkpoint_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(checkpoint_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int checkpoint_list_compare(struct checkpoint_list a, struct checkpoint_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = checkpoint_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct bidi_paragraph bidi_paragraph_clone(const struct bidi_paragraph *x) {
    struct bidi_paragraph copy = *x;
    copy.original = bidi_class_list_clone(copy.original);
    copy.classes = bidi_class_list_clone(copy.classes);
    copy.levels = u8_option_list_clone(copy.levels);
    copy.checkpoints = checkpoint_list_clone(copy.checkpoints);
    return copy;
}
bool bidi_paragraph_equal(const struct bidi_paragraph *a, const struct bidi_paragraph *b) {
    return a->base == b->base && bidi_class_list_equal(a->original, b->original) && bidi_class_list_equal(a->classes, b->classes) && u8_option_list_equal(a->levels, b->levels) && checkpoint_list_equal(a->checkpoints, b->checkpoints);
}
int bidi_paragraph_compare(const struct bidi_paragraph *a, const struct bidi_paragraph *b) {
    int order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = bidi_class_list_compare(a->original, b->original);
    if (!order) order = bidi_class_list_compare(a->classes, b->classes);
    if (!order) order = u8_option_list_compare(a->levels, b->levels);
    return order ? order : checkpoint_list_compare(a->checkpoints, b->checkpoints);
}
struct visual_line visual_line_clone(const struct visual_line *x) {
    struct visual_line copy = *x;
    copy.levels = u8_option_list_clone(copy.levels);
    copy.order = size_list_clone(copy.order);
    return copy;
}
bool visual_line_equal(const struct visual_line *a, const struct visual_line *b) {
    return u8_option_list_equal(a->levels, b->levels) && size_list_equal(a->order, b->order);
}
int visual_line_compare(const struct visual_line *a, const struct visual_line *b) {
    int order = u8_option_list_compare(a->levels, b->levels);
    return order ? order : size_list_compare(a->order, b->order);
}
struct visual_phase visual_phase_clone(const struct visual_phase *x) {
    return *x;
}
bool visual_phase_equal(const struct visual_phase *a, const struct visual_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case VISUAL_PHASE_EXTEND_RUN:
        return a->extend_run.start == b->extend_run.start;
    case VISUAL_PHASE_REVERSE_RUN:
        return a->reverse_run.left == b->reverse_run.left && a->reverse_run.right == b->reverse_run.right && a->reverse_run.next == b->reverse_run.next;
    default:
        return true;
    }
}
int visual_phase_compare(const struct visual_phase *a, const struct visual_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case VISUAL_PHASE_EXTEND_RUN: {
        return (a->extend_run.start > b->extend_run.start) - (a->extend_run.start < b->extend_run.start);
    }
    case VISUAL_PHASE_REVERSE_RUN: {
        int order = (a->reverse_run.left > b->reverse_run.left) - (a->reverse_run.left < b->reverse_run.left);
        if (!order) order = (a->reverse_run.right > b->reverse_run.right) - (a->reverse_run.right < b->reverse_run.right);
        return order ? order : (a->reverse_run.next > b->reverse_run.next) - (a->reverse_run.next < b->reverse_run.next);
    }
    default:
        return 0;
    }
}
struct visual_order visual_order_clone(const struct visual_order *x) {
    struct visual_order copy = *x;
    copy.result = visual_line_clone(&copy.result);
    return copy;
}
bool visual_order_equal(const struct visual_order *a, const struct visual_order *b) {
    return size_range_equal(a->range, b->range) && a->base == b->base && size_u8_pair_option_equal(a->hyphen, b->hyphen) && a->reset == b->reset && a->keep_spaces == b->keep_spaces && a->level == b->level && a->lowest_odd == b->lowest_odd && visual_phase_equal(&a->phase, &b->phase) && a->cursor == b->cursor && a->paint_positions == b->paint_positions && a->beside_next == b->beside_next && a->places == b->places && size_bool_pair_option_equal(a->seek, b->seek) && visual_line_equal(&a->result, &b->result);
}
int visual_order_compare(const struct visual_order *a, const struct visual_order *b) {
    int order = size_range_compare(a->range, b->range);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = size_u8_pair_option_compare(a->hyphen, b->hyphen);
    if (!order) order = (a->reset > b->reset) - (a->reset < b->reset);
    if (!order) order = (a->keep_spaces > b->keep_spaces) - (a->keep_spaces < b->keep_spaces);
    if (!order) order = (a->level > b->level) - (a->level < b->level);
    if (!order) order = (a->lowest_odd > b->lowest_odd) - (a->lowest_odd < b->lowest_odd);
    if (!order) order = visual_phase_compare(&a->phase, &b->phase);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = (a->paint_positions > b->paint_positions) - (a->paint_positions < b->paint_positions);
    if (!order) order = (a->beside_next > b->beside_next) - (a->beside_next < b->beside_next);
    if (!order) order = (a->places > b->places) - (a->places < b->places);
    if (!order) order = size_bool_pair_option_compare(a->seek, b->seek);
    return order ? order : visual_line_compare(&a->result, &b->result);
}
struct bidi_status bidi_status_clone(struct bidi_status x) {
    return x;
}
bool bidi_status_equal(struct bidi_status a, struct bidi_status b) {
    return a.level == b.level && bidi_class_option_equal(a.override_dir, b.override_dir) && a.isolate == b.isolate;
}
int bidi_status_compare(struct bidi_status a, struct bidi_status b) {
    int order = (a.level > b.level) - (a.level < b.level);
    if (!order) order = bidi_class_option_compare(a.override_dir, b.override_dir);
    return order ? order : (a.isolate > b.isolate) - (a.isolate < b.isolate);
}
struct items_item_kind items_item_kind_clone(const struct items_item_kind *x) {
    return *x;
}
bool items_item_kind_equal(const struct items_item_kind *a, const struct items_item_kind *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ITEMS_ITEM_KIND_INLINE_BOX_START:
        return node_key_equal(a->inline_box_start.node, b->inline_box_start.node) && a->inline_box_start.direction == b->inline_box_start.direction && a->inline_box_start.continuation == b->inline_box_start.continuation && layout_unit_equal(a->inline_box_start.padding_start, b->inline_box_start.padding_start) && layout_unit_equal(a->inline_box_start.border_start, b->inline_box_start.border_start) && layout_unit_equal(a->inline_box_start.margin_start, b->inline_box_start.margin_start) && style_vertical_align_equal(a->inline_box_start.vertical_align, b->inline_box_start.vertical_align) && a->inline_box_start.paint_only == b->inline_box_start.paint_only;
    case ITEMS_ITEM_KIND_INLINE_BOX_END:
        return node_key_equal(a->inline_box_end.node, b->inline_box_end.node) && layout_unit_equal(a->inline_box_end.padding_end, b->inline_box_end.padding_end) && layout_unit_equal(a->inline_box_end.border_end, b->inline_box_end.border_end) && layout_unit_equal(a->inline_box_end.margin_end, b->inline_box_end.margin_end);
    case ITEMS_ITEM_KIND_EMPTY_INLINE:
        return a->empty_inline.decorated == b->empty_inline.decorated;
    case ITEMS_ITEM_KIND_ATOMIC_INLINE:
        return node_key_equal(a->atomic_inline.node, b->atomic_inline.node) && layout_unit_equal(a->atomic_inline.width, b->atomic_inline.width) && layout_unit_equal(a->atomic_inline.height, b->atomic_inline.height) && layout_unit_equal(a->atomic_inline.baseline, b->atomic_inline.baseline) && style_vertical_align_equal(a->atomic_inline.vertical_align, b->atomic_inline.vertical_align) && a->atomic_inline.out_of_flow == b->atomic_inline.out_of_flow;
    case ITEMS_ITEM_KIND_BIDI_CONTROL:
        return a->bidi_control == b->bidi_control;
    default:
        return true;
    }
}
int items_item_kind_compare(const struct items_item_kind *a, const struct items_item_kind *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ITEMS_ITEM_KIND_INLINE_BOX_START: {
        int order = node_key_compare(a->inline_box_start.node, b->inline_box_start.node);
        if (!order) order = (a->inline_box_start.direction > b->inline_box_start.direction) - (a->inline_box_start.direction < b->inline_box_start.direction);
        if (!order) order = (a->inline_box_start.continuation > b->inline_box_start.continuation) - (a->inline_box_start.continuation < b->inline_box_start.continuation);
        if (!order) order = layout_unit_compare(a->inline_box_start.padding_start, b->inline_box_start.padding_start);
        if (!order) order = layout_unit_compare(a->inline_box_start.border_start, b->inline_box_start.border_start);
        if (!order) order = layout_unit_compare(a->inline_box_start.margin_start, b->inline_box_start.margin_start);
        if (!order) order = style_vertical_align_compare(a->inline_box_start.vertical_align, b->inline_box_start.vertical_align);
        return order ? order : (a->inline_box_start.paint_only > b->inline_box_start.paint_only) - (a->inline_box_start.paint_only < b->inline_box_start.paint_only);
    }
    case ITEMS_ITEM_KIND_INLINE_BOX_END: {
        int order = node_key_compare(a->inline_box_end.node, b->inline_box_end.node);
        if (!order) order = layout_unit_compare(a->inline_box_end.padding_end, b->inline_box_end.padding_end);
        if (!order) order = layout_unit_compare(a->inline_box_end.border_end, b->inline_box_end.border_end);
        return order ? order : layout_unit_compare(a->inline_box_end.margin_end, b->inline_box_end.margin_end);
    }
    case ITEMS_ITEM_KIND_EMPTY_INLINE: {
        return (a->empty_inline.decorated > b->empty_inline.decorated) - (a->empty_inline.decorated < b->empty_inline.decorated);
    }
    case ITEMS_ITEM_KIND_ATOMIC_INLINE: {
        int order = node_key_compare(a->atomic_inline.node, b->atomic_inline.node);
        if (!order) order = layout_unit_compare(a->atomic_inline.width, b->atomic_inline.width);
        if (!order) order = layout_unit_compare(a->atomic_inline.height, b->atomic_inline.height);
        if (!order) order = layout_unit_compare(a->atomic_inline.baseline, b->atomic_inline.baseline);
        if (!order) order = style_vertical_align_compare(a->atomic_inline.vertical_align, b->atomic_inline.vertical_align);
        return order ? order : (a->atomic_inline.out_of_flow > b->atomic_inline.out_of_flow) - (a->atomic_inline.out_of_flow < b->atomic_inline.out_of_flow);
    }
    case ITEMS_ITEM_KIND_BIDI_CONTROL: {
        return (a->bidi_control > b->bidi_control) - (a->bidi_control < b->bidi_control);
    }
    default:
        return 0;
    }
}
struct items_item_kind_option items_item_kind_option_clone(struct items_item_kind_option x) {
    return x;
}
bool items_item_kind_option_equal(struct items_item_kind_option a, struct items_item_kind_option b) {
    return a.some == b.some && (!a.some || items_item_kind_equal(&a.value, &b.value));
}
int items_item_kind_option_compare(struct items_item_kind_option a, struct items_item_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return items_item_kind_compare(&a.value, &b.value);
}
struct text_source_piece text_source_piece_clone(const struct text_source_piece *x) {
    return *x;
}
bool text_source_piece_equal(const struct text_source_piece *a, const struct text_source_piece *b) {
    return size_range_equal(a->source, b->source) && a->style == b->style && items_item_kind_option_equal(a->marker, b->marker);
}
int text_source_piece_compare(const struct text_source_piece *a, const struct text_source_piece *b) {
    int order = size_range_compare(a->source, b->source);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    return order ? order : items_item_kind_option_compare(a->marker, b->marker);
}
struct grapheme_bounds grapheme_bounds_clone(const struct grapheme_bounds *x) {
    struct grapheme_bounds copy = *x;
    switch (copy.kind) {
    case GRAPHEME_BOUNDS_EXPLICIT:
        copy.explicit = size_list_clone(copy.explicit);
        break;
    default:
        break;
    }
    return copy;
}
bool grapheme_bounds_equal(const struct grapheme_bounds *a, const struct grapheme_bounds *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GRAPHEME_BOUNDS_EVERY_BYTE:
        return a->every_byte == b->every_byte;
    case GRAPHEME_BOUNDS_EXPLICIT:
        return size_list_equal(a->explicit, b->explicit);
    default:
        return true;
    }
}
int grapheme_bounds_compare(const struct grapheme_bounds *a, const struct grapheme_bounds *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GRAPHEME_BOUNDS_EVERY_BYTE: {
        return (a->every_byte > b->every_byte) - (a->every_byte < b->every_byte);
    }
    case GRAPHEME_BOUNDS_EXPLICIT: {
        return size_list_compare(a->explicit, b->explicit);
    }
    default:
        return 0;
    }
}
struct itemize_run itemize_run_clone(const struct itemize_run *x) {
    return *x;
}
bool itemize_run_equal(const struct itemize_run *a, const struct itemize_run *b) {
    return size_range_equal(a->bytes, b->bytes) && bidi_level_equal(a->level, b->level) && a->script == b->script && font_instance_equal(a->font, b->font) && a->style == b->style;
}
int itemize_run_compare(const struct itemize_run *a, const struct itemize_run *b) {
    int order = size_range_compare(a->bytes, b->bytes);
    if (!order) order = bidi_level_compare(a->level, b->level);
    if (!order) order = (a->script > b->script) - (a->script < b->script);
    if (!order) order = font_instance_compare(a->font, b->font);
    return order ? order : (a->style > b->style) - (a->style < b->style);
}
struct itemize_run_list itemize_run_list_clone(struct itemize_run_list x) {
    struct itemize_run_list copy = COPY(x);
    return copy;
}
bool itemize_run_list_equal(struct itemize_run_list a, struct itemize_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(itemize_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int itemize_run_list_compare(struct itemize_run_list a, struct itemize_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = itemize_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct itemize_edge_list itemize_edge_list_clone(struct itemize_edge_list x) {
    struct itemize_edge_list copy = COPY(x);
    return copy;
}
bool itemize_edge_list_equal(struct itemize_edge_list a, struct itemize_edge_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(itemize_edge_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int itemize_edge_list_compare(struct itemize_edge_list a, struct itemize_edge_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = itemize_edge_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct itemize_inline_box_list itemize_inline_box_list_clone(struct itemize_inline_box_list x) {
    struct itemize_inline_box_list copy = COPY(x);
    return copy;
}
bool itemize_inline_box_list_equal(struct itemize_inline_box_list a, struct itemize_inline_box_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(itemize_inline_box_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int itemize_inline_box_list_compare(struct itemize_inline_box_list a, struct itemize_inline_box_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = itemize_inline_box_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct itemization itemization_clone(const struct itemization *x) {
    struct itemization copy = *x;
    copy.runs = itemize_run_list_clone(copy.runs);
    copy.edges = itemize_edge_list_clone(copy.edges);
    copy.boxes = itemize_inline_box_list_clone(copy.boxes);
    copy.contexts = size_option_list_clone(copy.contexts);
    return copy;
}
bool itemization_equal(const struct itemization *a, const struct itemization *b) {
    return itemize_run_list_equal(a->runs, b->runs) && a->committed_through == b->committed_through && itemize_edge_list_equal(a->edges, b->edges) && itemize_inline_box_list_equal(a->boxes, b->boxes) && size_option_list_equal(a->contexts, b->contexts);
}
int itemization_compare(const struct itemization *a, const struct itemization *b) {
    int order = itemize_run_list_compare(a->runs, b->runs);
    if (!order) order = (a->committed_through > b->committed_through) - (a->committed_through < b->committed_through);
    if (!order) order = itemize_edge_list_compare(a->edges, b->edges);
    if (!order) order = itemize_inline_box_list_compare(a->boxes, b->boxes);
    return order ? order : size_option_list_compare(a->contexts, b->contexts);
}
struct inline_edge inline_edge_clone(struct inline_edge x) {
    return x;
}
bool inline_edge_equal(struct inline_edge a, struct inline_edge b) {
    return layout_unit_equal(a.decoration, b.decoration) && layout_unit_equal(a.margin, b.margin);
}
int inline_edge_compare(struct inline_edge a, struct inline_edge b) {
    int order = layout_unit_compare(a.decoration, b.decoration);
    return order ? order : layout_unit_compare(a.margin, b.margin);
}
struct inline_edge_x2 inline_edge_x2_clone(const struct inline_edge_x2 *x) {
    return *x;
}
bool inline_edge_x2_equal(const struct inline_edge_x2 *a, const struct inline_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(inline_edge_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int inline_edge_x2_compare(const struct inline_edge_x2 *a, const struct inline_edge_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = inline_edge_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct itemize_inline_box itemize_inline_box_clone(const struct itemize_inline_box *x) {
    return *x;
}
bool itemize_inline_box_equal(const struct itemize_inline_box *a, const struct itemize_inline_box *b) {
    return size_option_equal(a->parent, b->parent) && node_key_equal(a->node, b->node) && style_vertical_align_equal(a->align, b->align) && a->style == b->style && a->direction == b->direction && size_range_equal(a->cells, b->cells) && bool_x2_equal(&a->boundaries, &b->boundaries) && inline_edge_x2_equal(&a->edges, &b->edges) && a->culled == b->culled;
}
int itemize_inline_box_compare(const struct itemize_inline_box *a, const struct itemize_inline_box *b) {
    int order = size_option_compare(a->parent, b->parent);
    if (!order) order = node_key_compare(a->node, b->node);
    if (!order) order = style_vertical_align_compare(a->align, b->align);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = size_range_compare(a->cells, b->cells);
    if (!order) order = bool_x2_compare(&a->boundaries, &b->boundaries);
    if (!order) order = inline_edge_x2_compare(&a->edges, &b->edges);
    return order ? order : (a->culled > b->culled) - (a->culled < b->culled);
}
struct itemize_edge itemize_edge_clone(struct itemize_edge x) {
    return x;
}
bool itemize_edge_equal(struct itemize_edge a, struct itemize_edge b) {
    return a.byte == b.byte && a.start == b.start && a.width == b.width && a.split == b.split;
}
int itemize_edge_compare(struct itemize_edge a, struct itemize_edge b) {
    int order = (a.byte > b.byte) - (a.byte < b.byte);
    if (!order) order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.split > b.split) - (a.split < b.split);
}
struct work_parts_scalar_size_size_option_triple work_parts_scalar_size_size_option_triple_clone(const struct work_parts_scalar_size_size_option_triple *x) {
    struct work_parts_scalar_size_size_option_triple copy = *x;
    copy.full = scalar_size_size_option_triple_list_list_clone(copy.full);
    copy.last = scalar_size_size_option_triple_list_clone(copy.last);
    return copy;
}
bool work_parts_scalar_size_size_option_triple_equal(const struct work_parts_scalar_size_size_option_triple *a, const struct work_parts_scalar_size_size_option_triple *b) {
    return scalar_size_size_option_triple_list_list_equal(a->full, b->full) && scalar_size_size_option_triple_list_equal(a->last, b->last);
}
int work_parts_scalar_size_size_option_triple_compare(const struct work_parts_scalar_size_size_option_triple *a, const struct work_parts_scalar_size_size_option_triple *b) {
    int order = scalar_size_size_option_triple_list_list_compare(a->full, b->full);
    return order ? order : scalar_size_size_option_triple_list_compare(a->last, b->last);
}
struct open open_clone(const struct open *x) {
    struct open copy = *x;
    copy.stack = work_parts_scalar_size_size_option_triple_clone(&copy.stack);
    copy.innermost = scalar_size_map_clone(copy.innermost);
    return copy;
}
bool open_equal(const struct open *a, const struct open *b) {
    return work_parts_scalar_size_size_option_triple_equal(&a->stack, &b->stack) && scalar_size_map_equal(a->innermost, b->innermost);
}
int open_compare(const struct open *a, const struct open *b) {
    int order = work_parts_scalar_size_size_option_triple_compare(&a->stack, &b->stack);
    return order ? order : scalar_size_map_compare(a->innermost, b->innermost);
}
struct open open_default(void) {
    return (struct open){.stack = work_parts_scalar_size_size_option_triple_default()};
}
struct script_set script_set_clone(const struct script_set *x) {
    struct script_set copy = *x;
    switch (copy.kind) {
    case SCRIPT_SET_MANY:
        copy.many = gen_script_script_list_clone(copy.many);
        break;
    default:
        break;
    }
    return copy;
}
bool script_set_equal(const struct script_set *a, const struct script_set *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCRIPT_SET_ONE:
        return a->one == b->one;
    case SCRIPT_SET_MANY:
        return gen_script_script_list_equal(a->many, b->many);
    default:
        return true;
    }
}
int script_set_compare(const struct script_set *a, const struct script_set *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCRIPT_SET_ONE: {
        return (a->one > b->one) - (a->one < b->one);
    }
    case SCRIPT_SET_MANY: {
        return gen_script_script_list_compare(a->many, b->many);
    }
    default:
        return 0;
    }
}
struct scripts scripts_clone(const struct scripts *x) {
    struct scripts copy = *x;
    switch (copy.kind) {
    case SCRIPTS_PER_CELL:
        copy.per_cell = gen_script_script_list_clone(copy.per_cell);
        break;
    default:
        break;
    }
    return copy;
}
bool scripts_equal(const struct scripts *a, const struct scripts *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SCRIPTS_UNIFORM:
        return a->uniform == b->uniform;
    case SCRIPTS_PER_CELL:
        return gen_script_script_list_equal(a->per_cell, b->per_cell);
    default:
        return true;
    }
}
int scripts_compare(const struct scripts *a, const struct scripts *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SCRIPTS_UNIFORM: {
        return (a->uniform > b->uniform) - (a->uniform < b->uniform);
    }
    case SCRIPTS_PER_CELL: {
        return gen_script_script_list_compare(a->per_cell, b->per_cell);
    }
    default:
        return 0;
    }
}
struct items_item items_item_clone(const struct items_item *x) {
    return *x;
}
bool items_item_equal(const struct items_item *a, const struct items_item *b) {
    return items_item_kind_equal(&a->kind, &b->kind) && size_range_equal(a->bytes, b->bytes) && size_range_equal(a->source, b->source) && a->style == b->style;
}
int items_item_compare(const struct items_item *a, const struct items_item *b) {
    int order = items_item_kind_compare(&a->kind, &b->kind);
    if (!order) order = size_range_compare(a->bytes, b->bytes);
    if (!order) order = size_range_compare(a->source, b->source);
    return order ? order : (a->style > b->style) - (a->style < b->style);
}
struct items_item_list_list items_item_list_list_clone(struct items_item_list_list x) {
    struct items_item_list_list copy = COPY(x);
    EACH (item, copy) *item = items_item_list_clone((*item));
    return copy;
}
bool items_item_list_list_equal(struct items_item_list_list a, struct items_item_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(items_item_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int items_item_list_list_compare(struct items_item_list_list a, struct items_item_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = items_item_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct items_item_list items_item_list_clone(struct items_item_list x) {
    struct items_item_list copy = COPY(x);
    return copy;
}
bool items_item_list_equal(struct items_item_list a, struct items_item_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(items_item_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int items_item_list_compare(struct items_item_list a, struct items_item_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = items_item_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_items_item work_parts_items_item_clone(const struct work_parts_items_item *x) {
    struct work_parts_items_item copy = *x;
    copy.full = items_item_list_list_clone(copy.full);
    copy.last = items_item_list_clone(copy.last);
    return copy;
}
bool work_parts_items_item_equal(const struct work_parts_items_item *a, const struct work_parts_items_item *b) {
    return items_item_list_list_equal(a->full, b->full) && items_item_list_equal(a->last, b->last);
}
int work_parts_items_item_compare(const struct work_parts_items_item *a, const struct work_parts_items_item *b) {
    int order = items_item_list_list_compare(a->full, b->full);
    return order ? order : items_item_list_compare(a->last, b->last);
}
struct items_item_list_option items_item_list_option_clone(struct items_item_list_option x) {
    struct items_item_list_option copy = x;
    if (copy.some) copy.value = items_item_list_clone(copy.value);
    return copy;
}
bool items_item_list_option_equal(struct items_item_list_option a, struct items_item_list_option b) {
    return a.some == b.some && (!a.some || items_item_list_equal(a.value, b.value));
}
int items_item_list_option_compare(struct items_item_list_option a, struct items_item_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return items_item_list_compare(a.value, b.value);
}
struct items_items items_items_clone(const struct items_items *x) {
    struct items_items copy = *x;
    copy.items = work_parts_items_item_clone(&copy.items);
    copy.contiguous = items_item_list_option_clone(copy.contiguous);
    copy.releases = fragment_arena_option_clone(copy.releases);
    copy.utf16 = size_size_pair_list_option_clone(copy.utf16);
    copy.open = node_key_bool_pair_list_clone(copy.open);
    return copy;
}
bool items_items_equal(const struct items_items *a, const struct items_items *b) {
    return slice_equal(a->text, b->text) && work_parts_items_item_equal(&a->items, &b->items) && items_item_list_option_equal(a->contiguous, b->contiguous) && fragment_arena_option_equal(a->releases, b->releases) && size_size_pair_list_option_equal(a->utf16, b->utf16) && node_key_bool_pair_list_equal(a->open, b->open);
}
int items_items_compare(const struct items_items *a, const struct items_items *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = work_parts_items_item_compare(&a->items, &b->items);
    if (!order) order = items_item_list_option_compare(a->contiguous, b->contiguous);
    if (!order) order = fragment_arena_option_compare(a->releases, b->releases);
    if (!order) order = size_size_pair_list_option_compare(a->utf16, b->utf16);
    return order ? order : node_key_bool_pair_list_compare(a->open, b->open);
}
struct items_items items_items_default(void) {
    return (struct items_items){.items = work_parts_items_item_default()};
}
struct atomic_cell atomic_cell_clone(const struct atomic_cell *x) {
    return *x;
}
bool atomic_cell_equal(const struct atomic_cell *a, const struct atomic_cell *b) {
    return node_key_equal(a->node, b->node) && layout_unit_equal(a->width, b->width) && layout_unit_equal(a->height, b->height) && layout_unit_equal(a->baseline, b->baseline) && style_vertical_align_equal(a->vertical_align, b->vertical_align) && a->out_of_flow == b->out_of_flow;
}
int atomic_cell_compare(const struct atomic_cell *a, const struct atomic_cell *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = layout_unit_compare(a->width, b->width);
    if (!order) order = layout_unit_compare(a->height, b->height);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = style_vertical_align_compare(a->vertical_align, b->vertical_align);
    return order ? order : (a->out_of_flow > b->out_of_flow) - (a->out_of_flow < b->out_of_flow);
}
struct items_cell items_cell_clone(struct items_cell x) {
    return x;
}
bool items_cell_equal(struct items_cell a, struct items_cell b) {
    return a.byte == b.byte && a.ch_and_tag == b.ch_and_tag;
}
int items_cell_compare(struct items_cell a, struct items_cell b) {
    int order = (a.byte > b.byte) - (a.byte < b.byte);
    return order ? order : (a.ch_and_tag > b.ch_and_tag) - (a.ch_and_tag < b.ch_and_tag);
}
struct items_cell_list items_cell_list_clone(struct items_cell_list x) {
    struct items_cell_list copy = COPY(x);
    return copy;
}
bool items_cell_list_equal(struct items_cell_list a, struct items_cell_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(items_cell_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int items_cell_list_compare(struct items_cell_list a, struct items_cell_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = items_cell_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_atomic_cell_pair_list u32_atomic_cell_pair_list_clone(struct u32_atomic_cell_pair_list x) {
    struct u32_atomic_cell_pair_list copy = COPY(x);
    return copy;
}
bool u32_atomic_cell_pair_list_equal(struct u32_atomic_cell_pair_list a, struct u32_atomic_cell_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_atomic_cell_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_atomic_cell_pair_list_compare(struct u32_atomic_cell_pair_list a, struct u32_atomic_cell_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_atomic_cell_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct items_flow items_flow_clone(const struct items_flow *x) {
    struct items_flow copy = *x;
    copy.text = shape_paragraph_clone(&copy.text);
    copy.cells = items_cell_list_clone(copy.cells);
    copy.edges = items_item_list_clone(copy.edges);
    copy.sources = u32_u32_pair_list_clone(copy.sources);
    copy.cell_styles = u32_list_clone(copy.cell_styles);
    copy.atomics = u32_atomic_cell_pair_list_clone(copy.atomics);
    copy.space_or_hyphen_shapes = u32_list_clone(copy.space_or_hyphen_shapes);
    copy.indices = u32_list_clone(copy.indices);
    return copy;
}
bool items_flow_equal(const struct items_flow *a, const struct items_flow *b) {
    return shape_paragraph_equal(&a->text, &b->text) && items_cell_list_equal(a->cells, b->cells) && items_item_list_equal(a->edges, b->edges) && u32_u32_pair_list_equal(a->sources, b->sources) && u32_list_equal(a->cell_styles, b->cell_styles) && u32_atomic_cell_pair_list_equal(a->atomics, b->atomics) && a->has_paint_positions == b->has_paint_positions && u32_list_equal(a->space_or_hyphen_shapes, b->space_or_hyphen_shapes) && a->has_place == b->has_place && u32_list_equal(a->indices, b->indices);
}
int items_flow_compare(const struct items_flow *a, const struct items_flow *b) {
    int order = shape_paragraph_compare(&a->text, &b->text);
    if (!order) order = items_cell_list_compare(a->cells, b->cells);
    if (!order) order = items_item_list_compare(a->edges, b->edges);
    if (!order) order = u32_u32_pair_list_compare(a->sources, b->sources);
    if (!order) order = u32_list_compare(a->cell_styles, b->cell_styles);
    if (!order) order = u32_atomic_cell_pair_list_compare(a->atomics, b->atomics);
    if (!order) order = (a->has_paint_positions > b->has_paint_positions) - (a->has_paint_positions < b->has_paint_positions);
    if (!order) order = u32_list_compare(a->space_or_hyphen_shapes, b->space_or_hyphen_shapes);
    if (!order) order = (a->has_place > b->has_place) - (a->has_place < b->has_place);
    return order ? order : u32_list_compare(a->indices, b->indices);
}
struct items_flow items_flow_default(void) {
    return (struct items_flow){.text = shape_paragraph_default()};
}
struct token token_clone(struct token x) {
    return x;
}
bool token_equal(struct token a, struct token b) {
    return a.class == b.class && a.ch == b.ch && a.zwj_end == b.zwj_end;
}
int token_compare(struct token a, struct token b) {
    int order = (a.class > b.class) - (a.class < b.class);
    if (!order) order = (a.ch > b.ch) - (a.ch < b.ch);
    return order ? order : (a.zwj_end > b.zwj_end) - (a.zwj_end < b.zwj_end);
}
struct size_token_pair size_token_pair_clone(struct size_token_pair x) {
    return x;
}
bool size_token_pair_equal(struct size_token_pair a, struct size_token_pair b) {
    return a.first == b.first && token_equal(a.second, b.second);
}
int size_token_pair_compare(struct size_token_pair a, struct size_token_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : token_compare(a.second, b.second);
}
struct size_token_pair_x4 size_token_pair_x4_clone(const struct size_token_pair_x4 *x) {
    return *x;
}
bool size_token_pair_x4_equal(const struct size_token_pair_x4 *a, const struct size_token_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_token_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_token_pair_x4_compare(const struct size_token_pair_x4 *a, const struct size_token_pair_x4 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_token_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct token_stream_callback token_stream_callback_clone(const struct token_stream_callback *x) {
    return *x;
}
bool token_stream_callback_equal(const struct token_stream_callback *a, const struct token_stream_callback *b) {
    return slice_equal(a->chars, b->chars) && a->strict == b->strict && size_token_pair_x4_equal(&a->buf, &b->buf) && a->head == b->head && a->len == b->len;
}
int token_stream_callback_compare(const struct token_stream_callback *a, const struct token_stream_callback *b) {
    int order = slice_compare(a->chars, b->chars);
    if (!order) order = 0;
    if (!order) order = size_token_pair_x4_compare(&a->buf, &b->buf);
    if (!order) order = (a->head > b->head) - (a->head < b->head);
    return order ? order : (a->len > b->len) - (a->len < b->len);
}
struct token_option token_option_clone(struct token_option x) {
    return x;
}
bool token_option_equal(struct token_option a, struct token_option b) {
    return a.some == b.some && (!a.some || token_equal(a.value, b.value));
}
int token_option_compare(struct token_option a, struct token_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return token_compare(a.value, b.value);
}
struct break_state break_state_clone(const struct break_state *x) {
    return *x;
}
bool break_state_equal(const struct break_state *a, const struct break_state *b) {
    return token_option_equal(a->last, b->last) && token_option_equal(a->before, b->before) && line_break_class_option_equal(a->non_space, b->non_space) && a->initial_quote_after_prefix == b->initial_quote_after_prefix && a->numeric == b->numeric && a->numeric_close == b->numeric_close && a->ri_odd == b->ri_odd;
}
int break_state_compare(const struct break_state *a, const struct break_state *b) {
    int order = token_option_compare(a->last, b->last);
    if (!order) order = token_option_compare(a->before, b->before);
    if (!order) order = line_break_class_option_compare(a->non_space, b->non_space);
    if (!order) order = (a->initial_quote_after_prefix > b->initial_quote_after_prefix) - (a->initial_quote_after_prefix < b->initial_quote_after_prefix);
    if (!order) order = (a->numeric > b->numeric) - (a->numeric < b->numeric);
    if (!order) order = (a->numeric_close > b->numeric_close) - (a->numeric_close < b->numeric_close);
    return order ? order : (a->ri_odd > b->ri_odd) - (a->ri_odd < b->ri_odd);
}
struct css_line_break_config css_line_break_config_clone(struct css_line_break_config x) {
    return x;
}
bool css_line_break_config_equal(struct css_line_break_config a, struct css_line_break_config b) {
    return a.white_space == b.white_space && a.line_break == b.line_break && a.word_break == b.word_break && a.overflow_wrap == b.overflow_wrap && lang_equal(a.lang, b.lang);
}
int css_line_break_config_compare(struct css_line_break_config a, struct css_line_break_config b) {
    int order = (a.white_space > b.white_space) - (a.white_space < b.white_space);
    if (!order) order = (a.line_break > b.line_break) - (a.line_break < b.line_break);
    if (!order) order = (a.word_break > b.word_break) - (a.word_break < b.word_break);
    if (!order) order = (a.overflow_wrap > b.overflow_wrap) - (a.overflow_wrap < b.overflow_wrap);
    return order ? order : lang_compare(a.lang, b.lang);
}
struct css_break css_break_clone(const struct css_break *x) {
    return *x;
}
bool css_break_equal(const struct css_break *a, const struct css_break *b) {
    return a->byte == b->byte && a->kind == b->kind && break_state_equal(&a->after_lookahead, &b->after_lookahead) && break_state_equal(&a->state, &b->state);
}
int css_break_compare(const struct css_break *a, const struct css_break *b) {
    int order = (a->byte > b->byte) - (a->byte < b->byte);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = break_state_compare(&a->after_lookahead, &b->after_lookahead);
    return order ? order : break_state_compare(&a->state, &b->state);
}
struct css_break_list css_break_list_clone(struct css_break_list x) {
    struct css_break_list copy = COPY(x);
    return copy;
}
bool css_break_list_equal(struct css_break_list a, struct css_break_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(css_break_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int css_break_list_compare(struct css_break_list a, struct css_break_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = css_break_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct css_restored css_restored_clone(const struct css_restored *x) {
    struct css_restored copy = *x;
    copy.breaks = css_break_list_clone(copy.breaks);
    return copy;
}
bool css_restored_equal(const struct css_restored *a, const struct css_restored *b) {
    return css_break_list_equal(a->breaks, b->breaks);
}
int css_restored_compare(const struct css_restored *a, const struct css_restored *b) {
    return css_break_list_compare(a->breaks, b->breaks);
}
struct size_break_kind_pair_list size_break_kind_pair_list_clone(struct size_break_kind_pair_list x) {
    struct size_break_kind_pair_list copy = COPY(x);
    return copy;
}
bool size_break_kind_pair_list_equal(struct size_break_kind_pair_list a, struct size_break_kind_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_break_kind_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_break_kind_pair_list_compare(struct size_break_kind_pair_list a, struct size_break_kind_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_break_kind_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct break_input break_input_clone(const struct break_input *x) {
    struct break_input copy = *x;
    copy.visible = items_flow_clone(&copy.visible);
    copy.original = size_list_clone(copy.original);
    copy.extra = size_break_kind_pair_list_clone(copy.extra);
    return copy;
}
bool break_input_equal(const struct break_input *a, const struct break_input *b) {
    return items_flow_equal(&a->visible, &b->visible) && size_list_equal(a->original, b->original) && size_break_kind_pair_list_equal(a->extra, b->extra);
}
int break_input_compare(const struct break_input *a, const struct break_input *b) {
    int order = items_flow_compare(&a->visible, &b->visible);
    if (!order) order = size_list_compare(a->original, b->original);
    return order ? order : size_break_kind_pair_list_compare(a->extra, b->extra);
}
struct lines_settings lines_settings_clone(const struct lines_settings *x) {
    struct lines_settings copy = *x;
    copy.vertical_calc = calc_expression_list_clone(copy.vertical_calc);
    return copy;
}
bool lines_settings_equal(const struct lines_settings *a, const struct lines_settings *b) {
    return layout_unit_equal(a->width, b->width) && layout_unit_equal(a->indent, b->indent) && a->tab_size == b->tab_size && a->direction == b->direction && a->joining == b->joining && calc_expression_list_equal(a->vertical_calc, b->vertical_calc);
}
int lines_settings_compare(const struct lines_settings *a, const struct lines_settings *b) {
    int order = layout_unit_compare(a->width, b->width);
    if (!order) order = layout_unit_compare(a->indent, b->indent);
    if (!order) order = (a->tab_size > b->tab_size) - (a->tab_size < b->tab_size);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->joining > b->joining) - (a->joining < b->joining);
    return order ? order : calc_expression_list_compare(a->vertical_calc, b->vertical_calc);
}
struct placed_glyph placed_glyph_clone(const struct placed_glyph *x) {
    return *x;
}
bool placed_glyph_equal(const struct placed_glyph *a, const struct placed_glyph *b) {
    return glyph_equal(a->glyph, b->glyph) && size_range_equal(a->source, b->source) && font_instance_equal(a->font, b->font) && layout_unit_equal(a->inline_, b->inline_) && layout_unit_equal(a->baseline, b->baseline);
}
int placed_glyph_compare(const struct placed_glyph *a, const struct placed_glyph *b) {
    int order = glyph_compare(a->glyph, b->glyph);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = layout_unit_compare(a->inline_, b->inline_);
    return order ? order : layout_unit_compare(a->baseline, b->baseline);
}
struct placed_atomic placed_atomic_clone(const struct placed_atomic *x) {
    return *x;
}
bool placed_atomic_equal(const struct placed_atomic *a, const struct placed_atomic *b) {
    return node_key_equal(a->node, b->node) && size_range_equal(a->source, b->source) && layout_unit_equal(a->inline_, b->inline_) && layout_unit_equal(a->top, b->top) && layout_size_equal(a->size, b->size);
}
int placed_atomic_compare(const struct placed_atomic *a, const struct placed_atomic *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = layout_unit_compare(a->inline_, b->inline_);
    if (!order) order = layout_unit_compare(a->top, b->top);
    return order ? order : layout_size_compare(a->size, b->size);
}
struct placed_inline placed_inline_clone(const struct placed_inline *x) {
    return *x;
}
bool placed_inline_equal(const struct placed_inline *a, const struct placed_inline *b) {
    return node_key_equal(a->node, b->node) && a->style == b->style && layout_unit_equal(a->inline_, b->inline_) && layout_unit_equal(a->width, b->width) && layout_unit_equal(a->baseline, b->baseline) && bool_x2_equal(&a->edges, &b->edges) && node_key_option_equal(a->extent_of, b->extent_of) && layout_unit_x2_option_equal(a->atomic, b->atomic);
}
int placed_inline_compare(const struct placed_inline *a, const struct placed_inline *b) {
    int order = node_key_compare(a->node, b->node);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    if (!order) order = layout_unit_compare(a->inline_, b->inline_);
    if (!order) order = layout_unit_compare(a->width, b->width);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = bool_x2_compare(&a->edges, &b->edges);
    if (!order) order = node_key_option_compare(a->extent_of, b->extent_of);
    return order ? order : layout_unit_x2_option_compare(a->atomic, b->atomic);
}
struct placed_text_range placed_text_range_clone(const struct placed_text_range *x) {
    return *x;
}
bool placed_text_range_equal(const struct placed_text_range *a, const struct placed_text_range *b) {
    return a->byte == b->byte && line_text_range_equal(&a->range, &b->range) && a->glyphs_before == b->glyphs_before && layout_unit_equal(a->gap, b->gap) && layout_unit_equal(a->advance, b->advance);
}
int placed_text_range_compare(const struct placed_text_range *a, const struct placed_text_range *b) {
    int order = (a->byte > b->byte) - (a->byte < b->byte);
    if (!order) order = line_text_range_compare(&a->range, &b->range);
    if (!order) order = (a->glyphs_before > b->glyphs_before) - (a->glyphs_before < b->glyphs_before);
    if (!order) order = layout_unit_compare(a->gap, b->gap);
    return order ? order : layout_unit_compare(a->advance, b->advance);
}
struct placed_glyph_list placed_glyph_list_clone(struct placed_glyph_list x) {
    struct placed_glyph_list copy = COPY(x);
    return copy;
}
bool placed_glyph_list_equal(struct placed_glyph_list a, struct placed_glyph_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_glyph_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int placed_glyph_list_compare(struct placed_glyph_list a, struct placed_glyph_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_glyph_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct placed_text_range_list placed_text_range_list_clone(struct placed_text_range_list x) {
    struct placed_text_range_list copy = COPY(x);
    return copy;
}
bool placed_text_range_list_equal(struct placed_text_range_list a, struct placed_text_range_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_text_range_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int placed_text_range_list_compare(struct placed_text_range_list a, struct placed_text_range_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_text_range_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct placed_atomic_list placed_atomic_list_clone(struct placed_atomic_list x) {
    struct placed_atomic_list copy = COPY(x);
    return copy;
}
bool placed_atomic_list_equal(struct placed_atomic_list a, struct placed_atomic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_atomic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int placed_atomic_list_compare(struct placed_atomic_list a, struct placed_atomic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_atomic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct placed_inline_list placed_inline_list_clone(struct placed_inline_list x) {
    struct placed_inline_list copy = COPY(x);
    return copy;
}
bool placed_inline_list_equal(struct placed_inline_list a, struct placed_inline_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(placed_inline_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int placed_inline_list_compare(struct placed_inline_list a, struct placed_inline_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = placed_inline_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lines_line lines_line_clone(const struct lines_line *x) {
    struct lines_line copy = *x;
    copy.glyphs = placed_glyph_list_clone(copy.glyphs);
    copy.text_ranges = placed_text_range_list_clone(copy.text_ranges);
    copy.atomics = placed_atomic_list_clone(copy.atomics);
    copy.pieces = placed_inline_list_clone(copy.pieces);
    return copy;
}
bool lines_line_equal(const struct lines_line *a, const struct lines_line *b) {
    return size_range_equal(a->bytes, b->bytes) && size_range_equal(a->source, b->source) && layout_unit_equal(a->block, b->block) && layout_unit_equal(a->origin, b->origin) && layout_unit_equal(a->height, b->height) && layout_unit_equal(a->baseline, b->baseline) && layout_unit_equal(a->used, b->used) && layout_unit_equal(a->available, b->available) && layout_unit_equal(a->scrollable_width, b->scrollable_width) && line_selection_extension_layout_unit_pair_option_equal(a->selection_extension, b->selection_extension) && size_option_equal(a->discretionary, b->discretionary) && a->forced == b->forced && a->empty_inline_line == b->empty_inline_line && layout_unit_x2_option_equal(a->hanging, b->hanging) && layout_unit_equal(a->max_content_used, b->max_content_used) && a->shifted_baselines == b->shifted_baselines && placed_glyph_list_equal(a->glyphs, b->glyphs) && placed_text_range_list_equal(a->text_ranges, b->text_ranges) && placed_atomic_list_equal(a->atomics, b->atomics) && placed_inline_list_equal(a->pieces, b->pieces) && shape_failure_option_equal(a->shape_failure, b->shape_failure);
}
int lines_line_compare(const struct lines_line *a, const struct lines_line *b) {
    int order = size_range_compare(a->bytes, b->bytes);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = layout_unit_compare(a->block, b->block);
    if (!order) order = layout_unit_compare(a->origin, b->origin);
    if (!order) order = layout_unit_compare(a->height, b->height);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = layout_unit_compare(a->used, b->used);
    if (!order) order = layout_unit_compare(a->available, b->available);
    if (!order) order = layout_unit_compare(a->scrollable_width, b->scrollable_width);
    if (!order) order = line_selection_extension_layout_unit_pair_option_compare(a->selection_extension, b->selection_extension);
    if (!order) order = size_option_compare(a->discretionary, b->discretionary);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    if (!order) order = (a->empty_inline_line > b->empty_inline_line) - (a->empty_inline_line < b->empty_inline_line);
    if (!order) order = layout_unit_x2_option_compare(a->hanging, b->hanging);
    if (!order) order = layout_unit_compare(a->max_content_used, b->max_content_used);
    if (!order) order = (a->shifted_baselines > b->shifted_baselines) - (a->shifted_baselines < b->shifted_baselines);
    if (!order) order = placed_glyph_list_compare(a->glyphs, b->glyphs);
    if (!order) order = placed_text_range_list_compare(a->text_ranges, b->text_ranges);
    if (!order) order = placed_atomic_list_compare(a->atomics, b->atomics);
    if (!order) order = placed_inline_list_compare(a->pieces, b->pieces);
    return order ? order : shape_failure_option_compare(a->shape_failure, b->shape_failure);
}
struct cached_run_list cached_run_list_clone(struct cached_run_list x) {
    struct cached_run_list copy = COPY(x);
    EACH (item, copy) *item = cached_run_clone(item);
    return copy;
}
bool cached_run_list_equal(struct cached_run_list a, struct cached_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(cached_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int cached_run_list_compare(struct cached_run_list a, struct cached_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = cached_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cached_runs cached_runs_clone(const struct cached_runs *x) {
    struct cached_runs copy = *x;
    copy.values = cached_run_list_clone(copy.values);
    copy.releases = fragment_arena_option_clone(copy.releases);
    return copy;
}
bool cached_runs_equal(const struct cached_runs *a, const struct cached_runs *b) {
    return cached_run_list_equal(a->values, b->values) && fragment_arena_option_equal(a->releases, b->releases);
}
int cached_runs_compare(const struct cached_runs *a, const struct cached_runs *b) {
    int order = cached_run_list_compare(a->values, b->values);
    return order ? order : fragment_arena_option_compare(a->releases, b->releases);
}
struct tab_stop tab_stop_clone(struct tab_stop x) {
    return x;
}
bool tab_stop_equal(struct tab_stop a, struct tab_stop b) {
    return a.interval == b.interval && a.minimum == b.minimum;
}
int tab_stop_compare(struct tab_stop a, struct tab_stop b) {
    int order = (a.interval > b.interval) - (a.interval < b.interval);
    return order ? order : (a.minimum > b.minimum) - (a.minimum < b.minimum);
}
struct hanging hanging_clone(const struct hanging *x) {
    return *x;
}
bool hanging_equal(const struct hanging *a, const struct hanging *b) {
    return a->before == b->before && a->through == b->through && a->resumed == b->resumed && a->opening_overflows == b->opening_overflows;
}
int hanging_compare(const struct hanging *a, const struct hanging *b) {
    int order = (a->before > b->before) - (a->before < b->before);
    if (!order) order = (a->through > b->through) - (a->through < b->through);
    if (!order) order = (a->resumed > b->resumed) - (a->resumed < b->resumed);
    return order ? order : (a->opening_overflows > b->opening_overflows) - (a->opening_overflows < b->opening_overflows);
}
struct hanging_option hanging_option_clone(struct hanging_option x) {
    return x;
}
bool hanging_option_equal(struct hanging_option a, struct hanging_option b) {
    return a.some == b.some && (!a.some || hanging_equal(&a.value, &b.value));
}
int hanging_option_compare(struct hanging_option a, struct hanging_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return hanging_compare(&a.value, &b.value);
}
struct lines_measure lines_measure_clone(const struct lines_measure *x) {
    return *x;
}
bool lines_measure_equal(const struct lines_measure *a, const struct lines_measure *b) {
    return a->start == b->start && hanging_option_equal(a->hanging, b->hanging) && a->word_overflow == b->word_overflow && a->settled == b->settled && a->next_tab == b->next_tab && a->next_edge == b->next_edge && a->x == b->x && a->origin == b->origin;
}
int lines_measure_compare(const struct lines_measure *a, const struct lines_measure *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = hanging_option_compare(a->hanging, b->hanging);
    if (!order) order = (a->word_overflow > b->word_overflow) - (a->word_overflow < b->word_overflow);
    if (!order) order = (a->settled > b->settled) - (a->settled < b->settled);
    if (!order) order = (a->next_tab > b->next_tab) - (a->next_tab < b->next_tab);
    if (!order) order = (a->next_edge > b->next_edge) - (a->next_edge < b->next_edge);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    return order ? order : (a->origin > b->origin) - (a->origin < b->origin);
}
struct break_point_list break_point_list_clone(struct break_point_list x) {
    struct break_point_list copy = COPY(x);
    return copy;
}
bool break_point_list_equal(struct break_point_list a, struct break_point_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(break_point_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int break_point_list_compare(struct break_point_list a, struct break_point_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = break_point_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct break_point_list_x2 break_point_list_x2_clone(const struct break_point_list_x2 *x) {
    struct break_point_list_x2 copy = *x;
    for (size_t i = 0; i < sizeof copy.at / sizeof *copy.at; i++) copy.at[i] = break_point_list_clone(copy.at[i]);
    return copy;
}
bool break_point_list_x2_equal(const struct break_point_list_x2 *a, const struct break_point_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(break_point_list_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int break_point_list_x2_compare(const struct break_point_list_x2 *a, const struct break_point_list_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = break_point_list_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct paint_slot_list paint_slot_list_clone(struct paint_slot_list x) {
    struct paint_slot_list copy = COPY(x);
    return copy;
}
bool paint_slot_list_equal(struct paint_slot_list a, struct paint_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(paint_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int paint_slot_list_compare(struct paint_slot_list a, struct paint_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = paint_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct alignment_group_list alignment_group_list_clone(struct alignment_group_list x) {
    struct alignment_group_list copy = COPY(x);
    return copy;
}
bool alignment_group_list_equal(struct alignment_group_list a, struct alignment_group_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(alignment_group_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int alignment_group_list_compare(struct alignment_group_list a, struct alignment_group_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = alignment_group_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct alignment_phase alignment_phase_clone(struct alignment_phase x) {
    return x;
}
bool alignment_phase_equal(struct alignment_phase a, struct alignment_phase b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ALIGNMENT_PHASE_PARENTS:
        return size_option_equal(a.parents, b.parents);
    case ALIGNMENT_PHASE_RESOLVE:
        return a.resolve == b.resolve;
    default:
        return true;
    }
}
int alignment_phase_compare(struct alignment_phase a, struct alignment_phase b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ALIGNMENT_PHASE_PARENTS: {
        return size_option_compare(a.parents, b.parents);
    }
    case ALIGNMENT_PHASE_RESOLVE: {
        return (a.resolve > b.resolve) - (a.resolve < b.resolve);
    }
    default:
        return 0;
    }
}
struct alignment_alignment alignment_alignment_clone(const struct alignment_alignment *x) {
    struct alignment_alignment copy = *x;
    copy.groups = alignment_group_list_clone(copy.groups);
    copy.active = size_list_clone(copy.active);
    copy.opening = size_list_clone(copy.opening);
    return copy;
}
bool alignment_alignment_equal(const struct alignment_alignment *a, const struct alignment_alignment *b) {
    return alignment_group_list_equal(a->groups, b->groups) && size_list_equal(a->active, b->active) && size_list_equal(a->opening, b->opening) && a->cell == b->cell && a->end == b->end && alignment_phase_equal(a->phase, b->phase) && a->shifted == b->shifted;
}
int alignment_alignment_compare(const struct alignment_alignment *a, const struct alignment_alignment *b) {
    int order = alignment_group_list_compare(a->groups, b->groups);
    if (!order) order = size_list_compare(a->active, b->active);
    if (!order) order = size_list_compare(a->opening, b->opening);
    if (!order) order = (a->cell > b->cell) - (a->cell < b->cell);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = alignment_phase_compare(a->phase, b->phase);
    return order ? order : (a->shifted > b->shifted) - (a->shifted < b->shifted);
}
struct alignment_alignment_option alignment_alignment_option_clone(struct alignment_alignment_option x) {
    struct alignment_alignment_option copy = x;
    if (copy.some) copy.value = alignment_alignment_clone(&copy.value);
    return copy;
}
bool alignment_alignment_option_equal(struct alignment_alignment_option a, struct alignment_alignment_option b) {
    return a.some == b.some && (!a.some || alignment_alignment_equal(&a.value, &b.value));
}
int alignment_alignment_option_compare(struct alignment_alignment_option a, struct alignment_alignment_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return alignment_alignment_compare(&a.value, &b.value);
}
struct paint_scratch paint_scratch_clone(const struct paint_scratch *x) {
    struct paint_scratch copy = *x;
    copy.slots = paint_slot_list_clone(copy.slots);
    copy.order = size_list_clone(copy.order);
    copy.order_levels = u8_option_list_clone(copy.order_levels);
    copy.spills = glyph_list_list_clone(copy.spills);
    copy.alignment = alignment_alignment_option_clone(copy.alignment);
    return copy;
}
bool paint_scratch_equal(const struct paint_scratch *a, const struct paint_scratch *b) {
    return paint_slot_list_equal(a->slots, b->slots) && size_list_equal(a->order, b->order) && u8_option_list_equal(a->order_levels, b->order_levels) && glyph_list_list_equal(a->spills, b->spills) && alignment_alignment_option_equal(a->alignment, b->alignment);
}
int paint_scratch_compare(const struct paint_scratch *a, const struct paint_scratch *b) {
    int order = paint_slot_list_compare(a->slots, b->slots);
    if (!order) order = size_list_compare(a->order, b->order);
    if (!order) order = u8_option_list_compare(a->order_levels, b->order_levels);
    if (!order) order = glyph_list_list_compare(a->spills, b->spills);
    return order ? order : alignment_alignment_option_compare(a->alignment, b->alignment);
}
struct lines_scan lines_scan_clone(const struct lines_scan *x) {
    return *x;
}
bool lines_scan_equal(const struct lines_scan *a, const struct lines_scan *b) {
    return lines_measure_equal(&a->measure, &b->measure) && a->origin == b->origin && a->width == b->width && a->next == b->next && a->leading == b->leading && size_option_equal(a->measuring, b->measuring) && bool_x2_equal(&a->seen, &b->seen);
}
int lines_scan_compare(const struct lines_scan *a, const struct lines_scan *b) {
    int order = lines_measure_compare(&a->measure, &b->measure);
    if (!order) order = (a->origin > b->origin) - (a->origin < b->origin);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->leading > b->leading) - (a->leading < b->leading);
    if (!order) order = size_option_compare(a->measuring, b->measuring);
    return order ? order : bool_x2_compare(&a->seen, &b->seen);
}
struct lines_scan_option lines_scan_option_clone(struct lines_scan_option x) {
    return x;
}
bool lines_scan_option_equal(struct lines_scan_option a, struct lines_scan_option b) {
    return a.some == b.some && (!a.some || lines_scan_equal(&a.value, &b.value));
}
int lines_scan_option_compare(struct lines_scan_option a, struct lines_scan_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_scan_compare(&a.value, &b.value);
}
struct attempt attempt_clone(const struct attempt *x) {
    return *x;
}
bool attempt_equal(const struct attempt *a, const struct attempt *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ATTEMPT_PROBE:
        return size_range_equal(a->probe, b->probe);
    case ATTEMPT_BEST:
        return a->best == b->best;
    default:
        return true;
    }
}
int attempt_compare(const struct attempt *a, const struct attempt *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ATTEMPT_PROBE: {
        return size_range_compare(a->probe, b->probe);
    }
    case ATTEMPT_BEST: {
        return (a->best > b->best) - (a->best < b->best);
    }
    default:
        return 0;
    }
}
struct direct_ltr direct_ltr_clone(const struct direct_ltr *x) {
    return *x;
}
bool direct_ltr_equal(const struct direct_ltr *a, const struct direct_ltr *b) {
    return size_range_equal(a->indices, b->indices) && a->cluster_end == b->cluster_end && size_range_equal(a->source, b->source) && a->inline_ == b->inline_ && a->advance == b->advance && layout_unit_equal(a->baseline, b->baseline);
}
int direct_ltr_compare(const struct direct_ltr *a, const struct direct_ltr *b) {
    int order = size_range_compare(a->indices, b->indices);
    if (!order) order = (a->cluster_end > b->cluster_end) - (a->cluster_end < b->cluster_end);
    if (!order) order = size_range_compare(a->source, b->source);
    if (!order) order = (a->inline_ > b->inline_) - (a->inline_ < b->inline_);
    if (!order) order = (a->advance > b->advance) - (a->advance < b->advance);
    return order ? order : layout_unit_compare(a->baseline, b->baseline);
}
struct shaping_edges shaping_edges_clone(struct shaping_edges x) {
    return x;
}
bool shaping_edges_equal(struct shaping_edges a, struct shaping_edges b) {
    return a.join_start == b.join_start && a.join_end == b.join_end && a.hyphen == b.hyphen;
}
int shaping_edges_compare(struct shaping_edges a, struct shaping_edges b) {
    int order = (a.join_start > b.join_start) - (a.join_start < b.join_start);
    if (!order) order = (a.join_end > b.join_end) - (a.join_end < b.join_end);
    return order ? order : (a.hyphen > b.hyphen) - (a.hyphen < b.hyphen);
}
struct shape_buffer shape_buffer_clone(const struct shape_buffer *x) {
    struct shape_buffer copy = *x;
    copy.text = shape_paragraph_clone(&copy.text);
    copy.sources = u32_option_list_clone(copy.sources);
    return copy;
}
bool shape_buffer_equal(const struct shape_buffer *a, const struct shape_buffer *b) {
    return shape_paragraph_equal(&a->text, &b->text) && u32_option_list_equal(a->sources, b->sources);
}
int shape_buffer_compare(const struct shape_buffer *a, const struct shape_buffer *b) {
    int order = shape_paragraph_compare(&a->text, &b->text);
    return order ? order : u32_option_list_compare(a->sources, b->sources);
}
struct shape_buffer shape_buffer_default(void) {
    return (struct shape_buffer){.text = shape_paragraph_default()};
}
struct shape_buffer_option shape_buffer_option_clone(struct shape_buffer_option x) {
    struct shape_buffer_option copy = x;
    if (copy.some) copy.value = shape_buffer_clone(&copy.value);
    return copy;
}
bool shape_buffer_option_equal(struct shape_buffer_option a, struct shape_buffer_option b) {
    return a.some == b.some && (!a.some || shape_buffer_equal(&a.value, &b.value));
}
int shape_buffer_option_compare(struct shape_buffer_option a, struct shape_buffer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return shape_buffer_compare(&a.value, &b.value);
}
struct isolated_shape isolated_shape_clone(const struct isolated_shape *x) {
    struct isolated_shape copy = *x;
    copy.buffer = shape_buffer_option_clone(copy.buffer);
    copy.reply = shaped_run_option_clone(copy.reply);
    return copy;
}
bool isolated_shape_equal(const struct isolated_shape *a, const struct isolated_shape *b) {
    return size_range_equal(a->target, b->target) && size_range_equal(a->selected, b->selected) && shaping_edges_equal(a->edges, b->edges) && font_instance_equal(a->font, b->font) && bidi_level_equal(a->level, b->level) && shaper_script_equal(a->script, b->script) && lang_equal(a->lang, b->lang) && feature_set_id_equal(a->features, b->features) && a->stage == b->stage && a->cursor == b->cursor && shape_buffer_option_equal(a->buffer, b->buffer) && a->substituted == b->substituted && shaped_run_option_equal(a->reply, b->reply) && a->write == b->write;
}
int isolated_shape_compare(const struct isolated_shape *a, const struct isolated_shape *b) {
    int order = size_range_compare(a->target, b->target);
    if (!order) order = size_range_compare(a->selected, b->selected);
    if (!order) order = shaping_edges_compare(a->edges, b->edges);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = bidi_level_compare(a->level, b->level);
    if (!order) order = shaper_script_compare(a->script, b->script);
    if (!order) order = lang_compare(a->lang, b->lang);
    if (!order) order = feature_set_id_compare(a->features, b->features);
    if (!order) order = (a->stage > b->stage) - (a->stage < b->stage);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = shape_buffer_option_compare(a->buffer, b->buffer);
    if (!order) order = (a->substituted > b->substituted) - (a->substituted < b->substituted);
    if (!order) order = shaped_run_option_compare(a->reply, b->reply);
    return order ? order : (a->write > b->write) - (a->write < b->write);
}
struct glyphs glyphs_clone(const struct glyphs *x) {
    struct glyphs copy = *x;
    switch (copy.kind) {
    case GLYPHS_SHAPED:
        copy.shaped = shaped_run_clone(&copy.shaped);
        break;
    default:
        break;
    }
    return copy;
}
bool glyphs_equal(const struct glyphs *a, const struct glyphs *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GLYPHS_CACHED:
        return size_range_equal(a->cached, b->cached);
    case GLYPHS_SHAPED:
        return shaped_run_equal(&a->shaped, &b->shaped);
    default:
        return true;
    }
}
int glyphs_compare(const struct glyphs *a, const struct glyphs *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GLYPHS_CACHED: {
        return size_range_compare(a->cached, b->cached);
    }
    case GLYPHS_SHAPED: {
        return shaped_run_compare(&a->shaped, &b->shaped);
    }
    default:
        return 0;
    }
}
struct leaf leaf_clone(struct leaf x) {
    return x;
}
bool leaf_equal(struct leaf a, struct leaf b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case LEAF_TEXT:
        return a.text == b.text;
    case LEAF_TAB:
        return a.tab == b.tab;
    case LEAF_BOX:
        return a.box.first == b.box.first && a.box.second == b.box.second;
    case LEAF_ATOMIC:
        return node_key_equal(a.atomic, b.atomic);
    default:
        return true;
    }
}
int leaf_compare(struct leaf a, struct leaf b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case LEAF_TEXT: {
        return (a.text > b.text) - (a.text < b.text);
    }
    case LEAF_TAB: {
        return (a.tab > b.tab) - (a.tab < b.tab);
    }
    case LEAF_BOX: {
        int order = (a.box.first > b.box.first) - (a.box.first < b.box.first);
        return order ? order : (a.box.second > b.box.second) - (a.box.second < b.box.second);
    }
    case LEAF_ATOMIC: {
        return node_key_compare(a.atomic, b.atomic);
    }
    default:
        return 0;
    }
}
struct leaf_option leaf_option_clone(struct leaf_option x) {
    return x;
}
bool leaf_option_equal(struct leaf_option a, struct leaf_option b) {
    return a.some == b.some && (!a.some || leaf_equal(a.value, b.value));
}
int leaf_option_compare(struct leaf_option a, struct leaf_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaf_compare(a.value, b.value);
}
struct leaf_option_option leaf_option_option_clone(struct leaf_option_option x) {
    return x;
}
bool leaf_option_option_equal(struct leaf_option_option a, struct leaf_option_option b) {
    return a.some == b.some && (!a.some || leaf_option_equal(a.value, b.value));
}
int leaf_option_option_compare(struct leaf_option_option a, struct leaf_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaf_option_compare(a.value, b.value);
}
struct paint_phase paint_phase_clone(const struct paint_phase *x) {
    struct paint_phase copy = *x;
    switch (copy.kind) {
    case PAINT_PHASE_SHAPE:
        copy.shape = isolated_shape_clone(&copy.shape);
        break;
    case PAINT_PHASE_GLYPHS:
        copy.glyphs.first = glyphs_clone(&copy.glyphs.first);
        break;
    case PAINT_PHASE_VISUAL:
        copy.visual = visual_order_clone(&copy.visual);
        break;
    case PAINT_PHASE_EMIT_GLYPHS:
        copy.emit_glyphs.glyphs = glyph_list_clone(copy.emit_glyphs.glyphs);
        break;
    default:
        break;
    }
    return copy;
}
bool paint_phase_equal(const struct paint_phase *a, const struct paint_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PAINT_PHASE_DIRECT_LTR:
        return direct_ltr_equal(&a->direct_ltr, &b->direct_ltr);
    case PAINT_PHASE_SHAPE:
        return isolated_shape_equal(&a->shape, &b->shape);
    case PAINT_PHASE_GLYPHS:
        return glyphs_equal(&a->glyphs.first, &b->glyphs.first) && a->glyphs.second == b->glyphs.second;
    case PAINT_PHASE_VISUAL:
        return visual_order_equal(&a->visual, &b->visual);
    case PAINT_PHASE_OBSERVE_BOX:
        return a->observe_box.cell == b->observe_box.cell && a->observe_box.index == b->observe_box.index;
    case PAINT_PHASE_EMIT_BOX:
        return a->emit_box.cell == b->emit_box.cell && a->emit_box.index == b->emit_box.index && layout_unit_equal(a->emit_box.baseline, b->emit_box.baseline) && f64_x2_equal(&a->emit_box.interval, &b->emit_box.interval) && a->emit_box.inline_ == b->emit_box.inline_ && f64_x2_equal(&a->emit_box.content, &b->emit_box.content) && a->emit_box.visual == b->emit_box.visual && leaf_option_option_equal(a->emit_box.up, b->emit_box.up) && u8_option_equal(a->emit_box.piece_level, b->emit_box.piece_level) && f64_option_equal(a->emit_box.range_end, b->emit_box.range_end);
    case PAINT_PHASE_EMIT_GLYPHS:
        return glyph_list_equal(a->emit_glyphs.glyphs, b->emit_glyphs.glyphs) && size_range_equal(a->emit_glyphs.source, b->emit_glyphs.source) && layout_unit_equal(a->emit_glyphs.baseline, b->emit_glyphs.baseline) && a->emit_glyphs.inline_ == b->emit_glyphs.inline_ && font_instance_equal(a->emit_glyphs.font, b->emit_glyphs.font) && a->emit_glyphs.expansion == b->emit_glyphs.expansion && f64_option_equal(a->emit_glyphs.range_end, b->emit_glyphs.range_end);
    default:
        return true;
    }
}
int paint_phase_compare(const struct paint_phase *a, const struct paint_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PAINT_PHASE_DIRECT_LTR: {
        return direct_ltr_compare(&a->direct_ltr, &b->direct_ltr);
    }
    case PAINT_PHASE_SHAPE: {
        return isolated_shape_compare(&a->shape, &b->shape);
    }
    case PAINT_PHASE_GLYPHS: {
        int order = glyphs_compare(&a->glyphs.first, &b->glyphs.first);
        return order ? order : (a->glyphs.second > b->glyphs.second) - (a->glyphs.second < b->glyphs.second);
    }
    case PAINT_PHASE_VISUAL: {
        return visual_order_compare(&a->visual, &b->visual);
    }
    case PAINT_PHASE_OBSERVE_BOX: {
        int order = (a->observe_box.cell > b->observe_box.cell) - (a->observe_box.cell < b->observe_box.cell);
        return order ? order : (a->observe_box.index > b->observe_box.index) - (a->observe_box.index < b->observe_box.index);
    }
    case PAINT_PHASE_EMIT_BOX: {
        int order = (a->emit_box.cell > b->emit_box.cell) - (a->emit_box.cell < b->emit_box.cell);
        if (!order) order = (a->emit_box.index > b->emit_box.index) - (a->emit_box.index < b->emit_box.index);
        if (!order) order = layout_unit_compare(a->emit_box.baseline, b->emit_box.baseline);
        if (!order) order = f64_x2_compare(&a->emit_box.interval, &b->emit_box.interval);
        if (!order) order = (a->emit_box.inline_ > b->emit_box.inline_) - (a->emit_box.inline_ < b->emit_box.inline_);
        if (!order) order = f64_x2_compare(&a->emit_box.content, &b->emit_box.content);
        if (!order) order = (a->emit_box.visual > b->emit_box.visual) - (a->emit_box.visual < b->emit_box.visual);
        if (!order) order = leaf_option_option_compare(a->emit_box.up, b->emit_box.up);
        if (!order) order = u8_option_compare(a->emit_box.piece_level, b->emit_box.piece_level);
        return order ? order : f64_option_compare(a->emit_box.range_end, b->emit_box.range_end);
    }
    case PAINT_PHASE_EMIT_GLYPHS: {
        int order = glyph_list_compare(a->emit_glyphs.glyphs, b->emit_glyphs.glyphs);
        if (!order) order = size_range_compare(a->emit_glyphs.source, b->emit_glyphs.source);
        if (!order) order = layout_unit_compare(a->emit_glyphs.baseline, b->emit_glyphs.baseline);
        if (!order) order = (a->emit_glyphs.inline_ > b->emit_glyphs.inline_) - (a->emit_glyphs.inline_ < b->emit_glyphs.inline_);
        if (!order) order = font_instance_compare(a->emit_glyphs.font, b->emit_glyphs.font);
        if (!order) order = (a->emit_glyphs.expansion > b->emit_glyphs.expansion) - (a->emit_glyphs.expansion < b->emit_glyphs.expansion);
        return order ? order : f64_option_compare(a->emit_glyphs.range_end, b->emit_glyphs.range_end);
    }
    default:
        return 0;
    }
}
struct text_pieces_piece_list text_pieces_piece_list_clone(struct text_pieces_piece_list x) {
    struct text_pieces_piece_list copy = COPY(x);
    EACH (item, copy) *item = text_pieces_piece_clone(item);
    return copy;
}
bool text_pieces_piece_list_equal(struct text_pieces_piece_list a, struct text_pieces_piece_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(text_pieces_piece_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int text_pieces_piece_list_compare(struct text_pieces_piece_list a, struct text_pieces_piece_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = text_pieces_piece_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct pieces pieces_clone(const struct pieces *x) {
    struct pieces copy = *x;
    copy.indices = size_size_map_clone(copy.indices);
    copy.members = text_pieces_piece_list_clone(copy.members);
    return copy;
}
bool pieces_equal(const struct pieces *a, const struct pieces *b) {
    return size_x8_equal(&a->keys, &b->keys) && size_size_map_equal(a->indices, b->indices) && text_pieces_piece_list_equal(a->members, b->members) && size_size_pair_equal(a->cursor, b->cursor);
}
int pieces_compare(const struct pieces *a, const struct pieces *b) {
    int order = size_x8_compare(&a->keys, &b->keys);
    if (!order) order = size_size_map_compare(a->indices, b->indices);
    if (!order) order = text_pieces_piece_list_compare(a->members, b->members);
    return order ? order : size_size_pair_compare(a->cursor, b->cursor);
}
struct break_point break_point_clone(struct break_point x) {
    return x;
}
bool break_point_equal(struct break_point a, struct break_point b) {
    return a.byte == b.byte && a.kind == b.kind;
}
int break_point_compare(struct break_point a, struct break_point b) {
    int order = (a.byte > b.byte) - (a.byte < b.byte);
    return order ? order : (a.kind > b.kind) - (a.kind < b.kind);
}
struct ends ends_clone(struct ends x) {
    return x;
}
bool ends_equal(struct ends a, struct ends b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ENDS_CONTENT:
        return a.content.stepped == b.content.stepped;
    case ENDS_HYPHEN:
        return a.hyphen.last == b.hyphen.last;
    default:
        return true;
    }
}
int ends_compare(struct ends a, struct ends b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ENDS_CONTENT: {
        return (a.content.stepped > b.content.stepped) - (a.content.stepped < b.content.stepped);
    }
    case ENDS_HYPHEN: {
        return (a.hyphen.last > b.hyphen.last) - (a.hyphen.last < b.hyphen.last);
    }
    default:
        return 0;
    }
}
struct ends_option ends_option_clone(struct ends_option x) {
    return x;
}
bool ends_option_equal(struct ends_option a, struct ends_option b) {
    return a.some == b.some && (!a.some || ends_equal(a.value, b.value));
}
int ends_option_compare(struct ends_option a, struct ends_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return ends_compare(a.value, b.value);
}
struct paint_job paint_job_clone(const struct paint_job *x) {
    struct paint_job copy = *x;
    copy.phase = paint_phase_clone(&copy.phase);
    copy.slots = paint_slot_list_clone(copy.slots);
    copy.spills = glyph_list_list_clone(copy.spills);
    copy.releases = fragment_arena_option_clone(copy.releases);
    copy.alignment = alignment_alignment_option_clone(copy.alignment);
    copy.order = size_list_clone(copy.order);
    copy.order_levels = u8_option_list_clone(copy.order_levels);
    copy.pieces = pieces_clone(&copy.pieces);
    copy.placed_pieces = placed_inline_list_clone(copy.placed_pieces);
    copy.glyphs = placed_glyph_list_clone(copy.glyphs);
    copy.text_ranges = placed_text_range_list_clone(copy.text_ranges);
    copy.atomics = placed_atomic_list_clone(copy.atomics);
    return copy;
}
bool paint_job_equal(const struct paint_job *a, const struct paint_job *b) {
    return paint_phase_equal(&a->phase, &b->phase) && a->start == b->start && a->end == b->end && a->first == b->first && a->fit_end == b->fit_end && a->ink_end == b->ink_end && a->places == b->places && size_option_equal(a->hyphen_end, b->hyphen_end) && line_selection_extension_layout_unit_pair_option_equal(a->selection_extension, b->selection_extension) && a->cursor == b->cursor && a->run == b->run && a->run_start == b->run_start && a->cluster_end == b->cluster_end && paint_slot_list_equal(a->slots, b->slots) && glyph_list_list_equal(a->spills, b->spills) && fragment_arena_option_equal(a->releases, b->releases) && alignment_alignment_option_equal(a->alignment, b->alignment) && a->needs_alignment == b->needs_alignment && a->ascent == b->ascent && a->descent == b->descent && a->x == b->x && a->used == b->used && a->available == b->available && a->spaces == b->spaces && a->skipped_space == b->skipped_space && a->share == b->share && a->break_spaces_text == b->break_spaces_text && size_size_pair_option_equal(a->text_ends, b->text_ends) && size_range_equal(a->prefix_spaces, b->prefix_spaces) && a->content_fits == b->content_fits && a->leading_end == b->leading_end && a->leading_width == b->leading_width && f64_x2_option_equal(a->justification_edges, b->justification_edges) && a->aligned == b->aligned && size_list_equal(a->order, b->order) && a->direct_ltr == b->direct_ltr && u8_option_list_equal(a->order_levels, b->order_levels) && a->visual_cursor == b->visual_cursor && pieces_equal(&a->pieces, &b->pieces) && placed_inline_list_equal(a->placed_pieces, b->placed_pieces) && a->has_empty_inline == b->has_empty_inline && a->has_line_content == b->has_line_content && f64_x2_option_equal(a->hanging, b->hanging) && placed_glyph_list_equal(a->glyphs, b->glyphs) && placed_text_range_list_equal(a->text_ranges, b->text_ranges) && a->range_count == b->range_count && a->pen_gap == b->pen_gap && placed_atomic_list_equal(a->atomics, b->atomics) && shape_failure_option_equal(a->shape_failure, b->shape_failure) && break_point_equal(a->b, b->b) && layout_unit_equal(a->block, b->block) && a->origin == b->origin && a->tab_offset == b->tab_offset && a->synchronous == b->synchronous && ends_option_equal(a->ends, b->ends) && a->space == b->space;
}
int paint_job_compare(const struct paint_job *a, const struct paint_job *b) {
    int order = paint_phase_compare(&a->phase, &b->phase);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->fit_end > b->fit_end) - (a->fit_end < b->fit_end);
    if (!order) order = (a->ink_end > b->ink_end) - (a->ink_end < b->ink_end);
    if (!order) order = (a->places > b->places) - (a->places < b->places);
    if (!order) order = size_option_compare(a->hyphen_end, b->hyphen_end);
    if (!order) order = line_selection_extension_layout_unit_pair_option_compare(a->selection_extension, b->selection_extension);
    if (!order) order = (a->cursor > b->cursor) - (a->cursor < b->cursor);
    if (!order) order = (a->run > b->run) - (a->run < b->run);
    if (!order) order = (a->run_start > b->run_start) - (a->run_start < b->run_start);
    if (!order) order = (a->cluster_end > b->cluster_end) - (a->cluster_end < b->cluster_end);
    if (!order) order = paint_slot_list_compare(a->slots, b->slots);
    if (!order) order = glyph_list_list_compare(a->spills, b->spills);
    if (!order) order = fragment_arena_option_compare(a->releases, b->releases);
    if (!order) order = alignment_alignment_option_compare(a->alignment, b->alignment);
    if (!order) order = (a->needs_alignment > b->needs_alignment) - (a->needs_alignment < b->needs_alignment);
    if (!order) order = (a->ascent > b->ascent) - (a->ascent < b->ascent);
    if (!order) order = (a->descent > b->descent) - (a->descent < b->descent);
    if (!order) order = (a->x > b->x) - (a->x < b->x);
    if (!order) order = (a->used > b->used) - (a->used < b->used);
    if (!order) order = (a->available > b->available) - (a->available < b->available);
    if (!order) order = (a->spaces > b->spaces) - (a->spaces < b->spaces);
    if (!order) order = (a->skipped_space > b->skipped_space) - (a->skipped_space < b->skipped_space);
    if (!order) order = (a->share > b->share) - (a->share < b->share);
    if (!order) order = (a->break_spaces_text > b->break_spaces_text) - (a->break_spaces_text < b->break_spaces_text);
    if (!order) order = size_size_pair_option_compare(a->text_ends, b->text_ends);
    if (!order) order = size_range_compare(a->prefix_spaces, b->prefix_spaces);
    if (!order) order = (a->content_fits > b->content_fits) - (a->content_fits < b->content_fits);
    if (!order) order = (a->leading_end > b->leading_end) - (a->leading_end < b->leading_end);
    if (!order) order = (a->leading_width > b->leading_width) - (a->leading_width < b->leading_width);
    if (!order) order = f64_x2_option_compare(a->justification_edges, b->justification_edges);
    if (!order) order = (a->aligned > b->aligned) - (a->aligned < b->aligned);
    if (!order) order = size_list_compare(a->order, b->order);
    if (!order) order = (a->direct_ltr > b->direct_ltr) - (a->direct_ltr < b->direct_ltr);
    if (!order) order = u8_option_list_compare(a->order_levels, b->order_levels);
    if (!order) order = (a->visual_cursor > b->visual_cursor) - (a->visual_cursor < b->visual_cursor);
    if (!order) order = pieces_compare(&a->pieces, &b->pieces);
    if (!order) order = placed_inline_list_compare(a->placed_pieces, b->placed_pieces);
    if (!order) order = (a->has_empty_inline > b->has_empty_inline) - (a->has_empty_inline < b->has_empty_inline);
    if (!order) order = (a->has_line_content > b->has_line_content) - (a->has_line_content < b->has_line_content);
    if (!order) order = f64_x2_option_compare(a->hanging, b->hanging);
    if (!order) order = placed_glyph_list_compare(a->glyphs, b->glyphs);
    if (!order) order = placed_text_range_list_compare(a->text_ranges, b->text_ranges);
    if (!order) order = (a->range_count > b->range_count) - (a->range_count < b->range_count);
    if (!order) order = (a->pen_gap > b->pen_gap) - (a->pen_gap < b->pen_gap);
    if (!order) order = placed_atomic_list_compare(a->atomics, b->atomics);
    if (!order) order = shape_failure_option_compare(a->shape_failure, b->shape_failure);
    if (!order) order = break_point_compare(a->b, b->b);
    if (!order) order = layout_unit_compare(a->block, b->block);
    if (!order) order = (a->origin > b->origin) - (a->origin < b->origin);
    if (!order) order = (a->tab_offset > b->tab_offset) - (a->tab_offset < b->tab_offset);
    if (!order) order = (a->synchronous > b->synchronous) - (a->synchronous < b->synchronous);
    if (!order) order = ends_option_compare(a->ends, b->ends);
    return order ? order : (a->space > b->space) - (a->space < b->space);
}
struct paint_job paint_job_default(void) {
    return (struct paint_job){.b = break_point_default()};
}
struct paint_job_option paint_job_option_clone(struct paint_job_option x) {
    struct paint_job_option copy = x;
    if (copy.some) copy.value = paint_job_clone(&copy.value);
    return copy;
}
bool paint_job_option_equal(struct paint_job_option a, struct paint_job_option b) {
    return a.some == b.some && (!a.some || paint_job_equal(&a.value, &b.value));
}
int paint_job_option_compare(struct paint_job_option a, struct paint_job_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return paint_job_compare(&a.value, &b.value);
}
struct lines_line_option lines_line_option_clone(struct lines_line_option x) {
    struct lines_line_option copy = x;
    if (copy.some) copy.value = lines_line_clone(&copy.value);
    return copy;
}
bool lines_line_option_equal(struct lines_line_option a, struct lines_line_option b) {
    return a.some == b.some && (!a.some || lines_line_equal(&a.value, &b.value));
}
int lines_line_option_compare(struct lines_line_option a, struct lines_line_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_line_compare(&a.value, &b.value);
}
struct lines_render lines_render_clone(const struct lines_render *x) {
    struct lines_render copy = *x;
    copy.paint = paint_job_option_clone(copy.paint);
    copy.best_line = lines_line_option_clone(copy.best_line);
    return copy;
}
bool lines_render_equal(const struct lines_render *a, const struct lines_render *b) {
    return a->tab_offset == b->tab_offset && a->origin == b->origin && a->width == b->width && attempt_equal(&a->attempt, &b->attempt) && paint_job_option_equal(a->paint, b->paint) && lines_line_option_equal(a->best_line, b->best_line);
}
int lines_render_compare(const struct lines_render *a, const struct lines_render *b) {
    int order = (a->tab_offset > b->tab_offset) - (a->tab_offset < b->tab_offset);
    if (!order) order = (a->origin > b->origin) - (a->origin < b->origin);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = attempt_compare(&a->attempt, &b->attempt);
    if (!order) order = paint_job_option_compare(a->paint, b->paint);
    return order ? order : lines_line_option_compare(a->best_line, b->best_line);
}
struct lines_render_option lines_render_option_clone(struct lines_render_option x) {
    struct lines_render_option copy = x;
    if (copy.some) copy.value = lines_render_clone(&copy.value);
    return copy;
}
bool lines_render_option_equal(struct lines_render_option a, struct lines_render_option b) {
    return a.some == b.some && (!a.some || lines_render_equal(&a.value, &b.value));
}
int lines_render_option_compare(struct lines_render_option a, struct lines_render_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_render_compare(&a.value, &b.value);
}
struct line_job line_job_clone(const struct line_job *x) {
    struct line_job copy = *x;
    copy.choices = break_point_list_x2_clone(&copy.choices);
    copy.paint_scratch = paint_scratch_clone(&copy.paint_scratch);
    copy.render = lines_render_option_clone(copy.render);
    return copy;
}
bool line_job_equal(const struct line_job *a, const struct line_job *b) {
    return a->start == b->start && layout_unit_equal(a->block, b->block) && a->continuation == b->continuation && a->break_cursor == b->break_cursor && a->filtering_band == b->filtering_band && break_point_list_x2_equal(&a->choices, &b->choices) && paint_scratch_equal(&a->paint_scratch, &b->paint_scratch) && lines_scan_option_equal(a->scan, b->scan) && a->synchronous == b->synchronous && lines_render_option_equal(a->render, b->render) && layout_unit_equal(a->probe_height, b->probe_height);
}
int line_job_compare(const struct line_job *a, const struct line_job *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = layout_unit_compare(a->block, b->block);
    if (!order) order = (a->continuation > b->continuation) - (a->continuation < b->continuation);
    if (!order) order = (a->break_cursor > b->break_cursor) - (a->break_cursor < b->break_cursor);
    if (!order) order = (a->filtering_band > b->filtering_band) - (a->filtering_band < b->filtering_band);
    if (!order) order = break_point_list_x2_compare(&a->choices, &b->choices);
    if (!order) order = paint_scratch_compare(&a->paint_scratch, &b->paint_scratch);
    if (!order) order = lines_scan_option_compare(a->scan, b->scan);
    if (!order) order = (a->synchronous > b->synchronous) - (a->synchronous < b->synchronous);
    if (!order) order = lines_render_option_compare(a->render, b->render);
    return order ? order : layout_unit_compare(a->probe_height, b->probe_height);
}
struct balance_policy balance_policy_clone(struct balance_policy x) {
    return x;
}
bool balance_policy_equal(struct balance_policy a, struct balance_policy b) {
    return a.select == b.select && a.max_lines == b.max_lines;
}
int balance_policy_compare(struct balance_policy a, struct balance_policy b) {
    int order = 0;
    return order ? order : (a.max_lines > b.max_lines) - (a.max_lines < b.max_lines);
}
struct lines_line_list lines_line_list_clone(struct lines_line_list x) {
    struct lines_line_list copy = COPY(x);
    EACH (item, copy) *item = lines_line_clone(item);
    return copy;
}
bool lines_line_list_equal(struct lines_line_list a, struct lines_line_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lines_line_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lines_line_list_compare(struct lines_line_list a, struct lines_line_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lines_line_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lines_line_list_option lines_line_list_option_clone(struct lines_line_list_option x) {
    struct lines_line_list_option copy = x;
    if (copy.some) copy.value = lines_line_list_clone(copy.value);
    return copy;
}
bool lines_line_list_option_equal(struct lines_line_list_option a, struct lines_line_list_option b) {
    return a.some == b.some && (!a.some || lines_line_list_equal(a.value, b.value));
}
int lines_line_list_option_compare(struct lines_line_list_option a, struct lines_line_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_line_list_compare(a.value, b.value);
}
struct balanced_lines balanced_lines_clone(const struct balanced_lines *x) {
    struct balanced_lines copy = *x;
    copy.greedy_job = line_job_clone(&copy.greedy_job);
    copy.greedy = lines_line_list_clone(copy.greedy);
    copy.candidates = break_point_list_clone(copy.candidates);
    copy.forced = size_list_clone(copy.forced);
    copy.paint = paint_job_option_clone(copy.paint);
    copy.output = size_list_option_clone(copy.output);
    copy.fallback = lines_line_list_option_clone(copy.fallback);
    return copy;
}
bool balanced_lines_equal(const struct balanced_lines *a, const struct balanced_lines *b) {
    return line_job_equal(&a->greedy_job, &b->greedy_job) && lines_line_list_equal(a->greedy, b->greedy) && a->breaks_read == b->breaks_read && break_point_list_equal(a->candidates, b->candidates) && size_list_equal(a->forced, b->forced) && a->search == b->search && paint_job_option_equal(a->paint, b->paint) && size_list_option_equal(a->output, b->output) && size_option_equal(a->chosen, b->chosen) && a->start == b->start && layout_unit_equal(a->block, b->block) && lines_line_list_option_equal(a->fallback, b->fallback);
}
int balanced_lines_compare(const struct balanced_lines *a, const struct balanced_lines *b) {
    int order = line_job_compare(&a->greedy_job, &b->greedy_job);
    if (!order) order = lines_line_list_compare(a->greedy, b->greedy);
    if (!order) order = (a->breaks_read > b->breaks_read) - (a->breaks_read < b->breaks_read);
    if (!order) order = break_point_list_compare(a->candidates, b->candidates);
    if (!order) order = size_list_compare(a->forced, b->forced);
    if (!order) order = 0;
    if (!order) order = paint_job_option_compare(a->paint, b->paint);
    if (!order) order = size_list_option_compare(a->output, b->output);
    if (!order) order = size_option_compare(a->chosen, b->chosen);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = layout_unit_compare(a->block, b->block);
    return order ? order : lines_line_list_option_compare(a->fallback, b->fallback);
}
struct spaced_hyphen spaced_hyphen_clone(const struct spaced_hyphen *x) {
    struct spaced_hyphen copy = *x;
    copy.glyphs = shaped_run_clone(&copy.glyphs);
    return copy;
}
bool spaced_hyphen_equal(const struct spaced_hyphen *a, const struct spaced_hyphen *b) {
    return a->cell == b->cell && a->end == b->end && a->width == b->width && shaped_run_equal(&a->glyphs, &b->glyphs) && a->following == b->following;
}
int spaced_hyphen_compare(const struct spaced_hyphen *a, const struct spaced_hyphen *b) {
    int order = (a->cell > b->cell) - (a->cell < b->cell);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = shaped_run_compare(&a->glyphs, &b->glyphs);
    return order ? order : (a->following > b->following) - (a->following < b->following);
}
struct slot_glyphs slot_glyphs_clone(struct slot_glyphs x) {
    return x;
}
bool slot_glyphs_equal(struct slot_glyphs a, struct slot_glyphs b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SLOT_GLYPHS_ONE:
        return glyph_equal(a.one, b.one);
    case SLOT_GLYPHS_MANY:
        return a.many == b.many;
    default:
        return true;
    }
}
int slot_glyphs_compare(struct slot_glyphs a, struct slot_glyphs b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SLOT_GLYPHS_ONE: {
        return glyph_compare(a.one, b.one);
    }
    case SLOT_GLYPHS_MANY: {
        return (a.many > b.many) - (a.many < b.many);
    }
    default:
        return 0;
    }
}
struct alignment_extent alignment_extent_clone(struct alignment_extent x) {
    return x;
}
bool alignment_extent_equal(struct alignment_extent a, struct alignment_extent b) {
    return a.above == b.above && a.below == b.below;
}
int alignment_extent_compare(struct alignment_extent a, struct alignment_extent b) {
    int order = (a.above > b.above) - (a.above < b.above);
    return order ? order : (a.below > b.below) - (a.below < b.below);
}
struct alignment_relative alignment_relative_clone(struct alignment_relative x) {
    return x;
}
bool alignment_relative_equal(struct alignment_relative a, struct alignment_relative b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ALIGNMENT_RELATIVE_BASELINE:
        return a.baseline == b.baseline;
    case ALIGNMENT_RELATIVE_TOP:
        return a.top == b.top;
    case ALIGNMENT_RELATIVE_BOTTOM:
        return a.bottom == b.bottom;
    default:
        return true;
    }
}
int alignment_relative_compare(struct alignment_relative a, struct alignment_relative b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ALIGNMENT_RELATIVE_BASELINE: {
        return (a.baseline > b.baseline) - (a.baseline < b.baseline);
    }
    case ALIGNMENT_RELATIVE_TOP: {
        return (a.top > b.top) - (a.top < b.top);
    }
    case ALIGNMENT_RELATIVE_BOTTOM: {
        return (a.bottom > b.bottom) - (a.bottom < b.bottom);
    }
    default:
        return 0;
    }
}
struct attachment attachment_clone(struct attachment x) {
    return x;
}
bool attachment_equal(struct attachment a, struct attachment b) {
    return a.group == b.group && alignment_relative_equal(a.relative, b.relative);
}
int attachment_compare(struct attachment a, struct attachment b) {
    int order = (a.group > b.group) - (a.group < b.group);
    return order ? order : alignment_relative_compare(a.relative, b.relative);
}
struct paint_slot paint_slot_clone(const struct paint_slot *x) {
    return *x;
}
bool paint_slot_equal(const struct paint_slot *a, const struct paint_slot *b) {
    return a->text_item == b->text_item && a->advance == b->advance && f64_x2_equal(&a->visual_edges, &b->visual_edges) && size_option_equal(a->opening_box, b->opening_box) && slot_glyphs_equal(a->glyphs, b->glyphs) && font_instance_equal(a->font, b->font) && a->source_end == b->source_end && alignment_extent_equal(a->extent, b->extent) && a->line_height == b->line_height && style_vertical_align_equal(a->align, b->align) && attachment_equal(a->attachment, b->attachment) && a->measured == b->measured && a->trimmed == b->trimmed && a->fits_line == b->fits_line;
}
int paint_slot_compare(const struct paint_slot *a, const struct paint_slot *b) {
    int order = (a->text_item > b->text_item) - (a->text_item < b->text_item);
    if (!order) order = (a->advance > b->advance) - (a->advance < b->advance);
    if (!order) order = f64_x2_compare(&a->visual_edges, &b->visual_edges);
    if (!order) order = size_option_compare(a->opening_box, b->opening_box);
    if (!order) order = slot_glyphs_compare(a->glyphs, b->glyphs);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = (a->source_end > b->source_end) - (a->source_end < b->source_end);
    if (!order) order = alignment_extent_compare(a->extent, b->extent);
    if (!order) order = (a->line_height > b->line_height) - (a->line_height < b->line_height);
    if (!order) order = style_vertical_align_compare(a->align, b->align);
    if (!order) order = attachment_compare(a->attachment, b->attachment);
    if (!order) order = (a->measured > b->measured) - (a->measured < b->measured);
    if (!order) order = (a->trimmed > b->trimmed) - (a->trimmed < b->trimmed);
    return order ? order : (a->fits_line > b->fits_line) - (a->fits_line < b->fits_line);
}
struct paint_slot paint_slot_default(void) {
    return (struct paint_slot){.font = font_instance_default(), .attachment = attachment_default()};
}
struct alignment_extent_style_vertical_align_pair alignment_extent_style_vertical_align_pair_clone(const struct alignment_extent_style_vertical_align_pair *x) {
    return *x;
}
bool alignment_extent_style_vertical_align_pair_equal(const struct alignment_extent_style_vertical_align_pair *a, const struct alignment_extent_style_vertical_align_pair *b) {
    return alignment_extent_equal(a->first, b->first) && style_vertical_align_equal(a->second, b->second);
}
int alignment_extent_style_vertical_align_pair_compare(const struct alignment_extent_style_vertical_align_pair *a, const struct alignment_extent_style_vertical_align_pair *b) {
    int order = alignment_extent_compare(a->first, b->first);
    return order ? order : style_vertical_align_compare(a->second, b->second);
}
struct alignment_extent_style_vertical_align_pair_option alignment_extent_style_vertical_align_pair_option_clone(struct alignment_extent_style_vertical_align_pair_option x) {
    return x;
}
bool alignment_extent_style_vertical_align_pair_option_equal(struct alignment_extent_style_vertical_align_pair_option a, struct alignment_extent_style_vertical_align_pair_option b) {
    return a.some == b.some && (!a.some || alignment_extent_style_vertical_align_pair_equal(&a.value, &b.value));
}
int alignment_extent_style_vertical_align_pair_option_compare(struct alignment_extent_style_vertical_align_pair_option a, struct alignment_extent_style_vertical_align_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return alignment_extent_style_vertical_align_pair_compare(&a.value, &b.value);
}
struct alignment_group alignment_group_clone(const struct alignment_group *x) {
    return *x;
}
bool alignment_group_equal(const struct alignment_group *a, const struct alignment_group *b) {
    return size_option_equal(a->inline_, b->inline_) && a->style == b->style && font_metrics_equal(a->font, b->font) && alignment_extent_equal(a->extent, b->extent) && a->parent == b->parent && a->anchor == b->anchor && alignment_extent_style_vertical_align_pair_option_equal(a->required, b->required) && attachment_equal(a->attachment, b->attachment) && a->down == b->down;
}
int alignment_group_compare(const struct alignment_group *a, const struct alignment_group *b) {
    int order = size_option_compare(a->inline_, b->inline_);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    if (!order) order = font_metrics_compare(a->font, b->font);
    if (!order) order = alignment_extent_compare(a->extent, b->extent);
    if (!order) order = (a->parent > b->parent) - (a->parent < b->parent);
    if (!order) order = (a->anchor > b->anchor) - (a->anchor < b->anchor);
    if (!order) order = alignment_extent_style_vertical_align_pair_option_compare(a->required, b->required);
    if (!order) order = attachment_compare(a->attachment, b->attachment);
    return order ? order : (a->down > b->down) - (a->down < b->down);
}
struct simple_ltr_header simple_ltr_header_clone(const struct simple_ltr_header *x) {
    return *x;
}
bool simple_ltr_header_equal(const struct simple_ltr_header *a, const struct simple_ltr_header *b) {
    return size_range_equal(a->runs, b->runs) && a->base == b->base && size_option_equal(a->forced_break, b->forced_break);
}
int simple_ltr_header_compare(const struct simple_ltr_header *a, const struct simple_ltr_header *b) {
    int order = size_range_compare(a->runs, b->runs);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    return order ? order : size_option_compare(a->forced_break, b->forced_break);
}
struct pieces_run pieces_run_clone(const struct pieces_run *x) {
    return *x;
}
bool pieces_run_equal(const struct pieces_run *a, const struct pieces_run *b) {
    return a->item == b->item && leaf_equal(a->leaf, b->leaf) && u8_option_equal(a->level, b->level) && a->left == b->left && a->right == b->right && layout_unit_equal(a->baseline, b->baseline) && a->style == b->style;
}
int pieces_run_compare(const struct pieces_run *a, const struct pieces_run *b) {
    int order = (a->item > b->item) - (a->item < b->item);
    if (!order) order = leaf_compare(a->leaf, b->leaf);
    if (!order) order = u8_option_compare(a->level, b->level);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    return order ? order : (a->style > b->style) - (a->style < b->style);
}
struct pieces_run_list pieces_run_list_clone(struct pieces_run_list x) {
    struct pieces_run_list copy = COPY(x);
    return copy;
}
bool pieces_run_list_equal(struct pieces_run_list a, struct pieces_run_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(pieces_run_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int pieces_run_list_compare(struct pieces_run_list a, struct pieces_run_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = pieces_run_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct text_pieces_piece text_pieces_piece_clone(const struct text_pieces_piece *x) {
    struct text_pieces_piece copy = *x;
    copy.fragments = f64_x2_list_clone(copy.fragments);
    copy.runs = pieces_run_list_clone(copy.runs);
    copy.descendant_fragments = size_size_pair_set_clone(copy.descendant_fragments);
    return copy;
}
bool text_pieces_piece_equal(const struct text_pieces_piece *a, const struct text_pieces_piece *b) {
    return a->box_index == b->box_index && a->first == b->first && a->last == b->last && a->has_content == b->has_content && a->removed == b->removed && bool_x2_equal(&a->present, &b->present) && inline_edge_x2_equal(&a->edges, &b->edges) && a->left == b->left && a->right == b->right && layout_unit_equal(a->baseline, b->baseline) && f64_x2_list_equal(a->fragments, b->fragments) && f64_x2_option_equal(a->fragment, b->fragment) && a->next_visual == b->next_visual && pieces_run_list_equal(a->runs, b->runs) && size_size_pair_set_equal(a->descendant_fragments, b->descendant_fragments) && a->last_visual == b->last_visual;
}
int text_pieces_piece_compare(const struct text_pieces_piece *a, const struct text_pieces_piece *b) {
    int order = (a->box_index > b->box_index) - (a->box_index < b->box_index);
    if (!order) order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->last > b->last) - (a->last < b->last);
    if (!order) order = (a->has_content > b->has_content) - (a->has_content < b->has_content);
    if (!order) order = (a->removed > b->removed) - (a->removed < b->removed);
    if (!order) order = bool_x2_compare(&a->present, &b->present);
    if (!order) order = inline_edge_x2_compare(&a->edges, &b->edges);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->right > b->right) - (a->right < b->right);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = f64_x2_list_compare(a->fragments, b->fragments);
    if (!order) order = f64_x2_option_compare(a->fragment, b->fragment);
    if (!order) order = (a->next_visual > b->next_visual) - (a->next_visual < b->next_visual);
    if (!order) order = pieces_run_list_compare(a->runs, b->runs);
    if (!order) order = size_size_pair_set_compare(a->descendant_fragments, b->descendant_fragments);
    return order ? order : (a->last_visual > b->last_visual) - (a->last_visual < b->last_visual);
}
struct line_offer line_offer_clone(struct line_offer x) {
    return x;
}
bool line_offer_equal(struct line_offer a, struct line_offer b) {
    return layout_unit_equal(a.width, b.width) && layout_unit_equal(a.indent, b.indent) && a.filter == b.filter;
}
int line_offer_compare(struct line_offer a, struct line_offer b) {
    int order = layout_unit_compare(a.width, b.width);
    if (!order) order = layout_unit_compare(a.indent, b.indent);
    return order ? order : (a.filter > b.filter) - (a.filter < b.filter);
}
struct break_state_break_state_pair_list break_state_break_state_pair_list_clone(struct break_state_break_state_pair_list x) {
    struct break_state_break_state_pair_list copy = COPY(x);
    return copy;
}
bool break_state_break_state_pair_list_equal(struct break_state_break_state_pair_list a, struct break_state_break_state_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(break_state_break_state_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int break_state_break_state_pair_list_compare(struct break_state_break_state_pair_list a, struct break_state_break_state_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = break_state_break_state_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct edit_state edit_state_clone(const struct edit_state *x) {
    struct edit_state copy = *x;
    copy.checkpoints = checkpoint_list_clone(copy.checkpoints);
    copy.break_states = break_state_break_state_pair_list_clone(copy.break_states);
    copy.cluster_starts = u32_list_clone(copy.cluster_starts);
    return copy;
}
bool edit_state_equal(const struct edit_state *a, const struct edit_state *b) {
    return checkpoint_list_equal(a->checkpoints, b->checkpoints) && break_state_break_state_pair_list_equal(a->break_states, b->break_states) && u32_list_equal(a->cluster_starts, b->cluster_starts);
}
int edit_state_compare(const struct edit_state *a, const struct edit_state *b) {
    int order = checkpoint_list_compare(a->checkpoints, b->checkpoints);
    if (!order) order = break_state_break_state_pair_list_compare(a->break_states, b->break_states);
    return order ? order : u32_list_compare(a->cluster_starts, b->cluster_starts);
}
struct spaced_hyphen_list spaced_hyphen_list_clone(struct spaced_hyphen_list x) {
    struct spaced_hyphen_list copy = COPY(x);
    EACH (item, copy) *item = spaced_hyphen_clone(item);
    return copy;
}
bool spaced_hyphen_list_equal(struct spaced_hyphen_list a, struct spaced_hyphen_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(spaced_hyphen_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int spaced_hyphen_list_compare(struct spaced_hyphen_list a, struct spaced_hyphen_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = spaced_hyphen_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_tab_stop_pair_list size_tab_stop_pair_list_clone(struct size_tab_stop_pair_list x) {
    struct size_tab_stop_pair_list copy = COPY(x);
    return copy;
}
bool size_tab_stop_pair_list_equal(struct size_tab_stop_pair_list a, struct size_tab_stop_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_tab_stop_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_tab_stop_pair_list_compare(struct size_tab_stop_pair_list a, struct size_tab_stop_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_tab_stop_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct rare_data rare_data_clone(const struct rare_data *x) {
    struct rare_data copy = *x;
    copy.bases = u8_list_clone(copy.bases);
    copy.break_space_items = size_range_list_clone(copy.break_space_items);
    copy.spaced_hyphens = spaced_hyphen_list_clone(copy.spaced_hyphens);
    copy.tabs = size_tab_stop_pair_list_clone(copy.tabs);
    copy.edge_width = f64_f64_pair_list_clone(copy.edge_width);
    copy.edge_prefix = f64_list_clone(copy.edge_prefix);
    copy.removed_edge_prefix = f64_list_clone(copy.removed_edge_prefix);
    copy.style_fonts = font_metrics_list_clone(copy.style_fonts);
    copy.word_segmentations = segmentation_list_clone(copy.word_segmentations);
    copy.vertical_calc = calc_expression_list_clone(copy.vertical_calc);
    return copy;
}
bool rare_data_equal(const struct rare_data *a, const struct rare_data *b) {
    return u8_list_equal(a->bases, b->bases) && size_range_list_equal(a->break_space_items, b->break_space_items) && spaced_hyphen_list_equal(a->spaced_hyphens, b->spaced_hyphens) && size_tab_stop_pair_list_equal(a->tabs, b->tabs) && f64_f64_pair_list_equal(a->edge_width, b->edge_width) && f64_list_equal(a->edge_prefix, b->edge_prefix) && f64_list_equal(a->removed_edge_prefix, b->removed_edge_prefix) && font_metrics_list_equal(a->style_fonts, b->style_fonts) && segmentation_list_equal(a->word_segmentations, b->word_segmentations) && calc_expression_list_equal(a->vertical_calc, b->vertical_calc);
}
int rare_data_compare(const struct rare_data *a, const struct rare_data *b) {
    int order = u8_list_compare(a->bases, b->bases);
    if (!order) order = size_range_list_compare(a->break_space_items, b->break_space_items);
    if (!order) order = spaced_hyphen_list_compare(a->spaced_hyphens, b->spaced_hyphens);
    if (!order) order = size_tab_stop_pair_list_compare(a->tabs, b->tabs);
    if (!order) order = f64_f64_pair_list_compare(a->edge_width, b->edge_width);
    if (!order) order = f64_list_compare(a->edge_prefix, b->edge_prefix);
    if (!order) order = f64_list_compare(a->removed_edge_prefix, b->removed_edge_prefix);
    if (!order) order = font_metrics_list_compare(a->style_fonts, b->style_fonts);
    if (!order) order = segmentation_list_compare(a->word_segmentations, b->word_segmentations);
    return order ? order : calc_expression_list_compare(a->vertical_calc, b->vertical_calc);
}
struct prepared_core prepared_core_clone(const struct prepared_core *x) {
    struct prepared_core copy = *x;
    copy.flow = items_flow_clone(&copy.flow);
    copy.styles = SHARE(copy.styles);
    copy.bidi = bidi_paragraph_clone(&copy.bidi);
    copy.breaks = break_point_list_clone(copy.breaks);
    copy.itemization = itemization_clone(&copy.itemization);
    copy.runs = cached_runs_clone(&copy.runs);
    copy.prefix = f64_list_clone(copy.prefix);
    copy.trim_end = u32_list_clone(copy.trim_end);
    copy.trim_start = u32_list_clone(copy.trim_start);
    copy.metrics = font_metrics_list_clone(copy.metrics);
    copy.rare = copy.rare ? BOX(rare_data_clone(copy.rare)) : nullptr;
    copy.edit = copy.edit ? BOX(edit_state_clone(copy.edit)) : nullptr;
    return copy;
}
bool prepared_core_equal(const struct prepared_core *a, const struct prepared_core *b) {
    return items_flow_equal(&a->flow, &b->flow) && (a->styles == b->styles || (a->styles && b->styles && style_text_style_list_equal((*a->styles), (*b->styles)))) && bidi_paragraph_equal(&a->bidi, &b->bidi) && break_point_list_equal(a->breaks, b->breaks) && itemization_equal(&a->itemization, &b->itemization) && cached_runs_equal(&a->runs, &b->runs) && shape_failure_option_equal(a->shape_failure, b->shape_failure) && a->default_base == b->default_base && a->direction == b->direction && a->joining == b->joining && shaper_capabilities_equal(a->shaper_caps, b->shaper_caps) && a->all_breaks_prefix_exact == b->all_breaks_prefix_exact && a->soft_breaks_prefix_exact == b->soft_breaks_prefix_exact && a->plain_prefix_header == b->plain_prefix_header && a->has_joining_runs == b->has_joining_runs && a->has_negative_edges == b->has_negative_edges && a->plain_measure == b->plain_measure && a->estimated_heap_bytes == b->estimated_heap_bytes && a->tab_size == b->tab_size && f64_list_equal(a->prefix, b->prefix) && u32_list_equal(a->trim_end, b->trim_end) && u32_list_equal(a->trim_start, b->trim_start) && font_metrics_list_equal(a->metrics, b->metrics) && font_metrics_equal(a->strut, b->strut) && (a->rare == b->rare || (a->rare && b->rare && rare_data_equal(a->rare, b->rare))) && (a->edit == b->edit || (a->edit && b->edit && edit_state_equal(a->edit, b->edit)));
}
int prepared_core_compare(const struct prepared_core *a, const struct prepared_core *b) {
    int order = items_flow_compare(&a->flow, &b->flow);
    if (!order) order = (!a->styles || !b->styles ? !!a->styles - !!b->styles : style_text_style_list_compare((*a->styles), (*b->styles)));
    if (!order) order = bidi_paragraph_compare(&a->bidi, &b->bidi);
    if (!order) order = break_point_list_compare(a->breaks, b->breaks);
    if (!order) order = itemization_compare(&a->itemization, &b->itemization);
    if (!order) order = cached_runs_compare(&a->runs, &b->runs);
    if (!order) order = shape_failure_option_compare(a->shape_failure, b->shape_failure);
    if (!order) order = (a->default_base > b->default_base) - (a->default_base < b->default_base);
    if (!order) order = (a->direction > b->direction) - (a->direction < b->direction);
    if (!order) order = (a->joining > b->joining) - (a->joining < b->joining);
    if (!order) order = shaper_capabilities_compare(a->shaper_caps, b->shaper_caps);
    if (!order) order = (a->all_breaks_prefix_exact > b->all_breaks_prefix_exact) - (a->all_breaks_prefix_exact < b->all_breaks_prefix_exact);
    if (!order) order = (a->soft_breaks_prefix_exact > b->soft_breaks_prefix_exact) - (a->soft_breaks_prefix_exact < b->soft_breaks_prefix_exact);
    if (!order) order = (a->plain_prefix_header > b->plain_prefix_header) - (a->plain_prefix_header < b->plain_prefix_header);
    if (!order) order = (a->has_joining_runs > b->has_joining_runs) - (a->has_joining_runs < b->has_joining_runs);
    if (!order) order = (a->has_negative_edges > b->has_negative_edges) - (a->has_negative_edges < b->has_negative_edges);
    if (!order) order = (a->plain_measure > b->plain_measure) - (a->plain_measure < b->plain_measure);
    if (!order) order = (a->estimated_heap_bytes > b->estimated_heap_bytes) - (a->estimated_heap_bytes < b->estimated_heap_bytes);
    if (!order) order = (a->tab_size > b->tab_size) - (a->tab_size < b->tab_size);
    if (!order) order = f64_list_compare(a->prefix, b->prefix);
    if (!order) order = u32_list_compare(a->trim_end, b->trim_end);
    if (!order) order = u32_list_compare(a->trim_start, b->trim_start);
    if (!order) order = font_metrics_list_compare(a->metrics, b->metrics);
    if (!order) order = font_metrics_compare(a->strut, b->strut);
    if (!order) order = (!a->rare || !b->rare ? !!a->rare - !!b->rare : rare_data_compare(a->rare, b->rare));
    return order ? order : (!a->edit || !b->edit ? !!a->edit - !!b->edit : edit_state_compare(a->edit, b->edit));
}
struct query_settings query_settings_clone(struct query_settings x) {
    struct query_settings copy = x;
    copy.vertical_calc = calc_expression_list_clone(copy.vertical_calc);
    return copy;
}
bool query_settings_equal(struct query_settings a, struct query_settings b) {
    return layout_unit_equal(a.width, b.width) && layout_unit_equal(a.indent, b.indent) && a.joining == b.joining && calc_expression_list_equal(a.vertical_calc, b.vertical_calc);
}
int query_settings_compare(struct query_settings a, struct query_settings b) {
    int order = layout_unit_compare(a.width, b.width);
    if (!order) order = layout_unit_compare(a.indent, b.indent);
    if (!order) order = (a.joining > b.joining) - (a.joining < b.joining);
    return order ? order : calc_expression_list_compare(a.vertical_calc, b.vertical_calc);
}
struct prepared_ref prepared_ref_clone(const struct prepared_ref *x) {
    struct prepared_ref copy = *x;
    copy.settings = query_settings_clone(copy.settings);
    return copy;
}
bool prepared_ref_equal(const struct prepared_ref *a, const struct prepared_ref *b) {
    return (a->core == b->core || (a->core && b->core && prepared_core_equal(a->core, b->core))) && query_settings_equal(a->settings, b->settings) && a->filter == b->filter;
}
int prepared_ref_compare(const struct prepared_ref *a, const struct prepared_ref *b) {
    int order = (!a->core || !b->core ? !!a->core - !!b->core : prepared_core_compare(a->core, b->core));
    if (!order) order = query_settings_compare(a->settings, b->settings);
    return order ? order : (a->filter > b->filter) - (a->filter < b->filter);
}
struct prepared_prepared prepared_prepared_clone(const struct prepared_prepared *x) {
    struct prepared_prepared copy = *x;
    copy.core = SHARE(copy.core);
    copy.settings = lines_settings_clone(&copy.settings);
    return copy;
}
bool prepared_prepared_equal(const struct prepared_prepared *a, const struct prepared_prepared *b) {
    return (a->core == b->core || (a->core && b->core && prepared_core_equal(a->core, b->core))) && lines_settings_equal(&a->settings, &b->settings) && a->filter == b->filter;
}
int prepared_prepared_compare(const struct prepared_prepared *a, const struct prepared_prepared *b) {
    int order = (!a->core || !b->core ? !!a->core - !!b->core : prepared_core_compare(a->core, b->core));
    if (!order) order = lines_settings_compare(&a->settings, &b->settings);
    return order ? order : (a->filter > b->filter) - (a->filter < b->filter);
}
struct line_start line_start_clone(struct line_start x) {
    return x;
}
bool line_start_equal(struct line_start a, struct line_start b) {
    return a.start == b.start && layout_unit_equal(a.block, b.block) && a.break_cursor == b.break_cursor;
}
int line_start_compare(struct line_start a, struct line_start b) {
    int order = (a.start > b.start) - (a.start < b.start);
    if (!order) order = layout_unit_compare(a.block, b.block);
    return order ? order : (a.break_cursor > b.break_cursor) - (a.break_cursor < b.break_cursor);
}
struct line_cursor line_cursor_clone(struct line_cursor x) {
    return x;
}
bool line_cursor_equal(struct line_cursor a, struct line_cursor b) {
    return a.cell == b.cell;
}
int line_cursor_compare(struct line_cursor a, struct line_cursor b) {
    return (a.cell > b.cell) - (a.cell < b.cell);
}
struct line_range line_range_clone(const struct line_range *x) {
    return *x;
}
bool line_range_equal(const struct line_range *a, const struct line_range *b) {
    return size_size_pair_equal(a->cells, b->cells) && size_size_pair_equal(a->bytes, b->bytes) && size_size_pair_equal(a->source, b->source) && layout_unit_equal(a->used, b->used) && layout_unit_equal(a->height, b->height) && layout_unit_equal(a->baseline, b->baseline) && a->forced == b->forced && line_cursor_equal(a->next, b->next);
}
int line_range_compare(const struct line_range *a, const struct line_range *b) {
    int order = size_size_pair_compare(a->cells, b->cells);
    if (!order) order = size_size_pair_compare(a->bytes, b->bytes);
    if (!order) order = size_size_pair_compare(a->source, b->source);
    if (!order) order = layout_unit_compare(a->used, b->used);
    if (!order) order = layout_unit_compare(a->height, b->height);
    if (!order) order = layout_unit_compare(a->baseline, b->baseline);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    return order ? order : line_cursor_compare(a->next, b->next);
}
struct text_block_metrics text_block_metrics_clone(struct text_block_metrics x) {
    return x;
}
bool text_block_metrics_equal(struct text_block_metrics a, struct text_block_metrics b) {
    return a.line_count == b.line_count && layout_unit_equal(a.height, b.height) && layout_unit_equal(a.max_line_width, b.max_line_width);
}
int text_block_metrics_compare(struct text_block_metrics a, struct text_block_metrics b) {
    int order = (a.line_count > b.line_count) - (a.line_count < b.line_count);
    if (!order) order = layout_unit_compare(a.height, b.height);
    return order ? order : layout_unit_compare(a.max_line_width, b.max_line_width);
}
struct walk_outcome_text_block_metrics walk_outcome_text_block_metrics_clone(struct walk_outcome_text_block_metrics x) {
    return x;
}
bool walk_outcome_text_block_metrics_equal(struct walk_outcome_text_block_metrics a, struct walk_outcome_text_block_metrics b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT:
        return text_block_metrics_equal(a.exact, b.exact);
    case WALK_OUTCOME_TEXT_BLOCK_METRICS_ESTIMATED:
        return text_block_metrics_equal(a.estimated, b.estimated);
    default:
        return true;
    }
}
int walk_outcome_text_block_metrics_compare(struct walk_outcome_text_block_metrics a, struct walk_outcome_text_block_metrics b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case WALK_OUTCOME_TEXT_BLOCK_METRICS_EXACT: {
        return text_block_metrics_compare(a.exact, b.exact);
    }
    case WALK_OUTCOME_TEXT_BLOCK_METRICS_ESTIMATED: {
        return text_block_metrics_compare(a.estimated, b.estimated);
    }
    default:
        return 0;
    }
}
struct walk_outcome_line_range walk_outcome_line_range_clone(const struct walk_outcome_line_range *x) {
    return *x;
}
bool walk_outcome_line_range_equal(const struct walk_outcome_line_range *a, const struct walk_outcome_line_range *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WALK_OUTCOME_LINE_RANGE_EXACT:
        return line_range_equal(&a->exact, &b->exact);
    case WALK_OUTCOME_LINE_RANGE_ESTIMATED:
        return line_range_equal(&a->estimated, &b->estimated);
    default:
        return true;
    }
}
int walk_outcome_line_range_compare(const struct walk_outcome_line_range *a, const struct walk_outcome_line_range *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WALK_OUTCOME_LINE_RANGE_EXACT: {
        return line_range_compare(&a->exact, &b->exact);
    }
    case WALK_OUTCOME_LINE_RANGE_ESTIMATED: {
        return line_range_compare(&a->estimated, &b->estimated);
    }
    default:
        return 0;
    }
}
struct tight_width_needs_shaper tight_width_needs_shaper_clone(struct tight_width_needs_shaper x) {
    return x;
}
bool tight_width_needs_shaper_equal(struct tight_width_needs_shaper a, struct tight_width_needs_shaper b) {
    (void)a;
    (void)b;
    return true;
}
int tight_width_needs_shaper_compare(struct tight_width_needs_shaper a, struct tight_width_needs_shaper b) {
    (void)a;
    (void)b;
    return 0;
}
struct scan_summary scan_summary_clone(const struct scan_summary *x) {
    return *x;
}
bool scan_summary_equal(const struct scan_summary *a, const struct scan_summary *b) {
    return a->indent == b->indent && a->width == b->width && a->last_idx == b->last_idx && a->end == b->end && break_point_equal(a->point, b->point) && a->last_used == b->last_used && a->has_earlier == b->has_earlier;
}
int scan_summary_compare(const struct scan_summary *a, const struct scan_summary *b) {
    int order = (a->indent > b->indent) - (a->indent < b->indent);
    if (!order) order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->last_idx > b->last_idx) - (a->last_idx < b->last_idx);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = break_point_compare(a->point, b->point);
    if (!order) order = (a->last_used > b->last_used) - (a->last_used < b->last_used);
    return order ? order : (a->has_earlier > b->has_earlier) - (a->has_earlier < b->has_earlier);
}
struct safe_bits safe_bits_clone(const struct safe_bits *x) {
    struct safe_bits copy = *x;
    switch (copy.kind) {
    case SAFE_BITS_HEAP:
        copy.heap = u64_list_clone(copy.heap);
        break;
    default:
        break;
    }
    return copy;
}
bool safe_bits_equal(const struct safe_bits *a, const struct safe_bits *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case SAFE_BITS_INLINE:
        return a->inline_ == b->inline_;
    case SAFE_BITS_HEAP:
        return u64_list_equal(a->heap, b->heap);
    default:
        return true;
    }
}
int safe_bits_compare(const struct safe_bits *a, const struct safe_bits *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case SAFE_BITS_INLINE: {
        return (a->inline_ > b->inline_) - (a->inline_ < b->inline_);
    }
    case SAFE_BITS_HEAP: {
        return u64_list_compare(a->heap, b->heap);
    }
    default:
        return 0;
    }
}
struct cached_run cached_run_clone(const struct cached_run *x) {
    struct cached_run copy = *x;
    copy.glyphs = glyph_list_clone(copy.glyphs);
    copy.safe = safe_bits_clone(&copy.safe);
    copy.clusters = u32_list_option_clone(copy.clusters);
    return copy;
}
bool cached_run_equal(const struct cached_run *a, const struct cached_run *b) {
    return itemize_run_equal(&a->run, &b->run) && glyph_list_equal(a->glyphs, b->glyphs) && font_instance_equal(a->font, b->font) && safe_bits_equal(&a->safe, &b->safe) && u32_list_option_equal(a->clusters, b->clusters);
}
int cached_run_compare(const struct cached_run *a, const struct cached_run *b) {
    int order = itemize_run_compare(&a->run, &b->run);
    if (!order) order = glyph_list_compare(a->glyphs, b->glyphs);
    if (!order) order = font_instance_compare(a->font, b->font);
    if (!order) order = safe_bits_compare(&a->safe, &b->safe);
    return order ? order : u32_list_option_compare(a->clusters, b->clusters);
}
struct line_source line_source_clone(const struct line_source *x) {
    struct line_source copy = *x;
    switch (copy.kind) {
    case LINE_SOURCE_SHAPE:
        copy.shape = isolated_shape_clone(&copy.shape);
        break;
    default:
        break;
    }
    return copy;
}
bool line_source_equal(const struct line_source *a, const struct line_source *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LINE_SOURCE_CACHED:
        return size_range_equal(a->cached, b->cached);
    case LINE_SOURCE_SHAPE:
        return isolated_shape_equal(&a->shape, &b->shape);
    default:
        return true;
    }
}
int line_source_compare(const struct line_source *a, const struct line_source *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LINE_SOURCE_CACHED: {
        return size_range_compare(a->cached, b->cached);
    }
    case LINE_SOURCE_SHAPE: {
        return isolated_shape_compare(&a->shape, &b->shape);
    }
    default:
        return 0;
    }
}
struct raw_cell raw_cell_clone(const struct raw_cell *x) {
    return *x;
}
bool raw_cell_equal(const struct raw_cell *a, const struct raw_cell *b) {
    return size_range_equal(a->source, b->source) && a->ch == b->ch && a->style == b->style && (a->kind == b->kind || (a->kind && b->kind && items_item_kind_equal(a->kind, b->kind)));
}
int raw_cell_compare(const struct raw_cell *a, const struct raw_cell *b) {
    int order = size_range_compare(a->source, b->source);
    if (!order) order = (a->ch > b->ch) - (a->ch < b->ch);
    if (!order) order = (a->style > b->style) - (a->style < b->style);
    return order ? order : (!a->kind || !b->kind ? !!a->kind - !!b->kind : items_item_kind_compare(a->kind, b->kind));
}
struct work_work work_work_clone(const struct work_work *x) {
    struct work_work copy = *x;
    copy.releases = fragment_arena_option_clone(copy.releases);
    return copy;
}
bool work_work_equal(const struct work_work *a, const struct work_work *b) {
    return a->steps == b->steps && a->can_wait_for_shaping == b->can_wait_for_shaping && fragment_arena_option_equal(a->releases, b->releases);
}
int work_work_compare(const struct work_work *a, const struct work_work *b) {
    int order = (a->steps > b->steps) - (a->steps < b->steps);
    if (!order) order = (a->can_wait_for_shaping > b->can_wait_for_shaping) - (a->can_wait_for_shaping < b->can_wait_for_shaping);
    return order ? order : fragment_arena_option_compare(a->releases, b->releases);
}
struct itemize_run_list_list itemize_run_list_list_clone(struct itemize_run_list_list x) {
    struct itemize_run_list_list copy = COPY(x);
    EACH (item, copy) *item = itemize_run_list_clone((*item));
    return copy;
}
bool itemize_run_list_list_equal(struct itemize_run_list_list a, struct itemize_run_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(itemize_run_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int itemize_run_list_list_compare(struct itemize_run_list_list a, struct itemize_run_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = itemize_run_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_itemize_run work_parts_itemize_run_clone(const struct work_parts_itemize_run *x) {
    struct work_parts_itemize_run copy = *x;
    copy.full = itemize_run_list_list_clone(copy.full);
    copy.last = itemize_run_list_clone(copy.last);
    return copy;
}
bool work_parts_itemize_run_equal(const struct work_parts_itemize_run *a, const struct work_parts_itemize_run *b) {
    return itemize_run_list_list_equal(a->full, b->full) && itemize_run_list_equal(a->last, b->last);
}
int work_parts_itemize_run_compare(const struct work_parts_itemize_run *a, const struct work_parts_itemize_run *b) {
    int order = itemize_run_list_list_compare(a->full, b->full);
    return order ? order : itemize_run_list_compare(a->last, b->last);
}
struct break_point_list_list break_point_list_list_clone(struct break_point_list_list x) {
    struct break_point_list_list copy = COPY(x);
    EACH (item, copy) *item = break_point_list_clone((*item));
    return copy;
}
bool break_point_list_list_equal(struct break_point_list_list a, struct break_point_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(break_point_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int break_point_list_list_compare(struct break_point_list_list a, struct break_point_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = break_point_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_break_point work_parts_break_point_clone(const struct work_parts_break_point *x) {
    struct work_parts_break_point copy = *x;
    copy.full = break_point_list_list_clone(copy.full);
    copy.last = break_point_list_clone(copy.last);
    return copy;
}
bool work_parts_break_point_equal(const struct work_parts_break_point *a, const struct work_parts_break_point *b) {
    return break_point_list_list_equal(a->full, b->full) && break_point_list_equal(a->last, b->last);
}
int work_parts_break_point_compare(const struct work_parts_break_point *a, const struct work_parts_break_point *b) {
    int order = break_point_list_list_compare(a->full, b->full);
    return order ? order : break_point_list_compare(a->last, b->last);
}
struct itemize_inline_box_list_list itemize_inline_box_list_list_clone(struct itemize_inline_box_list_list x) {
    struct itemize_inline_box_list_list copy = COPY(x);
    EACH (item, copy) *item = itemize_inline_box_list_clone((*item));
    return copy;
}
bool itemize_inline_box_list_list_equal(struct itemize_inline_box_list_list a, struct itemize_inline_box_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(itemize_inline_box_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int itemize_inline_box_list_list_compare(struct itemize_inline_box_list_list a, struct itemize_inline_box_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = itemize_inline_box_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_itemize_inline_box work_parts_itemize_inline_box_clone(const struct work_parts_itemize_inline_box *x) {
    struct work_parts_itemize_inline_box copy = *x;
    copy.full = itemize_inline_box_list_list_clone(copy.full);
    copy.last = itemize_inline_box_list_clone(copy.last);
    return copy;
}
bool work_parts_itemize_inline_box_equal(const struct work_parts_itemize_inline_box *a, const struct work_parts_itemize_inline_box *b) {
    return itemize_inline_box_list_list_equal(a->full, b->full) && itemize_inline_box_list_equal(a->last, b->last);
}
int work_parts_itemize_inline_box_compare(const struct work_parts_itemize_inline_box *a, const struct work_parts_itemize_inline_box *b) {
    int order = itemize_inline_box_list_list_compare(a->full, b->full);
    return order ? order : itemize_inline_box_list_compare(a->last, b->last);
}
struct css_break_list_list css_break_list_list_clone(struct css_break_list_list x) {
    struct css_break_list_list copy = COPY(x);
    EACH (item, copy) *item = css_break_list_clone((*item));
    return copy;
}
bool css_break_list_list_equal(struct css_break_list_list a, struct css_break_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(css_break_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int css_break_list_list_compare(struct css_break_list_list a, struct css_break_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = css_break_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_css_break work_parts_css_break_clone(const struct work_parts_css_break *x) {
    struct work_parts_css_break copy = *x;
    copy.full = css_break_list_list_clone(copy.full);
    copy.last = css_break_list_clone(copy.last);
    return copy;
}
bool work_parts_css_break_equal(const struct work_parts_css_break *a, const struct work_parts_css_break *b) {
    return css_break_list_list_equal(a->full, b->full) && css_break_list_equal(a->last, b->last);
}
int work_parts_css_break_compare(const struct work_parts_css_break *a, const struct work_parts_css_break *b) {
    int order = css_break_list_list_compare(a->full, b->full);
    return order ? order : css_break_list_compare(a->last, b->last);
}
struct work_parts_size_size_pair work_parts_size_size_pair_clone(const struct work_parts_size_size_pair *x) {
    struct work_parts_size_size_pair copy = *x;
    copy.full = size_size_pair_list_list_clone(copy.full);
    copy.last = size_size_pair_list_clone(copy.last);
    return copy;
}
bool work_parts_size_size_pair_equal(const struct work_parts_size_size_pair *a, const struct work_parts_size_size_pair *b) {
    return size_size_pair_list_list_equal(a->full, b->full) && size_size_pair_list_equal(a->last, b->last);
}
int work_parts_size_size_pair_compare(const struct work_parts_size_size_pair *a, const struct work_parts_size_size_pair *b) {
    int order = size_size_pair_list_list_compare(a->full, b->full);
    return order ? order : size_size_pair_list_compare(a->last, b->last);
}
struct size_items_item_pair_list_list size_items_item_pair_list_list_clone(struct size_items_item_pair_list_list x) {
    struct size_items_item_pair_list_list copy = COPY(x);
    EACH (item, copy) *item = size_items_item_pair_list_clone((*item));
    return copy;
}
bool size_items_item_pair_list_list_equal(struct size_items_item_pair_list_list a, struct size_items_item_pair_list_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_items_item_pair_list_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int size_items_item_pair_list_list_compare(struct size_items_item_pair_list_list a, struct size_items_item_pair_list_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_items_item_pair_list_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_items_item_pair_list size_items_item_pair_list_clone(struct size_items_item_pair_list x) {
    struct size_items_item_pair_list copy = COPY(x);
    return copy;
}
bool size_items_item_pair_list_equal(struct size_items_item_pair_list a, struct size_items_item_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_items_item_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_items_item_pair_list_compare(struct size_items_item_pair_list a, struct size_items_item_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_items_item_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct work_parts_size_items_item_pair work_parts_size_items_item_pair_clone(const struct work_parts_size_items_item_pair *x) {
    struct work_parts_size_items_item_pair copy = *x;
    copy.full = size_items_item_pair_list_list_clone(copy.full);
    copy.last = size_items_item_pair_list_clone(copy.last);
    return copy;
}
bool work_parts_size_items_item_pair_equal(const struct work_parts_size_items_item_pair *a, const struct work_parts_size_items_item_pair *b) {
    return size_items_item_pair_list_list_equal(a->full, b->full) && size_items_item_pair_list_equal(a->last, b->last);
}
int work_parts_size_items_item_pair_compare(const struct work_parts_size_items_item_pair *a, const struct work_parts_size_items_item_pair *b) {
    int order = size_items_item_pair_list_list_compare(a->full, b->full);
    return order ? order : size_items_item_pair_list_compare(a->last, b->last);
}
struct balance_policy_option balance_policy_option_clone(struct balance_policy_option x) {
    return x;
}
bool balance_policy_option_equal(struct balance_policy_option a, struct balance_policy_option b) {
    return a.some == b.some && (!a.some || balance_policy_equal(a.value, b.value));
}
int balance_policy_option_compare(struct balance_policy_option a, struct balance_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return balance_policy_compare(a.value, b.value);
}
struct u32_atomic_cell_pair u32_atomic_cell_pair_clone(const struct u32_atomic_cell_pair *x) {
    return *x;
}
bool u32_atomic_cell_pair_equal(const struct u32_atomic_cell_pair *a, const struct u32_atomic_cell_pair *b) {
    return a->first == b->first && atomic_cell_equal(&a->second, &b->second);
}
int u32_atomic_cell_pair_compare(const struct u32_atomic_cell_pair *a, const struct u32_atomic_cell_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : atomic_cell_compare(&a->second, &b->second);
}
struct size_tab_stop_pair size_tab_stop_pair_clone(struct size_tab_stop_pair x) {
    return x;
}
bool size_tab_stop_pair_equal(struct size_tab_stop_pair a, struct size_tab_stop_pair b) {
    return a.first == b.first && tab_stop_equal(a.second, b.second);
}
int size_tab_stop_pair_compare(struct size_tab_stop_pair a, struct size_tab_stop_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : tab_stop_compare(a.second, b.second);
}
struct break_state_break_state_pair break_state_break_state_pair_clone(const struct break_state_break_state_pair *x) {
    return *x;
}
bool break_state_break_state_pair_equal(const struct break_state_break_state_pair *a, const struct break_state_break_state_pair *b) {
    return break_state_equal(&a->first, &b->first) && break_state_equal(&a->second, &b->second);
}
int break_state_break_state_pair_compare(const struct break_state_break_state_pair *a, const struct break_state_break_state_pair *b) {
    int order = break_state_compare(&a->first, &b->first);
    return order ? order : break_state_compare(&a->second, &b->second);
}
struct prepared_core_shared_list prepared_core_shared_list_clone(struct prepared_core_shared_list x) {
    struct prepared_core_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool prepared_core_shared_list_equal(struct prepared_core_shared_list a, struct prepared_core_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && prepared_core_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int prepared_core_shared_list_compare(struct prepared_core_shared_list a, struct prepared_core_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : prepared_core_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct prepared_core_shared_option prepared_core_shared_option_clone(struct prepared_core_shared_option x) {
    struct prepared_core_shared_option copy = x;
    if (copy.some) copy.value = SHARE(copy.value);
    return copy;
}
bool prepared_core_shared_option_equal(struct prepared_core_shared_option a, struct prepared_core_shared_option b) {
    return a.some == b.some && (!a.some || (a.value == b.value || (a.value && b.value && prepared_core_equal(a.value, b.value))));
}
int prepared_core_shared_option_compare(struct prepared_core_shared_option a, struct prepared_core_shared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (!a.value || !b.value ? !!a.value - !!b.value : prepared_core_compare(a.value, b.value));
}
struct lines_line_option_option lines_line_option_option_clone(struct lines_line_option_option x) {
    struct lines_line_option_option copy = x;
    if (copy.some) copy.value = lines_line_option_clone(copy.value);
    return copy;
}
bool lines_line_option_option_equal(struct lines_line_option_option a, struct lines_line_option_option b) {
    return a.some == b.some && (!a.some || lines_line_option_equal(a.value, b.value));
}
int lines_line_option_option_compare(struct lines_line_option_option a, struct lines_line_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_line_option_compare(a.value, b.value);
}
struct prepared_prepared_layout_refusal_result prepared_prepared_layout_refusal_result_clone(const struct prepared_prepared_layout_refusal_result *x) {
    struct prepared_prepared_layout_refusal_result copy = *x;
    if (copy.ok) copy.value = prepared_prepared_clone(&copy.value);
    return copy;
}
bool prepared_prepared_layout_refusal_result_equal(const struct prepared_prepared_layout_refusal_result *a, const struct prepared_prepared_layout_refusal_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? prepared_prepared_equal(&a->value, &b->value) : layout_refusal_equal(a->error, b->error);
}
int prepared_prepared_layout_refusal_result_compare(const struct prepared_prepared_layout_refusal_result *a, const struct prepared_prepared_layout_refusal_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? prepared_prepared_compare(&a->value, &b->value) : layout_refusal_compare(a->error, b->error);
}
struct scripts_size_pair scripts_size_pair_clone(const struct scripts_size_pair *x) {
    struct scripts_size_pair copy = *x;
    copy.first = scripts_clone(&copy.first);
    return copy;
}
bool scripts_size_pair_equal(const struct scripts_size_pair *a, const struct scripts_size_pair *b) {
    return scripts_equal(&a->first, &b->first) && a->second == b->second;
}
int scripts_size_pair_compare(const struct scripts_size_pair *a, const struct scripts_size_pair *b) {
    int order = scripts_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct grapheme_bounds_size_pair grapheme_bounds_size_pair_clone(const struct grapheme_bounds_size_pair *x) {
    struct grapheme_bounds_size_pair copy = *x;
    copy.first = grapheme_bounds_clone(&copy.first);
    return copy;
}
bool grapheme_bounds_size_pair_equal(const struct grapheme_bounds_size_pair *a, const struct grapheme_bounds_size_pair *b) {
    return grapheme_bounds_equal(&a->first, &b->first) && a->second == b->second;
}
int grapheme_bounds_size_pair_compare(const struct grapheme_bounds_size_pair *a, const struct grapheme_bounds_size_pair *b) {
    int order = grapheme_bounds_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct items_flow_ref_grapheme_bounds_ref_pair items_flow_ref_grapheme_bounds_ref_pair_clone(struct items_flow_ref_grapheme_bounds_ref_pair x) {
    return x;
}
bool items_flow_ref_grapheme_bounds_ref_pair_equal(struct items_flow_ref_grapheme_bounds_ref_pair a, struct items_flow_ref_grapheme_bounds_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && items_flow_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && grapheme_bounds_equal(a.second, b.second)));
}
int items_flow_ref_grapheme_bounds_ref_pair_compare(struct items_flow_ref_grapheme_bounds_ref_pair a, struct items_flow_ref_grapheme_bounds_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : items_flow_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : grapheme_bounds_compare(a.second, b.second));
}
struct size_break_kind_pair size_break_kind_pair_clone(struct size_break_kind_pair x) {
    return x;
}
bool size_break_kind_pair_equal(struct size_break_kind_pair a, struct size_break_kind_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_break_kind_pair_compare(struct size_break_kind_pair a, struct size_break_kind_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct items_flow_ref_break_input_ref_pair items_flow_ref_break_input_ref_pair_clone(struct items_flow_ref_break_input_ref_pair x) {
    return x;
}
bool items_flow_ref_break_input_ref_pair_equal(struct items_flow_ref_break_input_ref_pair a, struct items_flow_ref_break_input_ref_pair b) {
    return (a.first == b.first || (a.first && b.first && items_flow_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && break_input_equal(a.second, b.second)));
}
int items_flow_ref_break_input_ref_pair_compare(struct items_flow_ref_break_input_ref_pair a, struct items_flow_ref_break_input_ref_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : items_flow_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : break_input_compare(a.second, b.second));
}
struct line_break_rules line_break_rules_clone(struct line_break_rules x) {
    return x;
}
bool line_break_rules_equal(struct line_break_rules a, struct line_break_rules b) {
    return a.call == b.call;
}
int line_break_rules_compare(struct line_break_rules a, struct line_break_rules b) {
    return 0;
}
struct line_break_before_space line_break_before_space_clone(struct line_break_before_space x) {
    return x;
}
bool line_break_before_space_equal(struct line_break_before_space a, struct line_break_before_space b) {
    return a.call == b.call;
}
int line_break_before_space_compare(struct line_break_before_space a, struct line_break_before_space b) {
    return 0;
}
struct line_break_around line_break_around_clone(struct line_break_around x) {
    return x;
}
bool line_break_around_equal(struct line_break_around a, struct line_break_around b) {
    return a.call == b.call;
}
int line_break_around_compare(struct line_break_around a, struct line_break_around b) {
    return 0;
}
struct line_break_rules_line_break_before_space_line_break_around_triple line_break_rules_line_break_before_space_line_break_around_triple_clone(const struct line_break_rules_line_break_before_space_line_break_around_triple *x) {
    return *x;
}
bool line_break_rules_line_break_before_space_line_break_around_triple_equal(const struct line_break_rules_line_break_before_space_line_break_around_triple *a, const struct line_break_rules_line_break_before_space_line_break_around_triple *b) {
    return line_break_rules_equal(a->first, b->first) && line_break_before_space_equal(a->second, b->second) && line_break_around_equal(a->third, b->third);
}
int line_break_rules_line_break_before_space_line_break_around_triple_compare(const struct line_break_rules_line_break_before_space_line_break_around_triple *a, const struct line_break_rules_line_break_before_space_line_break_around_triple *b) {
    int order = line_break_rules_compare(a->first, b->first);
    if (!order) order = line_break_before_space_compare(a->second, b->second);
    return order ? order : line_break_around_compare(a->third, b->third);
}
struct break_kind_option break_kind_option_clone(struct break_kind_option x) {
    return x;
}
bool break_kind_option_equal(struct break_kind_option a, struct break_kind_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int break_kind_option_compare(struct break_kind_option a, struct break_kind_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct css_line_break_config_option css_line_break_config_option_clone(struct css_line_break_config_option x) {
    return x;
}
bool css_line_break_config_option_equal(struct css_line_break_config_option a, struct css_line_break_config_option b) {
    return a.some == b.some && (!a.some || css_line_break_config_equal(a.value, b.value));
}
int css_line_break_config_option_compare(struct css_line_break_config_option a, struct css_line_break_config_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return css_line_break_config_compare(a.value, b.value);
}
struct size_token_pair_option size_token_pair_option_clone(struct size_token_pair_option x) {
    return x;
}
bool size_token_pair_option_equal(struct size_token_pair_option a, struct size_token_pair_option b) {
    return a.some == b.some && (!a.some || size_token_pair_equal(a.value, b.value));
}
int size_token_pair_option_compare(struct size_token_pair_option a, struct size_token_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_token_pair_compare(a.value, b.value);
}
struct size_hyphen_following_pair size_hyphen_following_pair_clone(struct size_hyphen_following_pair x) {
    return x;
}
bool size_hyphen_following_pair_equal(struct size_hyphen_following_pair a, struct size_hyphen_following_pair b) {
    return a.first == b.first && a.second == b.second;
}
int size_hyphen_following_pair_compare(struct size_hyphen_following_pair a, struct size_hyphen_following_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_hyphen_following_pair_option size_hyphen_following_pair_option_clone(struct size_hyphen_following_pair_option x) {
    return x;
}
bool size_hyphen_following_pair_option_equal(struct size_hyphen_following_pair_option a, struct size_hyphen_following_pair_option b) {
    return a.some == b.some && (!a.some || size_hyphen_following_pair_equal(a.value, b.value));
}
int size_hyphen_following_pair_option_compare(struct size_hyphen_following_pair_option a, struct size_hyphen_following_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_hyphen_following_pair_compare(a.value, b.value);
}
struct simple_ltr_header_option simple_ltr_header_option_clone(struct simple_ltr_header_option x) {
    return x;
}
bool simple_ltr_header_option_equal(struct simple_ltr_header_option a, struct simple_ltr_header_option b) {
    return a.some == b.some && (!a.some || simple_ltr_header_equal(&a.value, &b.value));
}
int simple_ltr_header_option_compare(struct simple_ltr_header_option a, struct simple_ltr_header_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return simple_ltr_header_compare(&a.value, &b.value);
}
struct line_range_f64_pair line_range_f64_pair_clone(const struct line_range_f64_pair *x) {
    return *x;
}
bool line_range_f64_pair_equal(const struct line_range_f64_pair *a, const struct line_range_f64_pair *b) {
    return line_range_equal(&a->first, &b->first) && a->second == b->second;
}
int line_range_f64_pair_compare(const struct line_range_f64_pair *a, const struct line_range_f64_pair *b) {
    int order = line_range_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct line_range_f64_pair_option line_range_f64_pair_option_clone(struct line_range_f64_pair_option x) {
    return x;
}
bool line_range_f64_pair_option_equal(struct line_range_f64_pair_option a, struct line_range_f64_pair_option b) {
    return a.some == b.some && (!a.some || line_range_f64_pair_equal(&a.value, &b.value));
}
int line_range_f64_pair_option_compare(struct line_range_f64_pair_option a, struct line_range_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_range_f64_pair_compare(&a.value, &b.value);
}
struct candidate_action_option candidate_action_option_clone(struct candidate_action_option x) {
    return x;
}
bool candidate_action_option_equal(struct candidate_action_option a, struct candidate_action_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int candidate_action_option_compare(struct candidate_action_option a, struct candidate_action_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct items_item_ref_list items_item_ref_list_clone(struct items_item_ref_list x) {
    struct items_item_ref_list copy = COPY(x);
    return copy;
}
bool items_item_ref_list_equal(struct items_item_ref_list a, struct items_item_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && items_item_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int items_item_ref_list_compare(struct items_item_ref_list a, struct items_item_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : items_item_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct break_point_option break_point_option_clone(struct break_point_option x) {
    return x;
}
bool break_point_option_equal(struct break_point_option a, struct break_point_option b) {
    return a.some == b.some && (!a.some || break_point_equal(a.value, b.value));
}
int break_point_option_compare(struct break_point_option a, struct break_point_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return break_point_compare(a.value, b.value);
}
struct break_point_size_pair break_point_size_pair_clone(struct break_point_size_pair x) {
    return x;
}
bool break_point_size_pair_equal(struct break_point_size_pair a, struct break_point_size_pair b) {
    return break_point_equal(a.first, b.first) && a.second == b.second;
}
int break_point_size_pair_compare(struct break_point_size_pair a, struct break_point_size_pair b) {
    int order = break_point_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct break_point_size_pair_option break_point_size_pair_option_clone(struct break_point_size_pair_option x) {
    return x;
}
bool break_point_size_pair_option_equal(struct break_point_size_pair_option a, struct break_point_size_pair_option b) {
    return a.some == b.some && (!a.some || break_point_size_pair_equal(a.value, b.value));
}
int break_point_size_pair_option_compare(struct break_point_size_pair_option a, struct break_point_size_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return break_point_size_pair_compare(a.value, b.value);
}
struct break_point_size_pair_option_option break_point_size_pair_option_option_clone(struct break_point_size_pair_option_option x) {
    return x;
}
bool break_point_size_pair_option_option_equal(struct break_point_size_pair_option_option a, struct break_point_size_pair_option_option b) {
    return a.some == b.some && (!a.some || break_point_size_pair_option_equal(a.value, b.value));
}
int break_point_size_pair_option_option_compare(struct break_point_size_pair_option_option a, struct break_point_size_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return break_point_size_pair_option_compare(a.value, b.value);
}
struct checkpoint_ref_break_state_pair checkpoint_ref_break_state_pair_clone(const struct checkpoint_ref_break_state_pair *x) {
    return *x;
}
bool checkpoint_ref_break_state_pair_equal(const struct checkpoint_ref_break_state_pair *a, const struct checkpoint_ref_break_state_pair *b) {
    return (a->first == b->first || (a->first && b->first && checkpoint_equal(a->first, b->first))) && break_state_equal(&a->second, &b->second);
}
int checkpoint_ref_break_state_pair_compare(const struct checkpoint_ref_break_state_pair *a, const struct checkpoint_ref_break_state_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : checkpoint_compare(a->first, b->first));
    return order ? order : break_state_compare(&a->second, &b->second);
}
struct checkpoint_ref_break_state_pair_option checkpoint_ref_break_state_pair_option_clone(struct checkpoint_ref_break_state_pair_option x) {
    return x;
}
bool checkpoint_ref_break_state_pair_option_equal(struct checkpoint_ref_break_state_pair_option a, struct checkpoint_ref_break_state_pair_option b) {
    return a.some == b.some && (!a.some || checkpoint_ref_break_state_pair_equal(&a.value, &b.value));
}
int checkpoint_ref_break_state_pair_option_compare(struct checkpoint_ref_break_state_pair_option a, struct checkpoint_ref_break_state_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return checkpoint_ref_break_state_pair_compare(&a.value, &b.value);
}
struct line_job_option line_job_option_clone(struct line_job_option x) {
    struct line_job_option copy = x;
    if (copy.some) copy.value = line_job_clone(&copy.value);
    return copy;
}
bool line_job_option_equal(struct line_job_option a, struct line_job_option b) {
    return a.some == b.some && (!a.some || line_job_equal(&a.value, &b.value));
}
int line_job_option_compare(struct line_job_option a, struct line_job_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return line_job_compare(&a.value, &b.value);
}
struct lines_line_f64_pair lines_line_f64_pair_clone(const struct lines_line_f64_pair *x) {
    struct lines_line_f64_pair copy = *x;
    copy.first = lines_line_clone(&copy.first);
    return copy;
}
bool lines_line_f64_pair_equal(const struct lines_line_f64_pair *a, const struct lines_line_f64_pair *b) {
    return lines_line_equal(&a->first, &b->first) && a->second == b->second;
}
int lines_line_f64_pair_compare(const struct lines_line_f64_pair *a, const struct lines_line_f64_pair *b) {
    int order = lines_line_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct lines_line_f64_pair_option lines_line_f64_pair_option_clone(struct lines_line_f64_pair_option x) {
    struct lines_line_f64_pair_option copy = x;
    if (copy.some) copy.value = lines_line_f64_pair_clone(&copy.value);
    return copy;
}
bool lines_line_f64_pair_option_equal(struct lines_line_f64_pair_option a, struct lines_line_f64_pair_option b) {
    return a.some == b.some && (!a.some || lines_line_f64_pair_equal(&a.value, &b.value));
}
int lines_line_f64_pair_option_compare(struct lines_line_f64_pair_option a, struct lines_line_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_line_f64_pair_compare(&a.value, &b.value);
}
struct size_inline_edge_pair size_inline_edge_pair_clone(struct size_inline_edge_pair x) {
    return x;
}
bool size_inline_edge_pair_equal(struct size_inline_edge_pair a, struct size_inline_edge_pair b) {
    return a.first == b.first && inline_edge_equal(a.second, b.second);
}
int size_inline_edge_pair_compare(struct size_inline_edge_pair a, struct size_inline_edge_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : inline_edge_compare(a.second, b.second);
}
struct size_inline_edge_pair_x2 size_inline_edge_pair_x2_clone(const struct size_inline_edge_pair_x2 *x) {
    return *x;
}
bool size_inline_edge_pair_x2_equal(const struct size_inline_edge_pair_x2 *a, const struct size_inline_edge_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++)
        if (!(size_inline_edge_pair_equal(a->at[i], b->at[i]))) return false;
    return true;
}
int size_inline_edge_pair_x2_compare(const struct size_inline_edge_pair_x2 *a, const struct size_inline_edge_pair_x2 *b) {
    for (size_t i = 0; i < sizeof a->at / sizeof *a->at; i++) {
        int order = size_inline_edge_pair_compare(a->at[i], b->at[i]);
        if (order) return order;
    }
    return 0;
}
struct size_inline_edge_pair_x2_option size_inline_edge_pair_x2_option_clone(struct size_inline_edge_pair_x2_option x) {
    return x;
}
bool size_inline_edge_pair_x2_option_equal(struct size_inline_edge_pair_x2_option a, struct size_inline_edge_pair_x2_option b) {
    return a.some == b.some && (!a.some || size_inline_edge_pair_x2_equal(&a.value, &b.value));
}
int size_inline_edge_pair_x2_option_compare(struct size_inline_edge_pair_x2_option a, struct size_inline_edge_pair_x2_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_inline_edge_pair_x2_compare(&a.value, &b.value);
}
struct placed_inline_option placed_inline_option_clone(struct placed_inline_option x) {
    return x;
}
bool placed_inline_option_equal(struct placed_inline_option a, struct placed_inline_option b) {
    return a.some == b.some && (!a.some || placed_inline_equal(&a.value, &b.value));
}
int placed_inline_option_compare(struct placed_inline_option a, struct placed_inline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return placed_inline_compare(&a.value, &b.value);
}
struct items_cell_option items_cell_option_clone(struct items_cell_option x) {
    return x;
}
bool items_cell_option_equal(struct items_cell_option a, struct items_cell_option b) {
    return a.some == b.some && (!a.some || items_cell_equal(a.value, b.value));
}
int items_cell_option_compare(struct items_cell_option a, struct items_cell_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return items_cell_compare(a.value, b.value);
}
struct size_items_item_pair size_items_item_pair_clone(const struct size_items_item_pair *x) {
    return *x;
}
bool size_items_item_pair_equal(const struct size_items_item_pair *a, const struct size_items_item_pair *b) {
    return a->first == b->first && items_item_equal(&a->second, &b->second);
}
int size_items_item_pair_compare(const struct size_items_item_pair *a, const struct size_items_item_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : items_item_compare(&a->second, &b->second);
}
struct lines_line_f64_pair_option_option lines_line_f64_pair_option_option_clone(struct lines_line_f64_pair_option_option x) {
    struct lines_line_f64_pair_option_option copy = x;
    if (copy.some) copy.value = lines_line_f64_pair_option_clone(copy.value);
    return copy;
}
bool lines_line_f64_pair_option_option_equal(struct lines_line_f64_pair_option_option a, struct lines_line_f64_pair_option_option b) {
    return a.some == b.some && (!a.some || lines_line_f64_pair_option_equal(a.value, b.value));
}
int lines_line_f64_pair_option_option_compare(struct lines_line_f64_pair_option_option a, struct lines_line_f64_pair_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lines_line_f64_pair_option_compare(a.value, b.value);
}
struct prepared_prepared_option prepared_prepared_option_clone(struct prepared_prepared_option x) {
    struct prepared_prepared_option copy = x;
    if (copy.some) copy.value = prepared_prepared_clone(&copy.value);
    return copy;
}
bool prepared_prepared_option_equal(struct prepared_prepared_option a, struct prepared_prepared_option b) {
    return a.some == b.some && (!a.some || prepared_prepared_equal(&a.value, &b.value));
}
int prepared_prepared_option_compare(struct prepared_prepared_option a, struct prepared_prepared_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return prepared_prepared_compare(&a.value, &b.value);
}
