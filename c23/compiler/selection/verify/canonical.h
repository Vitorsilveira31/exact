// session/verify/src/canonical.rs (LLP 1196 D1a).
#ifndef EXACT_SELECTION_VERIFY_CANONICAL_H
#define EXACT_SELECTION_VERIFY_CANONICAL_H
#include "../../core-engine/verify-engine-state.h"

struct verify_canonical_metrics {
    uint64_t boundary_violations;
    uint64_t work_items;
};

// Counts the two quiescent-boundary violations represented by CoreEngine::canonical.
uint64_t verify_canonical_engine_boundary_violations(
    const struct core_engine_core_engine *engine);
// Mirrors the production work-item accounting in CoreEngine::canonical and Session::canonical_encode.
bool verify_canonical_engine_metrics(const struct core_engine_core_engine *engine,
                                     struct verify_canonical_metrics *out,
                                     struct slice *error);

// `core_bytes` come directly from verify_engine_state. The provider suffix is
// part of canonical identity; no CLI envelope is included in `bytes`.
struct verify_canonical_state {
    enum verify_projection_status status;
    struct verify_projection_opaque_fields opaque;
    struct slice error;
    struct slice bytes;
    struct u8_x32 digest;
    uint64_t boundary_violations;
    uint64_t work_items;
    uint64_t work_bytes;
};

struct verify_canonical_state verify_canonical_state_from_core(
    const struct core_engine_core_engine *engine, struct verify_projection_result projection,
    struct slice core_bytes, bool provider_present,
    struct slice provider_key, bool force_hash_collision);

struct verify_canonical_entry {
    struct verify_canonical_state state;
    uint32_t index;
};
LIST(verify_canonical_entry_list, struct verify_canonical_entry);

struct verify_canonical_index {
    struct verify_canonical_entry_list entries;
    uint64_t merges;
    uint64_t collisions;
};

// True iff an identical byte sequence already exists; `existing` is then set.
bool verify_canonical_index_visit(struct verify_canonical_index *self,
                                  struct verify_canonical_state state, uint32_t index,
                                  uint32_t *existing);
uint64_t verify_canonical_index_merges(const struct verify_canonical_index *self);
uint64_t verify_canonical_index_collisions(const struct verify_canonical_index *self);

#endif
