// contract/cli/src/cache.rs
#include "driver.h"

enum : size_t { MAX_CACHE_ENTRIES = 1024 };

static uint64_t session_cache_next_tick(struct session_cache *self);
static void session_cache_remember_file(struct session_cache *self, struct file_load *load,
                                        struct slice_u8_x32_pair key, struct cached_file_unit value);
static struct u8_x32 cache_sha256_bytes(struct u8_list bytes);
static struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option cache_evict_lru_slice_u8_x32_pair_slice(
    struct slice_u8_x32_pair_driver_cache_entry_slice_map *map);
static struct slice cache_utf8_error(struct slice text);

// cache.rs:120-132
const struct cache_lowered *session_cache_reuse_lowered(struct session_cache *self,
                                                        const struct ast_file *file,
                                                        const struct lowered_key *key) {
    const struct cache_lowered *last = self->lowered;
    if (!last || !lowered_key_equal(&last->key, key) || !ast_file_equal(&last->file, file)
        || !lower_reads_reusable(&last->reads, key->asset_root,
                                 key->manifest.some ? &key->manifest.value : nullptr))
        return nullptr;
    self->stats.plan_hits++;
    return last;
}

// cache.rs:134-137
static uint64_t session_cache_next_tick(struct session_cache *self) {
    self->tick++;
    return self->tick;
}

// cache.rs:139-144
struct file_load session_cache_file_load(const struct session_cache *self) {
    return (struct file_load){.before = self->tick};
}

// cache.rs:149-205
bool session_cache_parse_unit(struct session_cache *self, struct file_load *load, struct slice path,
                              struct slice src, uint32_t source_id,
                              struct ast_file_file_ref_summary_shared_pair *out, struct partial *error) {
    struct slice_u8_x32_pair key = {path, cache_sha256_bytes(bytes_of_text(src))};
    struct cached_file_unit cached = {};
    bool found = false;
    struct driver_cache_entry_cached_file_unit *entry =
        slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_get(self->files, key);
    if (entry) {
        entry->last_used = session_cache_next_tick(self);
        cached = entry->value;
        found = true;
    } else if (slice_u8_x32_pair_cached_file_unit_map_remove(&load->evicted, key, &cached)) {
        session_cache_remember_file(self, load, key, cached);
        found = true;
    }
    if (found) {
        self->stats.file_hits++;
        struct ast_file file = ast_file_clone(cached.file);
        if (source_id != 0)
            ast_file_remap_source_id(&file, source_id);
        *out = (struct ast_file_file_ref_summary_shared_pair){file, cached.summary};
        return true;
    }
    self->stats.file_misses++;
    // Parse normalized at source_id = 0 for clean hits, or parse directly at `source_id`
    // if partial errors occur so diagnostic source_ids stay exact.
    struct ast_file parsed = {};
    if (!parser_parse_source_partial_raw(src, 0, &parsed, error)) {
        if (source_id != 0) {
            EACH (refusal, error->errors)
                refusal->span.source_id = source_id;
            if (error->file)
                ast_file_remap_source_id(error->file, source_id);
        }
        return false;
    }
    struct file_ref_summary *shared = BOX(summary(&parsed));
    struct cached_file_unit unit = {BOX(ast_file_clone(&parsed)), shared};
    session_cache_remember_file(self, load, key, unit);
    if (source_id != 0)
        ast_file_remap_source_id(&parsed, source_id);
    *out = (struct ast_file_file_ref_summary_shared_pair){parsed, shared};
    return true;
}

// cache.rs:207-217
static void session_cache_remember_file(struct session_cache *self, struct file_load *load,
                                        struct slice_u8_x32_pair key, struct cached_file_unit value) {
    if (self->files.count == MAX_CACHE_ENTRIES) {
        struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option old =
            cache_evict_lru_slice_u8_x32_pair_cached_file_unit(&self->files);
        if (old.some && old.value.second.last_used <= load->before)
            slice_u8_x32_pair_cached_file_unit_map_put(&load->evicted, old.value.first,
                                                       old.value.second.value);
    }
    uint64_t last_used = session_cache_next_tick(self);
    slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_put(
        &self->files, key, (struct driver_cache_entry_cached_file_unit){value, last_used});
}

// cache.rs:249-277
bool session_cache_intern_data_bytes(struct session_cache *self, struct slice canonical_path,
                                     struct u8_list bytes, struct slice *out, struct slice *error) {
    struct slice_u8_x32_pair key = {canonical_path, cache_sha256_bytes(bytes)};
    struct driver_cache_entry_slice *entry =
        slice_u8_x32_pair_driver_cache_entry_slice_map_get(self->data, key);
    if (entry) {
        entry->last_used = session_cache_next_tick(self);
        self->stats.data_hits++;
        *out = entry->value;
        return true;
    }
    self->stats.data_misses++;
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text)) {
        *error = cache_utf8_error(text);
        return false;
    }
    if (self->data.count >= MAX_CACHE_ENTRIES)
        cache_evict_lru_slice_u8_x32_pair_slice(&self->data);
    uint64_t tick = session_cache_next_tick(self);
    slice_u8_x32_pair_driver_cache_entry_slice_map_put(&self->data, key,
                                                       (struct driver_cache_entry_slice){text, tick});
    *out = text;
    return true;
}

// cache.rs:280-282
static struct u8_x32 cache_sha256_bytes(struct u8_list bytes) {
    return sha256(text_of_bytes(bytes));
}

// cache.rs:284-292
struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option
cache_evict_lru_slice_u8_x32_pair_cached_file_unit(
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map *map) {
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_pair_option out = {};
    if (!map->count)
        return out;
    struct slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_entry *oldest = map->at;
    EACH (e, *map)
        if (e->value.last_used < oldest->value.last_used)
            oldest = e;
    out.some = true;
    out.value.first = oldest->key;
    slice_u8_x32_pair_driver_cache_entry_cached_file_unit_map_remove(map, oldest->key, &out.value.second);
    return out;
}

// cache.rs:284-292
static struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option cache_evict_lru_slice_u8_x32_pair_slice(
    struct slice_u8_x32_pair_driver_cache_entry_slice_map *map) {
    struct slice_u8_x32_pair_driver_cache_entry_slice_pair_option out = {};
    if (!map->count)
        return out;
    struct slice_u8_x32_pair_driver_cache_entry_slice_map_entry *oldest = map->at;
    EACH (e, *map)
        if (e->value.last_used < oldest->value.last_used)
            oldest = e;
    out.some = true;
    out.value.first = oldest->key;
    slice_u8_x32_pair_driver_cache_entry_slice_map_remove(map, oldest->key, &out.value.second);
    return out;
}

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice cache_utf8_error(struct slice text) {
    uint32_t at = 0;
    while (at < text.length) {
        uint8_t first = text.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        uint32_t width = first >= 0xC2 && first <= 0xDF   ? 2
                         : first >= 0xE0 && first <= 0xEF ? 3
                         : first >= 0xF0 && first <= 0xF4 ? 4
                                                          : 0;
        if (!width)
            return format("invalid utf-8 sequence of {} bytes from index {}", 1, at);
        for (uint32_t k = 1; k < width; k++) {
            if (at + k >= text.length)
                return format("incomplete utf-8 byte sequence from index {}", at);
            uint8_t next = text.at[at + k];
            uint8_t low = 0x80, high = 0xBF;
            if (k == 1) {
                if (first == 0xE0)
                    low = 0xA0;
                else if (first == 0xED)
                    high = 0x9F;
                else if (first == 0xF0)
                    low = 0x90;
                else if (first == 0xF4)
                    high = 0x8F;
            }
            if (next < low || next > high)
                return format("invalid utf-8 sequence of {} bytes from index {}", k, at);
        }
        at += width;
    }
    return TEXT("");
}
