// contract/syntax/src/migrate.rs
#include "syntax.h"

// migrate.rs:15-21
struct migrate_edit migrate_edit_new(struct syntax_span start, struct syntax_span end, struct slice text) {
    return (struct migrate_edit){start, end, text};
}

// The byte where line `index` (counted from 0) starts, or the end of `src` when it has no such line.
static size_t migrate_line_start(struct slice src, uint32_t index) {
    if (index == 0)
        return 0;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < src.length; i++)
        if (src.at[i] == '\n' && ++seen == index)
            return i + 1;
    return src.length;
}

// migrate.rs:140-156: a span's column as a byte offset into `src`, moved back to a character boundary.
static size_t migrate_offset(struct slice src, struct syntax_span span, bool end) {
    size_t base = migrate_line_start(src, span.line ? span.line - 1 : 0);
    uint32_t col = end ? span.end_col : span.col;
    size_t at = base + (col ? col - 1 : 0);
    if (at > src.length)
        at = src.length;
    while (at > 0 && at < src.length && (src.at[at] & 0xC0) == 0x80)
        at--;
    return at;
}

static int migrate_edit_order(const void *a, const void *b) {
    const struct size_size_slice_triple *x = a, *y = b;
    if (x->first != y->first)
        return x->first < y->first ? -1 : 1;
    if (x->second != y->second)
        return x->second < y->second ? -1 : 1;
    return 0;
}

// migrate.rs:136-158
struct size_size_slice_triple_list migrate_retired_edits(struct slice src) {
    struct ast_file_partial_result_migrate_edit_list_pair parsed = migration_parsed_with_edits(src, 0);
    struct size_size_slice_triple_list out = {};
    EACH (e, parsed.second)
        PUSH(&out, {migrate_offset(src, e->start, false), migrate_offset(src, e->end, true), e->text});
    SORT(&out, migrate_edit_order);
    return out;
}

// migrate.rs:161-170
bool migrate_is_retired(struct slice id) {
    return slice_in(id, "syntax-list-type", "syntax-method-form", "syntax-view-keyword",
                    "syntax-else-keyword", "syntax-match-default");
}
