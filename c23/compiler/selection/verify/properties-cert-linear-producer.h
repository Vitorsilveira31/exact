// contract/certify/src/lib.rs; caller owns all values in its session arena.
#ifndef EXACT_VERIFY_PROPERTIES_CERT_LINEAR_PRODUCER_H
#define EXACT_VERIFY_PROPERTIES_CERT_LINEAR_PRODUCER_H
#include "properties-cert-linear-actions.h"

struct property_cert_linear_certificate_list { struct property_certificate *at; uint32_t count, room; };
enum property_cert_linear_verdict_kind : uint8_t {
    PROPERTY_CERT_LINEAR_CHECKED, PROPERTY_CERT_LINEAR_UNKNOWN,
};
struct property_cert_linear_verdict {
    enum property_cert_linear_verdict_kind kind;
    struct property_cert_linear_certificate_list certificates;
    struct slice reason;
    uint64_t visited, steps_used;
    bool cached;
};

struct property_cert_linear_cache_entry {
    struct slice ir_digest, claim_digest;
    uint64_t step_limit;
    uint32_t checker_version;
    struct property_cert_linear_verdict verdict;
};
LIST(property_cert_linear_cache_entry_list, struct property_cert_linear_cache_entry);
struct property_cert_linear_session {
    struct property_cert_linear_cache_entry_list cache;
    uint64_t step_limit;
};

// Uses the existing syntax Debug serializer and SHA-256 implementation.
bool properties_cert_linear_identity(const struct ast_component *, const struct property_decl *,
                                     struct slice *ir_digest, struct slice *claim_digest);
bool properties_cert_linear_requires_discharged(const struct ast_component *,
                                                const struct ast_action *);
struct property_cert_linear_session properties_cert_linear_session_new(void);
struct property_cert_linear_session properties_cert_linear_session_with_step_limit(uint64_t);
struct property_cert_linear_verdict properties_cert_linear_certify(
    struct property_cert_linear_session *, const struct ast_component *, const struct property_decl *,
    struct slice_list capabilities);
struct property_cert_linear_verdict properties_cert_linear_certify_property(
    const struct ast_component *, const struct property_decl *, struct slice_list capabilities);
#endif
