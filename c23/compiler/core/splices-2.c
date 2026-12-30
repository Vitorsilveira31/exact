// engine/core/src/splices.rs
#include "core.h"

static bool stale_base(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
    return false;
}

static bool integer_overflow(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
    return false;
}

// splices.rs:413-419
void staged_edits_truncate(struct staged_edits *self, size_t len) {
    if (self->kind == STAGED_EDITS_ONE) {
        if (len == 0)
            *self = (struct staged_edits){.kind = STAGED_EDITS_MANY};
        return;
    }
    if (len < self->many.count)
        self->many.count = (uint32_t)len;
}

// splices.rs:423-428
struct splice_edit_list staged_edits_deref(const struct staged_edits *self) {
    if (self->kind == STAGED_EDITS_ONE)
        return (struct splice_edit_list){(struct splice_edit *)&self->one, 1, 1};
    return self->many;
}

// splices.rs:462-473
struct splices_span origins_span(const struct origins *self, uint32_t len) {
    struct splices_span span = {.start = 0, .len = len};
    switch (self->kind) {
    case ORIGINS_BASE:
        span.source.kind = SPLICES_SOURCE_BASE;
        break;
    case ORIGINS_INSERTED:
        span.source.kind = SPLICES_SOURCE_INSERT;
        break;
    case ORIGINS_EDITED:
    case ORIGINS_MOVED:
        UNREACHABLE("an edited origin has spans of its own");
    }
    return span;
}

// splices.rs:501-514
struct pending_splices pending_splices_new(struct scene_base base, struct slot_id parent,
                                           struct child_order order) {
    uint32_t base_len = child_order_len(&order);
    return (struct pending_splices){.base = base,
                                    .parent = parent,
                                    .base_len = base_len,
                                    .order = order,
                                    .origins = {.kind = ORIGINS_BASE}};
}

// splices.rs:515-517
const struct child_order *pending_splices_order(const struct pending_splices *self) {
    return &self->order;
}

// splices.rs:526-544
size_t pending_splices_encoded_len(const struct pending_splices *self) {
    if (self->origins.kind == ORIGINS_BASE)
        return 0;
    if (self->origins.kind == ORIGINS_INSERTED) {
        uint32_t len = child_order_len(&self->order);
        return (size_t)(self->base_len > 0 || len > 0) * 21 + (size_t)len * 8;
    }
    const struct rope *spans =
        self->origins.kind == ORIGINS_EDITED ? &self->origins.edited : &self->origins.moved.spans;
    if (!spans->value)
        return (size_t)(self->base_len > 0) * 21;
    const struct splices_span *first = rope_end(spans, false);
    const struct splices_span *last = rope_end(spans, true);
    bool head = first->source.kind == SPLICES_SOURCE_BASE && first->start == 0;
    bool tail = last->source.kind == SPLICES_SOURCE_BASE && last->start + last->len == self->base_len;
    const struct core_splices_node *n = spans->value;
    uint32_t records = n->retains + 1 - (uint32_t)head - (uint32_t)tail;
    return (size_t)records * 21 + (size_t)n->inserted * 8;
}

// The spans of the order, from the first to the last, as `PendingSplices::visit_spans` gives them.
// splices.rs:518-525
static void pending_splices_visit_spans(const struct pending_splices *self,
                                        void (*f)(void *context, const struct splices_span *, uint32_t,
                                                  uint32_t),
                                        void *context) {
    uint32_t len = child_order_len(&self->order);
    if (self->origins.kind == ORIGINS_EDITED) {
        rope_visit(&self->origins.edited, 0, len, f, context);
    } else if (self->origins.kind == ORIGINS_MOVED) {
        rope_visit(&self->origins.moved.spans, 0, len, f, context);
    } else if (len != 0) {
        struct splices_span span = origins_span(&self->origins, len);
        f(context, &span, 0, len);
    }
}

struct keeps_state {
    const struct pending_splices *self;
    const struct child_order *base;
    uint64_t *compared;
    uint32_t at;
    bool same;
};

// splices.rs:553-562
static void keeps_span(void *context, const struct splices_span *s, uint32_t i, uint32_t len) {
    struct keeps_state *state = context;
    bool same_here = true;
    if (s->source.kind == SPLICES_SOURCE_BASE) {
        same_here = s->start + i == state->at;
    } else {
        for (uint32_t k = state->at; k < state->at + len && same_here; k++) {
            (*state->compared)++;
            same_here = slot_id_option_equal(child_order_get(&state->self->order, k),
                                             child_order_get(state->base, k));
        }
    }
    state->same &= same_here;
    state->at += len;
}

// splices.rs:548-564
bool pending_splices_keeps(const struct pending_splices *self, const struct child_order *base,
                           uint64_t *compared) {
    if (child_order_len(&self->order) != self->base_len)
        return false;
    struct keeps_state state = {self, base, compared, 0, true};
    pending_splices_visit_spans(self, keeps_span, &state);
    return state.same;
}

// splices.rs:566-568
struct slot_id pending_splices_parent(const struct pending_splices *self) {
    return self->parent;
}

// splices.rs:626-632
bool splices_advances(const struct pending_splices *pending, uint64_t head) {
    return head > pending->base.head;
}

// splices.rs:633-645
bool splices_coalesce_splices(const struct pending_splices *pending, struct turn_splices turn,
                              struct pending_splices *out, struct core_fault *error) {
    struct splice_edit_list edits = turn.edits;
    return splices_coalesce_splices_batches(pending, turn.base, turn.parent, turn.head, turn.anchors,
                                            (struct splice_edit_list_list){&edits, 1, 1}, out, error);
}

// The order of new children, as `OrderRepr` takes it for `ids`.
// splices.rs:680-685 and splices.rs:711-721
static struct child_order child_order_of_children(struct slot_id_list ids) {
    if (ids.count == 0)
        return (struct child_order){.value = {.kind = ORDER_REPR_EMPTY}};
    if (ids.count == 1)
        return (struct child_order){.value = {.kind = ORDER_REPR_ONE, .one = ids.at[0]}};
    if (ids.count == 2)
        return (struct child_order){.value = {.kind = ORDER_REPR_TWO, .two = {{ids.at[0], ids.at[1]}}}};
    return (struct child_order){
        .value = {.kind = ORDER_REPR_ROPE, .rope = rope_children_span(ids, ids.count)}};
}

// The child that a `Require` edit names at `index` of the order, for `rope_visit`.
// splices.rs:738-743
static void require_found(void *context, const struct splices_span *s, uint32_t i, uint32_t len) {
    (void)len;
    struct slot_id_option *found = context;
    if (s->source.kind != SPLICES_SOURCE_CHILDREN)
        UNREACHABLE("a row of the order that is required is a child");
    *found = (struct slot_id_option){true, s->source.children.at[s->start + i]};
}

// splices.rs:646-842
bool splices_coalesce_splices_batches(const struct pending_splices *pending, struct scene_base base,
                                      struct slot_id parent, uint64_t head,
                                      struct u32_slot_id_pair_list anchors,
                                      struct splice_edit_list_list batches, struct pending_splices *out,
                                      struct core_fault *error) {
    bool stale = !scene_base_equal(pending->base, base) || !slot_id_equal(pending->parent, parent)
                 || !splices_advances(pending, head);
    for (uint32_t k = 0; k < anchors.count && !stale; k++)
        stale = !slot_id_option_equal(child_order_get(&pending->order, anchors.at[k].first),
                                      (struct slot_id_option){true, anchors.at[k].second});
    if (stale)
        return stale_base(error);
    struct pending_splices p = pending_splices_clone(pending);
    p.base.head = head;
    // A whole replacement retains no origin, even after a move. Keep the
    // acknowledged length so the records still remove the original children.
    if (batches.count == 1 && batches.at[0].count == 1) {
        const struct splice_edit *edit = &batches.at[0].at[0];
        if (edit->kind == SPLICE_EDIT_REPLACE && edit->replace.index == 0
            && edit->replace.remove == child_order_len(&p.order)) {
            p.order = child_order_of_children(edit->replace.insert);
            p.origins = (struct origins){.kind = ORIGINS_INSERTED};
            *out = p;
            return true;
        }
    }
    struct splice_edit_list flat = {};
    EACH (batch, batches)
        EXTEND(&flat, *batch);
    // A mount can alternate between the parent and each new child's subtree.
    // Join the parent's consecutive appends into one leaf.
    if (child_order_is_empty(&p.order) && p.base_len == 0) {
        bool appends = true;
        uint64_t total = 0;
        for (uint32_t k = 0; k < flat.count && appends; k++) {
            const struct splice_edit *edit = &flat.at[k];
            appends = edit->kind == SPLICE_EDIT_REPLACE && edit->replace.remove == 0
                      && edit->replace.index == total;
            total += appends ? edit->replace.insert.count : 0;
        }
        if (appends) {
            if (total > UINT32_MAX)
                return integer_overflow(error);
            struct slot_id_list ids = {};
            EACH (edit, flat)
                EXTEND(&ids, edit->replace.insert);
            p.order = child_order_of_children(ids);
            p.origins = (struct origins){.kind = ORIGINS_INSERTED};
            *out = p;
            return true;
        }
    }
    struct rope spans = {};
    bool has_moved = false;
    struct rope moved = {};
    if (p.origins.kind == ORIGINS_EDITED) {
        spans = p.origins.edited;
    } else if (p.origins.kind == ORIGINS_MOVED) {
        spans = p.origins.moved.spans;
        has_moved = true;
        moved = p.origins.moved.originals;
    } else {
        spans = rope_leaf(origins_span(&p.origins, child_order_len(&p.order)));
    }
    struct rope order_rope = child_order_to_rope(&p.order);
    uint32_t next = 0;
    while (next < flat.count) {
        const struct splice_edit *edit = &flat.at[next++];
        if (edit->kind == SPLICE_EDIT_REQUIRE) {
            struct slot_id_option found = {};
            if (edit->require.index < rope_len(&order_rope))
                rope_visit(&order_rope, edit->require.index, 1, require_found, &found);
            if (!slot_id_option_equal(found, (struct slot_id_option){true, edit->require.handle}))
                return stale_base(error);
            continue;
        }
        bool replace = edit->kind == SPLICE_EDIT_REPLACE;
        uint32_t index = replace ? edit->replace.index : edit->move.index;
        uint32_t count = replace ? edit->replace.remove : edit->move.count;
        if ((uint64_t)index + count > rope_len(&order_rope))
            return stale_base(error);
        if (replace) {
            // The insertions that follow where this one ends are one insertion with it:
            // rows mounted in order are one span of the order, not a span a row.
            struct slot_id_list run = {};
            uint64_t end = (uint64_t)index + edit->replace.insert.count;
            bool joined = false;
            while (next < flat.count) {
                const struct splice_edit *more = &flat.at[next];
                if (more->kind != SPLICE_EDIT_REPLACE || more->replace.remove != 0
                    || more->replace.index != end)
                    break;
                if (!joined) {
                    EXTEND(&run, edit->replace.insert);
                    joined = true;
                }
                EXTEND(&run, more->replace.insert);
                end += more->replace.insert.count;
                next++;
            }
            struct slot_id_list insert = joined ? run : edit->replace.insert;
            uint32_t len = insert.count;
            if (len > UINT32_MAX - (rope_len(&order_rope) - count))
                return integer_overflow(error);
            rope_replace(&order_rope, index, count, rope_children_span(insert, len));
            struct rope insertion = rope_leaf((struct splices_span){
                .source = {.kind = SPLICES_SOURCE_INSERT},
                .start = 0,
                .len = len,
            });
            if (has_moved)
                rope_replace(&moved, index, count, rope_clone(&insertion));
            rope_replace(&spans, index, count, insertion);
        } else {
            uint32_t dest = edit->move.dest_after_removal;
            if (dest > rope_len(&order_rope) - count)
                return stale_base(error);
            if (dest == index || count == 0)
                continue;
            if (!has_moved) {
                has_moved = true;
                moved = rope_clone(&spans);
            }
            struct rope carried = rope_replace(&moved, index, count, (struct rope){});
            rope_replace(&moved, dest, 0, carried);
            struct rope cut = rope_replace(&order_rope, index, count, (struct rope){});
            rope_replace(&order_rope, dest, 0, cut);
            rope_replace(&spans, index, count, (struct rope){});
            rope_replace(&spans, dest, 0,
                         rope_leaf((struct splices_span){
                             .source = {.kind = SPLICES_SOURCE_INSERT},
                             .start = 0,
                             .len = count,
                         }));
        }
    }
    p.order = child_order_from_rope(order_rope);
    if (has_moved && moved.value && !moved.value->monotone) {
        p.origins = (struct origins){.kind = ORIGINS_MOVED, .moved = {.spans = spans, .originals = moved}};
    } else if (has_moved) {
        p.origins = (struct origins){.kind = ORIGINS_EDITED, .edited = moved};
    } else {
        p.origins = (struct origins){.kind = ORIGINS_EDITED, .edited = spans};
    }
    *out = p;
    return true;
}
