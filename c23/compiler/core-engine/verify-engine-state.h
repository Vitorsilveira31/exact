// engine/core-engine/src/canonical.rs (LLP 1196 D1a).
#ifndef EXACT_CORE_ENGINE_VERIFY_ENGINE_STATE_H
#define EXACT_CORE_ENGINE_VERIFY_ENGINE_STATE_H
#include "core-engine.h"

enum verify_projection_status : uint8_t {
    VERIFY_PROJECTION_COMPLETE,
    VERIFY_PROJECTION_DEGRADED,
    VERIFY_PROJECTION_ERROR,
};

enum verify_projection_opaque_field : uint8_t {
    VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE,
};
LIST(verify_projection_opaque_fields, enum verify_projection_opaque_field);

struct verify_projection_result {
    enum verify_projection_status status;
    struct verify_projection_opaque_fields opaque;
    struct slice error;
    uint64_t work_items;
};

// COMPLETE has no omitted fields. DEGRADED lists every known opaque field and is not exhaustive
// evidence. ERROR carries a reason. The caller must preserve and handle all three statuses.
// `out` receives canonical bytes only for COMPLETE or DEGRADED; ERROR leaves it unchanged.
struct verify_projection_result
verify_engine_state(const struct core_engine_core_engine *engine, struct builder *out);
#endif
