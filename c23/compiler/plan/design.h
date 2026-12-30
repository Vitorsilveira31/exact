// plan/src/lib.rs and plan/build/codec.rs
#ifndef COMPILER_PLAN_DESIGN_H
#define COMPILER_PLAN_DESIGN_H
#include "plan.h"

#if EXACT_ENGINE_DEVELOPMENT
struct plan *plan_with_design(const struct plan *self, struct plan *next);
struct u8_list plan_structure_parts(const struct plan *self, bool **values);
#endif
#endif
