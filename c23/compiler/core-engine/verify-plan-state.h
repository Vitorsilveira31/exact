// engine/core-plan/src/state/hooks.rs:1023-1136
#ifndef EXACT_CORE_ENGINE_VERIFY_PLAN_STATE_H
#define EXACT_CORE_ENGINE_VERIFY_PLAN_STATE_H
#include "core-engine.h"

bool verify_plan_state_prefix(const struct core_engine_core_engine *engine, struct builder *out,
                              struct slice *error);
bool verify_plan_state_data(const struct core_engine_core_engine *engine, struct builder *out,
                            struct slice *error);
#endif
