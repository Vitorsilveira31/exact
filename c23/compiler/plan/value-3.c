// plan/src/value.rs
#include "plan.h"

static bool plan_value_decode_one_plan_error_option(
    struct u8_list bytes, bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error),
    void *context, struct plan_value *out, struct plan_error_option *error);
static bool plan_value_decode_container_plan_error_option(
    uint8_t tag, struct bytes_reader *r, uint32_t depth, struct value_pool *pool,
    bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error), void *context,
    struct plan_value *out, struct plan_error_option *error);
static bool plan_value_decode_depth_plan_error_option(
    struct bytes_reader *r, uint32_t depth, struct value_pool *pool,
    bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error), void *context,
    struct plan_value *out, struct plan_error_option *error);

// The most bytes of text a value holds inline: `InlineStr::CAP`.
enum : size_t { VALUE_INLINE_STR_CAP = 14 };

// The nodes and the text bytes that a bounded decode may still use.
struct value_budget {
    uint64_t nodes;
    size_t text;
};

// Refuses with `reason`, as `Err(reason.into())` does for an error type of `Option<PlanError>`.
static bool plan_value_refuse(struct plan_error reason, struct plan_error_option *error) {
    *error = (struct plan_error_option){true, reason};
    return false;
}

// The list or record value of `items`.
static struct plan_value plan_value_of_items(bool record, struct plan_value_list items) {
    if (record)
        return (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = items};
    return (struct plan_value){.kind = PLAN_VALUE_LIST, .list = items};
}

// value.rs:521-529, the closure `charge` of `from_bytes_bounded`: exhaustion is `Err(None)`.
static bool plan_value_charge_budget(void *context, uint64_t count, size_t len,
                                     struct plan_error_option *error) {
    struct value_budget *budget = context;
    if (count > budget->nodes) {
        *error = (struct plan_error_option){};
        return false;
    }
    budget->nodes -= count;
    if (len > budget->text) {
        *error = (struct plan_error_option){};
        return false;
    }
    budget->text -= len;
    return true;
}

// value.rs:521-534
bool plan_value_from_bytes_bounded(struct u8_list bytes, struct u64_size_pair arg1,
                                   struct plan_value_option *out, struct plan_error *error) {
    struct value_budget budget = {arg1.first, arg1.second};
    struct plan_value value;
    struct plan_error_option reason = {};
    if (plan_value_decode_one_plan_error_option(bytes, plan_value_charge_budget, &budget, &value, &reason)) {
        *out = (struct plan_value_option){true, value};
        return true;
    }
    if (!reason.some) {
        *out = (struct plan_value_option){};
        return true;
    }
    *error = reason.value;
    return false;
}

// value.rs:540-553
static bool plan_value_decode_one_plan_error_option(
    struct u8_list bytes, bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error),
    void *context, struct plan_value *out, struct plan_error_option *error) {
    struct bytes_reader r = bytes_reader_new(bytes);
    if (!charge(context, 1, 0, error))
        return false;
    struct value_pool pool = {};
    struct plan_value value;
    if (!plan_value_decode_depth_plan_error_option(&r, 0, &pool, charge, context, &value, error))
        return false;
    if (!bytes_reader_is_empty(&r))
        return plan_value_refuse((struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES,
                                                     .trailing_bytes = bytes_reader_remaining(&r)},
                                 error);
    *out = value;
    return true;
}

// value.rs:557-592
static bool plan_value_decode_depth_plan_error_option(
    struct bytes_reader *r, uint32_t depth, struct value_pool *pool,
    bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error), void *context,
    struct plan_value *out, struct plan_error_option *error) {
    if (depth > 64)
        return plan_value_refuse((struct plan_error){.kind = PLAN_ERROR_VALUE_TOO_DEEP}, error);
    uint8_t tag;
    struct plan_error reason;
    if (!bytes_reader_u8(r, &tag, &reason))
        return plan_value_refuse(reason, error);
    struct plan_value value;
    switch (tag) {
    case 0: {
        double n;
        if (!bytes_reader_f64(r, &n, &reason))
            return plan_value_refuse(reason, error);
        if (!isfinite(n))
            return plan_value_refuse((struct plan_error){.kind = PLAN_ERROR_NON_FINITE_VALUE}, error);
        value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
        break;
    }
    case 1: {
        uint8_t byte;
        if (!bytes_reader_u8(r, &byte, &reason))
            return plan_value_refuse(reason, error);
        value = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = byte != 0};
        break;
    }
    case 2: {
        struct slice s;
        if (!bytes_reader_str(r, &s, &reason))
            return plan_value_refuse(reason, error);
        if (!charge(context, 0, s.length, error))
            return false;
        if (s.length <= VALUE_INLINE_STR_CAP) {
            pool->unique = false;
            *out = (struct plan_value){.kind = PLAN_VALUE_STR, .str = s};
            return true;
        }
        pool->unique = s.length > VALUE_STRINGS_SHORT;
        *out = (struct plan_value){.kind = PLAN_VALUE_STR,
                                   .str = value_strings_get(&pool->strings, s, bytes_reader_remaining(r))};
        return true;
    }
    case 3:
        value = (struct plan_value){.kind = PLAN_VALUE_UNIT};
        break;
    case 4:
        value = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = nullptr};
        break;
    case 5:
    case 6:
    case 7:
        return plan_value_decode_container_plan_error_option(tag, r, depth, pool, charge, context, out,
                                                             error);
    default:
        return plan_value_refuse(
            (struct plan_error){.kind = PLAN_ERROR_UNKNOWN_VALUE_TAG, .unknown_value_tag = tag}, error);
    }
    pool->unique = false;
    *out = value;
    return true;
}

// value.rs:594-639
static bool plan_value_decode_container_plan_error_option(
    uint8_t tag, struct bytes_reader *r, uint32_t depth, struct value_pool *pool,
    bool (*charge)(void *context, uint64_t, size_t, struct plan_error_option *error), void *context,
    struct plan_value *out, struct plan_error_option *error) {
    if (tag == 5) {
        struct plan_value inner;
        if (!plan_value_decode_depth_plan_error_option(r, depth + 1, pool, charge, context, &inner, error))
            return false;
        struct plan_value *shared =
            options_get(&pool->options, inner, pool->unique, bytes_reader_remaining(r));
        pool->unique = true;
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION, .option = shared};
        return true;
    }
    struct plan_error reason;
    size_t n;
    if (!bytes_reader_count(r, &n, &reason))
        return plan_value_refuse(reason, error);
    if (!charge(context, n, 0, error))
        return false;
    bool record = tag == 7;
    if (n == 0) {
        pool->unique = false;
        *out = plan_value_of_items(record, (struct plan_value_list){});
        return true;
    }
    // Gather children on the pool's stack to avoid a temporary vector per object.
    size_t start = pool->stack.count;
    bool unique = false;
    for (size_t i = 0; i < n; i++) {
        struct plan_value item;
        if (!plan_value_decode_depth_plan_error_option(r, depth + 1, pool, charge, context, &item, error))
            return false;
        unique |= pool->unique;
        PUSH(&pool->stack, item);
    }
    struct plan_value_list items =
        objects_get(&pool->objects, record, &pool->stack, start, unique, bytes_reader_remaining(r));
    pool->unique = unique || items.count > OBJECTS_LONGEST;
    *out = plan_value_of_items(record, items);
    return true;
}
