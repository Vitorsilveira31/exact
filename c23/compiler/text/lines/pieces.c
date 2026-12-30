// text/engine/src/lines/pieces.rs
#include "../text.h"

static struct text_pieces_piece *pieces_piece_mut(struct pieces *self, size_t index);

// The keys held inline before the index map takes over (`keys: [usize; 8]`).
enum { PIECE_KEYS = 8 };

// f64::total_cmp: the bits as a signed number, where a negative number keeps its sign bit and flips the rest.
static int pieces_total_cmp(double a, double b) {
    uint64_t bits_a = double_bits(a), bits_b = double_bits(b);
    int64_t left = (int64_t)(bits_a ^ ((bits_a >> 63) ? UINT64_MAX >> 1 : 0));
    int64_t right = (int64_t)(bits_b ^ ((bits_b >> 63) ? UINT64_MAX >> 1 : 0));
    return (left > right) - (left < right);
}

// `Range::contains` of a cell.
static bool pieces_contains(struct size_range range, size_t x) {
    return range.start <= x && x < range.end;
}

// The order of a culled box's runs: by source, then by where the run starts.
struct pieces_run_order {
    const struct pieces *pieces;
    struct itemize_inline_box_list boxes;
};

static size_t pieces_run_item(struct itemize_inline_box_list boxes, const struct pieces_run *r) {
    return r->leaf.kind == LEAF_BOX ? boxes.at[r->leaf.box.first].cells.start : r->item;
}

static double pieces_run_left(const struct pieces *pieces, const struct pieces_run *r) {
    if (r->leaf.kind == LEAF_BOX)
        return text_pieces_piece_interval(pieces_piece(pieces, r->leaf.box.first), r->leaf.box.second).at[0];
    return r->left;
}

static int pieces_run_order(void *context, const void *a, const void *b) {
    const struct pieces_run_order *order = context;
    const struct pieces_run *left = a, *right = b;
    size_t left_item = pieces_run_item(order->boxes, left), right_item = pieces_run_item(order->boxes, right);
    if (left_item != right_item)
        return left_item < right_item ? -1 : 1;
    return pieces_total_cmp(pieces_run_left(order->pieces, left), pieces_run_left(order->pieces, right));
}

// The text rectangle of a run, in the box's own style and at the run's baseline.
static struct placed_inline pieces_text(struct node_key node, size_t style, const struct pieces_run *r) {
    struct layout_unit inline_ = lines_unit(r->left, ROUNDING_TRUNC);
    return (struct placed_inline){
        .node = node,
        .style = style,
        .inline_ = inline_,
        .width = MAX_OF(layout_unit_compare,
                        layout_unit_sub_sub(lines_unit(r->right, ROUNDING_TRUNC), inline_), LAYOUT_UNIT_ZERO),
        .baseline = r->baseline,
    };
}

// pieces.rs:58-67
struct f64_x2 text_pieces_piece_interval(const struct text_pieces_piece *self, size_t part) {
    if (!self->fragments.count)
        return (struct f64_x2){{self->left, self->right}};
    if (part < self->fragments.count)
        return self->fragments.at[part];
    if (!self->fragment.some)
        UNREACHABLE("piece fragment");
    return self->fragment.value;
}

// pieces.rs:81-89
struct size_option pieces_find(const struct pieces *self, size_t index) {
    if (!self->indices.count) {
        for (uint32_t i = 0; i < self->members.count; i++)
            if (self->keys.at[i] == index)
                return (struct size_option){true, i};
        return (struct size_option){};
    }
    size_t *at = size_size_map_get(self->indices, index);
    return at ? (struct size_option){true, *at} : (struct size_option){};
}

// pieces.rs:91-93
const struct text_pieces_piece *pieces_piece(const struct pieces *self, size_t index) {
    struct size_option found = pieces_find(self, index);
    if (!found.some)
        UNREACHABLE("piece of a box");
    return &self->members.at[found.value];
}

// pieces.rs:95-98
static struct text_pieces_piece *pieces_piece_mut(struct pieces *self, size_t index) {
    struct size_option found = pieces_find(self, index);
    if (!found.some)
        UNREACHABLE("piece of a box");
    return &self->members.at[found.value];
}

// pieces.rs:100-102
void pieces_retire(struct pieces *self, const struct fragment_arena *arena) {
    // The list is given back to the arena in Rust, which only recycles its memory.
    (void)arena;
    (void)TAKE(&self->members);
}

// pieces.rs:104-166
void pieces_observe(struct pieces *self, struct prepared_ref p, size_t index, size_t cell,
                    struct size_range line, bool has_content) {
    // White space the line removed: a space outside its painted cells.
    const struct itemize_inline_box *bx = &p.core->itemization.boxes.at[index];
    // A space trimmed from a whole box leaves its empty rectangle.
    bool only_space =
        bx->cells.end == bx->cells.start + 1 && query_settings_applies(p.settings, PLACE_RULE_COLLAPSED_BOX);
    bool removed = !has_content && items_cell_ch(p.core->flow.cells.at[cell]) == ' ' && !only_space;
    struct size_option found = pieces_find(self, index);
    if (found.some) {
        struct text_pieces_piece *piece = &self->members.at[found.value];
        piece->removed &= removed;
        if (has_content) {
            if (!piece->has_content) {
                piece->first = cell;
                piece->has_content = true;
            }
            piece->last = cell;
        }
        return;
    }
    size_t last_cell = bx->cells.end ? bx->cells.end - 1 : 0;
    struct bool_x2 present = {{
        bx->boundaries.at[0] && pieces_contains(line, bx->cells.start),
        bx->boundaries.at[1] && pieces_contains(line, last_cell),
    }};
    struct inline_edge_x2 edges = bx->edges;
    if (bx->direction == TYPES_DIRECTION_RTL) {
        SWAP(&present.at[0], &present.at[1]);
        SWAP(&edges.at[0], &edges.at[1]);
    }
    struct inline_edge_x2 kept = {};
    for (int i = 0; i < 2; i++)
        kept.at[i] = present.at[i] ? edges.at[i] : (struct inline_edge){};
    size_t pos = self->members.count;
    if (pos < PIECE_KEYS) {
        self->keys.at[pos] = index;
    } else {
        if (pos == PIECE_KEYS)
            for (size_t i = 0; i < PIECE_KEYS; i++)
                size_size_map_put(&self->indices, self->keys.at[i], i);
        size_size_map_put(&self->indices, index, pos);
    }
    struct text_pieces_piece piece = {
        .box_index = index,
        .first = cell,
        .last = cell,
        .has_content = has_content,
        .removed = removed,
        .present = present,
        .edges = kept,
        .last_visual = SIZE_MAX,
    };
    PUSH(&self->members, piece);
}

// pieces.rs:168-171
struct size_inline_edge_pair_x2_option pieces_attachment(const struct pieces *self, size_t i) {
    if (i >= self->members.count)
        return (struct size_inline_edge_pair_x2_option){};
    const struct text_pieces_piece *piece = &self->members.at[i];
    struct size_inline_edge_pair_x2 pair = {
        {{piece->first, piece->edges.at[0]}, {piece->last, piece->edges.at[1]}}};
    return (struct size_inline_edge_pair_x2_option){true, pair};
}

// pieces.rs:175-177
bool pieces_sets_baseline(const struct pieces *self, size_t index, size_t cell) {
    return pieces_piece(self, index)->first == cell;
}

// pieces.rs:180-197
void pieces_place(struct pieces *self, size_t index, size_t cell, struct layout_unit_option baseline,
                  struct f64_x2 *interval) {
    struct text_pieces_piece *piece = pieces_piece_mut(self, index);
    if (piece->first == cell) {
        piece->left = interval->at[0] - layout_unit_to_f64(piece->edges.at[0].decoration);
        piece->baseline = baseline.some ? baseline.value : (struct layout_unit){};
        interval->at[0] = piece->left - layout_unit_to_f64(piece->edges.at[0].margin);
    }
    if (piece->last == cell) {
        piece->right = interval->at[1] + layout_unit_to_f64(piece->edges.at[1].decoration);
        interval->at[1] = piece->right + layout_unit_to_f64(piece->edges.at[1].margin);
    }
}

// pieces.rs:201-226
void pieces_fragment(struct pieces *self, size_t index, size_t cell, size_t visual, struct bool_x2 arg4,
                     struct f64_x2 interval) {
    struct text_pieces_piece *piece = pieces_piece_mut(self, index);
    double left = cell == piece->first ? piece->left : interval.at[0];
    double right = cell == piece->last ? piece->right : interval.at[1];
    if (visual == piece->next_visual && !arg4.at[0]) {
        if (!piece->fragment.some)
            UNREACHABLE("piece fragment");
        piece->fragment.value.at[1] = right;
    } else {
        struct f64_x2_option now = {true, {{left, right}}};
        struct f64_x2_option previous = REPLACE(&piece->fragment, now);
        if (previous.some)
            PUSH(&piece->fragments, previous.value);
    }
    piece->next_visual = arg4.at[1] ? 0 : visual + 1;
}

// pieces.rs:228-230
struct leaf pieces_descendant(const struct pieces *self, size_t index) {
    return (struct leaf){.kind = LEAF_BOX, .box = {index, pieces_piece(self, index)->fragments.count}};
}

// pieces.rs:237-272
void pieces_leaf(struct pieces *self, size_t index, struct leaf_option leaf, size_t item,
                 struct u8_option level, struct f64_x2 content, size_t visual, struct layout_unit baseline,
                 size_t style) {
    struct text_pieces_piece *piece = pieces_piece_mut(self, index);
    bool adjacent = piece->last_visual + 1 == visual;
    piece->last_visual = visual;
    if (!leaf.some)
        return;
    if (leaf.value.kind == LEAF_BOX) {
        struct size_size_pair part = {leaf.value.box.first, leaf.value.box.second};
        if (!size_size_pair_set_add(&piece->descendant_fragments, part))
            return;
    }
    struct pieces_run *last = LAST(piece->runs);
    if (last && adjacent && last->item == item && leaf_equal(last->leaf, leaf.value)
        && u8_option_equal(last->level, level)) {
        last->left = fmin(last->left, content.at[0]);
        last->right = fmax(last->right, content.at[1]);
    } else {
        struct pieces_run run = {item, leaf.value, level, content.at[0], content.at[1], baseline, style};
        PUSH(&piece->runs, run);
    }
}

// pieces.rs:274-291
struct placed_inline pieces_own(const struct pieces *self, struct itemize_inline_box_list boxes,
                                const struct text_pieces_piece *piece, size_t part) {
    (void)self;
    const struct itemize_inline_box *bx = &boxes.at[piece->box_index];
    struct f64_x2 span = text_pieces_piece_interval(piece, part);
    struct layout_unit inline_ = lines_unit(span.at[0], ROUNDING_TRUNC);
    return (struct placed_inline){
        .node = bx->node,
        .style = bx->style,
        .inline_ = inline_,
        .width =
            MAX_OF(layout_unit_compare, layout_unit_sub_sub(lines_unit(span.at[1], ROUNDING_TRUNC), inline_),
                   LAYOUT_UNIT_ZERO),
        .baseline = piece->baseline,
        .edges = {{part == 0 && piece->present.at[0],
                   part == piece->fragments.count && piece->present.at[1]}},
    };
}

// pieces.rs:295-379
struct placed_inline_option pieces_next(struct pieces *self, struct itemize_inline_box_list boxes,
                                        struct placed_atomic_list atomics) {
    for (;;) {
        size_t i = self->cursor.first, run = self->cursor.second;
        if (i >= self->members.count)
            return (struct placed_inline_option){};
        if (run == 0 && self->members.at[i].runs.count > 1) {
            // Visit source text and child boxes in order. Each contributes its own visual fragments from left to right.
            struct pieces_run_list runs = TAKE(&self->members.at[i].runs);
            struct pieces_run_order order = {self, boxes};
            SORT_WITH(&runs, pieces_run_order, &order);
            self->members.at[i].runs = runs;
        }
        const struct text_pieces_piece *piece = &self->members.at[i];
        // A culled box whose only cells on the line are white space the line removed has no rectangle there.
        if (boxes.at[piece->box_index].culled && piece->runs.count == 0 && piece->removed) {
            self->cursor = (struct size_size_pair){i + 1, 0};
            continue;
        }
        bool culled = boxes.at[piece->box_index].culled && piece->runs.count;
        if (!culled) {
            self->cursor = run < piece->fragments.count ? (struct size_size_pair){i, run + 1}
                                                        : (struct size_size_pair){i + 1, 0};
            return (struct placed_inline_option){true, pieces_own(self, boxes, piece, run)};
        }
        struct pieces_run r = piece->runs.at[run];
        self->cursor = run + 1 < piece->runs.count ? (struct size_size_pair){i, run + 1}
                                                   : (struct size_size_pair){i + 1, 0};
        struct node_key node = boxes.at[piece->box_index].node;
        if (r.leaf.kind == LEAF_BOX) {
            struct placed_inline child =
                pieces_own(self, boxes, pieces_piece(self, r.leaf.box.first), r.leaf.box.second);
            struct placed_inline result = child;
            result.node = node;
            result.extent_of = (struct node_key_option){true, child.node};
            return (struct placed_inline_option){true, result};
        }
        if (r.leaf.kind == LEAF_ATOMIC) {
            struct placed_inline result = pieces_text(node, r.style, &r);
            for (uint32_t k = 0; k < atomics.count; k++) {
                const struct placed_atomic *a = &atomics.at[k];
                if (node_key_equal(a->node, r.leaf.atomic)) {
                    result.inline_ = a->inline_;
                    result.width = a->size.width;
                    result.atomic = (struct layout_unit_x2_option){true, {{a->top, a->size.height}}};
                    break;
                }
            }
            return (struct placed_inline_option){true, result};
        }
        struct placed_inline result = pieces_text(node, boxes.at[piece->box_index].style, &r);
        result.baseline = piece->baseline;
        return (struct placed_inline_option){true, result};
    }
}
