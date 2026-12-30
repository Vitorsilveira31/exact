// contract/cli/src/native.rs
#include "driver.h"

// native.rs:86-86
// The platforms a hatch word may name (LLP 1075.003.000.001 §5). Its members are those of
// `exact_plan::page::PLATFORMS`, since a constant cannot take the value of another.
static const struct slice HATCH_PLATFORMS_1[] = {
    TEXT("ios"), TEXT("tvos"), TEXT("macos"), TEXT("web"), TEXT("linux"), TEXT("windows"), TEXT("android"),
};
const struct slice_list HATCH_PLATFORMS = {(void *)HATCH_PLATFORMS_1, 7, 0};
