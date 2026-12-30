#include "value.h"

struct value text_value(struct slice s) {
    struct value v = {.kind = STRING, .number = 0};
    if (s.length <= INLINE_TEXT) {
        v.length = (uint8_t)s.length;
        memcpy(v.bytes, s.at, s.length);
        return v;
    }
    struct text *t = heap_reallocate(nullptr, sizeof *t + s.length + 1);
    *t = (struct text){.references = 1, .length = s.length, .units = NONE};
    memcpy(t->at, s.at, s.length);
    t->at[s.length] = 0;
    v.length = SHARED;
    v.text = t;
    return v;
}

struct value built_value(struct builder *b) {
    struct value v = text_value(built(b));
    builder_free(b);
    return v;
}

struct items *items_new(uint32_t count) {
    struct items *items = heap_reallocate(nullptr, sizeof *items + count * sizeof *items->at);
    *items = (struct items){.references = 1, .count = count};
    return items;
}

static uint32_t saturating(uint64_t n) {
    return n > UINT32_MAX ? UINT32_MAX : (uint32_t)n;
}

static void measure(enum kind kind, struct items *items) {
    // A present option is the node it holds.
    uint64_t nodes = kind == SOME ? 0 : 1, bytes = 0;
    uint32_t depth = 0;
    for (uint32_t i = 0; i < items->count; ++i) {
        const struct value *v = &items->at[i];
        if (v->kind >= SOME) {
            nodes += v->items->nodes;
            bytes += v->items->bytes;
            depth = max_u32(depth, v->items->depth);
        } else {
            ++nodes;
            if (v->kind == STRING) bytes += text_of(v).length;
        }
    }
    items->nodes = saturating(nodes);
    items->bytes = saturating(bytes);
    items->depth = items->count || kind == SOME ? depth + 1 : 0;
}

struct value finish_items(enum kind kind, struct items *items) {
    measure(kind, items);
    return (struct value){.kind = kind, .items = items};
}

struct value some_value(struct value inner) {
    struct items *items = items_new(1);
    items->at[0] = inner;
    return finish_items(SOME, items);
}

struct value collect(enum kind kind, const struct value *elements, uint32_t count) {
    struct items *items = items_new(count);
    memcpy(items->at, elements, count * sizeof *elements);
    return finish_items(kind, items);
}

struct value items_with(struct value collection, uint32_t index, struct value item) {
    struct items *old = collection.items;
    if (old->references == 1) {
        assign(&old->at[index], item);
        return finish_items(collection.kind, old);
    }
    struct items *items = items_new(old->count);
    for (uint32_t i = 0; i < old->count; ++i)
        items->at[i] = i == index ? item : keep(&old->at[i]);
    enum kind kind = collection.kind;
    drop(collection);
    return finish_items(kind, items);
}

void drop_shared(struct value v) {
    if (v.kind == STRING) {
        if (!--v.text->references) heap_release(v.text);
        return;
    }
    struct items *items = v.items;
    if (--items->references) return;
    for (uint32_t i = 0; i < items->count; ++i)
        drop(items->at[i]);
    heap_release(items);
}

uint32_t text_units(const struct value *v) {
    if (v->length != SHARED) return utf16_length(text_of(v));
    if (v->text->units == NONE) v->text->units = utf16_length(text_of(v));
    return v->text->units;
}

static uint64_t number_bits(double n) {
    uint64_t bits;
    memcpy(&bits, &n, sizeof bits);
    return bits;
}

static bool texts_equal(const struct value *a, const struct value *b) {
    if (a->length == SHARED && b->length == SHARED && a->text == b->text) return true;
    return slice_equal(text_of(a), text_of(b));
}

bool value_equal(const struct value *a, const struct value *b, bool *comparable) {
    if (a->kind != b->kind) {
        bool options = (a->kind == ABSENT && b->kind == SOME) || (a->kind == SOME && b->kind == ABSENT);
        if (!options) *comparable = false;
        return false;
    }
    switch (a->kind) {
    case UNIT:
    case ABSENT: return true;
    case BOOL: return a->truth == b->truth;
    case NUMBER: return a->number == b->number;
    case STRING: return texts_equal(a, b);
    case SOME:
    case LIST:
    case RECORD: break;
    }
    // Shared storage can hold a NaN, which differs from itself.
    if (a->items->count != b->items->count) return false;
    for (uint32_t i = 0; i < a->items->count; ++i)
        if (!value_equal(&a->items->at[i], &b->items->at[i], comparable)) return false;
    return true;
}

bool value_identical(const struct value *a, const struct value *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case UNIT:
    case ABSENT: return true;
    case BOOL: return a->truth == b->truth;
    case NUMBER: return number_bits(a->number) == number_bits(b->number);
    case STRING: return texts_equal(a, b);
    case SOME:
    case LIST:
    case RECORD: break;
    }
    if (a->items == b->items) return true;
    if (a->items->count != b->items->count) return false;
    for (uint32_t i = 0; i < a->items->count; ++i)
        if (!value_identical(&a->items->at[i], &b->items->at[i])) return false;
    return true;
}

bool value_same(const struct value *a, const struct value *b) {
    if (a->kind != b->kind) return false;
    if (a->kind >= SOME) return a->items == b->items;
    if (a->kind == STRING && a->length == SHARED) return b->length == SHARED && a->text == b->text;
    return value_identical(a, b);
}

static double canonical_number(double n) {
    return n == n ? n : __builtin_nan("");
}

static bool holds_other_nan(const struct value *v) {
    if (v->kind == NUMBER) return number_bits(v->number) != number_bits(canonical_number(v->number));
    if (v->kind < SOME) return false;
    for (uint32_t i = 0; i < v->items->count; ++i)
        if (holds_other_nan(&v->items->at[i])) return true;
    return false;
}

struct value canonical_nan(struct value v) {
    if (v.kind == NUMBER) return number_value(canonical_number(v.number));
    // Everything beside the way to such a number keeps its storage.
    if (!holds_other_nan(&v)) return v;
    for (uint32_t i = 0; i < count_of(&v); ++i)
        if (holds_other_nan(item_of(&v, i))) v = items_with(v, i, canonical_nan(keep(item_of(&v, i))));
    return v;
}

enum size_refusal value_fits(const struct value *v) {
    if (v->kind < SOME) return FITS;
    if (v->items->depth > MAX_VALUE_DEPTH) return TOO_DEEP;
    if (v->items->nodes > MAX_NODES_IN_VALUE || v->items->bytes > MAX_TEXT) return TOO_LARGE;
    return FITS;
}

struct decoder {
    const uint8_t *at, *end;
};

static bool take_count(struct decoder *d, uint32_t *n) {
    if (d->end - d->at < 4) return false;
    memcpy(n, d->at, 4);
    d->at += 4;
    return true;
}

static bool decode_one(struct decoder *d, uint32_t depth, struct value *out) {
    if (depth > MAX_VALUE_DEPTH || d->at == d->end) return false;
    uint32_t n;
    switch (*d->at++) {
    case 0: {
        double number;
        if (d->end - d->at < 8) return false;
        memcpy(&number, d->at, 8);
        d->at += 8;
        if (!__builtin_isfinite(number)) return false;
        *out = number_value(number);
        return true;
    }
    case 1:
        if (d->at == d->end) return false;
        *out = bool_value(*d->at++);
        return true;
    case 2:
        if (!take_count(d, &n) || n > (size_t)(d->end - d->at)) return false;
        if (!valid_utf8((const char *)d->at, n)) return false;
        *out = text_value((struct slice){(const char *)d->at, n});
        d->at += n;
        return true;
    case 3: *out = unit_value(); return true;
    case 4: *out = absent_value(); return true;
    case 5: {
        struct value inner;
        if (!decode_one(d, depth + 1, &inner)) return false;
        *out = some_value(inner);
        return true;
    }
    case 6:
    case 7: {
        enum kind kind = d->at[-1] == 6 ? LIST : RECORD;
        // Each element takes at least one byte.
        if (!take_count(d, &n) || n > (size_t)(d->end - d->at)) return false;
        struct items *items = items_new(n);
        for (uint32_t i = 0; i < n; ++i)
            if (!decode_one(d, depth + 1, &items->at[i])) {
                items->count = i;
                drop((struct value){.kind = kind, .items = items});
                return false;
            }
        *out = finish_items(kind, items);
        return true;
    }
    default: return false;
    }
}

bool value_decode(const uint8_t *bytes, uint32_t size, struct value *out) {
    struct decoder d = {bytes, bytes + size};
    if (!decode_one(&d, 0, out)) return false;
    if (d.at == d.end) return true;
    drop(*out);
    return false;
}
