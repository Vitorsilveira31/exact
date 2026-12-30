// The list functions of the library, and the text functions that share their names: `length`,
// `isEmpty`, `includes`, `indexOf` and `slice` take either a list or a text.
#include "../compiler/stdlib/stdlib.h"
#include "calls.h"

// ECMA-262 ToIntegerOrInfinity, clamped to 0..len as `slice` clamps its indices.
static uint32_t clamp_index(double index, uint32_t len) {
    double n = (double)len;
    double i = index != index ? 0.0 : trunc(index);
    if (i < 0.0) return i + n > 0.0 ? (uint32_t)(i + n) : 0;
    return i < n ? (uint32_t)i : len;
}

// The first item that `x` finds, or NONE. Only numbers, bools and texts are found, and a NaN is
// found only when `same_value_zero`: `includes` finds it, `indexOf` never does.
static uint32_t find_item(const struct value *list, const struct value *x, bool same_value_zero) {
    if (x->kind != NUMBER && x->kind != BOOL && x->kind != STRING) return NONE;
    for (uint32_t i = 0; i < count_of(list); ++i) {
        const struct value *item = item_of(list, i);
        if (item->kind != x->kind) continue;
        switch (x->kind) {
        case NUMBER:
            if (item->number == x->number) return i;
            if (same_value_zero && item->number != item->number && x->number != x->number) return i;
            break;
        case BOOL:
            if (item->truth == x->truth) return i;
            break;
        case STRING:
            if (slice_equal(text_of(item), text_of(x))) return i;
            break;
        default: break;
        }
    }
    return NONE;
}

// The units from `from` up to `to` of a text with non-ASCII in it, where from < to. A surrogate
// pair that the cut takes half of becomes U+FFFD.
static struct value cut_units(struct slice text, uint32_t from, uint32_t to) {
    struct builder b = {};
    uint32_t at = 0, unit = 0;
    while (at < text.length && unit < to) {
        uint32_t start = at;
        uint32_t width = next_code_point(text, &at) > 0xffff ? 2 : 1;
        uint32_t kept = unit >= from && unit < to;
        if (width == 2) kept += unit + 1 >= from && unit + 1 < to;
        if (kept == width)
            put(&b, (struct slice){text.at + start, at - start});
        else if (kept)
            put_code_point(&b, 0xfffd);
        unit += width;
    }
    return built_value(&b);
}

// The number of items in the lists of `xs`, or false when an item is not a list.
static bool flat_count(const struct value *xs, uint64_t *count) {
    *count = 0;
    for (uint32_t i = 0; i < count_of(xs); ++i) {
        const struct value *item = item_of(xs, i);
        if (item->kind != LIST) return false;
        *count += count_of(item);
    }
    return true;
}

bool call_length(struct call *c, struct value *out) {
    const struct value *v = &c->arguments[0];
    if (v->kind == LIST) return give_number((double)count_of(v), out);
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_number(text_units(v), out);
}

bool call_is_empty(struct call *c, struct value *out) {
    const struct value *v = &c->arguments[0];
    if (v->kind == LIST) return give_bool(count_of(v) == 0, out);
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    return give_bool(text.length == 0, out);
}

bool call_includes(struct call *c, struct value *out) {
    const struct value *xs = &c->arguments[0];
    if (xs->kind == LIST) {
        uint32_t at = find_item(xs, &c->arguments[1], true);
        if (!spend(c, at == NONE ? count_of(xs) : (uint64_t)at + 1)) return false;
        return give_bool(at != NONE, out);
    }
    struct slice text, needle;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &needle)) return false;
    return give_bool(slice_find(text, needle, 0) != NONE, out);
}

bool call_index_of(struct call *c, struct value *out) {
    const struct value *xs = &c->arguments[0];
    if (xs->kind == LIST) {
        uint32_t at = find_item(xs, &c->arguments[1], false);
        if (!spend(c, at == NONE ? count_of(xs) : (uint64_t)at + 1)) return false;
        return give_number(at == NONE ? -1.0 : (double)at, out);
    }
    struct slice text, needle;
    if (!text_argument(c, 0, &text) || !text_argument(c, 1, &needle)) return false;
    uint32_t at = slice_find(text, needle, 0);
    if (at == NONE) return give_number(-1.0, out);
    return give_number(utf16_length((struct slice){text.at, at}), out);
}

bool call_slice(struct call *c, struct value *out) {
    double start, end;
    if (!number_argument(c, 1, &start) || !number_argument(c, 2, &end)) return false;
    const struct value *v = &c->arguments[0];
    if (v->kind == LIST) {
        uint32_t count = count_of(v);
        uint32_t from = clamp_index(start, count), to = max_u32(clamp_index(end, count), from);
        if (!spend(c, to - from)) return false;
        struct items *made = items_new(to - from);
        for (uint32_t i = from; i < to; ++i)
            made->at[i - from] = keep(item_of(v, i));
        return give_collection(c, finish_items(LIST, made), out);
    }
    struct slice text;
    if (!text_argument(c, 0, &text)) return false;
    uint32_t units = text_units(v);
    uint32_t from = clamp_index(start, units), to = max_u32(clamp_index(end, units), from);
    if (from == to) return give_text(c, TEXT(""), out);
    if (from == 0 && to == units) return give_first(c, out);
    if (units == text.length) return give_text(c, (struct slice){text.at + from, to - from}, out);
    *out = cut_units(text, from, to);
    return true;
}

bool call_first(struct call *c, struct value *out) {
    const struct value *xs;
    if (!list_argument(c, 0, &xs)) return false;
    if (!count_of(xs)) {
        *out = absent_value();
        return true;
    }
    *out = some_value(keep(item_of(xs, 0)));
    return true;
}

bool call_at(struct call *c, struct value *out) {
    const struct value *xs;
    double index;
    if (!list_argument(c, 0, &xs) || !number_argument(c, 1, &index)) return false;
    struct size_option at = number_at_index(count_of(xs), index);
    *out = at.some ? some_value(keep(item_of(xs, at.value))) : absent_value();
    return true;
}

bool call_concat(struct call *c, struct value *out) {
    const struct value *xs, *ys;
    if (!list_argument(c, 0, &xs) || !list_argument(c, 1, &ys)) return false;
    uint32_t left = count_of(xs), total = left + count_of(ys);
    if (!spend(c, (uint64_t)count_of(xs) + count_of(ys))) return false;
    struct items *made = items_new(total);
    for (uint32_t i = 0; i < left; ++i)
        made->at[i] = keep(item_of(xs, i));
    for (uint32_t i = left; i < total; ++i)
        made->at[i] = keep(item_of(ys, i - left));
    return give_collection(c, finish_items(LIST, made), out);
}

bool call_join(struct call *c, struct value *out) {
    const struct value *items;
    if (!list_argument(c, 0, &items)) return false;
    if (!spend(c, count_of(items))) return false;
    struct slice separator;
    if (!text_argument(c, 1, &separator)) return false;
    uint32_t count = count_of(items);
    if (count == 1 && item_of(items, 0)->kind == STRING) {
        const struct value *only = item_of(items, 0);
        if (text_of(only).length > MAX_TEXT) return refuse_call(c, TRAP_STRING_TOO_LONG);
        *out = keep(only);
        return true;
    }
    struct builder b = {};
    for (uint32_t i = 0; i < count; ++i) {
        if (i) put(&b, separator);
        const struct value *item = item_of(items, i);
        switch (item->kind) {
        case STRING: put(&b, text_of(item)); break;
        case NUMBER: put_number(&b, item->number); break;
        case BOOL: put_text(&b, item->truth ? "true" : "false"); break;
        default: return refuse_call(c, TRAP_TYPE_MISMATCH);
        }
        if (b.length > MAX_TEXT) return refuse_call(c, TRAP_STRING_TOO_LONG);
    }
    *out = built_value(&b);
    return true;
}

bool call_flat(struct call *c, struct value *out) {
    const struct value *xs;
    if (!list_argument(c, 0, &xs)) return false;
    uint64_t inner;
    if (!flat_count(xs, &inner)) return refuse_call(c, TRAP_TYPE_MISMATCH);
    if (!spend(c, (uint64_t)count_of(xs) + inner)) return false;
    struct items *made = items_new((uint32_t)inner);
    uint32_t next = 0;
    for (uint32_t i = 0; i < count_of(xs); ++i) {
        const struct value *list = item_of(xs, i);
        for (uint32_t j = 0; j < count_of(list); ++j)
            made->at[next++] = keep(item_of(list, j));
    }
    return give_collection(c, finish_items(LIST, made), out);
}

bool call_sum(struct call *c, struct value *out) {
    const struct value *xs;
    if (!list_argument(c, 0, &xs)) return false;
    if (!spend(c, count_of(xs))) return false;
    double total = 0.0;
    for (uint32_t i = 0; i < count_of(xs); ++i) {
        const struct value *item = item_of(xs, i);
        if (item->kind != NUMBER) return refuse_call(c, TRAP_TYPE_MISMATCH);
        total += item->number;
    }
    return give_number(total, out);
}

bool call_range(struct call *c, struct value *out) {
    double n;
    if (!number_argument(c, 0, &n)) return false;
    size_t count = 0;
    bool error = false;
    if (!number_range_count(n, &count, &error)) return refuse_call(c, TRAP_RANGE_COUNT);
    if (!spend(c, count)) return false;
    struct items *made = items_new((uint32_t)count);
    for (uint32_t i = 0; i < count; ++i)
        made->at[i] = number_value((double)i);
    return give_collection(c, finish_items(LIST, made), out);
}

// The key of an item as the sort compares it: a NaN and both zeros are 0, and a descending sort
// negates the rest.
static double sort_number(double n, bool descending) {
    if (n != n || n == 0.0) return 0.0;
    return descending ? -n : n;
}

struct sort_key {
    double number;
    struct slice text;
};
struct sorter {
    const struct sort_key *keys;
    bool texts, descending;
};

// Negative when item `a` comes before item `b`.
static int sort_order(const struct sorter *s, uint32_t a, uint32_t b) {
    const struct sort_key *x = &s->keys[a], *y = &s->keys[b];
    if (s->texts) {
        int order = utf16_compare(x->text, y->text);
        return s->descending ? -order : order;
    }
    return (x->number > y->number) - (x->number < y->number);
}

// A bottom-up merge sort of the item indices. Taking from the left run on a tie keeps it stable.
// Returns whichever of the two arrays holds the result.
static uint32_t *sort_indices(const struct sorter *s, uint32_t count, uint32_t *order, uint32_t *scratch) {
    uint32_t *from = order, *to = scratch;
    for (uint32_t width = 1; width < count; width *= 2) {
        for (uint32_t lo = 0; lo < count; lo += 2 * width) {
            uint32_t mid = min_u32(lo + width, count), hi = min_u32(lo + 2 * width, count);
            uint32_t i = lo, j = mid, k = lo;
            while (i < mid && j < hi)
                to[k++] = sort_order(s, from[j], from[i]) < 0 ? from[j++] : from[i++];
            while (i < mid)
                to[k++] = from[i++];
            while (j < hi)
                to[k++] = from[j++];
        }
        uint32_t *swap = from;
        from = to;
        to = swap;
    }
    return from;
}

// `sortBy(xs, keys, descending)`: the items of `xs` ordered by their keys. The keys are all numbers
// or all texts; an empty list has no keys to check.
bool call_sort_by(struct call *c, struct value *out) {
    if (c->arguments[2].kind != BOOL) return refuse_call(c, TRAP_TYPE_MISMATCH);
    bool descending = c->arguments[2].truth;
    const struct value *xs, *keys;
    if (!list_argument(c, 0, &xs) || !list_argument(c, 1, &keys)) return false;
    uint32_t count = count_of(keys);
    if (count_of(xs) != count) return refuse_call(c, TRAP_TYPE_MISMATCH);
    if (!count) {
        *out = finish_items(LIST, items_new(0));
        return true;
    }
    enum kind kind = item_of(keys, 0)->kind;
    if (kind != NUMBER && kind != STRING) return refuse_call(c, TRAP_TYPE_MISMATCH);
    bool texts = kind == STRING;
    struct sort_key *sort_keys = allocate(count * sizeof *sort_keys);
    for (uint32_t i = 0; i < count; ++i) {
        const struct value *key = item_of(keys, i);
        if (key->kind != kind) return refuse_call(c, TRAP_TYPE_MISMATCH);
        if (texts)
            sort_keys[i].text = text_of(key);
        else
            sort_keys[i].number = sort_number(key->number, descending);
    }
    uint32_t *order = allocate(count * sizeof *order), *scratch = allocate(count * sizeof *scratch);
    for (uint32_t i = 0; i < count; ++i)
        order[i] = i;
    struct sorter sorter = {sort_keys, texts, descending};
    uint32_t *sorted = sort_indices(&sorter, count, order, scratch);
    struct items *made = items_new(count);
    for (uint32_t i = 0; i < count; ++i)
        made->at[i] = keep(item_of(xs, sorted[i]));
    return give_collection(c, finish_items(LIST, made), out);
}
