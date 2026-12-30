// engine/core/src/splices.rs
#include "core.h"

static void child_order_visit_children(const struct child_order *self, uint32_t start, uint32_t len,
                                       void (*f)(void *context, struct slot_id_list), void *context);

// splices.rs:19-29
struct splices_span splices_span_part(const struct splices_span *self, uint32_t offset, uint32_t len) {
    return (struct splices_span){
        .source = self->source,
        .start = self->source.kind == SPLICES_SOURCE_INSERT ? 0 : self->start + offset,
        .len = len,
    };
}

// splices.rs:30-39
bool splices_span_joins(const struct splices_span *self, const struct splices_span *r) {
    enum splices_source_kind a = self->source.kind, b = r->source.kind;
    if (a == SPLICES_SOURCE_INSERT && b == SPLICES_SOURCE_INSERT)
        return true;
    if (a == SPLICES_SOURCE_BASE && b == SPLICES_SOURCE_BASE)
        return self->start + self->len == r->start;
    if (a == SPLICES_SOURCE_CHILDREN && b == SPLICES_SOURCE_CHILDREN)
        return self->source.children.at == r->source.children.at && self->start + self->len == r->start;
    return false;
}

// splices.rs:58-64
struct rope rope_children_span(struct slot_id_list ids, uint32_t len) {
    struct splices_span span = {
        .source = {SPLICES_SOURCE_CHILDREN, {.children = COPY(ids)}},
        .len = len,
    };
    return rope_leaf(span);
}

// splices.rs:65-83
struct rope rope_leaf(struct splices_span span) {
    if (span.len == 0)
        return (struct rope){};
    bool base = span.source.kind == SPLICES_SOURCE_BASE;
    struct core_splices_node node = {
        .len = span.len,
        .height = 1,
        .retains = base ? 1 : 0,
        .inserted = span.source.kind == SPLICES_SOURCE_INSERT ? span.len : 0,
        .first_base = base ? (struct u32_option){true, span.start} : (struct u32_option){},
        .end_base = base ? (struct u32_option){true, span.start + span.len} : (struct u32_option){},
        .monotone = true,
        .kind = {SPLICES_KIND_LEAF, {.leaf = span}},
    };
    return (struct rope){BOX(node)};
}

// splices.rs:84-86
uint32_t rope_len(const struct rope *self) {
    return self->value ? self->value->len : 0;
}

// splices.rs:87-89
uint8_t rope_height(const struct rope *self) {
    return self->value ? self->value->height : 0;
}

// splices.rs:90-105
struct rope rope_fork(struct rope a, struct rope b) {
    if (!a.value)
        return b;
    if (!b.value)
        return a;
    const struct core_splices_node *l = a.value, *r = b.value;
    struct core_splices_node node = {
        .len = l->len + r->len,
        .height = (uint8_t)(1 + (l->height > r->height ? l->height : r->height)),
        .retains = l->retains + r->retains,
        .inserted = l->inserted + r->inserted,
        .first_base = l->first_base.some ? l->first_base : r->first_base,
        .end_base = r->end_base.some ? r->end_base : l->end_base,
        .monotone = l->monotone && r->monotone
                    && (!l->end_base.some || !r->first_base.some || l->end_base.value <= r->first_base.value),
        .kind = {SPLICES_KIND_FORK, {.fork = {a, b}}},
    };
    return (struct rope){BOX(node)};
}

// splices.rs:106-111
struct rope_ref_rope_ref_pair rope_children(const struct rope *self) {
    const struct splices_kind *kind = &self->value->kind;
    if (kind->kind != SPLICES_KIND_FORK)
        UNREACHABLE("entered unreachable code");
    return (struct rope_ref_rope_ref_pair){&kind->fork.first, &kind->fork.second};
}

// splices.rs:112-130
struct rope rope_balance(struct rope a, struct rope b) {
    if (rope_height(&a) > rope_height(&b) + 1) {
        struct rope_ref_rope_ref_pair c = rope_children(&a);
        struct rope l = *c.first, r = *c.second;
        if (rope_height(&r) > rope_height(&l)) {
            struct rope_ref_rope_ref_pair d = rope_children(&r);
            return rope_fork(rope_fork(l, *d.first), rope_fork(*d.second, b));
        }
        return rope_fork(l, rope_fork(r, b));
    }
    if (rope_height(&b) > rope_height(&a) + 1) {
        struct rope_ref_rope_ref_pair c = rope_children(&b);
        struct rope l = *c.first, r = *c.second;
        if (rope_height(&l) > rope_height(&r)) {
            struct rope_ref_rope_ref_pair d = rope_children(&l);
            return rope_fork(rope_fork(a, *d.first), rope_fork(*d.second, r));
        }
        return rope_fork(rope_fork(a, l), r);
    }
    return rope_fork(a, b);
}

// splices.rs:154-164
struct rope rope_join(struct rope a, struct rope b) {
    if (rope_height(&a) > rope_height(&b) + 1) {
        struct rope_ref_rope_ref_pair c = rope_children(&a);
        struct rope l = *c.first, r = *c.second;
        return rope_balance(l, rope_join(r, b));
    }
    if (rope_height(&b) > rope_height(&a) + 1) {
        struct rope_ref_rope_ref_pair c = rope_children(&b);
        struct rope l = *c.first, r = *c.second;
        return rope_balance(rope_join(a, l), r);
    }
    return rope_fork(a, b);
}

// splices.rs:165-173
const struct splices_span *rope_end(const struct rope *self, bool last) {
    const struct core_splices_node *node = self->value;
    if (!node)
        return nullptr;
    for (;;) {
        if (node->kind.kind == SPLICES_KIND_LEAF)
            return &node->kind.leaf;
        const struct rope *child = last ? &node->kind.fork.second : &node->kind.fork.first;
        if (!child->value)
            UNREACHABLE("entered unreachable code");
        node = child->value;
    }
}

// splices.rs:174-185
struct rope rope_concat(struct rope a, struct rope b) {
    const struct splices_span *x = rope_end(&a, true), *y = rope_end(&b, false);
    if (x && y && splices_span_joins(x, y)) {
        struct rope middle = rope_leaf(splices_span_part(x, 0, x->len + y->len));
        struct rope left = rope_split(&a, rope_len(&a) - x->len).first;
        struct rope right = rope_split(&b, y->len).second;
        return rope_join(rope_join(left, middle), right);
    }
    return rope_join(a, b);
}

// splices.rs:186-207
struct rope_rope_pair rope_split(const struct rope *self, uint32_t index) {
    if (index == 0)
        return (struct rope_rope_pair){{}, *self};
    if (index == rope_len(self))
        return (struct rope_rope_pair){*self, {}};
    const struct splices_kind *kind = &self->value->kind;
    if (kind->kind == SPLICES_KIND_LEAF) {
        const struct splices_span *s = &kind->leaf;
        return (struct rope_rope_pair){rope_leaf(splices_span_part(s, 0, index)),
                                       rope_leaf(splices_span_part(s, index, s->len - index))};
    }
    const struct rope *l = &kind->fork.first, *r = &kind->fork.second;
    if (index <= rope_len(l)) {
        struct rope_rope_pair split = rope_split(l, index);
        return (struct rope_rope_pair){split.first, rope_join(split.second, *r)};
    }
    struct rope_rope_pair split = rope_split(r, index - rope_len(l));
    return (struct rope_rope_pair){rope_join(*l, split.first), split.second};
}

// splices.rs:208-213
struct rope rope_replace(struct rope *self, uint32_t index, uint32_t count, struct rope new) {
    struct rope_rope_pair head = rope_split(self, index);
    struct rope_rope_pair tail = rope_split(&head.second, count);
    *self = rope_concat(rope_concat(head.first, new), tail.second);
    return tail.first;
}

// splices.rs:214-226
void rope_visit(const struct rope *self, uint32_t start, uint32_t len,
                void (*f)(void *context, const struct splices_span *, uint32_t, uint32_t), void *context) {
    if (len == 0)
        return;
    const struct splices_kind *kind = &self->value->kind;
    if (kind->kind == SPLICES_KIND_LEAF) {
        f(context, &kind->leaf, start, len);
        return;
    }
    const struct rope *l = &kind->fork.first, *r = &kind->fork.second;
    uint32_t left = rope_len(l);
    uint32_t gap = left > start ? left - start : 0;
    uint32_t n = gap < len ? gap : len;
    rope_visit(l, start, n, f, context);
    rope_visit(r, start > left ? start - left : 0, len - n, f, context);
}

// The two ids of a rope of two, as they are read, and how many are filled.
struct order_fill {
    struct slot_id_x2 pair;
    uint32_t at;
};

static void order_one_visit(void *context, const struct splices_span *s, uint32_t i, uint32_t n) {
    (void)n;
    if (s->source.kind != SPLICES_SOURCE_CHILDREN)
        UNREACHABLE("entered unreachable code");
    *(struct slot_id *)context = s->source.children.at[s->start + i];
}

static void order_two_visit(void *context, const struct splices_span *s, uint32_t i, uint32_t n) {
    struct order_fill *fill = context;
    if (s->source.kind != SPLICES_SOURCE_CHILDREN)
        UNREACHABLE("entered unreachable code");
    uint32_t first = s->start + i;
    for (uint32_t k = 0; k < n; k++)
        fill->pair.at[fill->at++] = s->source.children.at[first + k];
}

// splices.rs:240-270
struct child_order child_order_from_rope(struct rope rope) {
    switch (rope_len(&rope)) {
    case 0:
        return (struct child_order){};
    case 1: {
        struct slot_id a = slot_id_initial(0);
        rope_visit(&rope, 0, 1, order_one_visit, &a);
        return (struct child_order){{ORDER_REPR_ONE, {.one = a}}};
    }
    case 2: {
        struct order_fill fill = {.pair = {{slot_id_initial(0), slot_id_initial(0)}}};
        rope_visit(&rope, 0, 2, order_two_visit, &fill);
        return (struct child_order){{ORDER_REPR_TWO, {.two = fill.pair}}};
    }
    default:
        return (struct child_order){{ORDER_REPR_ROPE, {.rope = rope}}};
    }
}

// splices.rs:271-286
struct rope child_order_to_rope(const struct child_order *self) {
    const struct order_repr *repr = &self->value;
    switch (repr->kind) {
    case ORDER_REPR_EMPTY:
        return (struct rope){};
    case ORDER_REPR_ONE: {
        struct splices_span span = {
            .source = {SPLICES_SOURCE_CHILDREN, {.children = LIST_OF(struct slot_id_list, repr->one)}},
            .len = 1,
        };
        return rope_leaf(span);
    }
    case ORDER_REPR_TWO: {
        struct splices_span span = {
            .source = {SPLICES_SOURCE_CHILDREN,
                       {.children = LIST_OF(struct slot_id_list, repr->two.at[0], repr->two.at[1])}},
            .len = 2,
        };
        return rope_leaf(span);
    }
    case ORDER_REPR_ROPE:
        return repr->rope;
    }
    UNREACHABLE("entered unreachable code");
}

// splices.rs:292-299
uint32_t child_order_len(const struct child_order *self) {
    switch (self->value.kind) {
    case ORDER_REPR_EMPTY:
        return 0;
    case ORDER_REPR_ONE:
        return 1;
    case ORDER_REPR_TWO:
        return 2;
    case ORDER_REPR_ROPE:
        return rope_len(&self->value.rope);
    }
    UNREACHABLE("entered unreachable code");
}

// splices.rs:300-302
bool child_order_is_empty(const struct child_order *self) {
    return child_order_len(self) == 0;
}

// The caller's function and context, for the leaves of a rope of children.
struct children_visit {
    void (*f)(void *context, struct slot_id_list);
    void *context;
};

static void child_order_visit_rope(void *context, const struct splices_span *s, uint32_t i, uint32_t n) {
    struct children_visit *visit = context;
    if (s->source.kind != SPLICES_SOURCE_CHILDREN)
        UNREACHABLE("entered unreachable code");
    uint32_t first = s->start + i;
    visit->f(visit->context, (struct slot_id_list){s->source.children.at + first, n, n});
}

// splices.rs:303-327
static void child_order_visit_children(const struct child_order *self, uint32_t start, uint32_t len,
                                       void (*f)(void *context, struct slot_id_list), void *context) {
    if (len == 0)
        return;
    const struct order_repr *repr = &self->value;
    switch (repr->kind) {
    case ORDER_REPR_EMPTY:
        return;
    case ORDER_REPR_ONE:
        if (start == 0) {
            struct slot_id one = repr->one;
            f(context, (struct slot_id_list){&one, 1, 1});
        }
        return;
    case ORDER_REPR_TWO: {
        if (start > 2 || len > 2 - start)
            UNREACHABLE("slice index out of range");
        struct slot_id_x2 pair = repr->two;
        f(context, (struct slot_id_list){pair.at + start, len, len});
        return;
    }
    case ORDER_REPR_ROPE: {
        struct children_visit visit = {f, context};
        rope_visit(&repr->rope, start, len, child_order_visit_rope, &visit);
        return;
    }
    }
    UNREACHABLE("entered unreachable code");
}

static void child_order_extend(void *context, struct slot_id_list slice) {
    struct slot_id_list *out = context;
    EXTEND(out, slice);
}

// splices.rs:328-330
void child_order_children(const struct child_order *self, uint32_t start, uint32_t len,
                          struct slot_id_list *out) {
    child_order_visit_children(self, start, len, child_order_extend, out);
}

static void child_order_get_one(void *context, const struct splices_span *s, uint32_t i, uint32_t n) {
    (void)n;
    struct slot_id_option *out = context;
    if (s->source.kind != SPLICES_SOURCE_CHILDREN)
        UNREACHABLE("entered unreachable code");
    *out = (struct slot_id_option){true, s->source.children.at[s->start + i]};
}

// splices.rs:331-350
struct slot_id_option child_order_get(const struct child_order *self, uint32_t index) {
    const struct order_repr *repr = &self->value;
    switch (repr->kind) {
    case ORDER_REPR_EMPTY:
        return (struct slot_id_option){};
    case ORDER_REPR_ONE:
        return index == 0 ? (struct slot_id_option){true, repr->one} : (struct slot_id_option){};
    case ORDER_REPR_TWO:
        return index < 2 ? (struct slot_id_option){true, repr->two.at[index]} : (struct slot_id_option){};
    case ORDER_REPR_ROPE: {
        if (index >= rope_len(&repr->rope))
            return (struct slot_id_option){};
        struct slot_id_option value = {};
        rope_visit(&repr->rope, index, 1, child_order_get_one, &value);
        return value;
    }
    }
    UNREACHABLE("entered unreachable code");
}

// The edits of `n` appended at once: `n` is 1 or 2 in this program.
static void staged_edits_append_items(struct staged_edits *self, const struct splice_edit *edits,
                                      uint32_t n) {
    if (self->kind == STAGED_EDITS_MANY && !self->many.count && n == 1) {
        self->kind = STAGED_EDITS_ONE;
        self->one = edits[0];
        return;
    }
    if (self->kind == STAGED_EDITS_MANY) {
        for (uint32_t i = 0; i < n; i++)
            PUSH(&self->many, edits[i]);
        return;
    }
    struct splice_edit first = self->one;
    self->kind = STAGED_EDITS_MANY;
    self->many = (struct splice_edit_list){};
    PUSH(&self->many, first);
    for (uint32_t i = 0; i < n; i++)
        PUSH(&self->many, edits[i]);
}

// splices.rs:382-406
bool staged_edits_append_1(struct staged_edits *self, struct splice_edit_x1 edits, struct core_fault *error) {
    // Growing the list reports no fault, so the result is always Ok.
    (void)error;
    staged_edits_append_items(self, edits.at, 1);
    return true;
}

// splices.rs:382-406
bool staged_edits_append_2(struct staged_edits *self, struct splice_edit_x2 edits, struct core_fault *error) {
    // Growing the list reports no fault, so the result is always Ok.
    (void)error;
    staged_edits_append_items(self, edits.at, 2);
    return true;
}

// splices.rs:407-412
struct splice_edit *staged_edits_last_mut(struct staged_edits *self) {
    if (self->kind == STAGED_EDITS_ONE)
        return &self->one;
    return LAST(self->many);
}
