// motion/src/gesture/arena/mod.rs
#include "../motion.h"

static bool gesture_arena_require_live_pair(const struct gesture_arena *self, struct gesture_id a,
                                            struct gesture_id b, struct gesture_error *error);
static bool gesture_arena_validate_dependency_dag(const struct gesture_arena *self,
                                                  struct gesture_error *error);

// mod.rs:497-534
bool gesture_arena_register_photo_pair(struct gesture_arena *self, uint64_t node, struct gesture_spec pan,
                                       enum scroll_policy scroll, bool clipped,
                                       struct gesture_id_gesture_id_gesture_id_option_triple *out,
                                       struct gesture_error *error) {
    struct gesture_spec specs[] = {pan, gesture_spec_pinch(), gesture_spec_rotate()};
    uint32_t count = clipped ? 2 : 3;
    struct gesture_id_list ids = {};
    for (uint32_t i = 0; i < count; i++) {
        struct gesture_id id = {};
        bool joined = gesture_arena_register(self, node, specs[i], scroll, &id, error);
        if (joined) {
            PUSH(&ids, id);
            for (uint32_t j = 0; joined && j + 1 < ids.count; j++)
                joined = gesture_arena_add_relation(
                    self, (struct relation){RELATION_SIMULTANEOUS, .simultaneous = {ids.at[j], id}}, error);
        }
        if (!joined) {
            EACH (other, ids)
                gesture_arena_unregister(self, *other, gesture_arena_now(self));
            return false;
        }
    }
    EACH (id, ids)
        gesture_id_recognizer_map_get(self->recognizers, *id)->photo_handle = clipped;
    *out = (struct gesture_id_gesture_id_gesture_id_option_triple){
        ids.at[0], ids.at[1],
        ids.count > 2 ? (struct gesture_id_option){true, ids.at[2]} : (struct gesture_id_option){}};
    return true;
}

// mod.rs:537-584
struct gesture_event_list gesture_arena_unregister(struct gesture_arena *self, struct gesture_id id,
                                                   double now_s) {
    struct gesture_event_list out = {};
    struct recognizer rec = {};
    if (gesture_id_recognizer_map_remove(&self->recognizers, id, &rec)) {
        struct gesture_id_list *ids = u64_gesture_id_list_map_get(self->by_node, rec.node);
        if (ids) {
            for (uint32_t i = 0; i < ids->count; i++) {
                if (ids->at[i].value == id.value) {
                    REMOVE(ids, i, 1);
                    break;
                }
            }
            if (!ids->count)
                u64_gesture_id_list_map_remove(&self->by_node, rec.node, nullptr);
        }
        gesture_arena_untrack_timed(self, id);
        if (self->require_failure.count)
            self->needs_reset_check = true;
        if (rec_state_is_active(rec.state)) {
            struct gesture_payload payload =
                rec.last_payload.some ? rec.last_payload.value : recognizer_current_payload(&rec, now_s);
            struct gesture_event cancelled = {.gesture_id = id,
                                              .node = rec.node,
                                              .kind = GESTURE_EVENT_KIND_CANCELLED,
                                              .time_s = now_s,
                                              .payload = payload};
            PUSH(&out, cancelled);
        }
    }
    EACH (c, self->contacts)
        RETAIN(g, &c->value.candidates, g->value != id.value);
    RETAIN(p, &self->simultaneous, p->first.value != id.value && p->second.value != id.value);
    RETAIN(p, &self->exclusive, p->first.value != id.value && p->second.value != id.value);
    RETAIN(s, &self->sequences, s->first.value != id.value && s->second.value != id.value);
    if (self->require_failure.count) {
        struct gesture_id_list waiters = {};
        EACH (p, self->require_failure)
            if (p->second.value == id.value)
                PUSH(&waiters, p->first);
        RETAIN(p, &self->require_failure, p->first.value != id.value && p->second.value != id.value);
        EACH (w, waiters)
            gesture_arena_try_flush_pending(self, *w, now_s, &out);
    }
    return out;
}

// mod.rs:587-661
bool gesture_arena_add_relation(struct gesture_arena *self, struct relation relation,
                                struct gesture_error *error) {
    switch (relation.kind) {
    case RELATION_SIMULTANEOUS: {
        struct gesture_id a = relation.simultaneous.first, b = relation.simultaneous.second;
        if (!gesture_arena_require_live_pair(self, a, b, error))
            return false;
        if (gesture_id_gesture_id_pair_set_has(self->exclusive, (struct gesture_id_gesture_id_pair){a, b})
            || gesture_id_gesture_id_pair_set_has(self->exclusive,
                                                  (struct gesture_id_gesture_id_pair){b, a})) {
            *error = (struct gesture_error){
                GESTURE_ERROR_CONFLICTING_RELATION,
                .conflicting_relation = TEXT("Simultaneous contradicts an existing Exclusive relation")};
            return false;
        }
        gesture_id_gesture_id_pair_set_add(&self->simultaneous, arena_ordered_pair(a, b));
        break;
    }
    case RELATION_EXCLUSIVE: {
        struct gesture_id winner = relation.exclusive.winner, loser = relation.exclusive.loser;
        if (!gesture_arena_require_live_pair(self, winner, loser, error))
            return false;
        if (gesture_id_gesture_id_pair_set_has(self->simultaneous, arena_ordered_pair(winner, loser))) {
            *error = (struct gesture_error){
                GESTURE_ERROR_CONFLICTING_RELATION,
                .conflicting_relation = TEXT("Exclusive contradicts an existing Simultaneous relation")};
            return false;
        }
        if (gesture_id_gesture_id_pair_set_has(self->exclusive,
                                               (struct gesture_id_gesture_id_pair){loser, winner})) {
            *error = (struct gesture_error){GESTURE_ERROR_CONFLICTING_RELATION,
                                            .conflicting_relation =
                                                TEXT("opposite Exclusive relation already registered")};
            return false;
        }
        gesture_id_gesture_id_pair_set_add(&self->exclusive,
                                           (struct gesture_id_gesture_id_pair){winner, loser});
        break;
    }
    case RELATION_SEQUENCE: {
        struct gesture_id first = relation.sequence.first, second = relation.sequence.second;
        struct sequence_mode mode = relation.sequence.mode;
        if (!gesture_arena_require_live_pair(self, first, second, error))
            return false;
        if (mode.kind == SEQUENCE_MODE_ON_FIRST_ENDED) {
            double max_gap_s = mode.on_first_ended.max_gap_s;
            if (!isfinite(max_gap_s) || max_gap_s <= 0.0) {
                *error = (struct gesture_error){
                    GESTURE_ERROR_INVALID_SPEC,
                    .invalid_spec = TEXT("Sequence OnFirstEnded max_gap_s must be finite > 0")};
                return false;
            }
        }
        EACH (p, self->require_failure)
            if (p->first.value == first.value && p->second.value == second.value) {
                *error = (struct gesture_error){GESTURE_ERROR_CYCLIC_RELATION};
                return false;
            }
        struct sequence_edge edge = {first, second, mode, false, {}};
        PUSH(&self->sequences, edge);
        if (!gesture_arena_validate_dependency_dag(self, error)) {
            POP(&self->sequences);
            return false;
        }
        break;
    }
    case RELATION_REQUIRE_FAILURE: {
        struct gesture_id waiter = relation.require_failure.waiter,
                          dependency = relation.require_failure.dependency;
        if (!gesture_arena_require_live_pair(self, waiter, dependency, error))
            return false;
        EACH (s, self->sequences)
            if (s->first.value == waiter.value && s->second.value == dependency.value) {
                *error = (struct gesture_error){GESTURE_ERROR_CYCLIC_RELATION};
                return false;
            }
        struct gesture_id_gesture_id_pair pair = {waiter, dependency};
        PUSH(&self->require_failure, pair);
        if (!gesture_arena_validate_dependency_dag(self, error)) {
            POP(&self->require_failure);
            return false;
        }
        break;
    }
    }
    return true;
}

// mod.rs:663-673
static bool gesture_arena_require_live_pair(const struct gesture_arena *self, struct gesture_id a,
                                            struct gesture_id b, struct gesture_error *error) {
    if (a.value == b.value) {
        *error =
            (struct gesture_error){GESTURE_ERROR_CONFLICTING_RELATION,
                                   .conflicting_relation = TEXT("self-referential relation is forbidden")};
        return false;
    }
    if (!gesture_id_recognizer_map_has(self->recognizers, a)
        || !gesture_id_recognizer_map_has(self->recognizers, b)) {
        *error = (struct gesture_error){GESTURE_ERROR_UNKNOWN_GESTURE};
        return false;
    }
    return true;
}

// Depth-first walk from `u` over the dependency edges, in the order the Rust builds them: the Sequence seconds of
// `u` first, then the RequireFailure waiters of `u`. `visiting` holds the nodes on the path, `done` the finished
// nodes with their depths in `depths`.
static bool dependency_visit(const struct gesture_arena *self, struct gesture_id u,
                             struct gesture_id_list *visiting, struct gesture_id_list *done,
                             struct size_list *depths, size_t *depth, struct gesture_error *error) {
    for (uint32_t i = 0; i < visiting->count; i++) {
        if (visiting->at[i].value == u.value) {
            *error = (struct gesture_error){GESTURE_ERROR_CYCLIC_RELATION};
            return false;
        }
    }
    for (uint32_t i = 0; i < done->count; i++) {
        if (done->at[i].value == u.value) {
            *depth = depths->at[i];
            return true;
        }
    }
    PUSH(visiting, u);
    size_t max_child = 0;
    for (uint32_t i = 0; i < self->sequences.count; i++) {
        if (self->sequences.at[i].first.value != u.value)
            continue;
        size_t child = 0;
        if (!dependency_visit(self, self->sequences.at[i].second, visiting, done, depths, &child, error))
            return false;
        if (child + 1 > MAX_COMBINATOR_DEPTH) {
            *error = (struct gesture_error){GESTURE_ERROR_DEPTH_EXCEEDED};
            return false;
        }
        max_child = max_child > child + 1 ? max_child : child + 1;
    }
    for (uint32_t i = 0; i < self->require_failure.count; i++) {
        if (self->require_failure.at[i].second.value != u.value)
            continue;
        size_t child = 0;
        if (!dependency_visit(self, self->require_failure.at[i].first, visiting, done, depths, &child, error))
            return false;
        if (child + 1 > MAX_COMBINATOR_DEPTH) {
            *error = (struct gesture_error){GESTURE_ERROR_DEPTH_EXCEEDED};
            return false;
        }
        max_child = max_child > child + 1 ? max_child : child + 1;
    }
    POP(visiting);
    PUSH(done, u);
    PUSH(depths, max_child);
    *depth = max_child;
    return true;
}

// mod.rs:675-720
static bool gesture_arena_validate_dependency_dag(const struct gesture_arena *self,
                                                  struct gesture_error *error) {
    // Unified directed dependency graph:
    // Sequence(first, second) -> edge first -> second
    // RequireFailure(waiter, dep) -> edge dep -> waiter
    struct gesture_id_list visiting = {}, done = {};
    struct size_list depths = {};
    EACH (entry, self->recognizers) {
        size_t depth = 0;
        if (!dependency_visit(self, entry->key, &visiting, &done, &depths, &depth, error))
            return false;
    }
    return true;
}

// mod.rs:752-754
double gesture_arena_now(const struct gesture_arena *self) {
    return self->last_time_s;
}

// mod.rs:997-1003
struct gesture_id_gesture_id_pair arena_ordered_pair(struct gesture_id a, struct gesture_id b) {
    if (a.value <= b.value)
        return (struct gesture_id_gesture_id_pair){a, b};
    return (struct gesture_id_gesture_id_pair){b, a};
}
