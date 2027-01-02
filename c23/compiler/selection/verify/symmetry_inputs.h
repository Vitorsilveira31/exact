// session/verify/src/lib.rs and walk.rs: symmetry inputs.
#ifndef EXACT_SELECTION_VERIFY_SYMMETRY_INPUTS_H
#define EXACT_SELECTION_VERIFY_SYMMETRY_INPUTS_H
#include "symmetry.h"
#include "../../core-plan/core-plan.h"

struct verify_symmetry_id_slot {
    struct slice slot;
    struct slice entity;
};
struct verify_symmetry_id_slot_list {
    struct verify_symmetry_id_slot *at;
    uint32_t count, room;
};

struct verify_symmetry_inputs {
    struct verify_symmetry_report report;
    struct verify_symmetry_id_slot_list id_slots;
};

struct verify_symmetry_observed_write {
    struct slice slot;
    struct slice value;
};
struct verify_symmetry_observed_write_list {
    struct verify_symmetry_observed_write *at;
    uint32_t count, room;
};

// Reproduces verify::run's plan-derived guards and collect_id_slots(file).
struct verify_symmetry_inputs verify_symmetry_inputs_make(const struct ast_file *file,
                                                          const struct plan *plan);

// Reproduces walk::orbit_state_for for one observed state write. ID tags come
// only from the explicit Expr::Typed state type collected above.
bool verify_symmetry_observed_write_value(const struct verify_symmetry_inputs *inputs,
                                          struct verify_symmetry_observed_write write,
                                          struct verify_orbit_value *out);

// Mirrors walk::orbit_state_for: sorted final writes become slots; URL
// parameters, requests, and world events are empty in that Rust function.
struct verify_orbit_state verify_symmetry_orbit_state_from_writes(
    const struct verify_symmetry_inputs *inputs,
    struct verify_symmetry_observed_write_list writes);
#endif
