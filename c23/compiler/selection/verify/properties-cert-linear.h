// contract/certify/src/farkas.rs; contract/certify/src/vc.rs; caller owns all values in its session arena.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_LINEAR_H
#define EXACT_VERIFY_PROPERTIES_CERT_LINEAR_H
#include "properties-cert.h"

struct property_cert_linear_row {
    struct property_cert_ineq inequality;
    struct property_cert_weight_list witness;
};
LIST(property_cert_linear_row_list, struct property_cert_linear_row);

struct property_cert_linear_budget { uint64_t visited, remaining; };

// Returns a positive-weight Farkas witness, or an empty list if no witness was found or
// the original Rust combination budget was exhausted.
struct property_cert_weight_list properties_cert_linear_solve(
    const struct property_cert_ineq_list *, struct property_cert_linear_budget *);

// Exact integer bounds inferred from one-variable inequalities. Missing endpoints are false.
struct property_cert_linear_bounds {
    bool has_lo, has_hi;
    __int128 lo, hi;
};
struct property_cert_linear_bounds properties_cert_linear_infer_bounds(
    const struct property_cert_ineq_list *, struct slice variable);
#endif
