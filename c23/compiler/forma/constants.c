// Constants of files that have no other C of their own.
#include "forma.h"

// forma/src/checked.rs
thread_local struct design_vocab_bool_folding_forma_diagnostic_list_result_tuple_list CHECKED_CHECKED = {};

// forma/src/edit.rs
static const struct slice EDIT_KEYWORDS_1[] = {
    TEXT("r"), TEXT("g"), TEXT("b"), TEXT("h"), TEXT("s"), TEXT("l"), TEXT("w"), TEXT("c"), TEXT("a"),
    TEXT("x"), TEXT("y"), TEXT("z"), TEXT("alpha"), TEXT("from"), TEXT("in"), TEXT("srgb"),
    TEXT("srgb-linear"), TEXT("display-p3"), TEXT("a98-rgb"), TEXT("prophoto-rgb"), TEXT("rec2020"),
    TEXT("xyz"), TEXT("xyz-d50"), TEXT("xyz-d65"), TEXT("lab"), TEXT("lch"), TEXT("oklab"), TEXT("oklch"),
    TEXT("hsl"), TEXT("hwb"), TEXT("shorter"), TEXT("longer"), TEXT("increasing"), TEXT("decreasing"),
    TEXT("transparent"), TEXT("currentcolor"),
};
const struct slice_list EDIT_KEYWORDS = {(void *)EDIT_KEYWORDS_1, 36, 0};

// forma/src/import/dtcg/pen.rs
static const struct slice PEN_SIDES_1[] = {
    TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left"), TEXT("topLeft"), TEXT("topRight"),
    TEXT("bottomRight"), TEXT("bottomLeft"),
};
const struct slice_list PEN_SIDES = {(void *)PEN_SIDES_1, 8, 0};
