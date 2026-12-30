// contract/syntax/src/state.rs
#include "syntax.h"

static const struct slice STATE_STATES_1[] = {TEXT("active"), TEXT("hover"), TEXT("focus-visible"),
                                              TEXT("disabled"), TEXT("checked")};
const struct slice_list STATE_STATES = {(void *)STATE_STATES_1, 5, 0};

// state.rs:10-12
struct slice state_attr(struct slice state, struct slice property) {
    return format("{} {}", state, property);
}

// state.rs:18-20
struct slice_slice_pair_option state_of(struct slice attr) {
    struct slice_slice_option_slice_triple_option parts = state_split(attr);
    if (!parts.some)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {parts.value.first, parts.value.third}};
}

// state.rs:23-25
struct slice_option state_child_of(struct slice attr) {
    struct slice_slice_option_slice_triple_option parts = state_split(attr);
    if (!parts.some)
        return (struct slice_option){};
    return parts.value.second;
}

// state.rs:28-31
struct slice_option state_layer(struct slice attr) {
    struct slice_slice_option_slice_triple_option parts = state_split(attr);
    if (!parts.some)
        return (struct slice_option){};
    struct slice head = slice_to(attr, attr.length - parts.value.third.length);
    return (struct slice_option){true, slice_trim_end(head)};
}

// state.rs:33-42
struct slice_slice_option_slice_triple_option state_split(struct slice attr) {
    struct slice rest, state, row;
    if (!slice_strip_prefix(attr, TEXT(":"), &rest) || slice_starts(rest, TEXT(":")))
        return (struct slice_slice_option_slice_triple_option){};
    if (!slice_split_once(rest, TEXT(" "), &state, &row) || !slice_list_has(STATE_STATES, state))
        return (struct slice_slice_option_slice_triple_option){};
    struct slice after_hash, child, inner;
    if (slice_strip_prefix(row, TEXT("#"), &after_hash)
        && slice_split_once(after_hash, TEXT(" "), &child, &inner))
        return (struct slice_slice_option_slice_triple_option){true, {state, {true, child}, inner}};
    return (struct slice_slice_option_slice_triple_option){true, {state, {}, row}};
}
