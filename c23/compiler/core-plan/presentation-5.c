// engine/core-plan/src/presentation.rs
#include "core-plan.h"

static bool presentation_fits_document(const struct plan *plan, const struct nodes_row *node);

// presentation.rs:950-953
// Whether an `iframe` takes the height of its document, with `frame-sizing="content-height"`.
// No build calls it: the declaration keeps it static, so the unused warning is silenced here.
[[maybe_unused]] static bool presentation_fits_document(const struct plan *plan,
                                                        const struct nodes_row *node) {
    struct dataset_key_option sizing = presentation_dataset_key(
        plan, node, TEXT("exact-frame-sizing"), (struct slice_option){true, TEXT("content-height")});
    return sizing.some && sizing.value == DATASET_KEY_PRESENT;
}

// presentation.rs:1155-1158
bool presentation_swipes(struct slice spec) {
    struct slice_list clauses = slice_split(spec, TEXT(";"));
    EACH (clause, clauses)
        if (slice_starts(slice_trim_start(*clause), TEXT("swipe")))
            return true;
    return false;
}
