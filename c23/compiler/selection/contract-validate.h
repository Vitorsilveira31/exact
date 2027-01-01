// contract/validate/src/{lib,dag}.rs
#ifndef EXACT_SELECTION_CONTRACT_VALIDATE_H
#define EXACT_SELECTION_CONTRACT_VALIDATE_H
#include "../driver/driver.h"

struct verify_program {
    struct ast_file file;
    struct expanded expanded;
    bool loaded;
};

struct verify_validation_report {
    uint32_t validated;
    uint32_t unknown;
    struct slice_list mismatches;
};

bool verify_program_load(struct slice app, struct verify_program *out);
struct verify_validation_report verify_plan_validate(const struct verify_program *program,
                                                     const struct plan *plan);
#endif
