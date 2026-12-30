// engine/core-data/src/kept.rs
#include "core-data.h"

const struct u8_x4 *const MAGIC = &(const struct u8_x4){{'E', 'X', 'K', 'P'}};

enum : size_t { KEPT_ENTRY_BYTES = 262144 };
enum : size_t { KEPT_VALIDATOR_BYTES = 512 };

bool kept_fetch_row_uses_secret(const struct plan *plan, const struct fetches_row *fetch);
static void kept_write_num(struct bytes_writer *w, double n);
static bool kept_type_print(const struct plan *plan, uint32_t ty, struct u32_list *places,
                            struct bytes_writer *w, uint32_t *count);
size_t kept_encoded_len(const struct plan_value *value);
static struct slice_option kept_valid_validator_str(struct slice raw);
static struct slice_option_slice_option_pair kept_extract_validators_str(
    struct slice_slice_pair_list headers);
static bool kept_says_no_store(struct slice_slice_pair_list headers);
static bool kept_says_vary_star(struct slice_slice_pair_list headers);

// kept.rs:27-29
bool kept_eligible(const struct resources_row *row) {
    return row->keep && !row->transient && row->each.len == 0;
}

// kept.rs:33-37
bool kept_declared(const struct plan *plan, size_t i) {
    if (i >= plan->resources.count)
        return false;
    const struct resources_row *row = &plan->resources.at[i];
    return kept_eligible(row) && plan_fetch_named(plan, plan_str(plan, row->source)) != nullptr;
}

// kept.rs:41-43
bool kept_has_kept_declared(const struct plan *plan) {
    for (size_t i = 0; i < plan->resources.count; i++)
        if (kept_declared(plan, i))
            return true;
    return false;
}

// kept.rs:46-49
// Whether `fetch` interpolates a `{secret:...}` token in any header.
bool kept_fetch_row_uses_secret(const struct plan *plan, const struct fetches_row *fetch) {
    struct slice_slice_pair_list parts = plan_fetch_parts(plan, fetch->headers);
    EACH (part, parts)
        if (slice_contains(part->second, TEXT("{secret:")))
            return true;
    return false;
}

// kept.rs:66-69
void kept_write_str(struct bytes_writer *w, struct slice s) {
    bytes_writer_u8(w, 2);
    bytes_writer_string(w, s);
}

// kept.rs:71-74
static void kept_write_num(struct bytes_writer *w, double n) {
    bytes_writer_u8(w, 0);
    bytes_writer_f64(w, n);
}

// kept.rs:79-136
struct u8_x32_option kept_request_key_scoped(const struct plan *plan, size_t i, struct plan_value_list args,
                                             struct slice_option account_key) {
    if (i >= plan->resources.count)
        return (struct u8_x32_option){};
    const struct resources_row *row = &plan->resources.at[i];
    const struct fetches_row *fetch = plan_fetch_named(plan, plan_str(plan, row->source));
    if (!fetch)
        return (struct u8_x32_option){};
    // An empty account key is no account.
    bool has_account = account_key.some && account_key.value.length > 0;
    if (kept_fetch_row_uses_secret(plan, fetch) && !has_account)
        return (struct u8_x32_option){};

    struct bytes_writer w = {};
    bytes_writer_u8(&w, 6);
    bytes_writer_u32(&w, has_account ? 12 : 11);
    kept_write_str(&w, plan_str(plan, row->source));
    kept_write_str(&w, plan_str(plan, fetch->method));
    kept_write_str(&w, plan_str(plan, fetch->url));
    kept_write_str(&w, plan_str(plan, fetch->origin));
    for (size_t k = 0; k < 2; k++) {
        struct fetch_parts_range range = k ? fetch->headers : fetch->params;
        bytes_writer_u8(&w, 6);
        bytes_writer_u32(&w, range.len * 2);
        struct slice_slice_pair_list parts = plan_fetch_parts(plan, range);
        EACH (pair, parts) {
            kept_write_str(&w, pair->first);
            kept_write_str(&w, pair->second);
        }
    }
    kept_write_str(&w, plan_str(plan, fetch->body));
    kept_write_str(&w, plan_str(plan, fetch->document));
    kept_write_str(&w, plan_str(plan, fetch->pointer));

    bytes_writer_u8(&w, 6);
    size_t type_count_pos = bytes_writer_len(&w);
    bytes_writer_u32(&w, 0);
    struct u32_list places = {};
    for (uint32_t k = 0; k < plan->types.count; k++)
        PUSH(&places, 0);
    uint32_t type_count = 0;
    struct source_params_range params = plan->sources.at[fetch->source].params;
    for (uint32_t k = 0; k < params.len; k++) {
        uint32_t ty = plan->source_params.at[params.start + k].ty;
        if (!kept_type_print(plan, ty, &places, &w, &type_count))
            return (struct u8_x32_option){};
    }
    if (!kept_type_print(plan, row->ty, &places, &w, &type_count))
        return (struct u8_x32_option){};

    bytes_writer_u8(&w, 6);
    bytes_writer_u32(&w, args.count);
    EACH (arg, args)
        plan_value_encode(arg, &w);
    if (has_account)
        kept_write_str(&w, account_key.value);
    for (int k = 0; k < 4; k++)
        w.buf.at[type_count_pos + k] = (uint8_t)(type_count >> (8 * k));
    return (struct u8_x32_option){true, core_sha256_sha256(w.buf)};
}

// kept.rs:138-171
static bool kept_type_print(const struct plan *plan, uint32_t ty, struct u32_list *places,
                            struct bytes_writer *w, uint32_t *count) {
    if (ty >= places->count)
        return false;
    uint32_t *place = &places->at[ty];
    if (*place != 0) {
        kept_write_num(w, -(double)*place);
        *count += 1;
        return true;
    }
    *place = *count + 1;
    const struct types_row *row = plan_type(plan, ty);
    kept_write_num(w, (double)(uint8_t)row->kind);
    kept_write_str(w, plan_str(plan, row->name));
    struct u32_option maximum = plan_list_maximum(plan, ty);
    kept_write_num(w, maximum.some ? (double)maximum.value : 0);
    bytes_writer_u8(w, 1);
    bytes_writer_u8(w, (uint8_t)row->elem.some);
    *count += 4;
    if (row->elem.some && !kept_type_print(plan, row->elem.value, places, w, count))
        return false;
    kept_write_num(w, (double)row->fields.len);
    *count += 1;
    for (uint32_t k = 0; k < row->fields.len; k++) {
        const struct fields_row *f = plan_field(plan, row->fields.start + k);
        kept_write_str(w, plan_str(plan, f->name));
        *count += 1;
        if (!kept_type_print(plan, f->ty, places, w, count))
            return false;
    }
    return true;
}

// kept.rs:174-185
// The bytes `Value::encode` writes.
size_t kept_encoded_len(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return 9;
    case PLAN_VALUE_BOOL:
        return 2;
    case PLAN_VALUE_STR:
        return 5 + plan_value_text_len(value);
    case PLAN_VALUE_UNIT:
        return 1;
    case PLAN_VALUE_OPTION:
        return value->option ? 1 + kept_encoded_len(value->option) : 1;
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        const struct plan_value_list *items = value->kind == PLAN_VALUE_LIST ? &value->list : &value->record;
        size_t total = 5;
        for (uint32_t k = 0; k < items->count; k++)
            total += kept_encoded_len(&items->at[k]);
        return total;
    }
    }
    UNREACHABLE("plan value kind");
}

// `Items::ptr_eq`: whether two lists are one allocation. A list that grew into the spare room of
// another shares its address, so the count tells them apart.
static bool kept_items_same(struct plan_value_list a, struct plan_value_list b) {
    return a.at == b.at && a.count == b.count;
}

// `list[at]`: Rust panics when the index is out of range.
static const struct plan_value *kept_item(struct plan_value_list list, size_t at) {
    if (at >= list.count)
        UNREACHABLE("list index");
    return &list.at[at];
}

// kept.rs:189-207
bool kept_unchanged(const struct plan_value *a, const struct plan_value *b,
                    const struct plan_value *landing) {
    if (a->kind == b->kind && (a->kind == PLAN_VALUE_LIST || a->kind == PLAN_VALUE_RECORD)) {
        struct plan_value_list old_items = a->kind == PLAN_VALUE_LIST ? a->list : a->record;
        struct plan_value_list new_items = b->kind == PLAN_VALUE_LIST ? b->list : b->record;
        if (kept_items_same(old_items, new_items))
            return true;
        struct size_list_option changed = kept_places(landing, old_items, new_items);
        if (changed.some) {
            for (uint32_t k = 0; k < changed.value.count; k++) {
                size_t at = changed.value.at[k];
                if (!kept_unchanged(kept_item(old_items, at), kept_item(new_items, at), nullptr))
                    return false;
            }
            return true;
        }
        if (old_items.count != new_items.count)
            return false;
        for (uint32_t k = 0; k < old_items.count; k++)
            if (!kept_unchanged(&old_items.at[k], &new_items.at[k], nullptr))
                return false;
        return true;
    }
    if (a->kind == PLAN_VALUE_OPTION && b->kind == PLAN_VALUE_OPTION && a->option && b->option)
        return kept_unchanged(a->option, b->option, nullptr);
    return plan_value_equal(a, b);
}

// The encoded bytes of the entries `from` up to `to` of `rows`.
static size_t kept_sum_encoded(const struct plan_value_list *rows, uint32_t from, uint32_t to) {
    size_t total = 0;
    for (uint32_t k = from; k < to; k++)
        total += kept_encoded_len(&rows->at[k]);
    return total;
}

// kept.rs:217-254
size_t kept_measure(struct size_kept_measured_map *sizes, size_t resource, const struct plan_value *value,
                    const struct plan_value *landing) {
    struct kept_measured *last = size_kept_measured_map_get(*sizes, resource);
    if (!last) {
        size_t bytes = kept_encoded_len(value);
        size_kept_measured_map_put(sizes, resource, (struct kept_measured){plan_value_clone(value), bytes});
        return bytes;
    }
    if (core_eval_same(&last->value, value))
        return last->bytes;
    size_t bytes = last->bytes;
    if (last->value.kind == PLAN_VALUE_LIST && value->kind == PLAN_VALUE_LIST) {
        const struct plan_value_list *old_items = &last->value.list;
        const struct plan_value_list *new_items = &value->list;
        struct size_list_option positions = kept_places(landing, *old_items, *new_items);
        if (positions.some) {
            for (uint32_t k = 0; k < positions.value.count; k++) {
                size_t at = positions.value.at[k];
                bytes = bytes - kept_encoded_len(kept_item(*old_items, at))
                        + kept_encoded_len(kept_item(*new_items, at));
            }
        } else {
            uint32_t shortest = old_items->count < new_items->count ? old_items->count : new_items->count;
            uint32_t head = 0;
            while (head < shortest && core_eval_same(&old_items->at[head], &new_items->at[head]))
                head++;
            uint32_t most = shortest - head;
            uint32_t tail = 0;
            while (tail < most
                   && core_eval_same(&old_items->at[old_items->count - 1 - tail],
                                     &new_items->at[new_items->count - 1 - tail]))
                tail++;
            bytes = bytes - kept_sum_encoded(old_items, head, old_items->count - tail)
                    + kept_sum_encoded(new_items, head, new_items->count - tail);
        }
    } else {
        bytes = kept_encoded_len(value);
    }
    last->bytes = bytes;
    last->value = plan_value_clone(value);
    return bytes;
}

// A position of the decoder as Rust's `as usize` gives it: truncated, saturated at both ends.
static size_t kept_position(double n) {
    if (!(n > 0))
        return 0;
    if (n >= 18446744073709551616.0)
        return SIZE_MAX;
    return (size_t)n;
}

// kept.rs:258-277
// A four-field landing names exactly the positions that changed. A fifth field
// describes moved rows, whose positions cannot be compared pairwise.
struct size_list_option kept_places(const struct plan_value *landing, struct plan_value_list old,
                                    struct plan_value_list new) {
    if (!landing || landing->kind != PLAN_VALUE_RECORD || landing->record.count != 4)
        return (struct size_list_option){};
    const struct plan_value *reply = &landing->record.at[0];
    const struct plan_value *places = &landing->record.at[1];
    const struct plan_value *held = &landing->record.at[2];
    if (reply->kind != PLAN_VALUE_LIST || places->kind != PLAN_VALUE_LIST || held->kind != PLAN_VALUE_LIST)
        return (struct size_list_option){};
    if (!kept_items_same(reply->list, new) || !kept_items_same(held->list, old))
        return (struct size_list_option){};
    struct size_list out = {};
    EACH (p, places->list) {
        if (p->kind != PLAN_VALUE_NUMBER)
            UNREACHABLE("decoder position");
        PUSH(&out, kept_position(p->number));
    }
    return (struct size_list_option){true, out};
}

// kept.rs:299-303
static struct slice_option kept_valid_validator_str(struct slice raw) {
    struct slice s = slice_trim(raw);
    bool valid = s.length > 0 && s.length <= KEPT_VALIDATOR_BYTES;
    for (uint32_t i = 0; valid && i < s.length; i++) {
        uint8_t b = (uint8_t)s.at[i];
        valid = b >= 0x20 && b != 0x7f;
    }
    return valid ? (struct slice_option){true, s} : (struct slice_option){};
}

// kept.rs:307-309
struct slice_option kept_valid_validator(struct slice raw) {
    return kept_valid_validator_str(raw);
}

// kept.rs:311-322
static struct slice_option_slice_option_pair kept_extract_validators_str(
    struct slice_slice_pair_list headers) {
    struct slice_option_slice_option_pair out = {};
    EACH (header, headers) {
        if (!out.first.some && slice_equal_ignore_case(header->first, TEXT("etag")))
            out.first = kept_valid_validator_str(header->second);
        else if (!out.second.some && slice_equal_ignore_case(header->first, TEXT("last-modified")))
            out.second = kept_valid_validator_str(header->second);
    }
    return out;
}

// kept.rs:325-328
struct slice_option_slice_option_pair kept_extract_validators(struct slice_slice_pair_list headers) {
    return kept_extract_validators_str(headers);
}

// kept.rs:341-343
struct plan_value_option kept_image_match_resource(const struct kept_image *self, const struct plan *plan,
                                                   size_t i, struct plan_value_list args) {
    const struct kept_entry *entry = kept_image_match_entry(self, plan, i, args);
    if (!entry)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_clone(&entry->value)};
}

// kept.rs:346-351
const struct kept_entry *kept_image_match_entry(const struct kept_image *self, const struct plan *plan,
                                                size_t i, struct plan_value_list args) {
    if (i >= plan->resources.count)
        return nullptr;
    const struct resources_row *row = &plan->resources.at[i];
    if (!kept_eligible(row))
        return nullptr;
    struct kept_entry *entry = slice_kept_entry_map_get(self->entries, plan_str(plan, row->name));
    if (!entry)
        return nullptr;
    struct u8_x32_option expected = kept_request_key_scoped(plan, i, args, self->account_key);
    if (!expected.some)
        return nullptr;
    bool matches =
        u8_x32_equal(&entry->key, &expected.value) && plan_value_conforms(&entry->value, plan, row->ty);
    return matches ? entry : nullptr;
}

// kept.rs:367-371
bool kept_image_remove_resource(struct kept_image *self, const struct plan *plan, size_t i) {
    if (i >= plan->resources.count)
        return false;
    return slice_kept_entry_map_remove(&self->entries, plan_str(plan, plan->resources.at[i].name), nullptr);
}

// kept.rs:375-402
bool kept_image_update_validators(struct kept_image *self, const struct plan *plan, size_t i,
                                  struct u8_x32 expected_key, struct slice_slice_pair_list headers) {
    if (i >= plan->resources.count)
        return false;
    struct kept_entry *entry =
        slice_kept_entry_map_get(self->entries, plan_str(plan, plan->resources.at[i].name));
    if (!entry || !u8_x32_equal(&entry->key, &expected_key))
        return false;
    struct slice_option_slice_option_pair next = kept_extract_validators_str(headers);
    struct slice_option *slots[] = {&entry->etag, &entry->last_modified};
    const struct slice_option nexts[] = {next.first, next.second};
    bool changed = false;
    for (size_t k = 0; k < 2; k++) {
        if (nexts[k].some && !(slots[k]->some && slice_equal(slots[k]->value, nexts[k].value))) {
            *slots[k] = (struct slice_option){true, nexts[k].value};
            changed = true;
        }
    }
    return changed;
}

// kept.rs:431-464
bool kept_image_record_entry(struct kept_image *self, const struct plan *plan, size_t i,
                             struct kept_entry next, struct size_kept_measured_map *sizes,
                             const struct plan_value *landing) {
    if (i >= plan->resources.count || !kept_eligible(&plan->resources.at[i]))
        return false;
    const struct resources_row *row = &plan->resources.at[i];
    const struct fetches_row *fetch = plan_fetch_named(plan, plan_str(plan, row->source));
    if (!fetch)
        return false;
    bool account_missing = !self->account_key.some || self->account_key.value.length == 0;
    if ((kept_fetch_row_uses_secret(plan, fetch) && account_missing)
        || kept_measure(sizes, i, &next.value, landing) > KEPT_ENTRY_BYTES)
        return false;
    next.etag = next.etag.some ? kept_valid_validator(next.etag.value) : (struct slice_option){};
    next.last_modified =
        next.last_modified.some ? kept_valid_validator(next.last_modified.value) : (struct slice_option){};
    struct slice name = plan_str(plan, row->name);
    const struct kept_entry *kept = slice_kept_entry_map_get(self->entries, name);
    if (kept && u8_x32_equal(&kept->key, &next.key) && slice_option_equal(kept->etag, next.etag)
        && slice_option_equal(kept->last_modified, next.last_modified)
        && kept_unchanged(&kept->value, &next.value, landing))
        return false;
    slice_kept_entry_map_put(&self->entries, name, next);
    return true;
}

// kept.rs:629-637
// Returns `true` if any `Cache-Control` response header contains the `no-store` directive (RFC
// 9111 §5.2.2.5, case-insensitive).
static bool kept_says_no_store(struct slice_slice_pair_list headers) {
    EACH (header, headers) {
        if (!slice_equal_ignore_case(header->first, TEXT("cache-control")))
            continue;
        struct slice_list parts = slice_split(header->second, TEXT(","));
        EACH (part, parts) {
            struct slice trimmed = slice_trim(*part);
            struct slice before;
            struct slice directive =
                slice_split_once(trimmed, TEXT("="), &before, nullptr) ? before : trimmed;
            if (slice_equal_ignore_case(slice_trim(directive), TEXT("no-store")))
                return true;
        }
    }
    return false;
}

// kept.rs:640-644
// Returns `true` if any `Vary` response header contains `*` (RFC 9111 §4.1).
static bool kept_says_vary_star(struct slice_slice_pair_list headers) {
    EACH (header, headers) {
        if (!slice_equal_ignore_case(header->first, TEXT("vary")))
            continue;
        struct slice_list parts = slice_split(header->second, TEXT(","));
        EACH (part, parts)
            if (slice_equal(slice_trim(*part), TEXT("*")))
                return true;
    }
    return false;
}

// kept.rs:647-649
bool kept_forbids_keep(struct slice_slice_pair_list headers) {
    return kept_says_no_store(headers) || kept_says_vary_star(headers);
}
