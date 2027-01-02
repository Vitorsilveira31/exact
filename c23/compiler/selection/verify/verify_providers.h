// session/verify/src/lib.rs::walked and session/src/startup.rs::SuitePlan::module_worker
#ifndef EXACT_SELECTION_VERIFY_PROVIDERS_H
#define EXACT_SELECTION_VERIFY_PROVIDERS_H

#include "../verify-world.h"
#include "../../plan/plan.h"
#include "verify_process.h"
#include <stddef.h>

enum verify_world_provider_kind : uint8_t {
    VERIFY_WORLD_PROVIDER_NONE,
    VERIFY_WORLD_PROVIDER_ANSWERS,
    VERIFY_WORLD_PROVIDER_PROCESS,
    VERIFY_WORLD_PROVIDER_PROCESS_MODULE_ABSENT,
    VERIFY_WORLD_PROVIDER_PROCESS_BUILD_REFUSED,
    VERIFY_WORLD_PROVIDER_PROCESS_START_REFUSED,
    VERIFY_WORLD_PROVIDER_SCRIPT_UNAVAILABLE,
    VERIFY_WORLD_PROVIDER_SELECTION_REFUSED,
};

struct verify_world_provider_options {
    struct slice app;
    const struct plan *plan;
    bool built_host;
    // Context ownership transfers to the world only after successful creation.
    const struct verify_world_carrier *answers;
    // Optional already-prepared process callbacks. If absent, the app carrier is built.
    const struct verify_world_carrier *process;
    // Exact checkout root passed to the built carrier implementation.
    struct slice checkout;
};

// Selects the provider in Rust's order and creates a session-owned World.
// A selected TypeScript module or an absent/failed Process provider is a refusal.
bool verify_world_provider_new(const struct verify_world_provider_options *options,
                               struct verify_world **out,
                               enum verify_world_provider_kind *kind,
                               struct slice *error);

#endif
