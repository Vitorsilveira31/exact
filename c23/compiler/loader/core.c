// loader/src/core.rs
#include "transport.h"

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
void loader_bind_engine(struct core_state_data_capability *state, struct loader_engine engine) {
    if (state->closed || state->next || !state->origin)
        UNREACHABLE("bind the loader engine before its first exchange");
    *(struct loader_engine *)state->origin = engine;
}
#endif

static struct cache_cache *core_state_data_capability_cache_mut(struct core_state_data_capability *self);

// Ends an exchange: its life is over, and its failure says why.
static void core_end_exchange(const struct exchange *ex) {
    ex->life->verdict = VERDICT_ENDED;
    ex->life->failure = (struct api_reply_option){
        true,
        {.kind = API_REPLY_FAILED,
         .failed = {API_FAILURE_KIND_REFUSED,
                    TEXT("loader closed: start a new loader before issuing work")}}};
}

// core.rs:32-34
struct capability_info exchange_info(const struct exchange *self) {
    return capability_info_clone(&self->info);
}

// core.rs:36-38
struct api_reply_option exchange_failure(const struct exchange *self) {
    return api_reply_option_clone(self->life->failure);
}

// core.rs:39-41
bool exchange_same(const struct exchange *self, const struct exchange *other) {
    return self->life == other->life;
}

// core.rs:42-44
bool exchange_live(const struct exchange *self) {
    return self->life->verdict == VERDICT_QUEUED;
}

// core.rs:95-97
struct core_state_data_capability core_state_data_capability_new(size_t bound) {
    return core_state_data_capability_with_cache_ceiling(bound, DEFAULT_CACHE_BYTES);
}

// core.rs:99-116
struct core_state_data_capability core_state_data_capability_with_cache_ceiling(size_t bound,
                                                                                size_t cache_cap) {
    return (struct core_state_data_capability){
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
        .origin = NEW(struct loader_engine),
#else
        .origin = NEW(uint8_t),
#endif
        .bound = bound,
        .cache_cap = cache_cap,
    };
}

// core.rs:137-140
static struct cache_cache *core_state_data_capability_cache_mut(struct core_state_data_capability *self) {
    if (!self->cache)
        self->cache = BOX(cache_cache_new(self->cache_cap));
    return self->cache;
}

// core.rs:142-152
void core_state_data_capability_remove_index_if_owner(struct canonical_key_u64_map *index,
                                                      const struct canonical_key *key, uint64_t wire_id) {
    if (!index)
        return;
    const uint64_t *owner = canonical_key_u64_map_get(*index, *key);
    if (owner && *owner == wire_id)
        canonical_key_u64_map_remove(index, *key, nullptr);
}

// core.rs:154-167
struct u64_exchange_pair core_state_data_capability_new_exchange(struct core_state_data_capability *self,
                                                                 struct capability_info info) {
    self->next++;
    uint64_t id = self->next;
    struct exchange x = {
        .id = id,
        .info = info,
        .origin = SHARE(self->origin),
        .life = BOX((struct core_life){.verdict = VERDICT_QUEUED}),
    };
    return (struct u64_exchange_pair){id, x};
}

// core.rs:169-252
enum verdict core_state_data_capability_complete(struct core_state_data_capability *self,
                                                 const struct exchange *x, struct api_reply reply,
                                                 uint64_t now) {
    if (self->origin != x->origin)
        return VERDICT_WRONG_SESSION;
    struct wire_group_data_capability *group = u64_wire_group_data_capability_map_get(self->groups, x->id);
    if (!group)
        return x->life->verdict;
    if (group->phase.kind != GROUP_PHASE_IN_FLIGHT)
        return VERDICT_CONSUMED;
    uint64_t wire_id = group->wire_id;

    if (reply.kind == API_REPLY_RESPONSE && reply.response.status == 304 && group->revalidating.some)
        reply = cache_merge_304(&group->revalidating.value, reply.response.headers, false);

    bool success =
        reply.kind == API_REPLY_RESPONSE && reply.response.status >= 200 && reply.response.status < 400;
    group->invalidates =
        success && !group->shareable && !slice_in(group->request.method, "GET", "HEAD", "OPTIONS", "TRACE");
    group->invalidation_headers = (struct slice_slice_pair_list){};
    if (group->invalidates && reply.kind == API_REPLY_RESPONSE) {
        EACH (header, reply.response.headers) {
            if (slice_equal_ignore_case(header->first, TEXT("location"))
                || slice_equal_ignore_case(header->first, TEXT("content-location")))
                PUSH(&group->invalidation_headers, *header);
        }
    }
    if (reply.kind == API_REPLY_RESPONSE && reply.response.body.count > self->bound) {
        reply = (struct api_reply){
            .kind = API_REPLY_FAILED,
            .failed =
                {
                    API_FAILURE_KIND_REFUSED,
                    format("body-ceiling: {} bytes exceeds bound {}; raise Loader::new(body_ceiling)",
                           reply.response.body.count, self->bound),
                },
        };
    }
    group->phase = (struct group_phase){
        .kind = GROUP_PHASE_READY,
        .ready = {reply, now, false},
    };
    core_state_data_capability_remove_index_if_owner(self->wire_index, &group->key, wire_id);
    PUSH(&self->ready, x->id);
    return VERDICT_QUEUED;
}

// core.rs:254-279
void core_state_data_capability_close(struct core_state_data_capability *self) {
    self->closed = true;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
    // A retained exchange can outlive the session. Keep only its identity.
    if (self->origin)
        *(struct loader_engine *)self->origin = (struct loader_engine){};
#endif
    struct u64_wire_group_data_capability_map groups = TAKE(&self->groups);
    EACH (entry, groups) {
        struct wire_group_data_capability *group = &entry->value;
        core_end_exchange(&group->wire_exchange);
        EACH (waiter, group->waiters) {
            core_end_exchange(&waiter->exchange);
        }
    }
    if (self->wire_index)
        *self->wire_index = (struct canonical_key_u64_map){};
    if (self->cache)
        cache_cache_clear(self->cache);
    self->ready = (struct u64_list){};
}

// core.rs:352-421
void core_state_data_capability_remember(struct core_state_data_capability *self,
                                         const struct wire_group_data_capability *group) {
    if (group->phase.kind != GROUP_PHASE_READY)
        return;
    const struct api_reply *reply = &group->phase.ready.reply;
    if (group->phase.ready.remembered)
        return;
    if (group->invalidates) {
        struct slice_slice_pair_list resp_headers = {};
        if (group->invalidation_headers.count)
            resp_headers = group->invalidation_headers;
        else if (reply->kind == API_REPLY_RESPONSE)
            resp_headers = reply->response.headers;
        if (self->cache)
            cache_cache_invalidate_related(self->cache, group->request.url, resp_headers);
    }
    if (reply->kind != API_REPLY_RESPONSE)
        return;
    // A caller-conditional `304` with no loader `revalidating` entry has no body to store
    // and must never evict an existing cached `200` under the same `CanonicalKey` (LLP 1240.004 D1).
    if (reply->response.status == 304 && group->caller_conditional)
        return;
    if (!group->shareable)
        return;
    cache_cache_store(core_state_data_capability_cache_mut(self), canonical_key_clone(&group->key), reply,
                      group->phase.ready.at, group->wire_id, false, false, false, false);
}
