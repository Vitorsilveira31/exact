// contract/validate/src/{lib,dag}.rs; LLP 1196 D5a.
#ifndef EXACT_SELECTION_VERIFY_LOWERING_H
#define EXACT_SELECTION_VERIFY_LOWERING_H

#include "../../driver/driver.h"

struct verify_lowering_report {
    uint32_t validated;
    uint32_t unknown;
    struct slice_list mismatches;
    struct slice_list unknowns;
};

struct verify_lowering_report verify_lowering_validate(const struct ast_file *file,
                                                       const struct expanded *expanded,
                                                       const struct plan *plan);

#endif
