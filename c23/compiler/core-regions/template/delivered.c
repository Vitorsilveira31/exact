// engine/core-regions/src/template/delivered.rs
#include "../core-regions.h"

static bool delivered_own_with(struct u8_list body, bool allow_index);
static struct occurrences_option forest_at_places(struct forest *self, uint32_t region, const struct plan *p,
                                                  struct core_eval_scope *scope, struct template_kept *kept,
                                                  struct u32_option (*from)(const struct plan *, uint32_t));

// delivered.rs:11-18
struct u32_option delivered_resource(struct u8_list body) {
    if (body.count != 6 || body.at[0] != OPCODE_LOAD_RESOURCE || body.at[5] != OPCODE_RETURN)
        return (struct u32_option){};
    const uint8_t *a = body.at + 1;
    return (struct u32_option){true, (uint32_t)a[0] | (uint32_t)a[1] << 8 | (uint32_t)a[2] << 16
                                         | (uint32_t)a[3] << 24};
}

// delivered.rs:26-28
bool delivered_own(struct u8_list body) {
    return delivered_own_with(body, true);
}

// delivered.rs:33-35
bool delivered_own_item_only(struct u8_list body) {
    return delivered_own_with(body, false);
}

// delivered.rs:38-49
static bool delivered_own_with(struct u8_list body, bool allow_index) {
    struct bytes_reader reader = bytes_reader_new(body);
    while (!bytes_reader_is_empty(&reader)) {
        struct opcode_u64_x3_pair instruction = {};
        struct trap error = {};
        if (!steps_instruction(&reader, &instruction, &error))
            return false;
        enum opcode op = instruction.first;
        uint64_t arg = instruction.second.at[0];
        if (op == OPCODE_LOAD_ITEM && arg == 0)
            continue;
        if (op == OPCODE_LOAD_INDEX && arg == 0 && allow_index)
            continue;
        if (!delivered_pure(op, (uint32_t)arg))
            return false;
    }
    return true;
}

// delivered.rs:51-55
bool delivered_pure(enum opcode op, uint32_t arg) {
    if (op == OPCODE_UNIT || op == OPCODE_RETURN || core_eval_local_expression(op))
        return true;
    if (op != OPCODE_CALL)
        return false;
    struct stdlib_option call = stdlib_from_wire((uint8_t)arg);
    return call.some && calls_pure(call.value);
}

// delivered.rs:61-73
bool forest_delivered(struct forest *self, uint32_t region, const struct plan *p,
                      struct core_eval_scope *scope, struct template_kept *kept,
                      struct u32_option (*from)(const struct plan *, uint32_t), struct occurrences *out,
                      struct trap *error) {
    struct occurrences_option found = forest_at_places(self, region, p, scope, kept, from);
    if (found.some) {
        *out = found.value;
        return true;
    }
    return forest_occurrences(self, region, p, scope, kept, out, error);
}

// The bytes that a key charges for its text: its length and 24.
static size_t delivered_key_bytes(const struct plan_value *raw) {
    size_t text = plan_value_text_len(raw);
    return text > SIZE_MAX - 24 ? SIZE_MAX : text + 24;
}

// `v as usize`: truncated, zero for NaN and below, saturated above.
static size_t delivered_size(double v) {
    if (!(v > 0))
        return 0;
    if (v >= 18446744073709551616.0)
        return SIZE_MAX;
    return (size_t)v;
}

// A number as a count, or false when the value is not a number.
static bool delivered_number(const struct plan_value *v, size_t *out) {
    struct f64_option n = plan_value_as_number(v);
    if (n.some)
        *out = delivered_size(n.value);
    return n.some;
}

// `a + b` unless it overflows.
static bool delivered_add(size_t a, size_t b, size_t *sum) {
    if (b > SIZE_MAX - a)
        return false;
    *sum = a + b;
    return true;
}

// The smallest power of two that is at least `n`.
static size_t delivered_power_of_two(size_t n) {
    size_t p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

// Whether two lists are one allocation (`Items::ptr_eq`).
static bool delivered_items_same(struct plan_value_list a, struct plan_value_list b) {
    return a.at == b.at;
}

// Whether `old` lies in one of the runs. Sorted runs are searched by bisection.
static bool delivered_survives(struct size_size_size_triple_list runs, bool sorted, size_t old) {
    if (sorted && runs.count > 8) {
        uint32_t lo = 0, hi = runs.count;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            if (runs.at[mid].first <= old)
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo > 0 && old < runs.at[lo - 1].first + runs.at[lo - 1].third;
    }
    EACH (run, runs)
        if (old >= run->first && old < run->first + run->third)
            return true;
    return false;
}

// delivered.rs:81-216
// The occurrences of a region whose subject is the resource `from` names, read whole, and whose
// key is its item's own (`own`), in the turn that delivers that resource a list whose decoder
// named the places: at every other place the occurrence kept there stands, and at a named place
// whose key is the kept one that key's identity and bytes do. `None` for any other region and
// turn, none of whose keys has run, and where a key is another than the kept one: the region is
// then matched whole, and runs what ran here again.
static struct occurrences_option forest_at_places(struct forest *self, uint32_t region, const struct plan *p,
                                                  struct core_eval_scope *scope, struct template_kept *kept,
                                                  struct u32_option (*from)(const struct plan *, uint32_t)) {
    // The landing: the source after those of the plan's mutations, which no instruction
    // reads, holds the delivered list, its places, and what it was decoded against, in
    // the turn that delivers it.
    struct plan_value landing_value = {};
    struct trap error = {};
    if (!scope->mutation(scope->self, p->mutations.count, false, 0, &landing_value, &error)
        || landing_value.kind != PLAN_VALUE_RECORD)
        return (struct occurrences_option){};
    struct plan_value_list landing = landing_value.record;
    struct u32_option resource = from(p, region);
    if (!resource.some)
        return (struct occurrences_option){};
    struct plan_value items_value = {};
    if (!scope->resource(scope->self, resource.value, RESOURCE_PART_VALUE, 0, &items_value, &error)
        || items_value.kind != PLAN_VALUE_LIST)
        return (struct occurrences_option){};
    struct plan_value_list items = items_value.list;
    struct core_regions_region reg = {};
    if (!forest_region_exec(self, p, region, &reg, &error) || !reg.key.some)
        return (struct occurrences_option){};
    const struct exec_body *key = &reg.key.value;
    if (landing.count < 2 || landing.at[0].kind != PLAN_VALUE_LIST || landing.at[1].kind != PLAN_VALUE_LIST)
        return (struct occurrences_option){};
    struct plan_value_list reply = landing.at[0].list;
    struct plan_value_list places = landing.at[1].list;
    const struct plan_value *tail = landing.at + 2;
    size_t tail_count = landing.count - 2;
    if (!delivered_items_same(items, reply))
        return (struct occurrences_option){};
    bool sorted = true;
    struct size_size_size_triple_list_option runs = {};
    if (tail_count == 3 && tail[2].kind == PLAN_VALUE_LIST) {
        struct plan_value_list raw = tail[2].list;
        struct size_option old_len = kept->unique_len(kept->self, false);
        if (!old_len.some)
            return (struct occurrences_option){};
        if (raw.count % 3 != 0 || !delivered_own_item_only(plan_code_at(p, p->regions.at[region].key)))
            return (struct occurrences_option){};
        struct size_size_size_triple_list found = {};
        size_t covered = places.count;
        size_t end = 0;
        for (uint32_t i = 0; i < raw.count; i += 3) {
            size_t old = 0, fresh = 0, len = 0;
            if (!delivered_number(&raw.at[i], &old) || !delivered_number(&raw.at[i + 1], &fresh)
                || !delivered_number(&raw.at[i + 2], &len))
                return (struct occurrences_option){};
            size_t old_end = 0, fresh_end = 0;
            if (len == 0 || !delivered_add(old, len, &old_end) || old_end > old_len.value
                || !delivered_add(fresh, len, &fresh_end) || fresh_end > items.count)
                return (struct occurrences_option){};
            if (old < end)
                sorted = false;
            end = old_end;
            if (!delivered_add(covered, len, &covered))
                return (struct occurrences_option){};
            PUSH(&found, ((struct size_size_size_triple){old, fresh, len}));
        }
        if (covered != items.count)
            return (struct occurrences_option){};
        runs = (struct size_size_size_triple_list_option){true, found};
    } else if (places.count == 0) {
        return (struct occurrences_option){};
    }
    struct size_template_keyed_pair_list keyed = {};
    size_t seen_len = 0;
    uint32_t *seen = nullptr;
    if (runs.some && places.count > 16) {
        seen_len = delivered_power_of_two((size_t)places.count * 2);
        seen = allocate(seen_len * sizeof *seen);
    }
    struct core_eval_scratch scratch = {};
    for (uint32_t pos = 0; pos < places.count; pos++) {
        size_t index = 0;
        if (!delivered_number(&places.at[pos], &index) || index >= items.count)
            return (struct occurrences_option){};
        const struct plan_value *item = &items.at[index];
        if (!runs.some && kept->stands(kept->self, index, item).some)
            continue;
        struct own frame = {.frame =
                                core_regions_item_row(scope, (struct u32_option){true, region}, item, index)};
        struct core_eval_scope frame_scope = own_as_core_eval_scope(&frame);
        struct plan_value raw = {};
        if (!exec_body_run_with(key, &scratch, p, &frame_scope, &raw, &error))
            return (struct occurrences_option){};
        struct slice identity = {};
        if (runs.some) {
            if (!core_regions_typed(exec_body_return_pc(key), &raw, &identity, &error))
                return (struct occurrences_option){};
            struct size_option old = kept->identity_index(kept->self, identity);
            if (old.some && delivered_survives(runs.value, sorted, old.value))
                return (struct occurrences_option){};
            if (seen_len == 0) {
                EACH (row, keyed)
                    if (slice_equal(row->second.identity, identity))
                        return (struct occurrences_option){};
            } else {
                // One-based positions leave zero for an empty slot. Compare the full key on collision.
                size_t mask = seen_len - 1;
                uint64_t hash = 0xcbf29ce484222325ull;
                for (size_t i = 0; i < identity.length; i++)
                    hash = (hash ^ (unsigned char)identity.at[i]) * 0x100000001b3ull;
                size_t slot = (size_t)hash & mask;
                while (seen[slot] != 0) {
                    if (slice_equal(keyed.at[seen[slot] - 1].second.identity, identity))
                        return (struct occurrences_option){};
                    slot = (slot + 1) & mask;
                }
                seen[slot] = (uint32_t)(keyed.count + 1);
            }
        } else {
            struct slice_option standing = kept->identity(kept->self, index, &raw);
            if (!standing.some)
                return (struct occurrences_option){};
            identity = standing.value;
        }
        PUSH(&keyed, ((struct size_template_keyed_pair){
                         index, {identity, raw, plan_value_clone(item), delivered_key_bytes(&raw), true}}));
    }
    return (struct occurrences_option){true, {.len = items.count, .keyed = keyed, .runs = runs}};
}
