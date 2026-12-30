// engine/core-eval/src/lists.rs
#include "core-eval.h"

LIST(lists_f64_pairs, struct f64_size_pair);
LIST(lists_slice_pairs, struct slice_size_pair);

static struct size_option lists_find_eq(bool nan_eq, struct plan_value_list xs, const struct plan_value *x);
static struct plan_value_list_option lists_sort_pairs_f64(
    struct plan_value_list xs, struct plan_value_list keys,
    struct f64_option (*get)(void *context, const struct plan_value *), void *get_context,
    int (*order)(void *context, double, double), void *order_context);
static struct plan_value_list_option lists_sort_pairs_slice(
    struct plan_value_list xs, struct plan_value_list keys,
    struct slice_option (*get)(void *context, const struct plan_value *), void *get_context,
    int (*order)(void *context, struct slice, struct slice), void *order_context);

// lists.rs:23-60
bool lists_join_into(struct plan_value_list items, struct slice separator, size_t limit, struct builder *out,
                     enum join_error *error) {
    for (uint32_t i = 0; i < items.count; i++) {
        const struct plan_value *item = &items.at[i];
        if (i > 0)
            put(out, separator);
        if (item->kind == PLAN_VALUE_STR)
            put(out, plan_value_text(item));
        else if (item->kind == PLAN_VALUE_NUMBER)
            js_push_js(item->number, out);
        else if (item->kind == PLAN_VALUE_BOOL)
            put(out, item->bool_ ? TEXT("true") : TEXT("false"));
        else {
            *error = JOIN_ERROR_TYPE;
            return false;
        }
        if (out->length > limit) {
            *error = JOIN_ERROR_TOO_LONG;
            return false;
        }
    }
    return true;
}

// lists.rs:63-65
struct plan_value_list lists_concat(struct plan_value_list xs, struct plan_value_list ys) {
    struct plan_value_list out = {};
    EACH (x, xs)
        PUSH(&out, plan_value_clone(x));
    EACH (y, ys)
        PUSH(&out, plan_value_clone(y));
    return out;
}

// lists.rs:70-76
struct plan_value_list lists_slice(struct plan_value_list xs, double start, double end) {
    size_t from = strings_clamp(start, xs.count);
    size_t to = strings_clamp(end, xs.count);
    if (to < from)
        to = from;
    return SUBLIST(xs, from, to);
}

// lists.rs:79-98
static struct size_option lists_find_eq(bool nan_eq, struct plan_value_list xs, const struct plan_value *x) {
    switch (x->kind) {
    case PLAN_VALUE_NUMBER:
        if (isnan(x->number) && !nan_eq)
            return (struct size_option){};
        for (uint32_t i = 0; i < xs.count; i++) {
            const struct plan_value *item = &xs.at[i];
            if (item->kind != PLAN_VALUE_NUMBER)
                continue;
            bool same = isnan(x->number) ? isnan(item->number) : item->number == x->number;
            if (same)
                return (struct size_option){true, i};
        }
        return (struct size_option){};
    case PLAN_VALUE_BOOL:
        for (uint32_t i = 0; i < xs.count; i++) {
            const struct plan_value *item = &xs.at[i];
            if (item->kind == PLAN_VALUE_BOOL && item->bool_ == x->bool_)
                return (struct size_option){true, i};
        }
        return (struct size_option){};
    case PLAN_VALUE_STR: {
        size_t len = plan_value_text_len(x);
        for (uint32_t i = 0; i < xs.count; i++) {
            const struct plan_value *item = &xs.at[i];
            if (plan_value_is_str(item) && plan_value_text_len(item) == len
                && slice_equal(plan_value_text(item), plan_value_text(x)))
                return (struct size_option){true, i};
        }
        return (struct size_option){};
    }
    default:
        return (struct size_option){};
    }
}

// lists.rs:104-106
struct size_option lists_position(struct plan_value_list xs, const struct plan_value *x) {
    return lists_find_eq(true, xs, x);
}

// lists.rs:110-112
struct size_option lists_index_of(struct plan_value_list xs, const struct plan_value *x) {
    return lists_find_eq(false, xs, x);
}

// lists.rs:115-120
struct size_option lists_flat_len(struct plan_value_list xs) {
    size_t n = 0;
    for (uint32_t i = 0; i < xs.count; i++) {
        if (xs.at[i].kind != PLAN_VALUE_LIST)
            return (struct size_option){};
        size_t more = xs.at[i].list.count;
        n = n > SIZE_MAX - more ? SIZE_MAX : n + more;
    }
    return (struct size_option){true, n};
}

// lists.rs:128-136
struct plan_value_list lists_flat_with_cap(struct plan_value_list xs, size_t cap) {
    (void)cap;
    struct plan_value_list out = {};
    for (uint32_t i = 0; i < xs.count; i++) {
        if (xs.at[i].kind != PLAN_VALUE_LIST)
            continue;
        EACH (y, xs.at[i].list)
            PUSH(&out, plan_value_clone(y));
    }
    return out;
}

// lists.rs:140-143
struct f64_option lists_sum(struct plan_value_list xs) {
    double total = 0.0;
    for (uint32_t i = 0; i < xs.count; i++) {
        struct f64_option n = plan_value_as_number(&xs.at[i]);
        if (!n.some)
            return (struct f64_option){};
        total = total + n.value;
    }
    return (struct f64_option){true, total};
}

// Keys that `sort_by` has normalized hold neither NaN nor -0, so `<` and `>` order them as
// `f64::total_cmp` does.
static int lists_order_number(void *context, double a, double b) {
    (void)context;
    if (a < b)
        return -1;
    return a > b;
}

static int lists_order_text(void *context, struct slice a, struct slice b) {
    bool descending = *(bool *)context;
    return descending ? strings_order(b, a) : strings_order(a, b);
}

// lists.rs:180-189: NaN and zero keys become 0, and a descending order negates the rest.
static struct f64_option lists_key_number(void *context, const struct plan_value *key) {
    bool descending = *(bool *)context;
    struct f64_option n = plan_value_as_number(key);
    if (!n.some)
        return n;
    if (isnan(n.value) || n.value == 0.0)
        return (struct f64_option){true, 0.0};
    return (struct f64_option){true, descending ? -n.value : n.value};
}

static struct slice_option lists_key_text(void *context, const struct plan_value *key) {
    (void)context;
    return plan_value_as_str(key);
}

struct lists_f64_order {
    int (*order)(void *context, double, double);
    void *context;
};

struct lists_slice_order {
    int (*order)(void *context, struct slice, struct slice);
    void *context;
};

static int lists_sort_f64_pair(void *context, const void *a, const void *b) {
    const struct lists_f64_order *by = context;
    return by->order(by->context, ((const struct f64_size_pair *)a)->first,
                     ((const struct f64_size_pair *)b)->first);
}

static int lists_sort_slice_pair(void *context, const void *a, const void *b) {
    const struct lists_slice_order *by = context;
    return by->order(by->context, ((const struct slice_size_pair *)a)->first,
                     ((const struct slice_size_pair *)b)->first);
}

// lists.rs:145-165
static struct plan_value_list_option lists_sort_pairs_f64(
    struct plan_value_list xs, struct plan_value_list keys,
    struct f64_option (*get)(void *context, const struct plan_value *), void *get_context,
    int (*order)(void *context, double, double), void *order_context) {
    struct f64_option first = get(get_context, &keys.at[0]);
    if (!first.some)
        return (struct plan_value_list_option){};
    double prev = first.value;
    for (uint32_t i = 1; i < keys.count; i++) {
        struct f64_option cur = get(get_context, &keys.at[i]);
        if (!cur.some)
            return (struct plan_value_list_option){};
        if (order(order_context, prev, cur.value) > 0) {
            struct lists_f64_pairs pairs = {};
            for (uint32_t j = 0; j < keys.count; j++) {
                struct f64_option key = get(get_context, &keys.at[j]);
                if (!key.some)
                    return (struct plan_value_list_option){};
                PUSH(&pairs, ((struct f64_size_pair){key.value, j}));
            }
            struct lists_f64_order by = {order, order_context};
            SORT_WITH(&pairs, lists_sort_f64_pair, &by);
            struct plan_value_list out = {};
            EACH (pair, pairs)
                PUSH(&out, plan_value_clone(&xs.at[pair->second]));
            return (struct plan_value_list_option){true, out};
        }
        prev = cur.value;
    }
    return (struct plan_value_list_option){true, plan_value_list_clone(xs)};
}

// lists.rs:145-165
static struct plan_value_list_option lists_sort_pairs_slice(
    struct plan_value_list xs, struct plan_value_list keys,
    struct slice_option (*get)(void *context, const struct plan_value *), void *get_context,
    int (*order)(void *context, struct slice, struct slice), void *order_context) {
    struct slice_option first = get(get_context, &keys.at[0]);
    if (!first.some)
        return (struct plan_value_list_option){};
    struct slice prev = first.value;
    for (uint32_t i = 1; i < keys.count; i++) {
        struct slice_option cur = get(get_context, &keys.at[i]);
        if (!cur.some)
            return (struct plan_value_list_option){};
        if (order(order_context, prev, cur.value) > 0) {
            struct lists_slice_pairs pairs = {};
            for (uint32_t j = 0; j < keys.count; j++) {
                struct slice_option key = get(get_context, &keys.at[j]);
                if (!key.some)
                    return (struct plan_value_list_option){};
                PUSH(&pairs, ((struct slice_size_pair){key.value, j}));
            }
            struct lists_slice_order by = {order, order_context};
            SORT_WITH(&pairs, lists_sort_slice_pair, &by);
            struct plan_value_list out = {};
            EACH (pair, pairs)
                PUSH(&out, plan_value_clone(&xs.at[pair->second]));
            return (struct plan_value_list_option){true, out};
        }
        prev = cur.value;
    }
    return (struct plan_value_list_option){true, plan_value_list_clone(xs)};
}

// lists.rs:172-202
struct plan_value_list_option lists_sort_by(struct plan_value_list xs, struct plan_value_list keys,
                                            bool descending) {
    if (xs.count != keys.count)
        return (struct plan_value_list_option){};
    if (!keys.count)
        return (struct plan_value_list_option){true, {}};
    if (plan_value_as_number(&keys.at[0]).some)
        return lists_sort_pairs_f64(xs, keys, lists_key_number, &descending, lists_order_number, nullptr);
    if (plan_value_is_str(&keys.at[0]))
        return lists_sort_pairs_slice(xs, keys, lists_key_text, nullptr, lists_order_text, &descending);
    return (struct plan_value_list_option){};
}
