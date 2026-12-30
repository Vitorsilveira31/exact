// Copies, equality and order of the types of loader.h.
#include "loader.h"

struct exchange exchange_clone(const struct exchange *x) {
    struct exchange copy = *x;
    copy.origin = SHARE(copy.origin);
    copy.life = SHARE(copy.life);
    return copy;
}
bool exchange_equal(const struct exchange *a, const struct exchange *b) {
    return a->id == b->id && capability_info_equal(&a->info, &b->info) && (a->origin == b->origin || (a->origin && b->origin && true)) && (a->life == b->life || (a->life && b->life && core_life_equal(a->life, b->life)));
}
int exchange_compare(const struct exchange *a, const struct exchange *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = capability_info_compare(&a->info, &b->info);
    if (!order) order = (!a->origin || !b->origin ? !!a->origin - !!b->origin : 0);
    return order ? order : (!a->life || !b->life ? !!a->life - !!b->life : core_life_compare(a->life, b->life));
}
struct api_work_exchange api_work_exchange_clone(const struct api_work_exchange *x) {
    struct api_work_exchange copy = *x;
    copy.capability = exchange_clone(&copy.capability);
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.body = u8_list_clone(copy.body);
    return copy;
}
bool api_work_exchange_equal(const struct api_work_exchange *a, const struct api_work_exchange *b) {
    return exchange_equal(&a->capability, &b->capability) && slice_equal(a->target, b->target) && slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_slice_pair_list_equal(a->headers, b->headers) && u8_list_equal(a->body, b->body) && a->forced == b->forced && a->cacheable == b->cacheable;
}
int api_work_exchange_compare(const struct api_work_exchange *a, const struct api_work_exchange *b) {
    int order = exchange_compare(&a->capability, &b->capability);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    if (!order) order = u8_list_compare(a->body, b->body);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    return order ? order : (a->cacheable > b->cacheable) - (a->cacheable < b->cacheable);
}
struct canonical_key canonical_key_clone(const struct canonical_key *x) {
    struct canonical_key copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    return copy;
}
bool canonical_key_equal(const struct canonical_key *a, const struct canonical_key *b) {
    return slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_slice_pair_list_equal(a->headers, b->headers) && u8_x32_option_equal(a->body_sha256, b->body_sha256);
}
int canonical_key_compare(const struct canonical_key *a, const struct canonical_key *b) {
    int order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    return order ? order : u8_x32_option_compare(a->body_sha256, b->body_sha256);
}
struct stored stored_clone(const struct stored *x) {
    struct stored copy = *x;
    copy.reply = api_reply_clone(&copy.reply);
    return copy;
}
bool stored_equal(const struct stored *a, const struct stored *b) {
    return api_reply_equal(&a->reply, &b->reply) && a->at == b->at && a->fresh_ms == b->fresh_ms && a->stale_until_ms == b->stale_until_ms && a->must_revalidate == b->must_revalidate && a->no_cache == b->no_cache && slice_option_equal(a->etag, b->etag) && slice_option_equal(a->last_modified, b->last_modified) && a->bytes == b->bytes && a->touched == b->touched;
}
int stored_compare(const struct stored *a, const struct stored *b) {
    int order = api_reply_compare(&a->reply, &b->reply);
    if (!order) order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->fresh_ms > b->fresh_ms) - (a->fresh_ms < b->fresh_ms);
    if (!order) order = (a->stale_until_ms > b->stale_until_ms) - (a->stale_until_ms < b->stale_until_ms);
    if (!order) order = (a->must_revalidate > b->must_revalidate) - (a->must_revalidate < b->must_revalidate);
    if (!order) order = (a->no_cache > b->no_cache) - (a->no_cache < b->no_cache);
    if (!order) order = slice_option_compare(a->etag, b->etag);
    if (!order) order = slice_option_compare(a->last_modified, b->last_modified);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order ? order : (a->touched > b->touched) - (a->touched < b->touched);
}
struct lookup lookup_clone(const struct lookup *x) {
    struct lookup copy = *x;
    switch (copy.kind) {
    case LOOKUP_FRESH:
        copy.fresh.first = api_reply_clone(&copy.fresh.first);
        break;
    case LOOKUP_STALE_WHILE_REVALIDATE:
        copy.stale_while_revalidate.reply = api_reply_clone(&copy.stale_while_revalidate.reply);
        copy.stale_while_revalidate.stored = stored_clone(&copy.stale_while_revalidate.stored);
        break;
    case LOOKUP_REVALIDATE:
        copy.revalidate = stored_clone(&copy.revalidate);
        break;
    default:
        break;
    }
    return copy;
}
bool lookup_equal(const struct lookup *a, const struct lookup *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LOOKUP_FRESH:
        return api_reply_equal(&a->fresh.first, &b->fresh.first) && a->fresh.second == b->fresh.second;
    case LOOKUP_STALE_WHILE_REVALIDATE:
        return api_reply_equal(&a->stale_while_revalidate.reply, &b->stale_while_revalidate.reply) && a->stale_while_revalidate.at == b->stale_while_revalidate.at && stored_equal(&a->stale_while_revalidate.stored, &b->stale_while_revalidate.stored);
    case LOOKUP_REVALIDATE:
        return stored_equal(&a->revalidate, &b->revalidate);
    default:
        return true;
    }
}
int lookup_compare(const struct lookup *a, const struct lookup *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LOOKUP_FRESH: {
        int order = api_reply_compare(&a->fresh.first, &b->fresh.first);
        return order ? order : (a->fresh.second > b->fresh.second) - (a->fresh.second < b->fresh.second);
    }
    case LOOKUP_STALE_WHILE_REVALIDATE: {
        int order = api_reply_compare(&a->stale_while_revalidate.reply, &b->stale_while_revalidate.reply);
        if (!order) order = (a->stale_while_revalidate.at > b->stale_while_revalidate.at) - (a->stale_while_revalidate.at < b->stale_while_revalidate.at);
        return order ? order : stored_compare(&a->stale_while_revalidate.stored, &b->stale_while_revalidate.stored);
    }
    case LOOKUP_REVALIDATE: {
        return stored_compare(&a->revalidate, &b->revalidate);
    }
    default:
        return 0;
    }
}
struct directives directives_clone(struct directives x) {
    return x;
}
bool directives_equal(struct directives a, struct directives b) {
    return a.no_store == b.no_store && a.no_cache == b.no_cache && a.must_revalidate == b.must_revalidate && u64_option_equal(a.max_age_ms, b.max_age_ms) && a.swr_ms == b.swr_ms && a.vary_star == b.vary_star;
}
int directives_compare(struct directives a, struct directives b) {
    int order = (a.no_store > b.no_store) - (a.no_store < b.no_store);
    if (!order) order = (a.no_cache > b.no_cache) - (a.no_cache < b.no_cache);
    if (!order) order = (a.must_revalidate > b.must_revalidate) - (a.must_revalidate < b.must_revalidate);
    if (!order) order = u64_option_compare(a.max_age_ms, b.max_age_ms);
    if (!order) order = (a.swr_ms > b.swr_ms) - (a.swr_ms < b.swr_ms);
    return order ? order : (a.vary_star > b.vary_star) - (a.vary_star < b.vary_star);
}
struct canonical_key_stored_map canonical_key_stored_map_clone(struct canonical_key_stored_map x) {
    struct canonical_key_stored_map copy = COPY(x);
    EACH (item, copy) {
        item->key = canonical_key_clone(&item->key);
        item->value = stored_clone(&item->value);
    }
    return copy;
}
bool canonical_key_stored_map_equal(struct canonical_key_stored_map a, struct canonical_key_stored_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(canonical_key_equal(&a.at[i].key, &b.at[i].key) && stored_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int canonical_key_stored_map_compare(struct canonical_key_stored_map a, struct canonical_key_stored_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = canonical_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = stored_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_canonical_key_map u64_canonical_key_map_clone(struct u64_canonical_key_map x) {
    struct u64_canonical_key_map copy = COPY(x);
    EACH (item, copy) {
        item->value = canonical_key_clone(&item->value);
    }
    return copy;
}
bool u64_canonical_key_map_equal(struct u64_canonical_key_map a, struct u64_canonical_key_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && canonical_key_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_canonical_key_map_compare(struct u64_canonical_key_map a, struct u64_canonical_key_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = canonical_key_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct canonical_key_u64_map canonical_key_u64_map_clone(struct canonical_key_u64_map x) {
    struct canonical_key_u64_map copy = COPY(x);
    EACH (item, copy) {
        item->key = canonical_key_clone(&item->key);
    }
    return copy;
}
bool canonical_key_u64_map_equal(struct canonical_key_u64_map a, struct canonical_key_u64_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(canonical_key_equal(&a.at[i].key, &b.at[i].key) && a.at[i].value == b.at[i].value)) return false;
    return true;
}
int canonical_key_u64_map_compare(struct canonical_key_u64_map a, struct canonical_key_u64_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = canonical_key_compare(&a.at[i].key, &b.at[i].key);
        if (!order) order = (a.at[i].value > b.at[i].value) - (a.at[i].value < b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct cache_cache cache_cache_clone(const struct cache_cache *x) {
    struct cache_cache copy = *x;
    copy.entries = canonical_key_stored_map_clone(copy.entries);
    copy.recency = u64_canonical_key_map_clone(copy.recency);
    copy.published_gen = canonical_key_u64_map_clone(copy.published_gen);
    return copy;
}
bool cache_cache_equal(const struct cache_cache *a, const struct cache_cache *b) {
    return a->cap_bytes == b->cap_bytes && a->used_bytes == b->used_bytes && a->clock_seq == b->clock_seq && canonical_key_stored_map_equal(a->entries, b->entries) && u64_canonical_key_map_equal(a->recency, b->recency) && canonical_key_u64_map_equal(a->published_gen, b->published_gen);
}
int cache_cache_compare(const struct cache_cache *a, const struct cache_cache *b) {
    int order = (a->cap_bytes > b->cap_bytes) - (a->cap_bytes < b->cap_bytes);
    if (!order) order = (a->used_bytes > b->used_bytes) - (a->used_bytes < b->used_bytes);
    if (!order) order = (a->clock_seq > b->clock_seq) - (a->clock_seq < b->clock_seq);
    if (!order) order = canonical_key_stored_map_compare(a->entries, b->entries);
    if (!order) order = u64_canonical_key_map_compare(a->recency, b->recency);
    return order ? order : canonical_key_u64_map_compare(a->published_gen, b->published_gen);
}
struct parsed_url parsed_url_clone(const struct parsed_url *x) {
    return *x;
}
bool parsed_url_equal(const struct parsed_url *a, const struct parsed_url *b) {
    return a->is_https == b->is_https && slice_equal(a->host, b->host) && u16_option_equal(a->port, b->port) && slice_equal(a->path, b->path) && slice_option_equal(a->query, b->query);
}
int parsed_url_compare(const struct parsed_url *a, const struct parsed_url *b) {
    int order = (a->is_https > b->is_https) - (a->is_https < b->is_https);
    if (!order) order = slice_compare(a->host, b->host);
    if (!order) order = u16_option_compare(a->port, b->port);
    if (!order) order = slice_compare(a->path, b->path);
    return order ? order : slice_option_compare(a->query, b->query);
}
struct core_life core_life_clone(const struct core_life *x) {
    struct core_life copy = *x;
    copy.failure = api_reply_option_clone(copy.failure);
    return copy;
}
bool core_life_equal(const struct core_life *a, const struct core_life *b) {
    return a->verdict == b->verdict && api_reply_option_equal(a->failure, b->failure);
}
int core_life_compare(const struct core_life *a, const struct core_life *b) {
    int order = (a->verdict > b->verdict) - (a->verdict < b->verdict);
    return order ? order : api_reply_option_compare(a->failure, b->failure);
}
struct group_phase group_phase_clone(const struct group_phase *x) {
    struct group_phase copy = *x;
    switch (copy.kind) {
    case GROUP_PHASE_READY:
        copy.ready.reply = api_reply_clone(&copy.ready.reply);
        break;
    default:
        break;
    }
    return copy;
}
bool group_phase_equal(const struct group_phase *a, const struct group_phase *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case GROUP_PHASE_READY:
        return api_reply_equal(&a->ready.reply, &b->ready.reply) && a->ready.at == b->ready.at && a->ready.remembered == b->ready.remembered;
    default:
        return true;
    }
}
int group_phase_compare(const struct group_phase *a, const struct group_phase *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case GROUP_PHASE_READY: {
        int order = api_reply_compare(&a->ready.reply, &b->ready.reply);
        if (!order) order = (a->ready.at > b->ready.at) - (a->ready.at < b->ready.at);
        return order ? order : (a->ready.remembered > b->ready.remembered) - (a->ready.remembered < b->ready.remembered);
    }
    default:
        return 0;
    }
}
struct faults_action faults_action_clone(const struct faults_action *x) {
    struct faults_action copy = *x;
    switch (copy.kind) {
    case FAULTS_ACTION_ANSWER:
        copy.answer = api_reply_clone(&copy.answer);
        break;
    case FAULTS_ACTION_DROPPED:
        copy.dropped.headers = slice_slice_pair_list_clone(copy.dropped.headers);
        break;
    default:
        break;
    }
    return copy;
}
bool faults_action_equal(const struct faults_action *a, const struct faults_action *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FAULTS_ACTION_ANSWER:
        return api_reply_equal(&a->answer, &b->answer);
    case FAULTS_ACTION_DROPPED:
        return a->dropped.status == b->dropped.status && slice_slice_pair_list_equal(a->dropped.headers, b->dropped.headers);
    default:
        return true;
    }
}
int faults_action_compare(const struct faults_action *a, const struct faults_action *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FAULTS_ACTION_ANSWER: {
        return api_reply_compare(&a->answer, &b->answer);
    }
    case FAULTS_ACTION_DROPPED: {
        int order = (a->dropped.status > b->dropped.status) - (a->dropped.status < b->dropped.status);
        return order ? order : slice_slice_pair_list_compare(a->dropped.headers, b->dropped.headers);
    }
    default:
        return 0;
    }
}
struct faults_row faults_row_clone(const struct faults_row *x) {
    struct faults_row copy = *x;
    copy.action = faults_action_clone(&copy.action);
    return copy;
}
bool faults_row_equal(const struct faults_row *a, const struct faults_row *b) {
    return slice_equal(a->prefix, b->prefix) && slice_option_equal(a->method, b->method) && faults_action_equal(&a->action, &b->action) && a->after == b->after && a->park == b->park && u32_option_equal(a->times, b->times);
}
int faults_row_compare(const struct faults_row *a, const struct faults_row *b) {
    int order = slice_compare(a->prefix, b->prefix);
    if (!order) order = slice_option_compare(a->method, b->method);
    if (!order) order = faults_action_compare(&a->action, &b->action);
    if (!order) order = (a->after > b->after) - (a->after < b->after);
    if (!order) order = (a->park > b->park) - (a->park < b->park);
    return order ? order : u32_option_compare(a->times, b->times);
}
struct faults_entry faults_entry_clone(const struct faults_entry *x) {
    struct faults_entry copy = *x;
    copy.row = faults_row_clone(&copy.row);
    return copy;
}
bool faults_entry_equal(const struct faults_entry *a, const struct faults_entry *b) {
    return faults_row_equal(&a->row, &b->row) && u32_option_equal(a->left, b->left) && a->hits == b->hits && a->armed == b->armed;
}
int faults_entry_compare(const struct faults_entry *a, const struct faults_entry *b) {
    int order = faults_row_compare(&a->row, &b->row);
    if (!order) order = u32_option_compare(a->left, b->left);
    if (!order) order = (a->hits > b->hits) - (a->hits < b->hits);
    return order ? order : (a->armed > b->armed) - (a->armed < b->armed);
}
struct faults_pending faults_pending_clone(const struct faults_pending *x) {
    struct faults_pending copy = *x;
    copy.exchange = exchange_clone(&copy.exchange);
    copy.reply = api_reply_clone(&copy.reply);
    return copy;
}
bool faults_pending_equal(const struct faults_pending *a, const struct faults_pending *b) {
    return exchange_equal(&a->exchange, &b->exchange) && a->row == b->row && a->due == b->due && api_reply_equal(&a->reply, &b->reply);
}
int faults_pending_compare(const struct faults_pending *a, const struct faults_pending *b) {
    int order = exchange_compare(&a->exchange, &b->exchange);
    if (!order) order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = (a->due > b->due) - (a->due < b->due);
    return order ? order : api_reply_compare(&a->reply, &b->reply);
}
struct faults_entry_list faults_entry_list_clone(struct faults_entry_list x) {
    struct faults_entry_list copy = COPY(x);
    EACH (item, copy) *item = faults_entry_clone(item);
    return copy;
}
bool faults_entry_list_equal(struct faults_entry_list a, struct faults_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(faults_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int faults_entry_list_compare(struct faults_entry_list a, struct faults_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = faults_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct faults_pending_list faults_pending_list_clone(struct faults_pending_list x) {
    struct faults_pending_list copy = COPY(x);
    EACH (item, copy) *item = faults_pending_clone(item);
    return copy;
}
bool faults_pending_list_equal(struct faults_pending_list a, struct faults_pending_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(faults_pending_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int faults_pending_list_compare(struct faults_pending_list a, struct faults_pending_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = faults_pending_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_work_exchange_list api_work_exchange_list_clone(struct api_work_exchange_list x) {
    struct api_work_exchange_list copy = COPY(x);
    EACH (item, copy) *item = api_work_exchange_clone(item);
    return copy;
}
bool api_work_exchange_list_equal(struct api_work_exchange_list a, struct api_work_exchange_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_work_exchange_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_work_exchange_list_compare(struct api_work_exchange_list a, struct api_work_exchange_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_work_exchange_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exchange_list exchange_list_clone(struct exchange_list x) {
    struct exchange_list copy = COPY(x);
    EACH (item, copy) *item = exchange_clone(item);
    return copy;
}
bool exchange_list_equal(struct exchange_list a, struct exchange_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exchange_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exchange_list_compare(struct exchange_list a, struct exchange_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exchange_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct faults faults_clone(const struct faults *x) {
    struct faults copy = *x;
    copy.rows = faults_entry_list_clone(copy.rows);
    copy.pending = faults_pending_list_clone(copy.pending);
    copy.started = api_work_exchange_list_clone(copy.started);
    copy.aborted = exchange_list_clone(copy.aborted);
    return copy;
}
bool faults_equal(const struct faults *a, const struct faults *b) {
    return faults_entry_list_equal(a->rows, b->rows) && faults_pending_list_equal(a->pending, b->pending) && api_work_exchange_list_equal(a->started, b->started) && exchange_list_equal(a->aborted, b->aborted) && a->now == b->now;
}
int faults_compare(const struct faults *a, const struct faults *b) {
    int order = faults_entry_list_compare(a->rows, b->rows);
    if (!order) order = faults_pending_list_compare(a->pending, b->pending);
    if (!order) order = api_work_exchange_list_compare(a->started, b->started);
    if (!order) order = exchange_list_compare(a->aborted, b->aborted);
    return order ? order : (a->now > b->now) - (a->now < b->now);
}
struct exchange_api_reply_pair_list exchange_api_reply_pair_list_clone(struct exchange_api_reply_pair_list x) {
    struct exchange_api_reply_pair_list copy = COPY(x);
    EACH (item, copy) *item = exchange_api_reply_pair_clone(item);
    return copy;
}
bool exchange_api_reply_pair_list_equal(struct exchange_api_reply_pair_list a, struct exchange_api_reply_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exchange_api_reply_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exchange_api_reply_pair_list_compare(struct exchange_api_reply_pair_list a, struct exchange_api_reply_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exchange_api_reply_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_exchange_pair_list size_exchange_pair_list_clone(struct size_exchange_pair_list x) {
    struct size_exchange_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_exchange_pair_clone(item);
    return copy;
}
bool size_exchange_pair_list_equal(struct size_exchange_pair_list a, struct size_exchange_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_exchange_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_exchange_pair_list_compare(struct size_exchange_pair_list a, struct size_exchange_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_exchange_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct faults_settled faults_settled_clone(const struct faults_settled *x) {
    struct faults_settled copy = *x;
    copy.completed = exchange_api_reply_pair_list_clone(copy.completed);
    copy.parked = size_exchange_pair_list_clone(copy.parked);
    return copy;
}
bool faults_settled_equal(const struct faults_settled *a, const struct faults_settled *b) {
    return exchange_api_reply_pair_list_equal(a->completed, b->completed) && size_exchange_pair_list_equal(a->parked, b->parked);
}
int faults_settled_compare(const struct faults_settled *a, const struct faults_settled *b) {
    int order = exchange_api_reply_pair_list_compare(a->completed, b->completed);
    return order ? order : size_exchange_pair_list_compare(a->parked, b->parked);
}
struct parsed_url_option parsed_url_option_clone(struct parsed_url_option x) {
    return x;
}
bool parsed_url_option_equal(struct parsed_url_option a, struct parsed_url_option b) {
    return a.some == b.some && (!a.some || parsed_url_equal(&a.value, &b.value));
}
int parsed_url_option_compare(struct parsed_url_option a, struct parsed_url_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return parsed_url_compare(&a.value, &b.value);
}
struct stored_option stored_option_clone(struct stored_option x) {
    struct stored_option copy = x;
    if (copy.some) copy.value = stored_clone(&copy.value);
    return copy;
}
bool stored_option_equal(struct stored_option a, struct stored_option b) {
    return a.some == b.some && (!a.some || stored_equal(&a.value, &b.value));
}
int stored_option_compare(struct stored_option a, struct stored_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return stored_compare(&a.value, &b.value);
}
struct exchange_verdict_pair_list exchange_verdict_pair_list_clone(struct exchange_verdict_pair_list x) {
    struct exchange_verdict_pair_list copy = COPY(x);
    EACH (item, copy) *item = exchange_verdict_pair_clone(item);
    return copy;
}
bool exchange_verdict_pair_list_equal(struct exchange_verdict_pair_list a, struct exchange_verdict_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exchange_verdict_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exchange_verdict_pair_list_compare(struct exchange_verdict_pair_list a, struct exchange_verdict_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exchange_verdict_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct exchange_verdict_pair exchange_verdict_pair_clone(const struct exchange_verdict_pair *x) {
    struct exchange_verdict_pair copy = *x;
    copy.first = exchange_clone(&copy.first);
    return copy;
}
bool exchange_verdict_pair_equal(const struct exchange_verdict_pair *a, const struct exchange_verdict_pair *b) {
    return exchange_equal(&a->first, &b->first) && a->second == b->second;
}
int exchange_verdict_pair_compare(const struct exchange_verdict_pair *a, const struct exchange_verdict_pair *b) {
    int order = exchange_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct exchange_api_reply_pair exchange_api_reply_pair_clone(const struct exchange_api_reply_pair *x) {
    struct exchange_api_reply_pair copy = *x;
    copy.first = exchange_clone(&copy.first);
    copy.second = api_reply_clone(&copy.second);
    return copy;
}
bool exchange_api_reply_pair_equal(const struct exchange_api_reply_pair *a, const struct exchange_api_reply_pair *b) {
    return exchange_equal(&a->first, &b->first) && api_reply_equal(&a->second, &b->second);
}
int exchange_api_reply_pair_compare(const struct exchange_api_reply_pair *a, const struct exchange_api_reply_pair *b) {
    int order = exchange_compare(&a->first, &b->first);
    return order ? order : api_reply_compare(&a->second, &b->second);
}
struct size_exchange_pair size_exchange_pair_clone(const struct size_exchange_pair *x) {
    struct size_exchange_pair copy = *x;
    copy.second = exchange_clone(&copy.second);
    return copy;
}
bool size_exchange_pair_equal(const struct size_exchange_pair *a, const struct size_exchange_pair *b) {
    return a->first == b->first && exchange_equal(&a->second, &b->second);
}
int size_exchange_pair_compare(const struct size_exchange_pair *a, const struct size_exchange_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : exchange_compare(&a->second, &b->second);
}
struct u64_exchange_pair u64_exchange_pair_clone(const struct u64_exchange_pair *x) {
    struct u64_exchange_pair copy = *x;
    copy.second = exchange_clone(&copy.second);
    return copy;
}
bool u64_exchange_pair_equal(const struct u64_exchange_pair *a, const struct u64_exchange_pair *b) {
    return a->first == b->first && exchange_equal(&a->second, &b->second);
}
int u64_exchange_pair_compare(const struct u64_exchange_pair *a, const struct u64_exchange_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : exchange_compare(&a->second, &b->second);
}
struct faults_row_list faults_row_list_clone(struct faults_row_list x) {
    struct faults_row_list copy = COPY(x);
    EACH (item, copy) *item = faults_row_clone(item);
    return copy;
}
bool faults_row_list_equal(struct faults_row_list a, struct faults_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(faults_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int faults_row_list_compare(struct faults_row_list a, struct faults_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = faults_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slice_exchange_map slice_exchange_map_clone(struct slice_exchange_map x) {
    struct slice_exchange_map copy = COPY(x);
    EACH (item, copy) {
        item->value = exchange_clone(&item->value);
    }
    return copy;
}
bool slice_exchange_map_equal(struct slice_exchange_map a, struct slice_exchange_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && exchange_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_exchange_map_compare(struct slice_exchange_map a, struct slice_exchange_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = exchange_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
int canonical_key_order(const void *a, const void *b) {
    return canonical_key_compare(&(*(const struct canonical_key *)a), &(*(const struct canonical_key *)b));
}
