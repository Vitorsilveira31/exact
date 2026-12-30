// loader/src/core.rs
#include "transport.h"

// core.rs:559-589: the arm of a ready group that has left the table. Its reply goes to each waiter in
// order; the last waiter gets the reply itself and the others copies.
static void deliver_ready_group(struct core_state_data_capability *self,
                                struct core_engine_core_engine *engine, struct wire_group_data_capability g,
                                struct exchange_verdict_pair_list *verdicts) {
    core_state_data_capability_remember(self, &g);
    if (g.phase.kind != GROUP_PHASE_READY)
        UNREACHABLE("ready group must be in Ready phase");
    struct api_reply reply = g.phase.ready.reply;
    g.wire_exchange.life->verdict = VERDICT_CONSUMED;
    if (g.waiters.count == 0) {
        PUSH(verdicts, {g.wire_exchange, VERDICT_ACCEPTED});
        return;
    }
    enum verdict primary = VERDICT_ACCEPTED;
    uint32_t last = g.waiters.count - 1;
    for (uint32_t idx = 0; idx < g.waiters.count; idx++) {
        struct waiter_data_capability *w = &g.waiters.at[idx];
        w->exchange.life->verdict = VERDICT_CONSUMED;
        struct api_reply payload = idx == last ? reply : api_reply_clone(&reply);
        enum verdict v;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
        const struct loader_engine *owner = self->origin;
        if (owner && owner->deliver)
            v = owner->deliver(owner->context, &w->capability, payload);
        else
#endif
            v = core_engine_core_engine_deliver(engine, &w->capability, payload);
        if (idx == 0 || (primary != VERDICT_ACCEPTED && v == VERDICT_ACCEPTED))
            primary = v;
    }
    PUSH(verdicts, {g.wire_exchange, primary});
}

// core.rs:462-474: removes the waiters that carry `ticket`. True when the group is left with no
// waiter and is not a background revalidation, so the caller aborts it.
static bool drop_waiters_for(struct wire_group_data_capability *g, uint64_t ticket) {
    for (uint32_t i = 0; i < g->waiters.count;) {
        if (g->waiters.at[i].exchange.info.ticket == ticket) {
            struct waiter_data_capability w = g->waiters.at[i];
            REMOVE(&g->waiters, i, 1);
            w.exchange.life->verdict = VERDICT_CANCELLED;
        } else {
            i++;
        }
    }
    return g->waiters.count == 0 && !g->background_swr;
}

// core.rs:715-723 and 769-777: the in-flight wire group that `key` names, or null.
static struct wire_group_data_capability *in_flight_for_key(struct core_state_data_capability *self,
                                                            const struct canonical_key *key) {
    if (!self->wire_index)
        return nullptr;
    uint64_t *wire_id = canonical_key_u64_map_get(*self->wire_index, *key);
    if (!wire_id)
        return nullptr;
    struct wire_group_data_capability *g = u64_wire_group_data_capability_map_get(self->groups, *wire_id);
    return g && g->phase.kind == GROUP_PHASE_IN_FLIGHT ? g : nullptr;
}

// core.rs:731-733 and 797-799: records `wire_id` as the newest wire group for `key`.
static void wire_index_put(struct core_state_data_capability *self, struct canonical_key key,
                           uint64_t wire_id) {
    if (!self->wire_index)
        self->wire_index = NEW(struct canonical_key_u64_map);
    canonical_key_u64_map_put(self->wire_index, key, wire_id);
}

// core.rs:599: whether the cancelled tickets hold `ticket`.
static bool ticket_in(struct u64_list tickets, uint64_t ticket) {
    EACH (t, tickets) {
        if (*t == ticket)
            return true;
    }
    return false;
}

// VecDeque::pop_front: the oldest ready id goes first, so the queue is served in order.
static bool ready_pop_front(struct u64_list *ready, uint64_t *id) {
    if (!ready->count)
        return false;
    *id = ready->at[0];
    REMOVE(ready, 0, 1);
    return true;
}

// core.rs:436-832
// A drive can collect more answers from the transport after its first pass.
// Only that first pass revisits replies already held for suspension.
struct exchange_verdict_pair_list loader_pump_ready(struct core_state_data_capability *self,
                                                     struct core_engine_core_engine *engine,
                                                     struct loader_transport transport, uint64_t now,
                                                     size_t *already_reported) {
    struct exchange_verdict_pair_list verdicts = {};
    if (self->closed)
        return verdicts;
    // Engine::completions_held is the trait default, false: the core engine has no method for it and
    // no engine that this loader drives overrides it outside tests, so no reply is held.
    const bool completions_held = false;
    struct u64_list held = {};
    if (*already_reported != 0 && completions_held) {
        size_t take = *already_reported < self->ready.count ? *already_reported : self->ready.count;
        for (uint32_t i = 0; i < take; i++)
            PUSH(&held, self->ready.at[i]);
        REMOVE(&self->ready, 0, take);
    }
    for (;;) {
        // Cancellations: stop carrying the tickets, and abort each wire group left with no waiter.
        struct u64_list cancelled;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
        const struct loader_engine *owner = self->origin;
        if (owner && owner->take_cancelled)
            cancelled = owner->take_cancelled(owner->context);
        else
#endif
            cancelled = core_engine_core_engine_take_cancelled(engine);
        EACH (ticket, cancelled) {
            struct u64_list matched = {};
            EACH (e, self->groups) {
                EACH (w, e->value.waiters) {
                    if (w->exchange.info.ticket == *ticket) {
                        PUSH(&matched, e->key);
                        break;
                    }
                }
            }
            EACH (id, matched) {
                uint64_t wire_id = *id;
                struct wire_group_data_capability *waited =
                    u64_wire_group_data_capability_map_get(self->groups, wire_id);
                if (!drop_waiters_for(waited, *ticket))
                    continue;
                struct wire_group_data_capability g = {};
                u64_wire_group_data_capability_map_remove(&self->groups, wire_id, &g);
                core_state_data_capability_remove_index_if_owner(self->wire_index, &g.key, wire_id);
                core_state_data_capability_remember(self, &g);
                g.wire_exchange.life->verdict = VERDICT_CANCELLED;
                if (!g.from_cache)
                    transport.abort(transport.context, &g.wire_exchange);
            }
        }
        bool progressed = self->ready.count > 0 || cancelled.count > 0;
        // Ready replies, each delivered to its waiters or held for suspension.
        uint64_t id;
        if (ready_pop_front(&self->ready, &id)) {
            if (completions_held) {
                for (uint64_t current = id;;) {
                    struct wire_group_data_capability *g =
                        u64_wire_group_data_capability_map_get(self->groups, current);
                    if (g) {
                        struct exchange exchange = exchange_clone(&g->wire_exchange);
                        if (g->phase.kind == GROUP_PHASE_READY && !g->phase.ready.remembered) {
                            struct wire_group_data_capability group = {};
                            u64_wire_group_data_capability_map_remove(&self->groups, current, &group);
                            core_state_data_capability_remember(self, &group);
                            group.phase.ready.remembered = true;
                            u64_wire_group_data_capability_map_put(&self->groups, current, group);
                        }
                        PUSH(&held, current);
                        PUSH(&verdicts, {exchange, VERDICT_SUSPENDED});
                    }
                    uint64_t next;
                    if (!ready_pop_front(&self->ready, &next))
                        break;
                    current = next;
                }
                progressed = cancelled.count > 0;
            } else {
                struct wire_group_data_capability g = {};
                if (u64_wire_group_data_capability_map_remove(&self->groups, id, &g)) {
                    core_state_data_capability_remove_index_if_owner(self->wire_index, &g.key, id);
                    deliver_ready_group(self, engine, g, &verdicts);
                }
            }
        }
        struct api_work_data_capability_list work = core_engine_core_engine_take_work(engine);
        if (work.count == 0 && !progressed)
            break;
        EACH (w, work) {
            struct capability_info info = core_engine_core_engine_info(&w->capability);
            if (ticket_in(cancelled, info.ticket))
                continue;
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
            if (owner && owner->issued)
                owner->issued(owner->context, w);
#endif
            struct api_work_unit request = {w->target, w->method, w->url,      w->headers,
                                            w->body,   w->forced, w->cacheable};
            // Strictly restrict cacheable/coalesceable requests to empty-body GET or
            // engine-verified read-only GraphQL POST (LLP 1240.004 D1).
            bool is_shareable = (slice_is(request.method, "GET") && request.body.count == 0)
                                || (request.cacheable && slice_is(request.method, "POST"));
            bool caller_conditional = false;
            EACH (h, request.headers) {
                if (slice_equal_ignore_case(h->first, TEXT("if-none-match"))
                    || slice_equal_ignore_case(h->first, TEXT("if-modified-since"))) {
                    caller_conditional = true;
                    break;
                }
            }
            struct canonical_key key =
                canonical_key_new(request.method, request.url, request.headers, request.body,
                                  is_shareable && slice_is(request.method, "POST"));

            // 1. Check in-memory RFC 9111 cache for non-forced, non-caller-conditional shareable requests.
            struct stored_option revalidating = {};
            if (is_shareable && !request.forced && !caller_conditional) {
                // serve_stale and ignore_must_revalidate are false outside tests.
                struct lookup lookup = {.kind = LOOKUP_MISS};
                if (self->cache)
                    lookup = cache_cache_lookup(self->cache, &key, now, false, false);
                switch (lookup.kind) {
                case LOOKUP_FRESH: {
                    struct u64_exchange_pair pair = core_state_data_capability_new_exchange(self, info);
                    PUSH(&self->ready, pair.first);
                    struct wire_group_data_capability group = {
                        .wire_id = pair.first,
                        .wire_exchange = exchange_clone(&pair.second),
                        .key = key,
                        .request = request,
                        .phase = {.kind = GROUP_PHASE_READY,
                                  .ready = {.reply = lookup.fresh.first,
                                            .at = lookup.fresh.second,
                                            .remembered = true}},
                        .shareable = true,
                        .from_cache = true,
                    };
                    PUSH(&group.waiters, {pair.second, w->capability});
                    u64_wire_group_data_capability_map_put(&self->groups, pair.first, group);
                    continue;
                }
                case LOOKUP_STALE_WHILE_REVALIDATE: {
                    // Satisfy the caller immediately from cache...
                    struct u64_exchange_pair pair = core_state_data_capability_new_exchange(self, info);
                    PUSH(&self->ready, pair.first);
                    struct wire_group_data_capability group = {
                        .wire_id = pair.first,
                        .wire_exchange = exchange_clone(&pair.second),
                        .key = canonical_key_clone(&key),
                        .request = api_work_unit_clone(&request),
                        .phase = {.kind = GROUP_PHASE_READY,
                                  .ready = {.reply = lookup.stale_while_revalidate.reply,
                                            .at = lookup.stale_while_revalidate.at,
                                            .remembered = true}},
                        .shareable = true,
                        .from_cache = true,
                    };
                    PUSH(&group.waiters, {pair.second, w->capability});
                    u64_wire_group_data_capability_map_put(&self->groups, pair.first, group);
                    // ...and spawn at most one coalesced background conditional revalidation.
                    if (!in_flight_for_key(self, &key)) {
                        struct stored stored = lookup.stale_while_revalidate.stored;
                        self->next_swr += 1;
                        struct capability_info bg_info = info;
                        bg_info.ticket = SYNTHETIC_TICKET_BIT | self->next_swr;
                        struct u64_exchange_pair bg = core_state_data_capability_new_exchange(self, bg_info);
                        struct api_work_unit bg_req = request;
                        cache_attach_validators(&bg_req.headers, &stored);
                        wire_index_put(self, canonical_key_clone(&key), bg.first);
                        struct wire_group_data_capability bg_group = {
                            .wire_id = bg.first,
                            .wire_exchange = exchange_clone(&bg.second),
                            .key = key,
                            .request = api_work_unit_clone(&bg_req),
                            .revalidating = {true, stored},
                            .background_swr = true,
                            .shareable = true,
                            .phase = {.kind = GROUP_PHASE_IN_FLIGHT},
                        };
                        u64_wire_group_data_capability_map_put(&self->groups, bg.first, bg_group);
                        transport.start(transport.context, bg.second, &bg_req);
                    }
                    continue;
                }
                case LOOKUP_REVALIDATE:
                    revalidating = (struct stored_option){true, lookup.revalidate};
                    break;
                case LOOKUP_MISS:
                    break;
                }
            }

            // 2. Coalesce eligible non-caller-conditional shareable requests onto the newest active WireGroup.
            if (is_shareable && !caller_conditional && !request.forced) {
                struct wire_group_data_capability *joined = in_flight_for_key(self, &key);
                if (joined) {
                    struct u64_exchange_pair waiter = core_state_data_capability_new_exchange(self, info);
                    PUSH(&joined->waiters, {waiter.second, w->capability});
                    continue;
                }
            }

            // 3. Start a new wire exchange.
            struct u64_exchange_pair fresh = core_state_data_capability_new_exchange(self, info);
            struct api_work_unit outbound = api_work_unit_clone(&request);
            if (revalidating.some)
                cache_attach_validators(&outbound.headers, &revalidating.value);
            if (is_shareable && !caller_conditional)
                wire_index_put(self, canonical_key_clone(&key), fresh.first);
            struct wire_group_data_capability group = {
                .wire_id = fresh.first,
                .wire_exchange = exchange_clone(&fresh.second),
                .key = key,
                .request = request,
                .revalidating = revalidating,
                .shareable = is_shareable,
                .caller_conditional = caller_conditional,
                .phase = {.kind = GROUP_PHASE_IN_FLIGHT},
            };
            PUSH(&group.waiters, {exchange_clone(&fresh.second), w->capability});
            u64_wire_group_data_capability_map_put(&self->groups, fresh.first, group);
            transport.start(transport.context, fresh.second, &outbound);
        }
    }
    if (held.count) {
        *already_reported = held.count;
        EXTEND(&self->ready, held);
    }
    return verdicts;
}

static void start(void *context, struct exchange exchange, const struct api_work_unit *request) {
    faults_start(context, exchange, request);
}

static void cancel(void *context, const struct exchange *exchange) {
    faults_abort(context, exchange);
}

struct exchange_verdict_pair_list core_state_data_capability_pump_ready(
    struct core_state_data_capability *self, struct core_engine_core_engine *engine, struct faults *transport,
    uint64_t now, size_t *already_reported) {
    struct loader_transport callbacks = {transport, start, cancel};
    return loader_pump_ready(self, engine, callbacks, now, already_reported);
}
