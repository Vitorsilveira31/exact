// delivery/src/evolution.rs (LLP 1248 D4, LLP 1209.000 D3)
#include "../base/flags.h"
#if EXACT_DELIVERY
#include "evolution.h"

static bool reject(struct slice *error, struct slice message) {
    *error = message;
    return false;
}
static bool integer(struct json value, uint32_t *out) {
    if (value.kind != JSON_UNSIGNED || value.whole > UINT32_MAX)
        return false;
    *out = (uint32_t)value.whole;
    return true;
}
bool delivery_parse_format(const struct json *input, bool host, struct delivery_format *out,
                           struct slice *error) {
    struct slice mask = host ? TEXT("admitted_tables_mask") : TEXT("required_tables_mask");
    struct delivery_format result = {};
    const struct json *tables = json_get(input, TEXT("optional_table_digests"));
    if (input->kind != JSON_OBJECT || input->object.count != 3u + (tables != nullptr)
        || !integer(json_member(input, TEXT("format_version")), &result.format_version)
        || !json_get(input, TEXT("core_digest")) || !json_get(input, mask)
        || !json_is_text(json_get(input, TEXT("core_digest")), &result.core_digest)
        || !json_is_text(json_get(input, mask), &result.mask) || (tables && tables->kind != JSON_OBJECT))
        return reject(error, TEXT("Invalid plan format contract"));
    if (tables) {
        EACH (entry, tables->object) {
            if (entry->value.kind != JSON_STRING)
                return reject(error, TEXT("Invalid optional table digest"));
            slice_slice_map_put(&result.optional_table_digests, entry->key, entry->value.string);
        }
    }
    *out = result;
    return true;
}

// Two words also cover hosts without a native 128-bit integer.
static bool parse_mask(struct slice text, uint64_t words[2]) {
    if (slice_starts(text, TEXT("+")))
        text = slice_from(text, 1);
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        int digit = hex_digit((uint8_t)text.at[i]);
        if (digit < 0 || (words[1] >> 60))
            return false;
        words[1] = (words[1] << 4) | (words[0] >> 60);
        words[0] = (words[0] << 4) | (uint64_t)digit;
    }
    return true;
}
bool delivery_check_plan_format(const struct delivery_format *host, const struct delivery_format *bundle,
                                struct slice *error) {
    if (bundle->format_version != host->format_version)
        return reject(
            error, format("plan format version {} != host {}", bundle->format_version, host->format_version));
    if (!slice_equal(bundle->core_digest, host->core_digest))
        return reject(error,
                      format("plan core digest {} != host {}", bundle->core_digest, host->core_digest));
    uint64_t admitted[2] = {}, required[2] = {};
    if (!parse_mask(host->mask, admitted))
        return reject(error,
                      format("invalid host admitted_tables_mask {}", json_print(json_text(host->mask))));
    if (!parse_mask(bundle->mask, required))
        return reject(error,
                      format("invalid bundle required_tables_mask {}", json_print(json_text(bundle->mask))));
    for (uint32_t i = 0; i < 2; i++) {
        uint64_t missing = required[i] & ~admitted[i];
        if (missing)
            return reject(error, format("unadmitted Format-7 table id {}",
                                        64u * i + (uint32_t)__builtin_ctzll(missing)));
    }
    EACH (entry, bundle->optional_table_digests) {
        const struct slice *expected = slice_slice_map_get(host->optional_table_digests, entry->key);
        if (!expected || !slice_equal(*expected, entry->value))
            return reject(error, format("optional table {} digest mismatch ({})", entry->key, entry->value));
    }
    return true;
}

static bool parse_range(const struct json *input, struct delivery_range *out) {
    return input && input->kind == JSON_OBJECT && input->object.count == 2
           && integer(json_member(input, TEXT("min_reader_version")), &out->min_reader_version)
           && integer(json_member(input, TEXT("written_version")), &out->written_version);
}
static bool parse_optional(const struct json *value, struct delivery_range **out) {
    if (!value || value->kind == JSON_NULL)
        return true;
    *out = NEW(struct delivery_range);
    return parse_range(value, *out);
}
bool delivery_parse_evolution(const struct json *input, struct delivery_evolution *out, struct slice *error) {
    struct delivery_evolution result = {};
    const struct json *collections = json_get(input, TEXT("collections")),
                      *save = json_get(input, TEXT("game_save"));
    if (input->kind != JSON_OBJECT || input->object.count != 2u + (save != nullptr) || !collections
        || collections->kind != JSON_OBJECT
        || !parse_range(json_get(input, TEXT("byte_store")), &result.byte_store)
        || !parse_optional(save, &result.game_save))
        return reject(error, TEXT("Invalid persisted-state evolution manifest"));
    EACH (entry, collections->object) {
        const struct json *value = &entry->value, *ops = json_get(value, TEXT("outbox_ops"));
        struct delivery_collection col = {};
        if (value->kind != JSON_OBJECT || value->object.count != 3u + (ops != nullptr)
            || !json_get(value, TEXT("sourced")) || !json_get(value, TEXT("shape_digest"))
            || !json_is_bool(json_get(value, TEXT("sourced")), &col.sourced)
            || !json_is_u64(json_get(value, TEXT("shape_digest")), &col.shape_digest)
            || !parse_range(json_get(value, TEXT("shape")), &col.shape)
            || !parse_optional(ops, &col.outbox_ops))
            return reject(error, format("Invalid evolution entry for {}", entry->key));
        delivery_collections_put(&result.collections, entry->key, col);
    }
    *out = result;
    return true;
}
static bool valid(struct delivery_range r) {
    return r.min_reader_version >= 1 && r.min_reader_version <= r.written_version;
}
bool delivery_range_reads(struct delivery_range r, uint32_t version) {
    return valid(r) && version >= r.min_reader_version && version <= r.written_version;
}
static bool validate(const struct delivery_evolution *m, struct slice *error) {
    if (!valid(m->byte_store))
        return reject(error, TEXT("Invalid range for byte_store"));
    if (m->game_save && !valid(*m->game_save))
        return reject(error, TEXT("Invalid range for game_save"));
    EACH (entry, m->collections) {
        if (!valid(entry->value.shape))
            return reject(error, format("Invalid range for collection.{}.shape", entry->key));
        if (entry->value.outbox_ops && !valid(*entry->value.outbox_ops))
            return reject(error, format("Invalid range for collection.{}.outbox_ops", entry->key));
    }
    return true;
}
static bool same_range(const struct delivery_range *a, const struct delivery_range *b) {
    return (!a || !b)
               ? a == b
               : a->min_reader_version == b->min_reader_version && a->written_version == b->written_version;
}
static bool readable(struct slice name, const struct delivery_range *reader,
                     const struct delivery_range *writer, struct slice *error) {
    if (!writer)
        return !reader || reject(error, format("Removed persisted surface {}", name));
    if (reader && delivery_range_reads(*reader, writer->written_version))
        return true;
    return reject(error, format("{} needs staged recovery for version {} (recovery writes {})", name,
                                writer->written_version, reader ? reader->written_version : 0));
}
static bool pair(const struct delivery_evolution *r, const struct delivery_evolution *w, bool beta,
                 struct slice *error) {
    TRY(readable(TEXT("byte_store"), &r->byte_store, &w->byte_store, error));
    TRY(readable(TEXT("game_save"), r->game_save, w->game_save, error));
    EACH (entry, r->collections) {
        const struct delivery_collection *a = &entry->value,
                                         *b = delivery_collections_get(w->collections, entry->key);
        if (!b)
            return reject(error, format("Removed persisted surface collection.{}", entry->key));
        if (beta && (a->sourced || b->sourced)) {
            if (a->shape_digest != b->shape_digest || !same_range(&a->shape, &b->shape)
                || !same_range(a->outbox_ops, b->outbox_ops))
                return reject(error, format("Beta refuses a change to sourced collection {}", entry->key));
        } else {
            TRY(readable(format("collection.{}.shape", entry->key), &a->shape, &b->shape, error));
            TRY(readable(format("collection.{}.outbox_ops", entry->key), a->outbox_ops, b->outbox_ops,
                         error));
        }
    }
    return true;
}
bool delivery_check_beta_ota_evolution(const struct delivery_evolution *recovery,
                                       const struct delivery_evolution *candidate, struct slice *error) {
    return validate(recovery, error) && validate(candidate, error) && pair(recovery, candidate, true, error);
}
bool delivery_check_ga_ota_evolution(const struct delivery_evolution *staged,
                                     const struct delivery_evolution *active,
                                     const struct delivery_evolution *candidate, bool *used_staged,
                                     struct slice *error) {
    TRY(validate(active, error));
    TRY(validate(candidate, error));
    if (staged)
        TRY(validate(staged, error));
    struct slice direct = {};
    *used_staged = false;
    if (pair(active, candidate, false, &direct))
        return true;
    if (!staged)
        return reject(error, direct);
    TRY(pair(staged, active, false, error));
    TRY(pair(staged, candidate, false, error));
    *used_staged = true;
    return true;
}
#endif
