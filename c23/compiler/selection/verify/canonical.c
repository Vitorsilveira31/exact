// session/verify/src/canonical.rs (LLP 1196 D1a).
#include "canonical.h"
#include "../../core-engine/development-state.h"
#include "../../core-engine/publisher.h"
#include "../../base/outside.h"

static void verify_canonical_put_u64(struct builder *out, uint64_t value) {
    uint8_t bytes[8];
    for (uint32_t i = 0; i < sizeof bytes; i++)
        bytes[i] = (uint8_t)(value >> (i * 8));
    put(out, (struct slice){(const char *)bytes, sizeof bytes});
}

uint64_t verify_canonical_engine_boundary_violations(
    const struct core_engine_core_engine *engine) {
    if (!engine) return 0;
    uint64_t violations = engine->queue.count ? 1 : 0;
#if EXACT_NATIVE
    if (engine->view.scene.out.some && engine->view.scene.out.value.third.some)
        violations++;
#else
    if (publisher_canonical_stamp(&engine->view.scene).second) violations++;
#endif
    return violations;
}

bool verify_canonical_engine_metrics(const struct core_engine_core_engine *engine,
                                     struct verify_canonical_metrics *out,
                                     struct slice *error) {
    if (!engine || !out) {
        if (error) *error = TEXT("missing engine or canonical metrics output");
        return false;
    }
    uint64_t work_items = 1;
    if (engine->session.some) {
        struct state_session *session = (struct state_session *)&engine->session.value;
        struct state_state *state = mounted_state_as_ref(&session->state);
        if (!state || !engine->plan) {
            if (error) *error = TEXT("exact-state work accounting has no mounted state or plan");
            return false;
        }
        const struct plan *plan = engine->plan;
        work_items += plan->slots.count;
        if (state_session_data((struct state_session *)session))
            work_items += (uint64_t)plan->resources.count + plan->mutations.count;

        struct reader_projection reader = state_session_reader(session);
        struct text_node_slot_id_list_pair_core_fault_result_list preorder =
            reader_projection_preorder(&reader, engine->view.sites.roots);
        EACH (row, preorder) {
            if (!row->ok) {
                if (error) *error = TEXT("exact-state work accounting found a stale scene slot");
                return false;
            }
            work_items++;
        }
    }
    *out = (struct verify_canonical_metrics){
        .boundary_violations = verify_canonical_engine_boundary_violations(engine),
        .work_items = work_items,
    };
    return true;
}

struct verify_canonical_state verify_canonical_state_from_core(
    const struct core_engine_core_engine *engine, struct verify_projection_result projection,
    struct slice core_bytes, bool provider_present,
    struct slice provider_key, bool force_hash_collision) {
    struct verify_canonical_state state = {
        .status = projection.status,
        .opaque = projection.opaque,
        .error = projection.error,
    };
    state.boundary_violations = verify_canonical_engine_boundary_violations(engine);
    struct verify_canonical_metrics metrics = {};
    struct slice metrics_error = {};
    if (!verify_canonical_engine_metrics(engine, &metrics, &metrics_error)) {
        if (state.status != VERIFY_PROJECTION_ERROR) {
            state.status = VERIFY_PROJECTION_ERROR;
            state.error = metrics_error;
        }
        return state;
    }
    state.boundary_violations = metrics.boundary_violations;
    state.work_items = metrics.work_items;
    if (projection.status == VERIFY_PROJECTION_ERROR) return state;

    struct builder bytes = {};
    put(&bytes, core_bytes);
    put_byte(&bytes, provider_present ? 1 : 0);
    if (provider_present) {
        verify_canonical_put_u64(&bytes, provider_key.length);
        put(&bytes, provider_key);
    }
    state.bytes = built(&bytes);
    state.work_bytes = state.bytes.length;
    state.digest = force_hash_collision ? (struct u8_x32){} : sha256(state.bytes);
    return state;
}

bool verify_canonical_index_visit(struct verify_canonical_index *self,
                                  struct verify_canonical_state state, uint32_t index,
                                  uint32_t *existing) {
    EACH (entry, self->entries) {
        if (!u8_x32_equal(&entry->state.digest, &state.digest)) continue;
        if (slice_equal(entry->state.bytes, state.bytes)) {
            self->merges++;
            *existing = entry->index;
            return true;
        }
        self->collisions++;
    }
    PUSH(&self->entries, ((struct verify_canonical_entry){state, index}));
    return false;
}

uint64_t verify_canonical_index_merges(const struct verify_canonical_index *self) {
    return self->merges;
}

uint64_t verify_canonical_index_collisions(const struct verify_canonical_index *self) {
    return self->collisions;
}
