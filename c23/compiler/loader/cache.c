// loader/src/cache.rs
#include "loader.h"

static bool stored_has_validator(const struct stored *self);
static void cache_cache_invalidate_where(struct cache_cache *self,
                                         bool (*matches)(void *context, struct slice), void *context);
static bool cache_cacheable_status(uint16_t status);

// Saturating arithmetic, as Rust's `saturating_*` methods give.
static uint64_t sat_add_u64(uint64_t a, uint64_t b) {
    return a > UINT64_MAX - b ? UINT64_MAX : a + b;
}

static uint64_t sat_sub_u64(uint64_t a, uint64_t b) {
    return a > b ? a - b : 0;
}

static size_t sat_add_size(size_t a, size_t b) {
    return a > SIZE_MAX - b ? SIZE_MAX : a + b;
}

static size_t sat_sub_size(size_t a, size_t b) {
    return a > b ? a - b : 0;
}

static int by_name(const void *a, const void *b) {
    return slice_compare(((const struct slice_slice_pair *)a)->first,
                         ((const struct slice_slice_pair *)b)->first);
}

// The URL that `invalidate_related` removes: the request's own URL, and every URL under its base.
struct related_request {
    struct slice request_url;
    struct parsed_url_option base;
};

static bool related_request_matches(void *context, struct slice url) {
    const struct related_request *r = context;
    return slice_equal(url, r->request_url) || (r->base.some && parsed_url_matches(&r->base.value, url));
}

static bool resolved_url_matches(void *context, struct slice url) {
    return parsed_url_matches(context, url);
}

// cache.rs:26-61
struct canonical_key canonical_key_new(struct slice method, struct slice url,
                                       struct slice_slice_pair_list headers, struct u8_list body,
                                       bool hash_body) {
    struct slice_slice_pair_list merged = {};
    EACH (header, headers) {
        struct slice trimmed = slice_trim(header->first);
        // Conditional validators belong to wire revalidation, never to cache/coalescing identity.
        if (slice_is_ignore_case(trimmed, "if-none-match")
            || slice_is_ignore_case(trimmed, "if-modified-since"))
            continue;
        struct slice value = slice_trim_of(header->second, TEXT(" \t"));
        PUSH(&merged, {slice_ascii_lower(trimmed), value});
    }
    // A stable sort keeps duplicate field values in request order (RFC 9110 §5.3).
    SORT(&merged, by_name);
    struct slice_slice_pair_list joined = {};
    EACH (pair, merged) {
        struct slice_slice_pair *last = LAST(joined);
        if (last && slice_equal(last->first, pair->first))
            last->second = format("{}, {}", last->second, pair->second);
        else
            PUSH(&joined, *pair);
    }
    struct u8_x32_option digest = {};
    if (hash_body && body.count)
        digest = (struct u8_x32_option){true, exls_sha256_bytes(body)};
    return (struct canonical_key){method, url, joined, digest};
}

// cache.rs:79-81
static bool stored_has_validator(const struct stored *self) {
    return self->etag.some || self->last_modified.some;
}

// cache.rs:121-132
struct cache_cache cache_cache_new(size_t cap_bytes) {
    return (struct cache_cache){.cap_bytes = cap_bytes};
}

// cache.rs:134-139
void cache_cache_clear(struct cache_cache *self) {
    self->entries = (struct canonical_key_stored_map){};
    self->recency = (struct u64_canonical_key_map){};
    self->published_gen = (struct canonical_key_u64_map){};
    self->used_bytes = 0;
}

// cache.rs:180-193
static void cache_cache_invalidate_where(struct cache_cache *self,
                                         bool (*matches)(void *context, struct slice), void *context) {
    size_t removed_bytes = 0;
    struct canonical_key_stored_map kept = {};
    EACH (e, self->entries) {
        if (matches(context, e->key.url)) {
            removed_bytes = sat_add_size(removed_bytes, e->value.bytes);
            u64_canonical_key_map_remove(&self->recency, e->value.touched, nullptr);
        } else {
            PUSH(&kept, *e);
        }
    }
    self->entries = kept;
    self->used_bytes = sat_sub_size(self->used_bytes, removed_bytes);
}

// cache.rs:195-219
void cache_cache_invalidate_related(struct cache_cache *self, struct slice request_url,
                                    struct slice_slice_pair_list response_headers) {
    struct related_request related = {request_url, parsed_url_parse(request_url)};
    cache_cache_invalidate_where(self, related_request_matches, &related);
    if (!related.base.some)
        return;
    const struct parsed_url *base = &related.base.value;
    EACH (header, response_headers) {
        if (slice_is_ignore_case(header->first, "location")
            || slice_is_ignore_case(header->first, "content-location")) {
            struct slice trimmed = slice_trim(header->second);
            struct parsed_url_option resolved = cache_resolve_uri_reference(base, trimmed);
            if (resolved.some && parsed_url_same_origin(base, &resolved.value))
                cache_cache_invalidate_where(self, resolved_url_matches, &resolved.value);
        }
    }
}

// cache.rs:221-226
void cache_cache_remove(struct cache_cache *self, const struct canonical_key *key) {
    struct stored old = {};
    if (canonical_key_stored_map_remove(&self->entries, *key, &old)) {
        u64_canonical_key_map_remove(&self->recency, old.touched, nullptr);
        self->used_bytes = sat_sub_size(self->used_bytes, old.bytes);
    }
}

// cache.rs:228-269
struct lookup cache_cache_lookup(struct cache_cache *self, const struct canonical_key *key, uint64_t now,
                                 bool serve_stale_seed, bool ignore_must_revalidate_seed) {
    struct stored *entry = canonical_key_stored_map_get(self->entries, *key);
    if (!entry)
        return (struct lookup){.kind = LOOKUP_MISS};
    bool aged = now >= entry->at;
    bool fresh = (!entry->no_cache && aged && now - entry->at < entry->fresh_ms) || serve_stale_seed;
    bool mr = entry->must_revalidate && !ignore_must_revalidate_seed;
    bool in_swr = !fresh && !entry->no_cache && !mr && entry->stale_until_ms > entry->at && now >= entry->at
                  && now < entry->stale_until_ms;
    if (fresh || in_swr) {
        uint64_t old_touched = entry->touched;
        self->clock_seq = sat_add_u64(self->clock_seq, 1);
        entry->touched = self->clock_seq;
        struct api_reply reply = api_reply_clone(&entry->reply);
        uint64_t at = entry->at;
        struct stored copy = {};
        if (!fresh)
            copy = stored_clone(entry);
        struct canonical_key owned = {};
        if (!u64_canonical_key_map_remove(&self->recency, old_touched, &owned))
            owned = canonical_key_clone(key);
        u64_canonical_key_map_put(&self->recency, self->clock_seq, owned);
        if (fresh)
            return (struct lookup){.kind = LOOKUP_FRESH, .fresh = {reply, at}};
        return (struct lookup){.kind = LOOKUP_STALE_WHILE_REVALIDATE,
                               .stale_while_revalidate = {.reply = reply, .at = at, .stored = copy}};
    }
    if (stored_has_validator(entry))
        return (struct lookup){.kind = LOOKUP_REVALIDATE, .revalidate = stored_clone(entry)};
    return (struct lookup){.kind = LOOKUP_MISS};
}

// cache.rs:272-390
void cache_cache_store(struct cache_cache *self, struct canonical_key key, const struct api_reply *reply,
                       uint64_t at, uint64_t generation, bool allow_non_cacheable_status_seed,
                       bool ignore_age_seed, bool allow_vary_star_seed, bool unbounded_store_seed) {
    // Ignore stale completions from flights started earlier than an already-published entry.
    const uint64_t *published = canonical_key_u64_map_get(self->published_gen, key);
    if (published && generation < *published)
        return;
    canonical_key_u64_map_put(&self->published_gen, key, generation);
    cache_cache_remove(self, &key);
    if (reply->kind != API_REPLY_RESPONSE)
        return;
    uint16_t status = reply->response.status;
    struct slice_slice_pair_list headers = reply->response.headers;
    bool is_post = slice_is(key.method, "POST");
    bool status_ok = is_post ? (status == 200 || status == 203) : cache_cacheable_status(status);
    if (!allow_non_cacheable_status_seed && !status_ok)
        return;
    struct directives d = cache_parse_directives(headers);
    if (d.no_store || (d.vary_star && !allow_vary_star_seed))
        return;
    struct slice_option etag = cache_first_header(headers, TEXT("etag"));
    struct slice_option last_modified = cache_first_header(headers, TEXT("last-modified"));
    bool has_validator = etag.some || last_modified.some;

    uint64_t age_ms = ignore_age_seed ? 0 : cache_parse_age_ms(headers);
    uint64_t fresh_ms = 0, stale_remaining_ms = 0;
    if (d.no_cache) {
        if (!has_validator)
            return;
    } else if (d.max_age_ms.some) {
        uint64_t max_age_ms = d.max_age_ms.value;
        if (max_age_ms == 0 && !has_validator)
            return;
        fresh_ms = sat_sub_u64(max_age_ms, age_ms);
        if (d.swr_ms != 0)
            stale_remaining_ms = sat_sub_u64(sat_add_u64(max_age_ms, d.swr_ms), age_ms);
    } else {
        if (!has_validator)
            return;
    }
    uint64_t stale_until_ms = stale_remaining_ms > 0 ? sat_add_u64(at, stale_remaining_ms) : at;
    if (fresh_ms == 0 && (d.must_revalidate || stale_remaining_ms == 0) && !has_validator)
        return;

    size_t bytes = cache_entry_bytes(reply->response.body, headers);
    if (!unbounded_store_seed) {
        if (self->cap_bytes == 0 || bytes > self->cap_bytes)
            return;
        while (sat_add_size(self->used_bytes, bytes) > self->cap_bytes) {
            if (!self->recency.count)
                break;
            struct u64_canonical_key_map_entry oldest = self->recency.at[0];
            REMOVE(&self->recency, 0, 1);
            struct stored old = {};
            if (canonical_key_stored_map_remove(&self->entries, oldest.value, &old))
                self->used_bytes = sat_sub_size(self->used_bytes, old.bytes);
        }
    }
    self->clock_seq = sat_add_u64(self->clock_seq, 1);
    self->used_bytes = sat_add_size(self->used_bytes, bytes);
    u64_canonical_key_map_put(&self->recency, self->clock_seq, key);
    canonical_key_stored_map_put(&self->entries, key,
                                 (struct stored){
                                     .reply = api_reply_clone(reply),
                                     .at = at,
                                     .fresh_ms = fresh_ms,
                                     .stale_until_ms = stale_until_ms,
                                     .must_revalidate = d.must_revalidate,
                                     .no_cache = d.no_cache,
                                     .etag = etag,
                                     .last_modified = last_modified,
                                     .bytes = bytes,
                                     .touched = self->clock_seq,
                                 });
}

// RFC 9111 §3 heuristically cacheable complete statuses (explicitly excludes `206 Partial
// Content`).
static bool cache_cacheable_status(uint16_t status) {
    return status == 200 || status == 203 || status == 204 || status == 300 || status == 301 || status == 404
           || status == 405 || status == 410 || status == 414 || status == 501;
}
