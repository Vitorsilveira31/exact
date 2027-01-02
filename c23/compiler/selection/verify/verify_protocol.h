// session/verify/src/lib.rs: reached-package discovery and D4 protocol coverage.
#ifndef EXACT_VERIFY_PROTOCOL_H
#define EXACT_VERIFY_PROTOCOL_H

#include "../contract-test.h"

enum verify_protocol_binding {
    VERIFY_PROTOCOL_DOUBLE,
    VERIFY_PROTOCOL_FIXTURE,
    VERIFY_PROTOCOL_REAL,
};

struct verify_protocol_model {
    struct slice package_id;
    struct slice version;
    enum verify_protocol_binding binding;
};
typedef struct verify_protocol_model_list {
    struct verify_protocol_model *at;
    size_t count;
    size_t capacity;
} verify_protocol_model_list;

struct verify_protocol_coverage {
    struct slice_list assumptions;
    struct slice_list unmodeled_packages;
    bool coverage_complete;
};

struct slice_list verify_protocol_reached_packages(const struct plan *plan,
                                                   const struct ast_file *file,
                                                   struct slice_list *world_lines);
struct verify_protocol_coverage verify_protocol_evaluate(
    const struct slice_list *reached_packages, const verify_protocol_model_list *modeled);
struct slice_list verify_protocol_receipt_lines(const struct verify_protocol_coverage *coverage);
struct json verify_protocol_claim(const struct verify_protocol_coverage *coverage);

#endif
