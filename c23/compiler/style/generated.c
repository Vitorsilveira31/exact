// kernel/style/src/generated.rs
#include "style.h"

// generated.rs:23-25
struct u8_option storage_safe_area_bits(struct slice text) {
    struct ignore_option ignore = ignore_from_plan(slice_trim_of(text, TEXT(" \t\n\f\r")));
    if (!ignore.some)
        return (struct u8_option){};
    return (struct u8_option){.some = true, .value = (uint8_t)ignore_bits(ignore.value)};
}
