// layout/api/src/receipt.rs
#include "layout.h"

static bool receipt_geometry_eq(const struct fragment *a, const struct fragment *b);

// A box of the fresh tree and the index of its next child.
struct receipt_emit_at {
    const struct fragment *fragment;
    size_t ordinal;
};
LIST(receipt_emit_at_list, struct receipt_emit_at);

// receipt.rs:9-11
struct node_key_u32_pair receipt_key(const struct fragment *f) {
    return (struct node_key_u32_pair){f->node, f->index};
}

// receipt.rs:13-15
const struct fragment *receipt_frag(struct fragment_storage *store, struct fragment_id id) {
    return fragment_arena_borrow(&(struct fragment_arena){store}, id);
}

// receipt.rs:18-32
struct fragment_id_fragment_ref_pair receipt_resolve_old(struct fragment_storage *store,
                                                         struct diff_overrides_option *patches,
                                                         struct fragment_id fid) {
    const struct fragment *f = receipt_frag(store, fid);
    if (patches->some) {
        struct fragment_id_option live_id = receipt_boundary_patch(patches->value.live, f);
        if (live_id.some) {
            PUSH(patches->value.consumed, f->node);
            fid = live_id.value;
            f = receipt_frag(store, fid);
        }
    }
    return (struct fragment_id_fragment_ref_pair){fid, f};
}

// receipt.rs:34-43
struct receipt_op receipt_insert(const struct fragment *f, struct layout_receipt_placement placement) {
    return (struct receipt_op){
        .kind = RECEIPT_OP_INSERT,
        .insert = {receipt_key(f), {receipt_geometry_from_fragment_ref(f), placement}},
    };
}

// receipt.rs:45-51
struct layout_receipt_placement receipt_place(struct node_key_u32_pair parent, struct placed_child child,
                                              size_t ordinal) {
    return (struct layout_receipt_placement){{true, parent}, child.offset, ordinal};
}

// receipt.rs:54-87
struct layout_receipt_option receipt_emit_fresh_tree(struct fragment_storage *store, struct fragment_id root,
                                                     struct job_budget *budget) {
    if (!receipt_is_direct(store, *budget))
        return (struct layout_receipt_option){};
    struct receipt_op_list ops = {};
    struct receipt_emit_at_list stack = {};
    struct receipt_emit_at at = {receipt_frag(store, root), 0};
    PUSH(&ops, receipt_insert(at.fragment, (struct layout_receipt_placement){}));
    for (;;) {
        const struct fragment *parent = at.fragment;
        size_t ordinal = at.ordinal;
        struct placed_child_option child = child_list_get(&parent->children, ordinal);
        if (child.some) {
            at.ordinal++;
            const struct fragment *f = receipt_frag(store, child.value.fragment);
            PUSH(&ops, receipt_insert(f, receipt_place(receipt_key(parent), child.value, ordinal)));
            if (!child_list_is_empty(&f->children)) {
                PUSH(&stack, at);
                at = (struct receipt_emit_at){f, 0};
            }
        } else if (stack.count) {
            at = *POP(&stack);
        } else {
            break;
        }
    }
    job_budget_charge(budget, (uint32_t)((ops.count + 255) / 256));
    return (struct layout_receipt_option){true, {.base_root = {}, .new_root = root, .ops = ops}};
}

// receipt.rs:90-98
static bool receipt_geometry_eq(const struct fragment *a, const struct fragment *b) {
    // The scroll geometries are compared by value, as `Option<Rc<ScrollGeometry>>` compares.
    if (a->scroll && b->scroll) {
        if (!scroll_geometry_equal(*a->scroll, *b->scroll))
            return false;
    } else if (a->scroll != b->scroll) {
        return false;
    }
    return layout_size_equal(a->size, b->size) && layout_rect_equal(a->overflow, b->overflow)
           && layout_sides_equal(a->padding, b->padding) && layout_sides_equal(a->border, b->border)
           && lines_id_option_equal(a->lines, b->lines) && baselines_equal(a->baselines, b->baselines);
}

// receipt.rs:111-121
struct receipt_geometry receipt_geometry_from_fragment_ref(const struct fragment *f) {
    return (struct receipt_geometry){
        .size = f->size,
        .overflow = f->overflow,
        .scroll = f->scroll ? SHARE(f->scroll) : nullptr,
        .padding = f->padding,
        .border = f->border,
        .lines = f->lines,
        .baselines = f->baselines,
    };
}

// receipt.rs:180-191
void receipts_receive(struct receipts *self, const struct fragment_arena *arena, size_t queued,
                      struct node_key_bool_layout_receipt_triple receipt) {
    // The capacity reserved for the queued receipts saves memory moves only.
    (void)queued;
    if (!self->arena.some)
        self->arena = (struct fragment_arena_option){true, {SHARE(arena->store)}};
    PUSH(&self->list, receipt);
}

// receipt.rs:195-197
struct node_key_bool_layout_receipt_triple_list receipts_deref(const struct receipts *self) {
    return self->list;
}

// receipt.rs:205-219
void receipts_drop(struct receipts *self) {
    // The drop only gives the operations' memory back to the arena. Nothing reads it afterwards.
    (void)self;
}

// receipt.rs:249-255
struct unmatched unmatched_default(void) {
    return (struct unmatched){.table = {.kind = EDGE_TABLE_SMALL}};
}

// receipt.rs:262-269
bool unmatched_compact(struct node_key_u32_pair_receipt_edge_pair_list entries,
                       struct node_key_u32_pair key) {
    if (entries.count >= UNMATCHED_LIMIT)
        return false;
    if (entries.count != 4)
        return true;
    unsigned __int128 slot = node_key_u32_pair_slot(key) >> 8;
    EACH (entry, entries) {
        if ((node_key_u32_pair_slot(entry->first) >> 8) != slot)
            return true;
    }
    return false;
}

// The heap of (fragment id, scene key) pairs is a maximum heap in Rust; `before` is its order.
static bool unmatched_before(const struct fragment_id_node_key_u32_pair_pair *a,
                             const struct fragment_id_node_key_u32_pair_pair *b) {
    if (a->first.value != b->first.value)
        return a->first.value < b->first.value;
    if (a->second.first.index != b->second.first.index)
        return a->second.first.index < b->second.first.index;
    if (a->second.first.generation != b->second.first.generation)
        return a->second.first.generation < b->second.first.generation;
    return a->second.second < b->second.second;
}

static void unmatched_push(struct fragment_id_node_key_u32_pair_pair_list *heap,
                           struct fragment_id_node_key_u32_pair_pair value) {
    PUSH(heap, value);
    size_t i = heap->count - 1;
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        if (!unmatched_before(&heap->at[parent], &heap->at[i]))
            return;
        SWAP(&heap->at[parent], &heap->at[i]);
        i = parent;
    }
}

static bool unmatched_pop(struct fragment_id_node_key_u32_pair_pair_list *heap,
                          struct fragment_id_node_key_u32_pair_pair *top) {
    if (!heap->count)
        return false;
    *top = heap->at[0];
    heap->at[0] = heap->at[--heap->count];
    size_t i = 0;
    for (;;) {
        size_t big = i, left = 2 * i + 1, right = left + 1;
        if (left < heap->count && unmatched_before(&heap->at[big], &heap->at[left]))
            big = left;
        if (right < heap->count && unmatched_before(&heap->at[big], &heap->at[right]))
            big = right;
        if (big == i)
            return true;
        SWAP(&heap->at[i], &heap->at[big]);
        i = big;
    }
}

// receipt.rs:273-277
void unmatched_index(struct fragment_id_node_key_u32_pair_pair_list *by_id,
                     struct node_key_u32_pair_receipt_edge_pair_list entries) {
    if (by_id->count)
        return;
    EACH (entry, entries) {
        unmatched_push(by_id,
                       (struct fragment_id_node_key_u32_pair_pair){entry->second.visit.id, entry->first});
    }
}

// Whether an edge is one the expected fragment id allows: any when none is expected.
static bool receipt_edge_expected(const struct receipt_edge *edge, struct fragment_id_option expected) {
    return !expected.some || fragment_id_equal(edge->visit.id, expected.value);
}

static bool receipt_edge_expected_in(void *context, const struct receipt_edge *edge) {
    return receipt_edge_expected(edge, *(const struct fragment_id_option *)context);
}

// receipt.rs:280-308
void unmatched_insert(struct unmatched *self, struct node_key_u32_pair key, struct receipt_edge edge) {
    self->counts.at[edge.side]++;
    unsigned __int128 page = node_key_u32_pair_slot(key);
    if (self->table.kind == EDGE_TABLE_SMALL && unmatched_compact(self->table.small, key)) {
        PUSH(&self->table.small, ((struct node_key_u32_pair_receipt_edge_pair){key, edge}));
        if (!self->by_id.count)
            return;
    } else if (self->table.kind == EDGE_TABLE_SMALL) {
        unmatched_index(&self->by_id, self->table.small);
        struct layout_pages_pages_receipt_edge pages = layout_pages_pages_receipt_edge_default();
        EACH (entry, self->table.small) {
            layout_pages_pages_receipt_edge_insert_fresh(&pages, node_key_u32_pair_slot(entry->first),
                                                         entry->second);
        }
        layout_pages_pages_receipt_edge_insert_fresh(&pages, page, edge);
        self->table.kind = EDGE_TABLE_PAGED;
        self->table.paged.changes = layout_pages_pages_receipt_edge_page_count(&pages);
        self->table.paged.pages = pages;
    } else {
        struct layout_pages_pages_receipt_edge *pages = &self->table.paged.pages;
        size_t before = layout_pages_pages_receipt_edge_page_count(pages);
        layout_pages_pages_receipt_edge_insert_fresh(pages, page, edge);
        self->table.paged.changes += layout_pages_pages_receipt_edge_page_count(pages) - before;
    }
    unmatched_push(&self->by_id, (struct fragment_id_node_key_u32_pair_pair){edge.visit.id, key});
}

// receipt.rs:310-318
struct receipt_visit_option_x2_option unmatched_next_edge(struct unmatched *self) {
    if (self->table.kind == EDGE_TABLE_SMALL)
        unmatched_index(&self->by_id, self->table.small);
    // Its opposite may already have matched it. A stale heap entry consumes one visit, just as expanding a
    // live edge does.
    struct fragment_id_node_key_u32_pair_pair top;
    if (!unmatched_pop(&self->by_id, &top))
        return (struct receipt_visit_option_x2_option){};
    return unmatched_take(self, top.second, (struct fragment_id_option){true, top.first});
}

// receipt.rs:321-339
struct receipt_visit_option_x2_option unmatched_take(struct unmatched *self, struct node_key_u32_pair key,
                                                     struct fragment_id_option expected) {
    struct receipt_edge edge;
    if (self->table.kind == EDGE_TABLE_SMALL) {
        struct node_key_u32_pair_receipt_edge_pair_list *entries = &self->table.small;
        uint32_t i = 0;
        while (i < entries->count
               && !(node_key_u32_pair_equal(entries->at[i].first, key)
                    && receipt_edge_expected(&entries->at[i].second, expected)))
            i++;
        if (i == entries->count)
            return (struct receipt_visit_option_x2_option){};
        edge = entries->at[i].second;
        entries->at[i] = entries->at[--entries->count];
    } else {
        struct layout_pages_pages_receipt_edge *pages = &self->table.paged.pages;
        size_t before = layout_pages_pages_receipt_edge_page_count(pages);
        struct receipt_edge_option taken = layout_pages_pages_receipt_edge_remove_if(
            pages, node_key_u32_pair_slot(key), receipt_edge_expected_in, &expected);
        if (!taken.some)
            return (struct receipt_visit_option_x2_option){};
        self->table.paged.changes += before - layout_pages_pages_receipt_edge_page_count(pages);
        edge = taken.value;
    }
    self->counts.at[edge.side]--;
    struct receipt_visit_option_x2 pair = {};
    pair.at[edge.side] = (struct receipt_visit_option){true, edge.visit};
    return (struct receipt_visit_option_x2_option){true, pair};
}

// receipt.rs:341-346
size_t unmatched_take_page_changes(struct unmatched *self) {
    if (self->table.kind == EDGE_TABLE_SMALL)
        return 0;
    return TAKE(&self->table.paged.changes);
}

// receipt.rs:348-353
size_t unmatched_len(struct unmatched *self) {
    if (self->table.kind == EDGE_TABLE_SMALL)
        return self->table.small.count;
    return layout_pages_pages_receipt_edge_len(&self->table.paged.pages);
}

// receipt.rs:355-357
bool unmatched_is_empty(struct unmatched *self) {
    return unmatched_len(self) == 0;
}

// receipt.rs:359-363
void unmatched_retire(struct unmatched self, const struct fragment_arena *arena) {
    if (self.table.kind == EDGE_TABLE_PAGED)
        layout_pages_pages_receipt_edge_retire(self.table.paged.pages, arena);
}

// receipt.rs:388-393
struct fragment_id_option receipt_boundary_patch(
    struct layout_pages_pages_fragment_id_node_key_list_pair *live, const struct fragment *fragment) {
    if (fragment->index != 0)
        return (struct fragment_id_option){};
    struct node_key node = fragment->node;
    unsigned __int128 key = node_key_slot(node);
    const struct fragment_id_node_key_list_pair *patch =
        layout_pages_pages_fragment_id_node_key_list_pair_get(live, key);
    return patch ? (struct fragment_id_option){true, patch->first} : (struct fragment_id_option){};
}

// receipt.rs:425-433
void operations_push(struct operations *self, struct receipt_op op) {
    if (!self->direct && self->tail.count == OPERATIONS_CHUNK)
        PUSH(&self->chunks, REPLACE(&self->tail, (struct receipt_op_list){}));
    PUSH(&self->tail, op);
}

// receipt.rs:435-450
struct receipt_op_list_option operations_collect_one(struct operations *self) {
    if (!self->chunks.count)
        return (struct receipt_op_list_option){true, TAKE(&self->tail)};
    if (self->next < self->chunks.count) {
        struct receipt_op_list chunk = TAKE(&self->chunks.at[self->next]);
        EXTEND(&self->collected, chunk);
        self->next++;
        return (struct receipt_op_list_option){};
    }
    struct receipt_op_list rest = TAKE(&self->tail);
    EXTEND(&self->collected, rest);
    return (struct receipt_op_list_option){true, TAKE(&self->collected)};
}

// receipt.rs:456-458
struct node_key_u32_pair_receipt_visit_pair receipt_unpaired(struct fragment_id_fragment_ref_pair arg0,
                                                             struct layout_receipt_placement place) {
    return (struct node_key_u32_pair_receipt_visit_pair){receipt_key(arg0.second), {arg0.first, place}};
}

// receipt.rs:461-464
bool receipt_patched_below(struct diff_overrides_option patches, const struct fragment *f) {
    if (!patches.some)
        return false;
    return layout_pages_pages_u32_contains_key(patches.value.above, node_key_slot(f->node));
}

// receipt.rs:467-469
bool receipt_is_direct(struct fragment_storage *store, struct job_budget budget) {
    return budget.remaining >= 64
           && (size_t)budget.remaining >= layout_pages_pages_fragment_u32_pair_len(&store->fragments);
}

// receipt.rs:473-489
bool receipt_compare_box(struct fragment_id_fragment_ref_pair old, struct fragment_id_fragment_ref_pair new,
                         struct diff_overrides_option patches, struct operations *ops) {
    if (fragment_id_equal(old.first, new.first))
        return !child_list_is_empty(&new.second->children) && receipt_patched_below(patches, new.second);
    if (!receipt_geometry_eq(old.second, new.second))
        operations_push(
            ops, (struct receipt_op){
                     .kind = RECEIPT_OP_UPDATE,
                     .update = {receipt_key(new.second), receipt_geometry_from_fragment_ref(new.second)},
                 });
    return !child_list_is_empty(&old.second->children) || !child_list_is_empty(&new.second->children);
}

// receipt.rs:503-541
struct node_key_u32_pair_receipt_visit_pair_option_x2 receipt_walk_pairs(
    struct receipt_walk *self, struct placed_child_list_x2 arg1, struct node_key_u32_pair_bool_pair arg2,
    size_t *idx) {
    struct node_key_u32_pair parent = arg2.first;
    bool plain = arg2.second;
    struct placed_child_list olds = arg1.at[0], news = arg1.at[1];
    size_t pairs = olds.count < news.count ? olds.count : news.count;
    for (size_t i = 0; i < pairs; i++) {
        if (self->room == 0)
            break;
        const struct placed_child *o = &olds.at[i], *n = &news.at[i];
        size_t ordinal = *idx;
        *idx += 1;
        self->room--;
        if (plain && placed_child_equal(*o, *n))
            continue;
        struct fragment_id_fragment_ref_pair old =
            receipt_resolve_old(self->store, self->patches, o->fragment);
        struct fragment_id_fragment_ref_pair new = {n->fragment, receipt_frag(self->store, n->fragment)};
        if (!node_key_u32_pair_equal(receipt_key(old.second), receipt_key(new.second))) {
            return (struct node_key_u32_pair_receipt_visit_pair_option_x2){
                .at =
                    {
                        {true, receipt_unpaired(old, receipt_place(parent, *o, ordinal))},
                        {true, receipt_unpaired(new, receipt_place(parent, *n, ordinal))},
                    },
            };
        }
        if (!layout_point_equal(o->offset, n->offset))
            operations_push(self->ops, (struct receipt_op){
                                           .kind = RECEIPT_OP_REPLACE,
                                           .replace = {receipt_key(new.second), {true, parent}, n->offset},
                                       });
        if (receipt_compare_box(old, new, *self->patches, self->ops)) {
            struct node_key_u32_pair_receipt_visit_pair_option_x2 below =
                receipt_walk_below(self, old, new, 0);
            if (below.at[0].some || below.at[1].some)
                return below;
        }
    }
    return (struct node_key_u32_pair_receipt_visit_pair_option_x2){};
}
