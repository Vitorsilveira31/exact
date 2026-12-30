// Constants of files that have no other C of their own.
#include "analyze.h"

// contract/analyze/src/footprint.rs
static const struct slice FOOTPRINT_NAV_VERBS_1[] = {
    TEXT("go"), TEXT("push"), TEXT("pop"), TEXT("back"), TEXT("open"), TEXT("replace"), TEXT("select"),
};
const struct slice_list FOOTPRINT_NAV_VERBS = {(void *)FOOTPRINT_NAV_VERBS_1, 7, 0};
