// contract/lower/src/warning_rank.rs
#include "lower.h"

// warning_rank.rs:12-54
uint8_t warning_rank_rank(struct slice id, struct slice message) {
    if (warning_rank_web_only(id, message))
        return 3;
    if (slice_in(id, "lower-header-unplaced", "lower-header-nested", "lower-header-routeless",
                 "lower-header-no-bar", "lower-navigation-key", "lower-navigation-back-id",
                 "lower-empty-path-parameter", "lower-screen-by-state", "lower-nested-button",
                 "lower-round-button-label", "lower-dialog-role", "lower-level-without-heading",
                 "lower-role-keys", "lower-scroll-grows", "lower-view-no-height", "lower-flex-on-block",
                 "lower-align-self-on-block", "lower-button-stacks", "lower-field-invisible",
                 "lower-border-no-style", "lower-width-padding", "lower-swipe-wiring",
                 "lower-transform-drag-ineligible", "lower-row-delete-button", "lower-delete-row",
                 "lower-byte-bound", "lower-saved-size", "lower-shared-then", "lower-signed-out-answer",
                 "lower-sound-undeclared", "lower-stale-answer", "lower-symbol-tint", "lower-unheard-failure",
                 "lower-symbol-unknown"))
        return 0;
    if (slice_in(id, "lower-symbol-alias", "lower-dialog-unnamed", "lower-image-unnamed",
                 "lower-more-warnings"))
        return 2;
    return 1;
}

// warning_rank.rs:59-71
bool warning_rank_web_only(struct slice id, struct slice message) {
    if (!slice_equal(id, TEXT("lower-symbol-platform")))
        return false;
    // Its first use names the targets, `ships web (…) and linux (…), where
    // it is blank`; a later one, `blank on web too`.
    struct slice targets = {};
    bool shipped = false;
    struct slice rest = {};
    if (slice_split_once(message, TEXT(" ships "), nullptr, &rest)
        && slice_split_once(rest, TEXT(", where it is blank"), &targets, nullptr))
        shipped = true;
    if (shipped)
        return slice_starts(targets, TEXT("web (")) && !slice_contains(targets, TEXT(") and "));
    return slice_contains(message, TEXT(" blank on web too"));
}

// The order of `keep_first`: by rank, the stable sort keeps the source order within one rank.
static int warning_rank_by_rank(void *context, const void *a, const void *b) {
    (void)context;
    const struct lower_error *x = a;
    const struct lower_error *y = b;
    uint8_t x_rank = warning_rank_rank(x->id, x->message);
    uint8_t y_rank = warning_rank_rank(y->id, y->message);
    return x_rank < y_rank ? -1 : x_rank > y_rank;
}

// warning_rank.rs:88-100
void warning_rank_keep_first(struct lower_error_list *out) {
    *out = error_distinct_errors(TAKE(out));
    SORT_WITH(out, warning_rank_by_rank, nullptr);
    uint32_t keep = out->count < WARNINGS_MAX_WARNINGS ? out->count : WARNINGS_MAX_WARNINGS;
    struct lower_error_list left = {};
    for (uint32_t i = keep; i < out->count; i++)
        PUSH(&left, out->at[i]);
    out->count = keep;
    if (!left.count)
        return;
    struct slice_size_pair_list counts = {};
    EACH (w, left)
        PUSH(&counts, ((struct slice_size_pair){w->id, 1}));
    PUSH(out, ((struct lower_error){
                  .id = WARNING_RANK_MORE,
                  .message = warning_rank_not_listed(TEXT("warning"), counts),
                  .span = left.at[0].span,
              }));
}

// warning_rank.rs:103-120
struct slice warning_rank_not_listed(struct slice what, struct slice_size_pair_list left) {
    struct slice_size_pair_list ids = {};
    EACH (entry, left) {
        struct slice_size_pair *known = nullptr;
        EACH (id, ids)
            if (slice_equal(id->first, entry->first)) {
                known = id;
                break;
            }
        if (known)
            known->second += entry->second;
        else
            PUSH(&ids, *entry);
    }
    size_t total = 0;
    EACH (id, ids)
        total += id->second;
    struct slice more = {};
    if (total == 1)
        more = format("1 more {} is", what);
    else
        more = format("{} more {}s are", total, what);
    struct slice_list parts = {};
    EACH (id, ids)
        PUSH(&parts, format("{} `{}`", id->second, id->first));
    return format("{} not listed ({}): repair those above and check again to see the rest", more,
                  slice_join(parts, TEXT(", ")));
}
