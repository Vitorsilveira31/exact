// contract/syntax/src/test_steps.rs
#include "syntax.h"

static const struct slice LAYOUT_MEASURES_1[] = {
    TEXT("width"), TEXT("height"), TEXT("x"),       TEXT("y"),       TEXT("left"),     TEXT("right"),
    TEXT("top"),   TEXT("bottom"), TEXT("centerX"), TEXT("centerY"), TEXT("baseline"),
};
const struct slice_list LAYOUT_MEASURES = {(void *)LAYOUT_MEASURES_1, 11, 0};

// test_steps.rs:86-86
const struct slice FETCH_FAILURE_WORDS = TEXT("timeout, refused, status, decode");

// test_steps.rs:86-86
struct fetch_failure_option fetch_failure_named(struct slice word) {
    if (slice_is(word, "timeout"))
        return (struct fetch_failure_option){true, FETCH_FAILURE_TIMEOUT};
    if (slice_is(word, "refused"))
        return (struct fetch_failure_option){true, FETCH_FAILURE_REFUSED};
    if (slice_is(word, "status"))
        return (struct fetch_failure_option){true, FETCH_FAILURE_STATUS};
    if (slice_is(word, "decode"))
        return (struct fetch_failure_option){true, FETCH_FAILURE_DECODE};
    return (struct fetch_failure_option){};
}

// test_steps.rs:87-87
const struct slice CALL_FAILURE_KIND_WORDS = TEXT("unknown-source, bad-arguments, unavailable");

// test_steps.rs:87-87
struct call_failure_kind_option call_failure_kind_named(struct slice word) {
    if (slice_is(word, "unknown-source"))
        return (struct call_failure_kind_option){true, CALL_FAILURE_KIND_UNKNOWN_SOURCE};
    if (slice_is(word, "bad-arguments"))
        return (struct call_failure_kind_option){true, CALL_FAILURE_KIND_BAD_ARGUMENTS};
    if (slice_is(word, "unavailable"))
        return (struct call_failure_kind_option){true, CALL_FAILURE_KIND_UNAVAILABLE};
    return (struct call_failure_kind_option){};
}

// test_steps.rs:154-157
struct test_steps_step_list_test_steps_step_list_pair test_steps_step_split_launch(
    struct test_steps_step_list steps) {
    uint32_t leading = 0;
    while (leading < steps.count && steps_is_launch(&steps.at[leading]))
        leading++;
    return (struct test_steps_step_list_test_steps_step_list_pair){SUBLIST(steps, 0, leading),
                                                                   SUBLIST(steps, leading, steps.count)};
}
