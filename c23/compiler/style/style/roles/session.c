// kernel/style/src/style/roles/session.rs
#include "../../style.h"

// session.rs:83-89
struct color_value_option roles_find(struct roles *self, uint8_t id) {
    EACH (pair, self->table)
        if (pair->first == id)
            return (struct color_value_option){true, pair->second};
    return (struct color_value_option){};
}

// session.rs:92-94
bool roles_is_empty(struct roles *self) {
    return !self->table.count;
}

// session.rs:97-103
// Used by `session_bound`, which is not translated yet: its caller's location is not in its signature.
thread_local struct roles *BOUND;
[[maybe_unused]] static thread_local struct roles_shared_list INSTALLED;

// session.rs:111-124
struct roles *session_bound(void) {
    if (BOUND)
        return BOUND;
    // Which sessions still live is not known here, so a guess among several is not reported.
    return INSTALLED.count ? INSTALLED.at[INSTALLED.count - 1] : NEW(struct roles);
}

// session.rs:133-151
// The Rust takes the caller's `Location`; the C form takes its file, line and column.
[[maybe_unused]] static void session_unbound(struct slice file, uint32_t line, uint32_t column) {
    static thread_local struct slice_u32_pair_list seen;
    bool first = true;
    EACH (entry, seen)
        if (slice_equal(entry->first, file) && entry->second == line)
            first = false;
    if (first) {
        if (!seen.at)
            clear_at_end(&seen, sizeof seen);
        PUSH(&seen, {file, line});
        style_diagnostic(
            format("exact: a role resolved at {}:{}:{} with no session bound while several live on this "
                   "thread: the newest installed one's (LLP 1121 stage 5)",
                   file, line, column));
    }
#ifndef NDEBUG
    panic(format("a role resolved at {}:{}:{} with no session bound while several live on this thread", file,
                 line, column));
#endif
}
