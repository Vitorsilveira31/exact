// session/verify/src/failure_view.rs.
#ifndef EXACT_SELECTION_VERIFY_FAILURE_VIEW_H
#define EXACT_SELECTION_VERIFY_FAILURE_VIEW_H
#include "../../plan/plan.h"
#include "../../core-engine/core-engine.h"

enum verify_failure_target_kind : uint8_t {
    VERIFY_FAILURE_TARGET_RESOURCE,
    VERIFY_FAILURE_TARGET_TAIL,
    VERIFY_FAILURE_TARGET_MUTATION,
};

struct verify_failure_target {
    enum verify_failure_target_kind kind;
    uint64_t index;
};

struct verify_failure_target_option {
    bool some;
    struct verify_failure_target value;
};

struct verify_failure_target_option verify_failure_target_of(const struct plan *plan,
                                                             struct slice name);
struct verify_failure_target verify_failure_target_at_release(
    struct verify_failure_target target, struct core_engine_core_engine *engine,
    struct slice name);
bool verify_failure_target_guards(struct verify_failure_target target, enum opcode op,
                                  uint64_t index);
bool verify_failure_read(struct core_engine_core_engine *engine,
                         struct verify_failure_target target, bool *read,
                         struct slice *error);
struct slice_option verify_failure_witness(const struct plan *plan,
                                           struct verify_failure_target target);
#endif
