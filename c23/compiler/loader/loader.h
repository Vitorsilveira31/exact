// Hostless request coordination (LLP 1172.000 E3, E7, E12, E15, E16).
#ifndef COMPILER_LOADER_H
#define COMPILER_LOADER_H
#include "../num/num.h"
#include "../location/location.h"
#include "../route/route.h"
#include "../plan/plan.h"
#include "../model/model.h"
#include "../api/api.h"

// A transport token, tied to one loader. It contains no engine authority.
struct exchange {
    uint64_t id;
    struct capability_info info;
    void *origin;
    struct core_life *life;
};

struct api_work_exchange {
    struct exchange capability;
    struct slice target;
    struct slice method;
    struct slice url;
    struct slice_slice_pair_list headers;
    struct u8_list body;
    bool forced;
    // Explicitly true when the engine proved this request is safe to coalesce and cache
    // (e.g., `GET` with empty body or a verified query-only GraphQL `POST`, `LLP 1240.004`
    // D1). Always `false` for mutations and arbitrary `POST`/`PUT`/`PATCH`/`DELETE`.
    bool cacheable;
};

// Canonical private key over method, URL, ASCII-lowercased/OWS-trimmed/merged/sorted
// non-conditional request headers, and optional SHA-256 body digest for read-only `POST` (`LLP
// 1240.001` D2, `LLP 1240.004` D1).
struct canonical_key {
    struct slice method;
    struct slice url;
    struct slice_slice_pair_list headers;
    struct u8_x32_option body_sha256;
};

struct stored {
    struct api_reply reply;
    uint64_t at;
    uint64_t fresh_ms;
    uint64_t stale_until_ms;
    bool must_revalidate;
    bool no_cache;
    struct slice_option etag;
    struct slice_option last_modified;
    size_t bytes;
    uint64_t touched;
};

enum lookup_kind : uint8_t {
    LOOKUP_FRESH,
    LOOKUP_STALE_WHILE_REVALIDATE,
    LOOKUP_REVALIDATE,
    LOOKUP_MISS,
};
struct lookup {
    enum lookup_kind kind;
    union {
        struct {
            struct api_reply first;
            uint64_t second;
        } fresh;
        struct {
            struct api_reply reply;
            uint64_t at;
            struct stored stored;
        } stale_while_revalidate;
        struct stored revalidate;
    };
};

struct directives {
    bool no_store;
    bool no_cache;
    bool must_revalidate;
    struct u64_option max_age_ms;
    uint64_t swr_ms;
    bool vary_star;
};

struct canonical_key_stored_map {
    struct canonical_key_stored_map_entry *at;
    uint32_t count, room;
};

struct u64_canonical_key_map {
    struct u64_canonical_key_map_entry *at;
    uint32_t count, room;
};

struct canonical_key_u64_map {
    struct canonical_key_u64_map_entry *at;
    uint32_t count, room;
};

struct cache_cache {
    size_t cap_bytes;
    size_t used_bytes;
    uint64_t clock_seq;
    struct canonical_key_stored_map entries;
    // Recency index (`touched` monotonic stamp -> `CanonicalKey`) so LRU victim selection is
    // `O(log N)` per evicted entry instead of scanning all remaining entries (`O(N^2)`).
    struct u64_canonical_key_map recency;
    // Highest `generation` (`wire_id`) published for each key so an older out-of-order flight
    // cannot overwrite or evict a newer flight's cache publication.
    struct canonical_key_u64_map published_gen;
};

struct parsed_url {
    bool is_https;
    struct slice host;
    struct u16_option port;
    struct slice path;
    struct slice_option query;
};

struct core_life {
    enum verdict verdict;
    struct api_reply_option failure;
};

enum group_phase_kind : uint8_t {
    GROUP_PHASE_IN_FLIGHT,
    GROUP_PHASE_READY,
};
struct group_phase {
    enum group_phase_kind kind;
    union {
        struct {
            struct api_reply reply;
            uint64_t at;
            bool remembered;
        } ready;
    };
};

enum faults_action_kind : uint8_t {
    FAULTS_ACTION_ANSWER,
    FAULTS_ACTION_UNREACHABLE,
    FAULTS_ACTION_DROPPED,
    FAULTS_ACTION_PASS,
};
struct faults_action {
    enum faults_action_kind kind;
    union {
        struct api_reply answer;
        struct {
            uint16_t status;
            struct slice_slice_pair_list headers;
        } dropped;
    };
};

struct faults_row {
    struct slice prefix;
    struct slice_option method;
    struct faults_action action;
    uint64_t after;
    bool park;
    struct u32_option times;
};

struct faults_entry {
    struct faults_row row;
    struct u32_option left;
    uint32_t hits;
    bool armed;
};

struct faults_pending {
    struct exchange exchange;
    size_t row;
    uint64_t due;
    struct api_reply reply;
};

struct faults_entry_list {
    struct faults_entry *at;
    uint32_t count, room;
};

struct faults_pending_list {
    struct faults_pending *at;
    uint32_t count, room;
};

struct api_work_exchange_list {
    struct api_work_exchange *at;
    uint32_t count, room;
};

struct exchange_list {
    struct exchange *at;
    uint32_t count, room;
};

struct faults {
    struct faults_entry_list rows;
    struct faults_pending_list pending;
    struct api_work_exchange_list started;
    struct exchange_list aborted;
    uint64_t now;
};

struct exchange_api_reply_pair_list {
    struct exchange_api_reply_pair *at;
    uint32_t count, room;
};

struct size_exchange_pair_list {
    struct size_exchange_pair *at;
    uint32_t count, room;
};

struct faults_settled {
    struct exchange_api_reply_pair_list completed;
    // Row index and token for each answer that remains parked.
    struct size_exchange_pair_list parked;
};

struct parsed_url_option {
    bool some;
    struct parsed_url value;
};

struct stored_option {
    bool some;
    struct stored value;
};

struct exchange_verdict_pair_list {
    struct exchange_verdict_pair *at;
    uint32_t count, room;
};

struct exchange_verdict_pair {
    struct exchange first;
    enum verdict second;
};

struct exchange_api_reply_pair {
    struct exchange first;
    struct api_reply second;
};

struct size_exchange_pair {
    size_t first;
    struct exchange second;
};

struct u64_exchange_pair {
    uint64_t first;
    struct exchange second;
};

struct faults_row_list {
    struct faults_row *at;
    uint32_t count, room;
};

struct slice_exchange_map {
    struct slice_exchange_map_entry *at;
    uint32_t count, room;
};

struct canonical_key_u64_map_entry {
    struct canonical_key key;
    uint64_t value;
};

struct canonical_key_stored_map_entry {
    struct canonical_key key;
    struct stored value;
};

struct u64_canonical_key_map_entry {
    uint64_t key;
    struct canonical_key value;
};

struct slice_exchange_map_entry {
    struct slice key;
    struct exchange value;
};

#include "support.h"

// ---- loader/src/cache.rs -----------------------------------------------------------------------

// Default in-memory HTTP cache cap (8 MiB).
enum : size_t { DEFAULT_CACHE_BYTES = 8388608 };
struct canonical_key canonical_key_new(struct slice method, struct slice url, struct slice_slice_pair_list headers, struct u8_list body, bool hash_body);
struct cache_cache cache_cache_new(size_t cap_bytes);
void cache_cache_clear(struct cache_cache *self);
void cache_cache_invalidate_related(struct cache_cache *self, struct slice request_url, struct slice_slice_pair_list response_headers);
void cache_cache_remove(struct cache_cache *self, const struct canonical_key *key);
struct lookup cache_cache_lookup(struct cache_cache *self, const struct canonical_key *key, uint64_t now, bool serve_stale_seed, bool ignore_must_revalidate_seed);
void cache_cache_store(struct cache_cache *self, struct canonical_key key, const struct api_reply *reply, uint64_t at, uint64_t generation, bool allow_non_cacheable_status_seed, bool ignore_age_seed, bool allow_vary_star_seed, bool unbounded_store_seed);
// Merge a `304 Not Modified` reply onto a stored `2xx` reply per RFC 9111 §3.2. Replaces any
// header present in `not_modified_headers` and drops stale `Age` unless refreshed.
struct api_reply cache_merge_304(const struct stored *stored, struct slice_slice_pair_list not_modified_headers, bool keep_stale_age_seed);
void cache_attach_validators(struct slice_slice_pair_list *headers, const struct stored *stored);
uint64_t cache_parse_age_ms(struct slice_slice_pair_list headers);
struct slice_option cache_first_header(struct slice_slice_pair_list headers, struct slice target);
struct directives cache_parse_directives(struct slice_slice_pair_list headers);
size_t cache_entry_bytes(struct u8_list body, struct slice_slice_pair_list headers);
struct parsed_url_option parsed_url_parse(struct slice raw);
bool parsed_url_same_origin(const struct parsed_url *self, const struct parsed_url *other);
bool parsed_url_matches(const struct parsed_url *self, struct slice url);
// Resolve an RFC 3986 §5.2 URI reference (absolute, scheme-relative, root-relative,
// path-relative, query-only, or empty) against `base`.
struct parsed_url_option cache_resolve_uri_reference(const struct parsed_url *base, struct slice reference);
// ---- loader/src/core.rs ------------------------------------------------------------------------

// High-bit prefix for loader-originated synthetic tickets (background `stale-while-revalidate`),
// disjoint from engine-minted tickets (`LLP 1240.001` D1).
enum : uint64_t { SYNTHETIC_TICKET_BIT = 9223372036854775808ull };
struct capability_info exchange_info(const struct exchange *self);
// Teardown is observable even by a parked transport retaining this token.
struct api_reply_option exchange_failure(const struct exchange *self);
bool exchange_same(const struct exchange *self, const struct exchange *other);
bool exchange_live(const struct exchange *self);
void core_state_data_capability_remove_index_if_owner(struct canonical_key_u64_map *index, const struct canonical_key *key, uint64_t wire_id);
// ---- loader/src/exls.rs ------------------------------------------------------------------------

// Pure-Rust `#![no_std]` FIPS 180-4 SHA-256.
struct u8_x32 exls_sha256_bytes(struct u8_list data);
// ---- loader/src/faults.rs ----------------------------------------------------------------------

bool faults_new(struct faults_row_list rows, struct faults *out, struct slice *error);
bool faults_parked(const struct faults *self, size_t row);
void faults_clock(struct faults *self, uint64_t now);
struct api_work_exchange_list faults_take_started(struct faults *self);
struct exchange_list faults_take_aborted(struct faults *self);
// Complete only what is due at `now`; a parked answer never advances the clock.
struct faults_settled faults_settle(struct faults *self, uint64_t now);
void faults_forget(struct faults *self, const struct exchange *exchange);
void faults_start(struct faults *self, struct exchange exchange, const struct api_work_unit *request);
void faults_abort(struct faults *self, const struct exchange *exchange);
// ---- loader/src/launch.rs ----------------------------------------------------------------------

// The top route entry, its parameter record, and its matched route index when `plan` opens `url`.
struct route_entry_option_slice_list_size_option_triple_option launch_top(const struct plan *plan, struct slice url);
#endif
