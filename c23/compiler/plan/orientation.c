// plan/src/orientation.rs
#include "plan.h"

static const struct slice ORIENTATION_WORDS_1[] = {
    TEXT("portrait"),          TEXT("landscape"),
    TEXT("portrait-primary"),  TEXT("portrait-secondary"),
    TEXT("landscape-primary"), TEXT("landscape-secondary"),
    TEXT("natural"),           TEXT("any"),
    TEXT("current"),           TEXT("none"),
};
const struct slice_list ORIENTATION_WORDS = {(void *)ORIENTATION_WORDS_1, 10, 0};
static const struct slice ORIENTATIONS_1[] = {
    TEXT("portrait-primary"),
    TEXT("portrait-secondary"),
    TEXT("landscape-primary"),
    TEXT("landscape-secondary"),
};
static const struct slice_list ORIENTATIONS = {(void *)ORIENTATIONS_1, 4, 0};

// orientation.rs:25-32
struct u8_option orientation_types(struct slice word) {
    if (slice_is(word, "portrait"))
        return (struct u8_option){true, 0x3};
    if (slice_is(word, "landscape"))
        return (struct u8_option){true, 0xC};
    if (slice_is(word, "any"))
        return (struct u8_option){true, ORIENTATION_ALL};
    for (uint32_t i = 0; i < ORIENTATIONS.count; i++)
        if (slice_equal(word, ORIENTATIONS.at[i]))
            return (struct u8_option){true, (uint8_t)(1u << i)};
    return (struct u8_option){};
}
