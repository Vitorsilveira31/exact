// contract/certify/src/vc.rs; caller owns all values in its session arena.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_LINEAR_STATE_H
#define EXACT_VERIFY_PROPERTIES_CERT_LINEAR_STATE_H
#include "properties-cert-linear.h"

enum property_cert_linear_value_kind : uint8_t {
    PROPERTY_CERT_LINEAR_INT, PROPERTY_CERT_LINEAR_BOOL, PROPERTY_CERT_LINEAR_SYM,
};
struct property_cert_linear_form { struct property_cert_term_list terms; __int128 constant; };
struct property_cert_linear_value {
    enum property_cert_linear_value_kind kind;
    union {
        struct property_cert_linear_form integer;
        struct { struct slice variable; bool polarity, literal; } boolean;
        struct slice symbol;
    };
};
struct property_cert_linear_binding { struct slice name; struct property_cert_linear_value value; };
LIST(property_cert_linear_binding_list, struct property_cert_linear_binding);
struct property_cert_linear_state {
    struct property_cert_domain_list domains;
    struct property_cert_ineq_list ineqs;
    struct property_cert_bool_list bools;
    struct property_cert_eq_list eqs, neqs;
    struct property_cert_arith_list safe_checks;
    struct property_cert_linear_binding_list slots;
};
struct property_cert_linear_env { struct property_cert_linear_binding_list values; };
struct property_cert_linear_state properties_cert_linear_fork(const struct property_cert_linear_state *);
struct property_cert_linear_value_result { bool ok; struct property_cert_linear_value value; struct slice error; };

bool properties_cert_linear_supported(const struct expr *, uint64_t *visited, struct slice *error);
bool properties_cert_linear_eval(struct property_cert_linear_state *, const struct expr *,
                                 const struct property_cert_linear_env *,
                                 struct property_cert_linear_budget *,
                                 struct property_cert_linear_value *, struct slice *error);
bool properties_cert_linear_assume(struct property_cert_linear_state *, const struct expr *,
                                   const struct property_cert_linear_env *, bool negated,
                                   struct property_cert_linear_budget *, struct slice *error);
bool properties_cert_linear_prove(const struct property_cert_linear_state *, const struct expr *,
                                  const struct property_cert_linear_env *, struct slice obligation,
                                  struct slice ir_digest, struct slice claim_digest,
                                  uint64_t step_limit, uint32_t checker_version,
                                  struct property_cert_linear_budget *,
                                  struct property_certificate *, struct slice *error);
#endif
