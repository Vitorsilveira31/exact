// engine/core-data/src/kept.rs
#include "core-data.h"

enum : uint16_t { VERSION = 1 };
enum : uint16_t { VERSION_SCOPED = 2 };
enum : uint16_t { VERSION_VALIDATORS = 3 };
enum : uint16_t { VERSION_SCOPED_VALIDATORS = 4 };
enum : size_t { KEPT_ENTRY_BYTES = 262144 };
enum : size_t { KEPT_IMAGE_BYTES = 524288 };

// kept.rs:332-337
struct kept_image kept_image_for_account(struct slice account_key) {
    return (struct kept_image){
        .account_key =
            account_key.length ? (struct slice_option){true, account_key} : (struct slice_option){},
        .entries = {},
    };
}

// A length-prefixed text: `u16` length, then its bytes (the `push_u16` of kept.rs).
static void kept_push_u16(struct bytes_writer *w, struct slice s) {
    bytes_writer_u16(w, (uint16_t)s.length);
    bytes_writer_bytes(w, (struct u8_list){(uint8_t *)s.at, s.length, 0});
}

// kept.rs:469-514
struct u8_list kept_image_encode(const struct kept_image *self) {
    struct bytes_writer w = {};
    bytes_writer_bytes(&w, (struct u8_list){(uint8_t *)MAGIC->at, 4, 0});
    if (self->account_key.some && self->account_key.value.length) {
        struct slice account = self->account_key.value;
        if (account.length > UINT16_MAX)
            return (struct u8_list){};
        bytes_writer_u16(&w, VERSION_SCOPED_VALIDATORS);
        kept_push_u16(&w, account);
    } else {
        bytes_writer_u16(&w, VERSION_VALIDATORS);
    }
    size_t count_pos = bytes_writer_len(&w);
    bytes_writer_u16(&w, 0);
    uint16_t written = 0;
    EACH (e, self->entries) {
        struct slice name = e->key;
        const struct kept_entry *entry = &e->value;
        struct slice etag = entry->etag.some ? entry->etag.value : (struct slice){};
        struct slice last_modified =
            entry->last_modified.some ? entry->last_modified.value : (struct slice){};
        size_t val_len = kept_encoded_len(&entry->value);
        if (name.length > UINT16_MAX || etag.length > UINT16_MAX || last_modified.length > UINT16_MAX
            || val_len > KEPT_ENTRY_BYTES)
            continue;
        size_t entry_size = 2 + name.length + 32 + 2 + etag.length + 2 + last_modified.length + 4 + val_len;
        if (bytes_writer_len(&w) + entry_size > KEPT_IMAGE_BYTES)
            continue;
        kept_push_u16(&w, name);
        bytes_writer_bytes(&w, (struct u8_list){(uint8_t *)entry->key.at, 32, 0});
        kept_push_u16(&w, etag);
        kept_push_u16(&w, last_modified);
        bytes_writer_u32(&w, (uint32_t)val_len);
        plan_value_encode(&entry->value, &w);
        if (written < UINT16_MAX)
            written++;
    }
    struct u8_list out = bytes_writer_into_vec(w);
    out.at[count_pos] = (uint8_t)written;
    out.at[count_pos + 1] = (uint8_t)(written >> 8);
    return out;
}

// The `read_str` of kept.rs: a `u16` length, then that many bytes which must be UTF-8.
static struct slice_option kept_read_str(struct bytes_reader *input) {
    struct plan_error error = {};
    uint16_t len;
    if (!bytes_reader_u16(input, &len, &error))
        return (struct slice_option){};
    struct u8_list bytes = {};
    if (!bytes_reader_bytes(input, len, &bytes, &error))
        return (struct slice_option){};
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// The `validator` closure of kept.rs. An absent or empty validator is `Some(None)`; a present one must pass
// `kept_valid_validator`. `None` (a refusal) is an unreadable or invalid one.
static struct slice_option_option kept_read_validator(struct bytes_reader *input, bool has_validators) {
    struct slice raw = {};
    if (has_validators) {
        struct slice_option s = kept_read_str(input);
        if (!s.some)
            return (struct slice_option_option){};
        raw = s.value;
    }
    if (!raw.length)
        return (struct slice_option_option){true, (struct slice_option){}};
    struct slice_option valid = kept_valid_validator(raw);
    if (!valid.some)
        return (struct slice_option_option){};
    return (struct slice_option_option){true, valid};
}

// The first kept-eligible resource called `name`: the index and the scan of kept.rs pick the same one.
static const struct resources_row *kept_resource_named(const struct plan *plan, struct slice name) {
    EACH (row, plan->resources)
        if (kept_eligible(row) && slice_equal(plan_str(plan, row->name), name))
            return row;
    return nullptr;
}

// kept.rs:526-624
struct kept_image_option kept_image_decode_for_account(const struct plan *plan, struct u8_list bytes,
                                                       struct slice_option expected_account) {
    if (bytes.count < 8 || bytes.count > KEPT_IMAGE_BYTES
        || !u8_list_equal(SUBLIST(bytes, 0, 4), (struct u8_list){(uint8_t *)MAGIC->at, 4, 0}))
        return (struct kept_image_option){};
    struct bytes_reader input = bytes_reader_new(SUBLIST(bytes, 4, bytes.count));
    struct plan_error error = {};
    uint16_t version;
    if (!bytes_reader_u16(&input, &version, &error))
        return (struct kept_image_option){};
    struct slice_option account_key = {};
    bool has_validators;
    if (version == VERSION && !expected_account.some) {
        has_validators = false;
    } else if (version == VERSION_VALIDATORS && !expected_account.some) {
        has_validators = true;
    } else if ((version == VERSION_SCOPED || version == VERSION_SCOPED_VALIDATORS) && expected_account.some
               && expected_account.value.length) {
        struct slice expected = expected_account.value;
        struct slice_option read = kept_read_str(&input);
        if (!read.some || !slice_equal(read.value, expected))
            return (struct kept_image_option){};
        account_key = expected_account;
        has_validators = version == VERSION_SCOPED_VALIDATORS;
    } else {
        return (struct kept_image_option){};
    }
    uint16_t count;
    if (!bytes_reader_u16(&input, &count, &error))
        return (struct kept_image_option){};
    struct slice_kept_entry_map entries = {};
    for (uint32_t n = 0; n < count; n++) {
        struct slice_option name_read = kept_read_str(&input);
        if (!name_read.some)
            return (struct kept_image_option){};
        struct slice name = name_read.value;
        struct u8_list key_bytes = {};
        if (!bytes_reader_bytes(&input, 32, &key_bytes, &error))
            return (struct kept_image_option){};
        struct u8_x32 key = {};
        memcpy(key.at, key_bytes.at, 32);
        struct slice_option_option etag_read = kept_read_validator(&input, has_validators);
        if (!etag_read.some)
            return (struct kept_image_option){};
        struct slice_option_option last_read = kept_read_validator(&input, has_validators);
        if (!last_read.some)
            return (struct kept_image_option){};
        uint32_t len;
        if (!bytes_reader_u32(&input, &len, &error))
            return (struct kept_image_option){};
        if (len > KEPT_ENTRY_BYTES)
            return (struct kept_image_option){};
        struct u8_list vbytes = {};
        if (!bytes_reader_bytes(&input, len, &vbytes, &error))
            return (struct kept_image_option){};
        const struct resources_row *row = kept_resource_named(plan, name);
        if (!row)
            return (struct kept_image_option){};
        const struct fetches_row *fetch = plan_fetch_named(plan, plan_str(plan, row->source));
        if (!fetch)
            return (struct kept_image_option){};
        if (!account_key.some && kept_fetch_row_uses_secret(plan, fetch))
            return (struct kept_image_option){};
        struct plan_value value = {};
        if (!plan_value_from_bytes(vbytes, &value, &error) || !plan_value_conforms(&value, plan, row->ty))
            return (struct kept_image_option){};
        bool fresh;
        struct kept_entry *slot = slice_kept_entry_map_entry(&entries, name, &fresh);
        if (!fresh)
            return (struct kept_image_option){};
        *slot = (struct kept_entry){
            .key = key,
            .value = value,
            .etag = etag_read.value,
            .last_modified = last_read.value,
        };
    }
    if (!bytes_reader_is_empty(&input))
        return (struct kept_image_option){};
    return (struct kept_image_option){true, {.account_key = account_key, .entries = entries}};
}
