// contract/lower/src/termination/coverage.rs
#include "../lower.h"

// coverage.rs:30-50
// coverage.rs:11 (NAMES, built by body_kinds! at coverage.rs:30-50), one name per Kind in order
static const struct slice COVERAGE_NAMES_1[] = {
    TEXT("actions"),
    TEXT("derives"),
    TEXT("render bindings"),
    TEXT("render regions"),
    TEXT("render keys"),
    TEXT("handlers"),
    TEXT("arguments"),
    TEXT("timer expressions"),
    TEXT("timer delays"),
    TEXT("sequence expressions"),
    TEXT("surface arguments"),
    TEXT("route guards"),
    TEXT("state initializers"),
    TEXT("page expressions"),
    TEXT("resources"),
    TEXT("function bodies"),
};
const struct slice_list COVERAGE_NAMES = {(void *)COVERAGE_NAMES_1, 16, 0};
