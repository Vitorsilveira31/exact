// engine/core-engine/src/canonical.rs (LLP 1196 D1a).
#ifndef EXACT_CORE_ENGINE_VERIFY_ENGINE_STATE_H
#define EXACT_CORE_ENGINE_VERIFY_ENGINE_STATE_H
#include "core-engine.h"

// The outer CoreEngine projection around `verify_plan_state`.
bool verify_engine_state(const struct core_engine_core_engine *engine, struct builder *out,
                         struct slice *error);
#endif
