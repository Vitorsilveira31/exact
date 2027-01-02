// contract/certify-validator/src/lib.rs; caller owns all values in its session arena.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_H
#define EXACT_VERIFY_PROPERTIES_CERT_H
#include "../../syntax/syntax.h"

#define PROPERTY_CERT_SAFE_INT_MAX (((__int128)1 << 53) - 1)
#define PROPERTY_CERT_SAFE_INT_MIN (-PROPERTY_CERT_SAFE_INT_MAX)

enum property_cert_node_kind : uint8_t {
    PROPERTY_CERT_FARKAS, PROPERTY_CERT_EQUALITY, PROPERTY_CERT_BOOL_CONTRADICTION,
    PROPERTY_CERT_SAFE_ARITH, PROPERTY_CERT_CASE_SPLIT, PROPERTY_CERT_FRAME_ONLY_WRITES,
};
enum property_cert_arith_kind : uint8_t {
    PROPERTY_CERT_ADD, PROPERTY_CERT_SUB, PROPERTY_CERT_MUL_CONST,
};
enum property_cert_split_kind : uint8_t {
    PROPERTY_CERT_SPLIT_BOOL, PROPERTY_CERT_SPLIT_ENUM_TAG, PROPERTY_CERT_SPLIT_INT_ORDER,
};
struct property_cert_domain { struct slice name; bool finite, integral, has_bounds; __int128 lo, hi; };
struct property_cert_term { struct slice name; __int128 coefficient; };
LIST(property_cert_term_list, struct property_cert_term);
struct property_cert_ineq { struct property_cert_term_list terms; __int128 rhs; };
LIST(property_cert_ineq_list, struct property_cert_ineq);
struct property_cert_weight { uint32_t premise; unsigned __int128 weight; };
LIST(property_cert_weight_list, struct property_cert_weight);
struct property_cert_arith {
    enum property_cert_arith_kind op;
    struct slice lhs_var;
    struct slice_option rhs_var;
    __int128 lhs_lo, lhs_hi, rhs_lo, rhs_hi, out_lo, out_hi, multiplier;
};
LIST(property_cert_arith_list, struct property_cert_arith);
struct property_cert_branch { struct slice label; struct property_cert_node *proof; };
LIST(property_cert_branch_list, struct property_cert_branch);
struct property_cert_domain_list { struct property_cert_domain *at; uint32_t count, room; };
struct property_cert_bool { struct slice name; bool value; };
LIST(property_cert_bool_list, struct property_cert_bool);
struct property_cert_eq { struct slice a, b; };
LIST(property_cert_eq_list, struct property_cert_eq);
struct property_cert_node {
    enum property_cert_node_kind kind;
    union {
        struct property_cert_weight_list farkas;
        struct { struct slice a, b; } equality;
        struct slice bool_contradiction;
        struct { struct property_cert_arith_list checks; struct property_cert_node *inner; } safe_arith;
        struct { enum property_cert_split_kind kind; struct slice left, right; struct slice_list variants; struct property_cert_branch_list branches; } split;
        struct { struct slice_list allowed, writes; } frame;
    };
};
struct property_certificate {
    struct slice obligation, ir_digest, claim_digest;
    uint64_t step_limit;
    uint32_t checker_version;
    struct property_cert_domain_list domains;
    struct property_cert_ineq_list base_ineqs;
    struct property_cert_bool_list base_bools;
    struct property_cert_eq_list base_eqs, base_neqs;
    struct property_cert_node root;
};
struct property_cert_validated { struct slice obligation; uint64_t steps_checked; };
bool properties_cert_validate(const struct property_certificate *, struct property_cert_validated *, struct slice *error);
#endif
