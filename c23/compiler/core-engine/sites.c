// engine/core-engine/src/sites.rs
#include "development-table.h"

static bool sites_public_path(struct slice path);
static struct u8_u64_pair_slice_u32_x2_pair_pair_option sites_read_entry(struct u8_list *input, struct u32_x4 *position);

// Read `n` bytes of `input` as a little-endian number of at most 8 bytes.
static bool sites_take_number(struct u8_list *input, size_t n, uint64_t *out) {
    struct u8_list_option taken = sites_take(input, n);
    if (!taken.some)
        return false;
    uint64_t value = 0;
    for (size_t i = n; i-- > 0;)
        value = (value << 8) | taken.value.at[i];
    *out = value;
    return true;
}

static bool sites_input(struct u8_list bytes, struct u8_list plan, struct u8_list *body,
                        struct u8_x32 *plan_digest, struct slice *error) {
    struct slice invalid = TEXT("development sites: corrupt table; rebuild the development bundle");
    if (bytes.count < 68 || !slice_equal(text_of_bytes(SUBLIST(bytes, 0, 4)), TEXT("XST\x01"))) {
        *error = invalid;
        return false;
    }
    struct u8_x32 digest = sha256(text_of_bytes(plan));
    if (memcmp(bytes.at + 4, digest.at, 32) != 0) {
        *error = TEXT("development sites: plan digest mismatch; rebuild the development bundle");
        return false;
    }
    struct u8_list input = SUBLIST(bytes, 0, bytes.count - 32);
    struct u8_x32 checksum = sha256(text_of_bytes(input));
    if (memcmp(checksum.at, bytes.at + bytes.count - 32, 32) != 0) {
        *error = invalid;
        return false;
    }
    *body = SUBLIST(input, 36, input.count);
    *plan_digest = digest;
    return true;
}

// sites.rs:13-45
bool development_sites_read(struct u8_list bytes, struct u8_list plan, struct development_sites *out,
                            struct slice *error) {
    struct slice invalid = TEXT("development sites: corrupt table; rebuild the development bundle");
    struct u8_list input;
    struct u8_x32 digest;
    TRY(sites_input(bytes, plan, &input, &digest, error));
    struct u8_u64_pair_slice_u32_x2_pair_map entries = {};
    while (input.count) {
        if (input.at[0] == 9) {
            if (input.count != 33) {
                *error = invalid;
                return false;
            }
            break;
        }
        struct u8_u64_pair_slice_u32_x2_pair_pair_option entry = sites_read_entry(&input, nullptr);
        if (!entry.some) {
            *error = invalid;
            return false;
        }
        bool fresh = false;
        struct slice_u32_x2_pair *slot =
            u8_u64_pair_slice_u32_x2_pair_map_entry(&entries, entry.value.first, &fresh);
        if (!fresh) {
            *error = invalid;
            return false;
        }
        *slot = entry.value.second;
    }
    *out = (struct development_sites){entries, {}};
    return true;
}

// sites.rs:47-49
struct slice_list development_sites_sources(const struct development_sites *self) {
    return slice_list_clone(self->files);
}

// sites.rs:51-77
struct api_site_option development_sites_node_site(struct development_sites *self, uint32_t declaration) {
    struct slice_u32_x2_pair *entry =
        u8_u64_pair_slice_u32_x2_pair_map_get(self->entries, (struct u8_u64_pair){0, declaration});
    if (!entry)
        return (struct api_site_option){};
    struct slice path = entry->first;
    uint32_t index = 0;
    while (index < self->files.count && !slice_equal(self->files.at[index], path))
        index++;
    if (index == self->files.count)
        PUSH(&self->files, path);
    struct api_site site = {
        .declaration = {true, declaration},
        .source = {index, entry->second.at[0], entry->second.at[1]},
#if !EXACT_CORE_PRODUCT
        .header = {},
        .presenter = {},
#endif
    };
    return (struct api_site_option){true, site};
}

// sites.rs:80-84
struct u8_list_option sites_take(struct u8_list *input, size_t n) {
    if (n > input->count)
        return (struct u8_list_option){};
    struct u8_list out = SUBLIST(*input, 0, n);
    *input = SUBLIST(*input, n, input->count);
    return (struct u8_list_option){true, out};
}

// sites.rs:86-91
static bool sites_public_path(struct slice path) {
    if (!path.length || slice_starts(path, TEXT("/")) || slice_contains(path, TEXT("\\")))
        return false;
    EACH (part, slice_split(path, TEXT("/")))
        if (!part->length || slice_is(*part, ".."))
            return false;
    return true;
}

// sites.rs:93-111
static struct u8_u64_pair_slice_u32_x2_pair_pair_option sites_read_entry(struct u8_list *input, struct u32_x4 *position) {
    uint64_t kind = 0, id = 0, len = 0;
    if (!sites_take_number(input, 1, &kind) || !sites_take_number(input, 8, &id)
        || !sites_take_number(input, 4, &len))
        return (struct u8_u64_pair_slice_u32_x2_pair_pair_option){};
    struct u8_list_option bytes = sites_take(input, len);
    if (!bytes.some || !text_is_utf8(text_of_bytes(bytes.value)))
        return (struct u8_u64_pair_slice_u32_x2_pair_pair_option){};
    struct slice path = text_of_bytes(bytes.value);
    uint32_t n[6] = {};
    for (size_t i = 0; i < 6; i++) {
        uint64_t value = 0;
        if (!sites_take_number(input, 4, &value))
            return (struct u8_u64_pair_slice_u32_x2_pair_pair_option){};
        n[i] = (uint32_t)value;
    }
    if (kind > 8 || !sites_public_path(path) || n[0] > n[1] || n[2] == 0 || n[3] == 0 || n[4] == 0
        || n[5] == 0 || n[2] > n[4] || (n[2] == n[4] && n[3] > n[5]))
        return (struct u8_u64_pair_slice_u32_x2_pair_pair_option){};
    if (position)
        *position = (struct u32_x4){{n[2], n[3], n[4], n[5]}};
    struct slice_u32_x2_pair value = {slice_copy(path), {.at = {n[0], n[1]}}};
    struct u8_u64_pair key = {(uint8_t)kind, id};
    return (struct u8_u64_pair_slice_u32_x2_pair_pair_option){true, {key, value}};
}

#if EXACT_ENGINE_DEVELOPMENT
// The development table keeps line and column positions as well as the byte ranges used by sites.
bool dev_read_table(struct u8_list bytes, struct u8_list plan, struct development_table *out,
                    struct slice *error) {
    struct development_table table = {};
    struct u8_list input;
    TRY(sites_input(bytes, plan, &input, &table.plan_digest, error));
    while (input.count) {
        if (input.at[0] == 9) {
            if (input.count != 33)
                goto invalid;
            table.contract_revision = (struct slice_option){true, format("contract:{}", hex_text(input.at + 1, 32))};
            break;
        }
        struct u32_x4 position;
        struct u8_u64_pair_slice_u32_x2_pair_pair_option entry = sites_read_entry(&input, &position);
        if (!entry.some || !map_public_path(entry.value.second.first))
            goto invalid;
        bool fresh;
        struct development_location *location =
            u8_u64_pair_development_location_map_entry(&table.entries, entry.value.first, &fresh);
        if (!fresh)
            goto invalid;
        *location = (struct development_location){entry.value.second.first, entry.value.second.second, position};
    }
    *out = table;
    return true;
invalid:
    *error = TEXT("development sites: corrupt table; rebuild the development bundle");
    return false;
}
#endif
